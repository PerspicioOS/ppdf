// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/documentlayout.h"
#include "core/renderservice.h"

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>

class Document;

// A área do documento: páginas em rolagem contínua, desenhadas direto no scene graph.
//
// - Fica dentro de um Flickable (que cuida da rolagem); recebe a região visível (viewport) e
//   cria nós só para as páginas que aparecem.
// - Pede as imagens ao RenderService (segundo plano). Enquanto a imagem certa não chega, mostra
//   a melhor que já existe (outro zoom ou a miniatura) esticada, ou a página em branco.
// - Cada página tem resolução limitada (12 MP): a memória fica controlada em qualquer zoom.
// - Seleção de texto com o mouse (arrastar; Shift+clique estende), links (cursor de mão),
//   destaques da pesquisa.
class PageView : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(Document *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(QRectF viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qreal contentWidth READ contentWidth NOTIFY layoutChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY layoutChanged)
    Q_PROPERTY(qreal pageMargin READ pageMargin WRITE setPageMargin NOTIFY layoutChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(QColor selectionColor MEMBER m_selectionColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor searchColor MEMBER m_searchColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor currentSearchColor MEMBER m_currentSearchColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor borderColor MEMBER m_borderColor NOTIFY colorsChanged)

public:
    explicit PageView(QQuickItem *parent = nullptr);
    ~PageView() override;

    Document *document() const { return m_doc; }
    void setDocument(Document *doc);
    QRectF viewport() const { return m_viewport; }
    void setViewport(const QRectF &r);
    qreal contentWidth() const { return m_layout.contentWidth(); }
    qreal contentHeight() const { return m_layout.contentHeight(); }
    qreal pageMargin() const { return m_margin; }
    void setPageMargin(qreal m);
    bool hasSelection() const { return m_hasSelection; }

    // Posições na área de rolagem (para o QML rolar até elas)
    Q_INVOKABLE qreal pageTop(int page) const;
    Q_INVOKABLE QPointF locationPosition(int page, QPointF location) const;    // ponto da página
    Q_INVOKABLE QRectF pageRectToContent(int page, QRectF rect) const;
    Q_INVOKABLE QRectF pageRect(int page) const;
    // Âncora para manter o mesmo ponto sob o mouse ao mudar o zoom ou a rotação
    Q_INVOKABLE QVariantMap anchorAt(QPointF contentPoint) const;
    Q_INVOKABLE QPointF anchorPosition(const QVariantMap &anchor) const;
    // Onde a leitura desta aba parou (guardado no documento ao trocar de aba)
    Q_INVOKABLE void saveViewState();
    Q_INVOKABLE QPointF restoredPosition() const;

    Q_INVOKABLE void copySelection();
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();

    // Para os testes
    int visiblePageCount() const { return int(m_draw.size()); }
    int lastFirstVisible() const { return m_firstVisible; }

signals:
    void documentChanged();
    void viewportChanged();
    void layoutChanged();
    void selectionChanged();
    void colorsChanged();
    void contextMenuRequested(QPointF position);
    void navigateRequested(int page, QPointF location);
    void externalLinkRequested(const QString &url);
    void zoomRequested(qreal steps, QPointF contentPoint);
    void autoScrollRequested(qreal dy);
    // A janela mudou de tamanho (e o zoom de ajuste junto): rolar para manter o mesmo trecho
    void scrollRequested(QPointF position);
    void copied(int characters);

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;
    void updatePolish() override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void hoverMoveEvent(QHoverEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    struct TextPos
    {
        int page = -1;
        QPointF pt;          // pontos da página, já encaixado numa linha; (-1,-1) = borda
    };
    struct DrawPage
    {
        int page = 0;
        QRectF rect;
        QImage base;
        QList<QRectF> selection;
        QList<QRectF> search;
        QList<QRectF> current;
    };

    void relayout();
    QVariantMap currentAnchor() const;
    void scrollToAnchor(const QVariantMap &anchor);
    void onRendered(const RenderKey &key);
    TextPos hitTest(const QPointF &p, bool clampToPage) const;
    bool linkAtPoint(const QPointF &p, int *page, QPointF *location, QString *url) const;
    void updateSelection(const QPointF &itemPos);
    QList<QRectF> selectionRects(int page);
    QList<QRectF> toContent(int page, const QList<QRectF> &pageRects) const;
    void updateCurrentPage();

    QPointer<Document> m_doc;
    DocumentLayout m_layout;
    QRectF m_viewport;
    qreal m_margin = 16;
    bool m_inRelayout = false;
    bool m_layoutReady = false;
    QPointF m_pendingScroll;
    bool m_hasPendingScroll = false;
    int m_pendingSerial = 0;

    QList<DrawPage> m_draw;
    QHash<int, QPair<RenderKey, QImage>> m_shown;     // imagem em exibição, por página visível
    QTimer m_requestTimer;                // agrupa pedidos durante zoom contínuo
    int m_firstVisible = -1;

    // Seleção
    bool m_hasSelection = false;
    TextPos m_selStart, m_selEnd;
    TextPos m_anchor;
    QHash<int, QList<QRectF>> m_selRects;
    bool m_pressed = false;
    bool m_dragging = false;
    QPointF m_pressPos;
    QPointF m_lastScenePos;
    QTimer m_autoScroll;
    qreal m_autoScrollSpeed = 0;
    quint64 m_copyJob = 0;

    QColor m_selectionColor = QColor(61, 174, 233, 90);
    QColor m_searchColor = QColor(255, 196, 0, 110);
    QColor m_currentSearchColor = QColor(255, 140, 0, 150);
    QColor m_borderColor = QColor(0, 0, 0, 40);
};
