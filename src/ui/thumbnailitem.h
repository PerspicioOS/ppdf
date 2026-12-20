// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/renderservice.h"

#include <QColor>
#include <QImage>
#include <QPointer>
#include <QQuickItem>

class Document;

// Miniatura de uma página (barra lateral). Desenha a página encaixada no próprio tamanho,
// centralizada, com borda fina. Renderiza em segundo plano, com prioridade menor que a das
// páginas do documento; só existe enquanto está visível na lista.
class ThumbnailItem : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(Document *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(QColor borderColor MEMBER m_borderColor NOTIFY borderColorChanged)
    Q_PROPERTY(QRectF paintedRect READ paintedRect NOTIFY paintedRectChanged)

public:
    explicit ThumbnailItem(QQuickItem *parent = nullptr);
    ~ThumbnailItem() override;

    Document *document() const { return m_doc; }
    void setDocument(Document *d);
    int page() const { return m_page; }
    void setPage(int p);
    QRectF paintedRect() const { return m_painted; }

signals:
    void documentChanged();
    void pageChanged();
    void borderColorChanged();
    void paintedRectChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void updatePolish() override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    QPointer<Document> m_doc;
    int m_page = -1;
    RenderKey m_key;
    QImage m_image;
    QRectF m_painted;
    QColor m_borderColor = QColor(0, 0, 0, 50);
    bool m_imageChanged = false;
};
