// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include <QApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

#include "app/application.h"
#include "app/documentmanager.h"
#include "app/settings.h"
#include "app/singleinstance.h"
#include "core/history.h"
#include "core/renderservice.h"
#include "core/textservice.h"
#include "ui/iconprovider.h"

namespace {

// Argumentos são só dados: viram caminhos absolutos. Nada passa por um shell.
QString resolvePath(const QString &arg)
{
    QString path = arg;
    if (path.startsWith(QLatin1String("file:")))
        path = QUrl(arg).toLocalFile();
    else if (path.startsWith(QLatin1String("~/")))
        path = QDir::homePath() + path.mid(1);
    return QDir::cleanPath(QFileInfo(QDir::current(), path).absoluteFilePath());
}

}   // namespace

int main(int argc, char *argv[])
{
    // 1) Linha de comando sem interface: "ppdf --help" e "ppdf --version" funcionam sem tela
    QStringList files;
    int page = -1;
    bool newWindow = false;
    {
        QCoreApplication core(argc, argv);
        core.setApplicationName(QStringLiteral("ppdf"));
        core.setApplicationVersion(QStringLiteral(PPDF_VERSION));

        QCommandLineParser parser;
        parser.setApplicationDescription(QStringLiteral(
            "PPDF - visualizador de documentos PDF do Perspicio OS\n\n"
            "Exemplos:\n"
            "  ppdf documento.pdf\n"
            "  ppdf --page 12 manual.pdf\n"
            "  ppdf relatorio.pdf contrato.pdf"));
        const QCommandLineOption helpOption = parser.addHelpOption();
        const QCommandLineOption versionOption = parser.addVersionOption();
        const QCommandLineOption pageOption({QStringLiteral("p"), QStringLiteral("page")},
            QStringLiteral("Abre o (primeiro) documento nesta página."), QStringLiteral("número"));
        const QCommandLineOption newWindowOption({QStringLiteral("n"), QStringLiteral("new-window")},
            QStringLiteral("Abre uma janela separada, mesmo com o PPDF já aberto."));
        parser.addOption(pageOption);
        parser.addOption(newWindowOption);
        parser.addPositionalArgument(QStringLiteral("arquivos"), QStringLiteral("Documentos PDF para abrir."),
                                     QStringLiteral("[arquivos…]"));

        if (!parser.parse(core.arguments())) {
            QTextStream(stderr) << "ppdf: " << parser.errorText() << "\nUse ppdf --help para ver as opções.\n";
            return 2;
        }
        if (parser.isSet(helpOption))
            parser.showHelp(0);
        if (parser.isSet(versionOption))
            parser.showVersion();
        if (parser.isSet(pageOption)) {
            bool ok = false;
            const int p = parser.value(pageOption).toInt(&ok);
            if (!ok || p < 1) {
                QTextStream(stderr) << "ppdf: número de página inválido: " << parser.value(pageOption) << "\n";
                return 2;
            }
            page = p - 1;
        }
        newWindow = parser.isSet(newWindowOption);
        for (const QString &a : parser.positionalArguments()) {
            const QString p = resolvePath(a);
            const QFileInfo fi(p);
            if (!fi.exists()) {
                QTextStream(stderr) << "ppdf: arquivo não encontrado: " << a << "\n";
                continue;
            }
            if (fi.isDir()) {
                QTextStream(stderr) << "ppdf: «" << a << "» é uma pasta, não um documento.\n";
                continue;
            }
            files << p;
        }
        // Já existe um PPDF aberto? Entrega os arquivos para ele (abre em novas abas).
        if (!newWindow && !files.isEmpty() && SingleInstance::sendToRunning(files, page))
            return 0;
    }

    // 2) Interface. QApplication (e não QGuiApplication) só por causa do diálogo de impressão
    // do sistema; o visual é todo QML com o Perspicio UI.
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("PPDF"));
    app.setOrganizationName(QStringLiteral("Perspicio"));
    app.setApplicationDisplayName(QStringLiteral("PPDF"));
    app.setApplicationVersion(QStringLiteral(PPDF_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("ppdf"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("ppdf"), QIcon(QStringLiteral(":/ppdf/icons/ppdf.svg"))));

    // Avisos internos do Qt PDF sobre destinos sem posição (comuns e inofensivos) não interessam
    // a quem abre o PPDF pelo terminal
    QLoggingCategory::setFilterRules(QStringLiteral("qt.pdf.*.warning=false\nqt.pdf.*.debug=false"));

    QQuickStyle::setStyle(QStringLiteral("Basic"));
    // Sem tema de ícones definido (fora do Plasma), usa o Breeze, que o Perspicio OS instala
    if (QIcon::themeName().isEmpty() || QIcon::themeName() == QLatin1String("hicolor"))
        QIcon::setThemeName(QStringLiteral("breeze"));
    QIcon::setFallbackThemeName(QStringLiteral("hicolor"));

    RenderService renderService;
    TextService textService;
    History history;
    Settings settings;
    DocumentManager documents(&history);
    PpdfApp ppdfApp;

    SingleInstance instance;
    if (!newWindow)
        instance.listen();
    QObject::connect(&instance, &SingleInstance::filesRequested, &app, [&](const QStringList &list, int p) {
        for (int i = 0; i < list.size(); ++i)
            documents.openFile(list[i], i == 0 ? p : -1);
        ppdfApp.raiseMainWindow();
    });

    for (int i = 0; i < files.size(); ++i)
        documents.openFile(files[i], i == 0 ? page : -1);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("icon"), new IconProvider);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("PPDF", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    ppdfApp.setMainWindow(window);

    // Medição (docs/RELATORIO.md): PPDF_BENCH_PROBE=frame imprime o instante do primeiro quadro;
    // =rendered, o do primeiro quadro com a página do documento já desenhada. Depois sai.
    const QByteArray probe = qgetenv("PPDF_BENCH_PROBE");
    if (!probe.isEmpty() && window) {
        auto report = [window] {
            QObject::connect(window, &QQuickWindow::frameSwapped, window, [] {
                // Memória do processo agora (RSS) e o pico (HWM), em KB, lidas de /proc
                QString rss, hwm;
                QFile status(QStringLiteral("/proc/self/status"));
                if (status.open(QIODevice::ReadOnly)) {
                    for (const QByteArray &line : status.readAll().split('\n')) {
                        if (line.startsWith("VmRSS:"))
                            rss = QString::fromLatin1(line.mid(6).trimmed().split(' ').value(0));
                        else if (line.startsWith("VmHWM:"))
                            hwm = QString::fromLatin1(line.mid(6).trimmed().split(' ').value(0));
                    }
                }
                QTextStream(stdout) << "PROBE " << QDateTime::currentMSecsSinceEpoch() << " RSS " << rss
                                    << " HWM " << hwm << Qt::endl;
                QTimer::singleShot(qEnvironmentVariableIntValue("PPDF_BENCH_LINGER"), qApp, &QCoreApplication::quit);
            }, Qt::SingleShotConnection);
            window->update();
        };
        if (probe == "rendered" && documents.count() > 0) {
            auto conn = std::make_shared<QMetaObject::Connection>();
            *conn = QObject::connect(&renderService, &RenderService::rendered, window,
                                     [report, conn](const RenderKey &k) {
                                         if (k.thumbnail)
                                             return;
                                         QObject::disconnect(*conn);
                                         report();
                                     });
        } else {
            report();
        }
    }

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&] { documents.saveAll(); });
    const int rc = app.exec();
    engine.clearComponentCache();
    return rc;
}
