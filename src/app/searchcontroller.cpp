// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "searchcontroller.h"

#include "core/textservice.h"

#include <QPdfDocument>
#include <QPdfSelection>

SearchController::SearchController(QObject *parent)
    : QObject(parent)
{
    auto *svc = TextService::instance();
    connect(svc, &TextService::searchResults, this, &SearchController::onResults);
    connect(svc, &TextService::searchProgress, this, &SearchController::onProgress);
    connect(svc, &TextService::searchFinished, this, &SearchController::onFinished);
}

SearchController::~SearchController()
{
    if (m_handle && TextService::instance())
        TextService::instance()->cancel(m_handle->id);
}

void SearchController::setDocument(const DocHandlePtr &handle, QPdfDocument *doc)
{
    m_handle = handle;
    m_doc = doc;
}

int SearchController::lowerBound(int page, int start) const
{
    auto it = std::lower_bound(m_hits.cbegin(), m_hits.cend(), std::make_pair(page, start),
                               [](const Hit &h, const std::pair<int, int> &k) {
                                   return h.page < k.first || (h.page == k.first && h.start < k.second);
                               });
    return int(it - m_hits.cbegin());
}

int SearchController::currentIndex() const
{
    if (m_curPage < 0)
        return -1;
    const int i = lowerBound(m_curPage, m_curStart);
    return i < m_hits.size() && m_hits[i].page == m_curPage && m_hits[i].start == m_curStart ? i : -1;
}

int SearchController::currentPage() const
{
    return m_curPage;
}

void SearchController::setBusy(bool b)
{
    if (m_busy == b)
        return;
    m_busy = b;
    emit busyChanged();
}

void SearchController::setQuery(const QString &q, int fromPage)
{
    const QString query = q.trimmed().isEmpty() ? QString() : q;
    if (query == m_query && (m_busy || !m_hits.isEmpty()))
        return;
    m_query = query;
    m_hits.clear();
    m_rectCache.clear();
    m_curPage = m_curStart = -1;
    m_progress = 0;
    emit queryChanged();
    emit resultsChanged();
    emit currentChanged();
    emit progressChanged();
    if (!m_handle || query.isEmpty()) {
        m_search = 0;
        if (m_handle)
            TextService::instance()->cancel(m_handle->id);
        setBusy(false);
        return;
    }
    m_search = TextService::instance()->search(m_handle, query, std::max(0, fromPage));
    setBusy(true);
}

void SearchController::clear()
{
    setQuery(QString(), 0);
}

void SearchController::onResults(quint64 search, int page, const QVector<int> &starts, int length)
{
    if (search != m_search || starts.isEmpty())
        return;
    const int at = lowerBound(page, starts.first());
    QVector<Hit> add;
    add.reserve(starts.size());
    for (int s : starts)
        add.append({page, s, length});
    m_hits.insert(at, add.size(), Hit{});
    std::copy(add.cbegin(), add.cend(), m_hits.begin() + at);
    emit resultsChanged();
    // Primeira ocorrência encontrada (a busca começa pela página atual): vira a atual
    if (m_curPage < 0)
        setCurrent(at, true);
    else
        emit currentChanged();      // o índice da atual pode ter mudado
}

void SearchController::onProgress(quint64 search, int done, int total)
{
    if (search != m_search || total <= 0)
        return;
    m_progress = qreal(done) / total;
    emit progressChanged();
}

void SearchController::onFinished(quint64 search)
{
    if (search != m_search)
        return;
    m_progress = 1;
    emit progressChanged();
    setBusy(false);
}

void SearchController::setCurrent(int index, bool reveal)
{
    if (index < 0 || index >= m_hits.size())
        return;
    m_curPage = m_hits[index].page;
    m_curStart = m_hits[index].start;
    emit currentChanged();
    if (reveal) {
        const QList<QRectF> rects = hitRects(index);
        QRectF r;
        for (const QRectF &x : rects)
            r = r.united(x);
        emit revealRequested(m_curPage, r);
    }
}

void SearchController::next(int fromPage)
{
    if (m_hits.isEmpty())
        return;
    int i = currentIndex();
    if (i < 0 || m_hits[i].page != fromPage && std::abs(m_hits[i].page - fromPage) > 1) {
        // A vista foi para outro lugar: continua a partir da página visível
        i = lowerBound(fromPage, 0);
        setCurrent(i < m_hits.size() ? i : 0, true);
        return;
    }
    setCurrent((i + 1) % int(m_hits.size()), true);
}

void SearchController::previous(int fromPage)
{
    if (m_hits.isEmpty())
        return;
    int i = currentIndex();
    if (i < 0 || m_hits[i].page != fromPage && std::abs(m_hits[i].page - fromPage) > 1) {
        i = lowerBound(fromPage + 1, 0) - 1;
        setCurrent(i >= 0 ? i : int(m_hits.size()) - 1, true);
        return;
    }
    setCurrent((i - 1 + int(m_hits.size())) % int(m_hits.size()), true);
}

QPair<int, int> SearchController::hitsOnPage(int page) const
{
    const int first = lowerBound(page, 0);
    int last = first - 1;
    while (last + 1 < m_hits.size() && m_hits[last + 1].page == page)
        ++last;
    return {first, last};
}

QList<QRectF> SearchController::hitRects(int index)
{
    if (index < 0 || index >= m_hits.size() || !m_doc)
        return {};
    const Hit &h = m_hits[index];
    const quint64 key = (quint64(h.page) << 32) | quint32(h.start);
    auto it = m_rectCache.constFind(key);
    if (it != m_rectCache.cend())
        return *it;
    QList<QRectF> rects;
    const QList<QPolygonF> polys = m_doc->getSelectionAtIndex(h.page, h.start, h.length).bounds();
    for (const QPolygonF &p : polys)
        rects << p.boundingRect();
    if (m_rectCache.size() > 4000)
        m_rectCache.clear();
    m_rectCache.insert(key, rects);
    return rects;
}
