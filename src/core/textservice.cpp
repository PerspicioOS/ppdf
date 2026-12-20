// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "textservice.h"

#include "textgeometry.h"
#include "textsearch.h"

#include <QPdfDocument>
#include <QPdfSelection>

namespace {
TextService *g_instance = nullptr;
}

TextService *TextService::instance()
{
    if (!g_instance)
        g_instance = new TextService;
    return g_instance;
}

TextService::TextService(QObject *parent)
    : QObject(parent)
{
    if (!g_instance)
        g_instance = this;
    m_thread = std::thread([this] { run(); });
}

TextService::~TextService()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_quit = true;
        m_jobs.clear();
    }
    m_wake.notify_all();
    if (m_thread.joinable())
        m_thread.join();
    if (g_instance == this)
        g_instance = nullptr;
}

quint64 TextService::search(const DocHandlePtr &doc, const QString &query, int startPage)
{
    Job job;
    job.doc = doc;
    job.isSearch = true;
    job.query = query;
    job.startPage = startPage;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        job.id = ++m_counter;
        // Pesquisa nova do mesmo documento: as anteriores deixam de valer
        m_jobs.removeIf([&](const Job &j) { return j.isSearch && j.doc == doc; });
        if (m_current)
            m_canceled << m_current;      // conferido entre páginas; ver canceled()
        m_jobs.append(job);
    }
    m_wake.notify_one();
    return job.id;
}

void TextService::cancel(quint64 docId)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_jobs.removeIf([docId](const Job &j) { return j.doc && j.doc->id == docId; });
    if (m_current)
        m_canceled << m_current;
}

quint64 TextService::extract(const DocHandlePtr &doc, int firstPage, QPointF a, int lastPage, QPointF b)
{
    Job job;
    job.doc = doc;
    job.isSearch = false;
    job.firstPage = firstPage;
    job.lastPage = lastPage;
    job.a = a;
    job.b = b;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        job.id = ++m_counter;
        m_jobs.append(job);
    }
    m_wake.notify_one();
    return job.id;
}

bool TextService::canceled(quint64 id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_quit || m_canceled.contains(id);
}

QString TextService::pageText(DocHandle *h, int page)
{
    if (!h->doc || page < 0 || page >= h->pageCount)
        return {};
    if (h->hasPageText.size() == h->pageCount && h->hasPageText[page])
        return h->pageText[page];
    const QString text = h->doc->getAllText(page).text();
    const qint64 bytes = text.size() * 2;
    if (h->textCacheBytes + bytes <= DocHandle::kTextCacheLimit) {
        if (h->hasPageText.size() != h->pageCount) {
            h->pageText.resize(h->pageCount);
            h->hasPageText.fill(false, h->pageCount);
        }
        h->pageText[page] = text;
        h->hasPageText[page] = true;
        h->textCacheBytes += bytes;
    }
    return text;
}

QPair<QPointF, QPointF> TextService::pageTextEnds(QPdfDocument *doc, int page)
{
    if (!doc)
        return {};
    const QPdfSelection all = doc->getAllText(page);
    const int n = all.endIndex();
    if (n <= 0)
        return {};
    // Pula caracteres gerados sem caixa (quebras de linha) nas pontas
    auto charCenter = [&](int i) {
        const QRectF r = doc->getSelectionAtIndex(page, i, 1).boundingRectangle().normalized();
        return r.width() > 0.1 && r.height() > 0.1 ? r.center() : QPointF();
    };
    QPointF first, last;
    for (int i = 0; i < n && i < 16 && first.isNull(); ++i)
        first = charCenter(i);
    for (int i = n - 1; i >= 0 && i >= n - 16 && last.isNull(); --i)
        last = charCenter(i);
    return {first, last};
}

void TextService::run()
{
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_wake.wait(lock, [this] { return m_quit || !m_jobs.isEmpty(); });
            if (m_quit)
                return;
            job = m_jobs.takeFirst();
            m_current = job.id;
            m_canceled.clear();
        }
        if (job.isSearch)
            runSearch(job);
        else
            runExtract(job);
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_current = 0;
        }
    }
}

void TextService::runSearch(const Job &job)
{
    const QString query = TextSearch::fold(job.query);
    DocHandle *h = job.doc.get();
    int count = 0;
    {
        QMutexLocker locker(&h->mutex);
        count = h->alive ? h->pageCount : 0;
    }
    const int start = count > 0 ? std::clamp(job.startPage, 0, count - 1) : 0;
    for (int i = 0; i < count; ++i) {
        if (canceled(job.id))
            return;
        const int page = (start + i) % count;
        QString text;
        {
            QMutexLocker locker(&h->mutex);
            if (!h->alive)
                return;
            text = pageText(h, page);
        }
        const QVector<int> hits = TextSearch::findAll(TextSearch::fold(text), query);
        const quint64 id = job.id;
        const int len = int(query.size());
        if (!hits.isEmpty())
            QMetaObject::invokeMethod(this, [this, id, page, hits, len] { emit searchResults(id, page, hits, len); },
                                      Qt::QueuedConnection);
        if ((i + 1) % 25 == 0 || i + 1 == count) {
            const int done = i + 1;
            QMetaObject::invokeMethod(this, [this, id, done, count] { emit searchProgress(id, done, count); },
                                      Qt::QueuedConnection);
        }
    }
    const quint64 id = job.id;
    QMetaObject::invokeMethod(this, [this, id] { emit searchFinished(id); }, Qt::QueuedConnection);
}

void TextService::runExtract(const Job &job)
{
    // Convenção: a = (-1, -1) começa no início da primeira página; b = (-1, -1) vai até o fim
    // da última. Páginas do meio entram inteiras.
    const QPointF kEdge(-1, -1);
    DocHandle *h = job.doc.get();
    QStringList parts;
    for (int page = job.firstPage; page <= job.lastPage; ++page) {
        QMutexLocker locker(&h->mutex);
        if (!h->alive || !h->doc)
            break;
        const bool fromStart = page != job.firstPage || job.a == kEdge;
        const bool toEnd = page != job.lastPage || job.b == kEdge;
        if (fromStart && toEnd) {
            parts << pageText(h, page);
            continue;
        }
        const QPair<QPointF, QPointF> ends = pageTextEnds(h->doc, page);
        if (ends.first.isNull() && ends.second.isNull())
            continue;
        const QPointF a = fromStart ? ends.first : job.a;
        const QPointF b = toEnd ? ends.second : job.b;
        parts << h->doc->getSelection(page, a, b).text();
    }
    QString text = parts.join(QLatin1Char('\n'));
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.remove(QChar(0x0002));         // hífen de quebra de linha gerado pelo PDFium
    text.remove(QChar(0xFFFE));
    const quint64 id = job.id;
    QMetaObject::invokeMethod(this, [this, id, text] { emit extracted(id, text); }, Qt::QueuedConnection);
}
