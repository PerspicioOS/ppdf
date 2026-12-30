// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "app/application.h"
#include "app/document.h"
#include "app/documentmanager.h"
#include "app/settings.h"
#include "core/history.h"
#include "core/renderservice.h"

#include <QFile>
#include <QPdfDocument>
#include <QPdfSelection>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

static const QString kData = QStringLiteral(PPDF_TEST_DATA);

class TstDocument : public QObject
{
    Q_OBJECT

private slots:
    void openSample()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        QCOMPARE(d.state(), QStringLiteral("loading"));
        d.load();
        QCOMPARE(d.state(), QStringLiteral("ready"));
        QCOMPARE(d.pageCount(), 12);
        QCOMPARE(d.title(), QStringLiteral("Documento de exemplo do PPDF"));
        QCOMPARE(d.fileName(), QStringLiteral("sample.pdf"));
        // Página deitada (8) e página em pé com /Rotate 90 (9, exibida deitada)
        QVERIFY(d.pageSizes().at(7).width() > d.pageSizes().at(7).height());
        QVERIFY(d.pageSizes().at(8).width() > d.pageSizes().at(8).height());
        QVERIFY(d.pageSizes().at(0).width() < d.pageSizes().at(0).height());
        QVERIFY(d.lineRects(2).size() > 30);
    }

    void outline()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        OutlineModel *o = d.outline();
        QCOMPARE(o->rowCount(), 14);
        QVERIFY(d.hasOutline());
        int sections = 0;
        for (int r = 0; r < o->rowCount(); ++r) {
            const QModelIndex i = o->index(r);
            if (o->data(i, OutlineModel::LevelRole).toInt() == 1) {
                ++sections;
                QVERIFY(o->data(i, OutlineModel::TitleRole).toString().startsWith(QStringLiteral("Secao")));
            }
        }
        QCOMPARE(sections, 2);
        QCOMPARE(o->data(o->index(0), OutlineModel::PageRole).toInt(), 0);
        QCOMPARE(o->rowForPage(5), o->rowCount() > 0 ? 7 : -1);   // "Capitulo 6"
        // Recolher "Capitulo 2" esconde a seção dele
        const int before = o->rowCount();
        o->toggle(1);
        QCOMPARE(o->rowCount(), before - 1);
        o->toggle(1);
        QCOMPARE(o->rowCount(), before);
    }

    void links()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        // O link interno, o externo e o endereço escrito no texto (que o PDFium também reconhece)
        const QList<Document::Link> &links = d.links(0);
        QVERIFY(links.size() >= 2);
        bool internal = false, external = false;
        for (const Document::Link &l : links) {
            if (l.page == 4)
                internal = true;
            if (l.url == QLatin1String("https://example.org"))
                external = true;
            QVERIFY(!l.rects.isEmpty());
        }
        QVERIFY(internal);
        QVERIFY(external);
        QVERIFY(d.links(3).isEmpty());
    }

    void rotatedPage()
    {
        // Página 9: em pé no arquivo, com /Rotate 90 (exibida deitada). O Qt PDF entrega a
        // imagem e as posições do texto já giradas; o retângulo de uma palavra cai nas letras.
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        const QSizeF page = d.pageSizes().at(8);
        QVERIFY(page.width() > page.height());
        const QString text = d.pdf()->getAllText(8).text();
        const int i = int(text.indexOf(QStringLiteral("perspicio09")));
        QVERIFY(i >= 0);
        const QRectF word = d.pdf()->getSelectionAtIndex(8, i, 11).boundingRectangle().normalized();
        QVERIFY(QRectF(QPointF(0, 0), page).contains(word));
        QVERIFY(word.height() > word.width());           // a palavra corre na vertical
        const QImage img = RenderService::renderNow(d.pdf(), RenderKey{0, 8, 0, page.toSize(), false});
        int dark = 0;
        const QRect box = word.toRect().intersected(img.rect());
        for (int y = box.top(); y <= box.bottom(); ++y)
            for (int x = box.left(); x <= box.right(); ++x)
                dark += qGray(img.pixel(x, y)) < 128;
        QVERIFY2(dark > 30, qPrintable(QString::number(dark)));
        // Começo e fim do texto da página (seleção de página inteira)
        const auto ends = d.textEnds(8);
        QVERIFY(!ends.first.isNull() && !ends.second.isNull());
        QVERIFY(d.pdf()->getSelection(8, ends.first, ends.second).text().contains(QStringLiteral("perspicio09")));
    }

    void password()
    {
        Document d(kData + QStringLiteral("/protected.pdf"));
        d.load();
        QCOMPARE(d.state(), QStringLiteral("password"));
        QVERIFY(!d.passwordRejected());
        d.unlock(QStringLiteral("errada"));
        QCOMPARE(d.state(), QStringLiteral("password"));
        QVERIFY(d.passwordRejected());
        QSignalSpy loaded(&d, &Document::loaded);
        d.unlock(QStringLiteral("perspicio"));
        QCOMPARE(d.state(), QStringLiteral("ready"));
        QCOMPARE(loaded.count(), 1);
        QCOMPARE(d.pageCount(), 12);
        QVERIFY(d.pdf()->password().isEmpty());     // a senha não fica guardada
    }

    void javascriptIsInert()
    {
        // O Qt PDF não tem motor de JavaScript: o documento abre e nada é executado
        Document d(kData + QStringLiteral("/javascript.pdf"));
        d.load();
        QCOMPARE(d.state(), QStringLiteral("ready"));
        QCOMPARE(d.pageCount(), 12);
    }

    void errors()
    {
        Document missing(QStringLiteral("/nao/existe.pdf"));
        missing.load();
        QCOMPARE(missing.state(), QStringLiteral("error"));
        QVERIFY(!missing.errorMessage().isEmpty());

        QTemporaryDir dir;
        const QString fake = dir.filePath(QStringLiteral("falso.pdf"));
        QFile f(fake);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("isto não é um PDF\n");
        f.close();
        Document bad(fake);
        bad.load();
        QCOMPARE(bad.state(), QStringLiteral("error"));

        const QString empty = dir.filePath(QStringLiteral("vazio.pdf"));
        QFile e(empty);
        QVERIFY(e.open(QIODevice::WriteOnly));
        e.close();
        Document zero(empty);
        zero.load();
        QCOMPARE(zero.state(), QStringLiteral("error"));
    }

    void zoomAndRotation()
    {
        Document d(kData + QStringLiteral("/sample.pdf"));
        d.load();
        QCOMPARE(d.zoomMode(), QStringLiteral("width"));
        d.setZoom(2.5);
        QCOMPARE(d.zoomMode(), QStringLiteral("custom"));
        d.setZoom(100);
        QCOMPARE(d.zoom(), 4.0);
        d.setFitZoom(0.8);
        QCOMPARE(d.zoomMode(), QStringLiteral("custom"));
        d.rotateBy(-1);
        QCOMPARE(d.rotation(), 3);
        QVERIFY(d.pageAspect(0) < 1);       // girada: mais larga que alta
        d.setCurrentPage(500);
        QCOMPARE(d.currentPage(), 11);
    }

    void managerAndHistory()
    {
        QTemporaryDir dir;
        History history(dir.filePath(QStringLiteral("h.json")));
        Settings settings(dir.filePath(QStringLiteral("s.conf")));
        DocumentManager m(&history);
        const QString path = kData + QStringLiteral("/sample.pdf");
        Document *d = m.openFile(QUrl::fromLocalFile(path).toString());
        QVERIFY(d);
        QCOMPARE(m.count(), 1);
        QTRY_COMPARE(d->state(), QStringLiteral("ready"));
        QCOMPARE(m.openFile(path), d);                    // já aberto: mesma aba
        QCOMPARE(m.count(), 1);
        QCOMPARE(m.recentFiles().size(), 1);
        d->setCurrentPage(6);
        m.closeDocument(d);
        QCOMPARE(m.count(), 0);
        QVERIFY(m.current() == nullptr);
        QCOMPARE(history.lastPage(path), 6);
        // Reabrir continua da página 7 (índice 6)
        QSignalSpy opened(&m, &DocumentManager::opened);
        Document *again = m.openFile(path);
        QTRY_COMPARE(again->state(), QStringLiteral("ready"));
        QCOMPARE(again->initialPage(), 6);
        QCOMPARE(again->currentPage(), 6);
        QCOMPARE(opened.count(), 1);
        QCOMPARE(opened.at(0).at(1).toInt(), 6);
        // Página pedida explicitamente vence o histórico
        Document *other = m.openFile(kData + QStringLiteral("/javascript.pdf"), 3);
        QTRY_COMPARE(other->state(), QStringLiteral("ready"));
        QCOMPARE(other->currentPage(), 3);
        QCOMPARE(m.count(), 2);
        m.moveDocument(1, 0);
        QCOMPARE(m.at(0), other);
        QCOMPARE(m.current(), other);
        m.clearHistory();
        QCOMPARE(m.recentFiles().size(), 0);
    }

    void pageInOpenDocument()       // "ppdf --page" com o documento já numa aba
    {
        QTemporaryDir dir;
        History history(dir.filePath(QStringLiteral("h.json")));
        DocumentManager m(&history);
        const QString path = kData + QStringLiteral("/sample.pdf");
        Document *d = m.openFile(path);
        QCOMPARE(m.openFile(path, 2), d);                 // ainda abrindo
        QTRY_COMPARE(d->state(), QStringLiteral("ready"));
        QCOMPARE(d->currentPage(), 2);
        Document::ViewState saved;
        saved.valid = true;
        saved.page = 1;
        d->setViewState(saved);
        m.openFile(kData + QStringLiteral("/javascript.pdf"));
        QSignalSpy requested(d, &Document::pageRequested);
        QCOMPARE(m.openFile(path), d);                    // sem página: fica onde estava
        QCOMPARE(requested.count(), 0);
        QVERIFY(d->viewState().valid);
        QCOMPARE(m.openFile(path, 7), d);
        QCOMPARE(m.current(), d);
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toInt(), 7);
        QCOMPARE(d->currentPage(), 7);
        QCOMPARE(d->initialPage(), 7);
        QVERIFY(!d->viewState().valid);
        m.openFile(path, 999);                            // além do fim: a última
        QCOMPARE(d->currentPage(), 11);
        QCOMPARE(m.count(), 2);
    }

    void linkSafety()
    {
        PpdfApp app;
        QVERIFY(app.isAllowedLink(QStringLiteral("https://example.org/a?b=1")));
        QVERIFY(app.isAllowedLink(QStringLiteral("http://example.org")));
        QVERIFY(app.isAllowedLink(QStringLiteral("mailto:alguem@example.org")));
        QVERIFY(!app.isAllowedLink(QStringLiteral("file:///etc/passwd")));
        QVERIFY(!app.isAllowedLink(QStringLiteral("javascript:alert(1)")));
        QVERIFY(!app.isAllowedLink(QStringLiteral("smb://servidor/x")));
        QVERIFY(!app.isAllowedLink(QStringLiteral("https://")));
        QVERIFY(!app.isAllowedLink(QStringLiteral("/usr/bin/xterm")));
        QVERIFY(!app.openExternalLink(QStringLiteral("file:///etc/passwd")));
    }
};

QTEST_MAIN(TstDocument)
#include "tst_document.moc"
