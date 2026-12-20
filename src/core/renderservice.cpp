// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "renderservice.h"

#include "pagegeometry.h"

#include <QPainter>
#include <QPdfDocument>
#include <QPointer>

namespace {
RenderService *g_instance = nullptr;
int costOf(const QImage &img) { return std::max<qint64>(1, img.sizeInBytes() / 1024); }
}

size_t qHash(const RenderKey &k, size_t seed)
{
    return qHashMulti(seed, k.doc, k.page, k.rotation, k.size.width(), k.size.height(), k.thumbnail);
}

RenderService *RenderService::instance()
{
    if (!g_instance)
        g_instance = new RenderService;
    return g_instance;
}

RenderService::RenderService(qint64 pageBudget, qint64 thumbBudget, QObject *parent)
    : QObject(parent)
{
    m_pages.setMaxCost(int(pageBudget / 1024));
    m_thumbs.setMaxCost(int(thumbBudget / 1024));
    if (!g_instance)
        g_instance = this;
    m_thread = std::thread([this] { run(); });
}

RenderService::~RenderService()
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

void RenderService::submit(const void *owner, const QList<Request> &requests)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_jobs.removeIf([owner](const Job &j) { return j.owner == owner; });
        for (const Request &r : requests) {
            if (!r.doc || contains(r.key))
                continue;
            if (m_busy && m_inFlight == r.key)
                continue;
            bool duplicate = false;
            for (const Job &j : std::as_const(m_jobs))
                if (j.request.key == r.key) {
                    duplicate = true;
                    break;
                }
            if (!duplicate)
                m_jobs.append({owner, r, ++m_sequence});
        }
    }
    m_wake.notify_one();
}

void RenderService::cancel(const void *owner)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_jobs.removeIf([owner](const Job &j) { return j.owner == owner; });
}

void RenderService::dropDocument(quint64 docId)
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_jobs.removeIf([docId](const Job &j) { return j.request.key.doc == docId; });
    }
    const auto pageKeys = m_pages.keys();
    for (const RenderKey &k : pageKeys)
        if (k.doc == docId)
            m_pages.remove(k);
    const auto thumbKeys = m_thumbs.keys();
    for (const RenderKey &k : thumbKeys)
        if (k.doc == docId)
            m_thumbs.remove(k);
}

QImage RenderService::cached(const RenderKey &key) const
{
    const QImage *img = key.thumbnail ? m_thumbs.object(key) : m_pages.object(key);
    return img ? *img : QImage();
}

bool RenderService::contains(const RenderKey &key) const
{
    return key.thumbnail ? m_thumbs.contains(key) : m_pages.contains(key);
}

QImage RenderService::anyCached(quint64 doc, int page, int rotation, bool includeThumbnails) const
{
    QImage best;
    auto consider = [&](const QCache<RenderKey, QImage> &cache) {
        const auto keys = cache.keys();
        for (const RenderKey &k : keys) {
            if (k.doc != doc || k.page != page || k.rotation != rotation)
                continue;
            const QImage *img = cache.object(k);
            if (img && img->width() > best.width())
                best = *img;
        }
    };
    consider(m_pages);
    if (best.isNull() && includeThumbnails)
        consider(m_thumbs);
    return best;
}

qint64 RenderService::pageCacheBytes() const { return qint64(m_pages.totalCost()) * 1024; }
qint64 RenderService::thumbCacheBytes() const { return qint64(m_thumbs.totalCost()) * 1024; }

int RenderService::pendingCount() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return int(m_jobs.size()) + (m_busy ? 1 : 0);
}

QImage RenderService::renderNow(QPdfDocument *doc, const RenderKey &key)
{
    if (!doc || key.size.isEmpty())
        return {};
    QPdfDocumentRenderOptions options;
    options.setRotation(PageGeometry::pdfRotation(key.rotation));
    options.setRenderFlags(QPdfDocumentRenderOptions::RenderFlag::Annotations);
    // Sempre a página inteira: o recorte (scaledClipRect) do Qt PDF sai deslocado alguns pixels
    // em relação à página inteira, o que desalinharia seleção e destaques.
    const QImage raw = doc->render(key.page, key.size, options);
    if (raw.isNull())
        return {};
    // O Qt PDF devolve fundo transparente; a página de papel é branca e opaca.
    QImage page(raw.size(), QImage::Format_RGB32);
    page.fill(Qt::white);
    QPainter p(&page);
    p.drawImage(0, 0, raw);
    p.end();
    return page;
}

void RenderService::run()
{
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_wake.wait(lock, [this] { return m_quit || !m_jobs.isEmpty(); });
            if (m_quit)
                return;
            // Menor prioridade primeiro; empate: o pedido mais antigo
            int best = 0;
            for (int i = 1; i < m_jobs.size(); ++i) {
                const Job &a = m_jobs[i], &b = m_jobs[best];
                if (a.request.priority < b.request.priority
                    || (a.request.priority == b.request.priority && a.sequence < b.sequence))
                    best = i;
            }
            job = m_jobs.takeAt(best);
            m_inFlight = job.request.key;
            m_busy = true;
        }

        QImage image;
        {
            DocHandle *h = job.request.doc.get();
            QMutexLocker locker(&h->mutex);
            if (h->alive && h->doc)
                image = renderNow(h->doc, job.request.key);
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_busy = false;
            m_inFlight = RenderKey();
        }
        if (!image.isNull()) {
            const RenderKey key = job.request.key;
            QMetaObject::invokeMethod(this, [this, key, image] { store(key, image); }, Qt::QueuedConnection);
        }
    }
}

void RenderService::store(const RenderKey &key, const QImage &image)
{
    auto *copy = new QImage(image);
    if (key.thumbnail)
        m_thumbs.insert(key, copy, costOf(image));
    else
        m_pages.insert(key, copy, costOf(image));
    emit rendered(key);
}
