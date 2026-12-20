// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "printrenderer.h"

#include "renderservice.h"

#include <QPainter>
#include <QPdfDocument>

#include <cmath>

namespace PrintRenderer {

bool drawPage(QPdfDocument *doc, int page, QPainter &painter, const QRectF &target, qreal dpi, qreal maxDpi)
{
    if (!doc || page < 0 || page >= doc->pageCount() || target.isEmpty())
        return false;
    const QSizeF pts = doc->pagePointSize(page);
    if (pts.isEmpty())
        return false;
    // Página deitada numa folha em pé (ou o contrário): gira 90°
    const bool pageLandscape = pts.width() > pts.height();
    const bool targetLandscape = target.width() > target.height();
    const int rotation = pageLandscape != targetLandscape ? 1 : 0;
    const QSizeF shown = rotation ? pts.transposed() : pts;

    // Encaixa sem distorcer, centralizada
    const qreal fit = std::min(target.width() / shown.width(), target.height() / shown.height());
    const QSizeF drawSize = shown * fit;
    const QRectF drawRect(target.x() + (target.width() - drawSize.width()) / 2,
                          target.y() + (target.height() - drawSize.height()) / 2,
                          drawSize.width(), drawSize.height());

    // Resolução da imagem: a da impressora, limitada (padrão 300 dpi) e a no máximo ~60 MP
    const qreal effDpi = std::min(dpi, maxDpi);
    QSizeF px = drawSize * (effDpi / std::max<qreal>(dpi, 1));
    const qreal mp = px.width() * px.height() / 1e6;
    if (mp > 60)
        px *= std::sqrt(60 / mp);
    RenderKey key;
    key.page = page;
    key.rotation = rotation;
    key.size = px.toSize().expandedTo(QSize(1, 1));
    const QImage image = RenderService::renderNow(doc, key);
    if (image.isNull())
        return false;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(drawRect, image);
    return true;
}

}   // namespace PrintRenderer
