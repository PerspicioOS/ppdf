// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "pagegeometry.h"

namespace PageGeometry {

int normalizedRotation(int rotation)
{
    return ((rotation % 4) + 4) % 4;
}

QSizeF rotatedSize(const QSizeF &size, int rotation)
{
    return normalizedRotation(rotation) % 2 ? size.transposed() : size;
}

QPointF pageToView(const QPointF &p, const QSizeF &s, int rotation, qreal scale)
{
    switch (normalizedRotation(rotation)) {
    case 1: return QPointF((s.height() - p.y()) * scale, p.x() * scale);
    case 2: return QPointF((s.width() - p.x()) * scale, (s.height() - p.y()) * scale);
    case 3: return QPointF(p.y() * scale, (s.width() - p.x()) * scale);
    default: return p * scale;
    }
}

QPointF viewToPage(const QPointF &v, const QSizeF &s, int rotation, qreal scale)
{
    if (scale <= 0)
        return {};
    const QPointF q = v / scale;
    switch (normalizedRotation(rotation)) {
    case 1: return QPointF(q.y(), s.height() - q.x());
    case 2: return QPointF(s.width() - q.x(), s.height() - q.y());
    case 3: return QPointF(s.width() - q.y(), q.x());
    default: return q;
    }
}

QRectF pageRectToView(const QRectF &r, const QSizeF &s, int rotation, qreal scale)
{
    return QRectF(pageToView(r.topLeft(), s, rotation, scale),
                  pageToView(r.bottomRight(), s, rotation, scale)).normalized();
}

QPdfDocumentRenderOptions::Rotation pdfRotation(int rotation)
{
    switch (normalizedRotation(rotation)) {
    case 1: return QPdfDocumentRenderOptions::Rotation::Clockwise90;
    case 2: return QPdfDocumentRenderOptions::Rotation::Clockwise180;
    case 3: return QPdfDocumentRenderOptions::Rotation::Clockwise270;
    default: return QPdfDocumentRenderOptions::Rotation::None;
    }
}

}   // namespace PageGeometry
