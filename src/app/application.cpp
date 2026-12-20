// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "application.h"

#include "core/printrenderer.h"
#include "document.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPainter>
#include <QPdfDocument>
#include <QPrintDialog>
#include <QPrinter>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

namespace {
PpdfApp *g_instance = nullptr;
}

PpdfApp::PpdfApp(QObject *parent)
    : QObject(parent)
{
    if (!g_instance)
        g_instance = this;
}

PpdfApp::~PpdfApp()
{
    if (m_printer)
        finishPrint(false, QString());
    if (g_instance == this)
        g_instance = nullptr;
}

PpdfApp *PpdfApp::instance()
{
    return g_instance;
}

PpdfApp *PpdfApp::create(QQmlEngine *, QJSEngine *)
{
    if (!g_instance)
        g_instance = new PpdfApp;
    QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
    return g_instance;
}

QString PpdfApp::version() const
{
    return QStringLiteral(PPDF_VERSION);
}

QString PpdfApp::urlToPath(const QUrl &url) const
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

QUrl PpdfApp::pathToUrl(const QString &path) const
{
    return QUrl::fromLocalFile(path);
}

QUrl PpdfApp::folderUrl(const QString &filePath) const
{
    if (filePath.isEmpty())
        return documentsUrl();
    return QUrl::fromLocalFile(QFileInfo(filePath).absolutePath());
}

QUrl PpdfApp::documentsUrl() const
{
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return QUrl::fromLocalFile(QDir(docs).exists() ? docs : QDir::homePath());
}

QString PpdfApp::displayPath(const QString &path) const
{
    const QString home = QDir::homePath();
    if (path == home)
        return QStringLiteral("~");
    if (path.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + path.mid(home.size());
    return path;
}

bool PpdfApp::fileExists(const QString &path) const
{
    return QFileInfo::exists(path);
}

void PpdfApp::openFolder(const QString &filePath) const
{
    QDesktopServices::openUrl(folderUrl(filePath));
}

bool PpdfApp::isAllowedLink(const QString &url) const
{
    const QUrl u(url, QUrl::StrictMode);
    if (!u.isValid())
        return false;
    const QString scheme = u.scheme().toLower();
    if (scheme == QLatin1String("mailto"))
        return !u.path().isEmpty();
    return (scheme == QLatin1String("http") || scheme == QLatin1String("https")) && !u.host().isEmpty();
}

bool PpdfApp::openExternalLink(const QString &url) const
{
    if (!isAllowedLink(url))
        return false;
    return QDesktopServices::openUrl(QUrl(url, QUrl::StrictMode));
}

void PpdfApp::copyText(const QString &text) const
{
    QGuiApplication::clipboard()->setText(text);
}

void PpdfApp::raiseMainWindow()
{
    if (!m_window)
        return;
    if (m_window->visibility() == QWindow::Minimized)
        m_window->showNormal();
    m_window->raise();
    m_window->requestActivate();
}

// ---------- Impressão ----------

bool PpdfApp::print(Document *doc)
{
    if (!doc || doc->state() != QLatin1String("ready") || m_printer)
        return false;
    auto *printer = new QPrinter(QPrinter::HighResolution);
    printer->setDocName(doc->title());
    printer->setFromTo(1, doc->pageCount());
    QPrintDialog dialog(printer);
    dialog.setWindowTitle(tr("Imprimir"));
    dialog.setMinMax(1, doc->pageCount());
    dialog.setOption(QAbstractPrintDialog::PrintCurrentPage, true);
    dialog.setOption(QAbstractPrintDialog::PrintToFile, true);
    dialog.setOption(QAbstractPrintDialog::PrintPageRange, true);
    dialog.setOption(QAbstractPrintDialog::PrintSelection, false);
    if (dialog.exec() != QDialog::Accepted) {
        delete printer;
        return false;
    }
    QList<int> pages;
    const int n = doc->pageCount();
    switch (printer->printRange()) {
    case QPrinter::CurrentPage:
        pages << doc->currentPage();
        break;
    case QPrinter::PageRange: {
        const QPageRanges ranges = printer->pageRanges();
        for (int i = 0; i < n; ++i)
            if (ranges.isEmpty() || ranges.contains(i + 1))
                pages << i;
        break;
    }
    default:
        for (int i = 0; i < n; ++i)
            pages << i;
    }
    m_ownsPrinter = true;
    if (!startPrint(doc, printer, pages)) {
        if (m_printer != printer)
            delete printer;
        return false;
    }
    return true;
}

bool PpdfApp::startPrint(Document *doc, QPrinter *printer, const QList<int> &pages)
{
    if (!doc || !printer || pages.isEmpty() || m_printer)
        return false;
    m_printDoc = doc;
    m_printer = printer;
    m_printPages = pages;
    m_printDone = 0;
    m_printCanceled = false;
    m_painter = new QPainter;
    if (!m_painter->begin(printer)) {
        delete m_painter;
        m_painter = nullptr;
        m_printer = nullptr;
        if (m_ownsPrinter)
            delete printer;
        m_ownsPrinter = false;
        emit notify(tr("Não foi possível começar a impressão."));
        return false;
    }
    emit printingChanged();
    emit printProgress();
    QTimer::singleShot(0, this, &PpdfApp::printNextPage);
    return true;
}

void PpdfApp::printNextPage()
{
    if (!m_printer)
        return;
    if (m_printCanceled || !m_printDoc) {
        m_printer->abort();
        finishPrint(false, tr("Impressão cancelada."));
        return;
    }
    if (m_printDone >= m_printPages.size()) {
        finishPrint(true, m_printPages.size() == 1 ? tr("1 página enviada para impressão.")
                                                  : tr("%1 páginas enviadas para impressão.").arg(m_printPages.size()));
        return;
    }
    if (m_printDone > 0)
        m_printer->newPage();
    const QRectF target = m_printer->pageLayout().paintRectPixels(m_printer->resolution());
    const QRectF area(0, 0, target.width(), target.height());
    const bool ok = PrintRenderer::drawPage(m_printDoc->pdf(), m_printPages[m_printDone], *m_painter, area,
                                            m_printer->resolution());
    if (!ok) {
        m_printer->abort();
        finishPrint(false, tr("Não foi possível imprimir a página %1.").arg(m_printPages[m_printDone] + 1));
        return;
    }
    ++m_printDone;
    emit printProgress();
    QTimer::singleShot(0, this, &PpdfApp::printNextPage);
}

void PpdfApp::cancelPrint()
{
    m_printCanceled = true;
}

void PpdfApp::finishPrint(bool ok, const QString &message)
{
    if (m_painter) {
        if (m_painter->isActive())
            m_painter->end();
        delete m_painter;
        m_painter = nullptr;
    }
    if (m_ownsPrinter)
        delete m_printer;
    m_printer = nullptr;
    m_ownsPrinter = false;
    m_printPages.clear();
    m_printDoc = nullptr;
    emit printingChanged();
    emit printProgress();
    emit printFinished(ok, message);
    if (!message.isEmpty())
        emit notify(message);
}
