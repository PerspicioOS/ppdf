// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "documentmanager.h"

#include "core/renderservice.h"
#include "core/textservice.h"
#include "settings.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

namespace {
DocumentManager *g_instance = nullptr;

QString toPath(const QString &pathOrUrl)
{
    if (pathOrUrl.startsWith(QLatin1String("file:")))
        return QUrl(pathOrUrl).toLocalFile();
    return pathOrUrl;
}
}

DocumentManager::DocumentManager(History *history, QObject *parent)
    : QObject(parent)
    , m_history(history)
{
    if (!g_instance)
        g_instance = this;
    connect(m_history, &History::changed, this, &DocumentManager::recentChanged);
}

DocumentManager::~DocumentManager()
{
    saveAll();
    qDeleteAll(m_docs);
    if (g_instance == this)
        g_instance = nullptr;
}

DocumentManager *DocumentManager::instance()
{
    return g_instance;
}

DocumentManager *DocumentManager::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
    return g_instance;
}

Document *DocumentManager::current() const
{
    return m_current >= 0 && m_current < m_docs.size() ? m_docs[m_current] : nullptr;
}

void DocumentManager::setCurrentIndex(int i)
{
    if (m_docs.isEmpty())
        i = -1;
    else
        i = std::clamp(i, 0, int(m_docs.size()) - 1);
    if (i == m_current)
        return;
    if (Document *old = current())
        remember(old);
    m_current = i;
    emit currentChanged();
}

Document *DocumentManager::openFile(const QString &pathOrUrl, int page)
{
    const QString path = QDir::cleanPath(QFileInfo(toPath(pathOrUrl)).absoluteFilePath());
    if (path.isEmpty())
        return nullptr;
    // Já aberto: muda para a aba e, se foi pedida, para a página
    for (int i = 0; i < m_docs.size(); ++i) {
        if (m_docs[i]->filePath() == path) {
            setCurrentIndex(i);
            if (page >= 0)
                m_docs[i]->requestPage(page);
            return m_docs[i];
        }
    }
    auto *doc = new Document(path, this);
    const bool remember = !Settings::instance() || Settings::instance()->rememberPosition();
    const int last = remember ? m_history->lastPage(path) : -1;
    const int initial = page >= 0 ? page : std::max(0, last);
    doc->setInitialPage(initial);
    if (Settings::instance())
        doc->setZoomMode(Settings::instance()->defaultZoom());
    m_docs << doc;
    emit documentsChanged();
    setCurrentIndex(int(m_docs.size()) - 1);
    // Ao abrir: entra no histórico; avisa a interface (que mostra "continuando da página…")
    const int restored = page < 0 && last > 0 ? initial : -1;
    connect(doc, &Document::loaded, this, [this, doc, restored] {
        m_history->touch(doc->filePath());
        emit opened(doc, restored);
    });
    // A aba aparece primeiro; o arquivo abre logo em seguida
    QMetaObject::invokeMethod(doc, &Document::load, Qt::QueuedConnection);
    return doc;
}

void DocumentManager::openFiles(const QStringList &list)
{
    for (const QString &p : list)
        openFile(p);
}

void DocumentManager::remember(Document *doc)
{
    if (doc && doc->state() == QLatin1String("ready"))
        m_history->setPage(doc->filePath(), doc->currentPage());
}

void DocumentManager::saveAll()
{
    for (Document *d : std::as_const(m_docs))
        remember(d);
    m_history->flush();
}

void DocumentManager::closeDocument(Document *doc)
{
    const int i = indexOf(doc);
    if (i < 0)
        return;
    remember(doc);
    RenderService::instance()->dropDocument(doc->handle()->id);
    TextService::instance()->cancel(doc->handle()->id);
    m_docs.removeAt(i);
    int next = m_current;
    if (i < m_current || m_current >= m_docs.size())
        next = m_current - 1;
    m_current = -2;               // força o aviso de mudança
    emit documentsChanged();
    setCurrentIndex(m_docs.isEmpty() ? -1 : std::max(0, next));
    if (m_docs.isEmpty() && m_current != -1) {
        m_current = -1;
        emit currentChanged();
    }
    doc->deleteLater();
}

void DocumentManager::closeOthers(Document *keep)
{
    const QList<Document *> list = m_docs;
    for (Document *d : list)
        if (d != keep)
            closeDocument(d);
}

void DocumentManager::moveDocument(int from, int to)
{
    if (from < 0 || from >= m_docs.size() || to < 0 || to >= m_docs.size() || from == to)
        return;
    Document *cur = current();
    m_docs.move(from, to);
    m_current = int(m_docs.indexOf(cur));
    emit documentsChanged();
    emit currentChanged();
}

Document *DocumentManager::at(int i) const
{
    return i >= 0 && i < m_docs.size() ? m_docs[i] : nullptr;
}

int DocumentManager::indexOf(Document *doc) const
{
    return int(m_docs.indexOf(doc));
}

QVariantList DocumentManager::recentFiles() const
{
    QVariantList out;
    const QString home = QDir::homePath();
    for (const History::Entry &e : m_history->recent(10)) {
        const QFileInfo fi(e.path);
        QString folder = fi.absolutePath();
        if (folder == home)
            folder = QStringLiteral("~");
        else if (folder.startsWith(home + QLatin1Char('/')))
            folder = QLatin1Char('~') + folder.mid(home.size());
        out << QVariantMap{{QStringLiteral("path"), e.path},
                           {QStringLiteral("name"), fi.fileName()},
                           {QStringLiteral("folder"), folder},
                           {QStringLiteral("page"), e.page}};
    }
    return out;
}

void DocumentManager::clearHistory()
{
    m_history->clear();
}

void DocumentManager::removeRecent(const QString &path)
{
    m_history->remove(path);
}
