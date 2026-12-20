// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "thumbnailitem.h"

#include "app/document.h"
#include "core/pagegeometry.h"

#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGSimpleRectNode>

namespace {
class ThumbNode : public QSGNode
{
public:
    ~ThumbNode() override { delete texture; }
    QSGSimpleRectNode *border = nullptr;
    QSGSimpleRectNode *paper = nullptr;
    QSGImageNode *image = nullptr;
    QSGTexture *texture = nullptr;
};
}

ThumbnailItem::ThumbnailItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    connect(RenderService::instance(), &RenderService::rendered, this, [this](const RenderKey &k) {
        if (k == m_key)
            polish();
    });
    connect(this, &ThumbnailItem::borderColorChanged, this, [this] { update(); });
}

ThumbnailItem::~ThumbnailItem()
{
    if (RenderService::instance())
        RenderService::instance()->cancel(this);
}

void ThumbnailItem::setDocument(Document *d)
{
    if (d == m_doc)
        return;
    if (m_doc)
        disconnect(m_doc, nullptr, this, nullptr);
    m_doc = d;
    if (m_doc)
        connect(m_doc, &Document::rotationChanged, this, [this] { polish(); });
    polish();
    emit documentChanged();
}

void ThumbnailItem::setPage(int p)
{
    if (p == m_page)
        return;
    m_page = p;
    polish();
    emit pageChanged();
}

void ThumbnailItem::geometryChange(const QRectF &n, const QRectF &o)
{
    QQuickItem::geometryChange(n, o);
    if (n.size() != o.size())
        polish();
}

void ThumbnailItem::updatePolish()
{
    if (!m_doc || m_doc->state() != QLatin1String("ready") || m_page < 0 || m_page >= m_doc->pageCount()
        || width() <= 0 || height() <= 0 || !window()) {
        RenderService::instance()->cancel(this);
        return;
    }
    const int rot = m_doc->rotation();
    const QSizeF s = PageGeometry::rotatedSize(m_doc->pageSizes().at(m_page), rot);
    const qreal fit = std::min(width() / s.width(), height() / s.height());
    const QSizeF shown = s * fit;
    const QRectF painted(std::round((width() - shown.width()) / 2), std::round((height() - shown.height()) / 2),
                         std::round(shown.width()), std::round(shown.height()));
    if (painted != m_painted) {
        m_painted = painted;
        emit paintedRectChanged();
    }
    const qreal dpr = window()->effectiveDevicePixelRatio();
    RenderKey key;
    key.doc = m_doc->handle()->id;
    key.page = m_page;
    key.rotation = rot;
    key.size = (painted.size() * dpr).toSize().expandedTo(QSize(1, 1));
    key.thumbnail = true;
    m_key = key;
    auto *svc = RenderService::instance();
    QImage img = svc->cached(key);
    if (img.isNull()) {
        // Enquanto isso, uma página do documento que já esteja pronta serve (reduzida)
        img = svc->anyCached(key.doc, m_page, rot, false);
        svc->submit(this, {RenderService::Request{m_doc->handle(), key, 5}});
    } else {
        svc->cancel(this);
    }
    if (img.cacheKey() != m_image.cacheKey()) {
        m_image = img;
        m_imageChanged = true;
    }
    update();
}

QSGNode *ThumbnailItem::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<ThumbNode *>(old);
    if (!node) {
        node = new ThumbNode;
        node->border = new QSGSimpleRectNode;
        node->paper = new QSGSimpleRectNode;
        node->paper->setColor(Qt::white);
        node->appendChildNode(node->border);
        node->appendChildNode(node->paper);
    }
    if (m_painted.isEmpty()) {
        node->border->setRect(QRectF());
        node->paper->setRect(QRectF());
        return node;
    }
    node->border->setColor(m_borderColor);
    node->border->setRect(m_painted.adjusted(-1, -1, 1, 1));
    node->paper->setRect(m_painted);
    if (m_imageChanged) {
        m_imageChanged = false;
        if (node->image) {
            node->removeChildNode(node->image);
            delete node->image;
            node->image = nullptr;
        }
        delete node->texture;
        node->texture = nullptr;
        if (!m_image.isNull() && window()) {
            node->texture = window()->createTextureFromImage(m_image, QQuickWindow::TextureIsOpaque);
            node->image = window()->createImageNode();
            node->image->setTexture(node->texture);
            node->image->setOwnsTexture(false);
            node->image->setFiltering(QSGTexture::Linear);
            node->appendChildNode(node->image);
        }
    }
    if (node->image)
        node->image->setRect(m_painted);
    return node;
}
