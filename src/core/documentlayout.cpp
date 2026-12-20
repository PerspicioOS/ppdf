// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "documentlayout.h"

#include "pagegeometry.h"

#include <algorithm>

void DocumentLayout::setPageSizes(const QVector<QSizeF> &sizes)
{
    m_sizes = sizes;
    // Tamanho típico: mediana das larguras e das alturas
    if (!sizes.isEmpty()) {
        QVector<qreal> w, h;
        w.reserve(sizes.size());
        h.reserve(sizes.size());
        for (const QSizeF &s : sizes) {
            w << s.width();
            h << s.height();
        }
        const int mid = int(sizes.size() / 2);
        std::nth_element(w.begin(), w.begin() + mid, w.end());
        std::nth_element(h.begin(), h.begin() + mid, h.end());
        m_typical = QSizeF(w[mid], h[mid]);
    } else {
        m_typical = QSizeF(595, 842);
    }
    relayout();
}

void DocumentLayout::setParameters(qreal scale, int rotation, qreal viewportWidth, qreal spacing, qreal margin)
{
    m_scale = scale > 0 ? scale : 1;
    m_rotation = PageGeometry::normalizedRotation(rotation);
    m_viewportWidth = viewportWidth;
    m_spacing = spacing;
    m_margin = margin;
    relayout();
}

void DocumentLayout::relayout()
{
    const int n = count();
    m_top.resize(n);
    m_heights.resize(n);
    m_widths.resize(n);
    qreal y = m_margin;
    qreal maxW = 0;
    for (int i = 0; i < n; ++i) {
        const QSizeF s = PageGeometry::rotatedSize(m_sizes[i], m_rotation) * m_scale;
        m_top[i] = y;
        m_heights[i] = s.height();
        m_widths[i] = s.width();
        maxW = std::max(maxW, s.width());
        y += s.height() + m_spacing;
    }
    if (n > 0)
        y -= m_spacing;
    m_contentHeight = y + m_margin;
    m_contentWidth = std::max(m_viewportWidth, maxW + 2 * m_margin);
}

QSizeF DocumentLayout::pageSize(int page) const
{
    return page >= 0 && page < count() ? m_sizes[page] : QSizeF();
}

QRectF DocumentLayout::pageRect(int page) const
{
    if (page < 0 || page >= count())
        return {};
    // Página que cabe na largura da tela: centralizada na tela. Mais larga: encostada na margem
    // (rola na horizontal). Assim uma página deitada num documento em pé não empurra as outras.
    const qreal w = m_widths[page];
    const qreal x = w + 2 * m_margin <= m_viewportWidth ? (m_viewportWidth - w) / 2 : m_margin;
    return QRectF(x, m_top[page], w, m_heights[page]);
}

int DocumentLayout::pageAtY(qreal y) const
{
    const int n = count();
    if (n == 0)
        return -1;
    // Primeira página cujo fim (topo + altura + metade do espaço) passa de y
    auto it = std::upper_bound(m_top.cbegin(), m_top.cend(), y);
    int i = int(it - m_top.cbegin()) - 1;
    i = std::clamp(i, 0, n - 1);
    if (i + 1 < n && y > m_top[i] + m_heights[i] + m_spacing / 2)
        ++i;
    return i;
}

QPair<int, int> DocumentLayout::pagesInRange(qreal y0, qreal y1) const
{
    const int n = count();
    if (n == 0 || y1 < y0)
        return {0, -1};
    int first = pageAtY(y0);
    if (first > 0 && m_top[first] > y0 && m_top[first - 1] + m_heights[first - 1] > y0)
        --first;
    int last = first;
    while (last + 1 < n && m_top[last + 1] <= y1)
        ++last;
    // Descarta páginas que só aparecem no espaço entre elas
    if (m_top[first] + m_heights[first] < y0 && first < last)
        ++first;
    if (m_top[last] > y1 && last > first)
        --last;
    return {first, last};
}

qreal DocumentLayout::fitWidthZoom(qreal viewportWidth, int rotation, qreal margin) const
{
    const QSizeF s = PageGeometry::rotatedSize(m_typical, rotation);
    if (s.width() <= 0)
        return 1;
    return std::max(0.05, (viewportWidth - 2 * margin) / (s.width() * PageGeometry::kPointsToPixels));
}

qreal DocumentLayout::fitPageZoom(qreal viewportWidth, qreal viewportHeight, int rotation, qreal margin) const
{
    const QSizeF s = PageGeometry::rotatedSize(m_typical, rotation);
    if (s.width() <= 0 || s.height() <= 0)
        return 1;
    const qreal zw = (viewportWidth - 2 * margin) / (s.width() * PageGeometry::kPointsToPixels);
    const qreal zh = (viewportHeight - 2 * margin) / (s.height() * PageGeometry::kPointsToPixels);
    return std::max(0.05, std::min(zw, zh));
}
