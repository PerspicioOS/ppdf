// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "textgeometry.h"

#include <algorithm>
#include <cmath>

namespace TextGeometry {

QList<QRectF> lineRects(const QList<QPolygonF> &bounds)
{
    QList<QRectF> out;
    out.reserve(bounds.size());
    for (const QPolygonF &poly : bounds) {
        const QRectF r = poly.boundingRect().normalized();
        if (r.width() > 0.1 && r.height() > 0.1)
            out << r;
    }
    return out;
}

static qreal distance(const QRectF &r, const QPointF &p)
{
    const qreal dx = std::max({r.left() - p.x(), 0.0, p.x() - r.right()});
    const qreal dy = std::max({r.top() - p.y(), 0.0, p.y() - r.bottom()});
    // Ao arrastar, trocar de linha pesa mais que andar ao longo dela
    return r.width() >= r.height() ? std::hypot(dx, dy * 3) : std::hypot(dx * 3, dy);
}

QPointF snap(const QList<QRectF> &lines, const QPointF &p)
{
    if (lines.isEmpty())
        return p;
    const QRectF *best = &lines.first();
    qreal bestD = distance(*best, p);
    for (const QRectF &r : lines) {
        const qreal d = distance(r, p);
        if (d < bestD) {
            bestD = d;
            best = &r;
        }
    }
    const QRectF &r = *best;
    if (r.width() >= r.height()) {
        const qreal inset = std::min<qreal>(0.5, r.width() / 4);
        return QPointF(std::clamp(p.x(), r.left() + inset, r.right() - inset), r.center().y());
    }
    const qreal inset = std::min<qreal>(0.5, r.height() / 4);
    return QPointF(r.center().x(), std::clamp(p.y(), r.top() + inset, r.bottom() - inset));
}

}   // namespace TextGeometry
