// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "pageview.h"

#include "app/document.h"
#include "core/pagegeometry.h"
#include "core/textgeometry.h"
#include "core/textservice.h"

#include <QClipboard>
#include <QCursor>
#include <QGuiApplication>
#include <QPdfDocument>
#include <QPdfSelection>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGNode>
#include <QSGSimpleRectNode>
#include <QSGTexture>

#include <cmath>

namespace {

constexpr qreal kSpacing = 12;               // entre páginas
// Limite de uma página renderizada: 12 MP (≈ 48 MB) e 8192 px de lado (limite de textura).
// Uma A4 fica nítida até 400% numa tela comum; acima disso (páginas enormes, telas HiDPI com
// muito zoom) a imagem é ampliada e perde um pouco de nitidez.
constexpr qint64 kMaxBasePixels = 12'000'000;
constexpr int kMaxBaseSide = 8192;
constexpr qint64 kMaxPrefetchBytes = 16ll << 20;
const QPointF kEdge(-1, -1);

// Nó raiz: guarda as texturas enviadas à placa de vídeo, para não reenviar a cada quadro.
// Vive na linha de renderização; as texturas são apagadas junto com ele.
class RootNode : public QSGNode
{
public:
    ~RootNode() override { qDeleteAll(textures); }
    QHash<qint64, QSGTexture *> textures;
};

}   // namespace

PageView::PageView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAcceptHoverEvents(true);
    setActiveFocusOnTab(false);

    connect(RenderService::instance(), &RenderService::rendered, this, &PageView::onRendered);
    connect(TextService::instance(), &TextService::extracted, this, [this](quint64 job, const QString &text) {
        if (job != m_copyJob)
            return;
        m_copyJob = 0;
        QGuiApplication::clipboard()->setText(text);
        emit copied(int(text.size()));
    });

    m_requestTimer.setSingleShot(true);
    m_requestTimer.setInterval(60);
    connect(&m_requestTimer, &QTimer::timeout, this, [this] { polish(); });

    m_autoScroll.setInterval(16);
    connect(&m_autoScroll, &QTimer::timeout, this, [this] {
        if (!m_dragging || m_autoScrollSpeed == 0) {
            m_autoScroll.stop();
            return;
        }
        emit autoScrollRequested(m_autoScrollSpeed);
        updateSelection(mapFromScene(m_lastScenePos));
    });
    connect(this, &PageView::colorsChanged, this, [this] { update(); });
}

PageView::~PageView()
{
    if (RenderService::instance())
        RenderService::instance()->cancel(this);
}

void PageView::setDocument(Document *doc)
{
    if (doc == m_doc)
        return;
    if (m_doc) {
        disconnect(m_doc, nullptr, this, nullptr);
        disconnect(m_doc->search(), nullptr, this, nullptr);
    }
    RenderService::instance()->cancel(this);
    m_doc = doc;
    m_hasSelection = false;
    m_selRects.clear();
    m_draw.clear();
    m_shown.clear();
    m_layoutReady = false;
    if (m_doc) {
        connect(m_doc, &Document::zoomChanged, this, &PageView::relayout);
        connect(m_doc, &Document::rotationChanged, this, [this] {
            m_selRects.clear();
            relayout();
        });
        connect(m_doc, &Document::stateChanged, this, &PageView::relayout);
        connect(m_doc->search(), &SearchController::resultsChanged, this, [this] { polish(); });
        connect(m_doc->search(), &SearchController::currentChanged, this, [this] { polish(); });
    }
    relayout();
    emit documentChanged();
    emit selectionChanged();
}

void PageView::setViewport(const QRectF &r)
{
    if (r == m_viewport)
        return;
    const bool resized = !qFuzzyCompare(r.width(), m_viewport.width()) || !qFuzzyCompare(r.height(), m_viewport.height());
    if (resized) {
        // Mudou o tamanho (e o zoom de ajuste junto): continua no mesmo trecho do documento
        const QVariantMap anchor = currentAnchor();
        m_viewport = r;
        relayout();
        scrollToAnchor(anchor);
    } else {
        m_viewport = r;
    }
    polish();
    updateCurrentPage();
    emit viewportChanged();
}

void PageView::setPageMargin(qreal m)
{
    if (qFuzzyCompare(m, m_margin))
        return;
    const QVariantMap anchor = currentAnchor();
    m_margin = m;
    relayout();
    scrollToAnchor(anchor);
}

QVariantMap PageView::currentAnchor() const
{
    // Ponto do documento no alto da tela. Se uma rolagem já foi pedida e ainda não aplicada
    // (vários redimensionamentos seguidos, como ao entrar na tela cheia), parte dela.
    QRectF v = m_viewport;
    if (m_hasPendingScroll)
        v.moveTopLeft(m_pendingScroll);
    if (!m_layoutReady || v.height() <= 0)
        return {};
    return anchorAt(QPointF(v.center().x(), v.top()));
}

void PageView::scrollToAnchor(const QVariantMap &anchor)
{
    if (anchor.isEmpty() || !m_layoutReady)
        return;
    const QPointF p = anchorPosition(anchor);
    const QPointF target(std::max<qreal>(0, p.x() - m_viewport.width() / 2), p.y());
    QPointF cur = m_hasPendingScroll ? m_pendingScroll : m_viewport.topLeft();
    if (QLineF(target, cur).length() <= 0.5)
        return;
    m_pendingScroll = target;
    m_hasPendingScroll = true;
    const int serial = ++m_pendingSerial;
    QMetaObject::invokeMethod(this, [this, target, serial] {
        if (serial != m_pendingSerial)
            return;          // um pedido mais novo vai valer
        m_hasPendingScroll = false;
        emit scrollRequested(target);
    }, Qt::QueuedConnection);
}

void PageView::relayout()
{
    if (m_inRelayout)
        return;
    m_inRelayout = true;
    const qreal oldW = m_layout.contentWidth(), oldH = m_layout.contentHeight();
    const bool wasReady = m_layoutReady;
    const qreal oldScale = m_layout.scale();
    if (!m_doc || m_doc->state() != QLatin1String("ready")) {
        m_layout.setPageSizes({});
        m_layout.setParameters(1, 0, m_viewport.width(), kSpacing, m_margin);
        m_layoutReady = false;
    } else {
        if (!m_layoutReady || m_layout.count() != m_doc->pageCount())
            m_layout.setPageSizes(m_doc->pageSizes());
        m_layoutReady = true;
        const int rot = m_doc->rotation();
        if (m_viewport.width() > 0) {
            if (m_doc->zoomMode() == QLatin1String("width"))
                m_doc->setFitZoom(m_layout.fitWidthZoom(m_viewport.width(), rot, m_margin));
            else if (m_doc->zoomMode() == QLatin1String("page"))
                m_doc->setFitZoom(m_layout.fitPageZoom(m_viewport.width(), m_viewport.height(), rot, m_margin));
        }
        m_layout.setParameters(m_doc->zoom() * PageGeometry::kPointsToPixels, rot, m_viewport.width(), kSpacing,
                               m_margin);
    }
    m_inRelayout = false;
    if (!qFuzzyCompare(oldW, m_layout.contentWidth()) || !qFuzzyCompare(oldH, m_layout.contentHeight()))
        emit layoutChanged();
    // Zoom mudando (Ctrl+roda, redimensionar): espera um instante antes de pedir as imagens
    // novas, para não renderizar tamanhos intermediários. Na primeira vez, pede na hora.
    if (wasReady && m_layoutReady && !qFuzzyCompare(oldScale, m_layout.scale()))
        m_requestTimer.start();
    polish();
}

// ---------- Posições ----------

qreal PageView::pageTop(int page) const
{
    const QRectF r = m_layout.pageRect(page);
    return r.isNull() ? 0 : std::max<qreal>(0, r.top() - m_margin / 2);
}

QRectF PageView::pageRect(int page) const
{
    return m_layout.pageRect(page);
}

QPointF PageView::locationPosition(int page, QPointF location) const
{
    const QRectF r = m_layout.pageRect(page);
    if (r.isNull())
        return {};
    const QPointF v = PageGeometry::pageToView(location, m_layout.pageSize(page), m_layout.rotation(), m_layout.scale());
    return r.topLeft() + v;
}

QRectF PageView::pageRectToContent(int page, QRectF rect) const
{
    const QRectF r = m_layout.pageRect(page);
    if (r.isNull())
        return {};
    return PageGeometry::pageRectToView(rect, m_layout.pageSize(page), m_layout.rotation(), m_layout.scale())
        .translated(r.topLeft());
}

QVariantMap PageView::anchorAt(QPointF p) const
{
    const int page = m_layout.pageAtY(p.y());
    if (page < 0)
        return {};
    const QRectF r = m_layout.pageRect(page);
    const QPointF local = p - r.topLeft();
    const QPointF pt = PageGeometry::viewToPage(local, m_layout.pageSize(page), m_layout.rotation(), m_layout.scale());
    return {{QStringLiteral("page"), page}, {QStringLiteral("x"), pt.x()}, {QStringLiteral("y"), pt.y()}};
}

QPointF PageView::anchorPosition(const QVariantMap &a) const
{
    if (a.isEmpty())
        return {};
    return locationPosition(a.value(QStringLiteral("page")).toInt(),
                            QPointF(a.value(QStringLiteral("x")).toReal(), a.value(QStringLiteral("y")).toReal()));
}

void PageView::saveViewState()
{
    if (!m_doc || !m_layoutReady)
        return;
    Document::ViewState s;
    s.valid = true;
    s.page = m_layout.pageAtY(m_viewport.top());
    const QRectF r = m_layout.pageRect(s.page);
    s.offsetY = r.height() > 0 ? (m_viewport.top() - r.top()) / r.height() : 0;
    s.centerX = m_layout.contentWidth() > 0 ? m_viewport.center().x() / m_layout.contentWidth() : 0.5;
    m_doc->setViewState(s);
}

QPointF PageView::restoredPosition() const
{
    if (!m_doc || !m_layoutReady)
        return {};
    const Document::ViewState s = m_doc->viewState();
    if (!s.valid) {
        const int page = std::max(0, m_doc->initialPage());
        return QPointF(0, page > 0 ? pageTop(page) : 0);
    }
    const QRectF r = m_layout.pageRect(s.page);
    return QPointF(std::max<qreal>(0, s.centerX * m_layout.contentWidth() - m_viewport.width() / 2),
                   r.top() + s.offsetY * r.height());
}

void PageView::updateCurrentPage()
{
    if (!m_doc || !m_layoutReady || m_viewport.height() <= 0)
        return;
    int page;
    if (m_viewport.bottom() >= m_layout.contentHeight() - 1)
        page = m_layout.count() - 1;                     // fim do documento: a última página
    else
        page = m_layout.pageAtY(m_viewport.top() + m_viewport.height() * 0.3);
    m_doc->setCurrentPage(page);
}

// ---------- Renderização ----------

void PageView::onRendered(const RenderKey &key)
{
    if (m_doc && key.doc == m_doc->handle()->id && !key.thumbnail)
        polish();
}

void PageView::updatePolish()
{
    m_draw.clear();
    if (!m_doc || !m_layoutReady || m_viewport.isEmpty() || !window()) {
        RenderService::instance()->cancel(this);
        update();
        return;
    }
    const qreal dpr = window()->effectiveDevicePixelRatio();
    const quint64 docId = m_doc->handle()->id;
    const int rot = m_layout.rotation();
    auto *svc = RenderService::instance();
    SearchController *search = m_doc->search();
    const int currentHit = search->currentIndex();

    // Visíveis (desenhadas) e vizinhas (só pré-carregadas)
    const QPair<int, int> vis = m_layout.pagesInRange(m_viewport.top(), m_viewport.bottom());
    const QPair<int, int> pre = m_layout.pagesInRange(m_viewport.top() - m_viewport.height() * 0.5,
                                                      m_viewport.bottom() + m_viewport.height());
    m_firstVisible = vis.first;
    const qreal centerY = m_viewport.center().y();

    QList<RenderService::Request> requests;
    QList<QPair<qreal, RenderService::Request>> visibleReqs;
    QSet<int> visiblePages;
    const bool batching = m_requestTimer.isActive();

    for (int page = pre.first; page <= pre.second; ++page) {
        const QRectF rect = m_layout.pageRect(page);
        const bool visible = page >= vis.first && page <= vis.second && rect.intersects(m_viewport);
        QSize full = (rect.size() * dpr).toSize().expandedTo(QSize(1, 1));
        QSize base = full;
        const qint64 px = qint64(full.width()) * full.height();
        if (px > kMaxBasePixels || full.width() > kMaxBaseSide || full.height() > kMaxBaseSide) {
            qreal f = std::sqrt(qreal(kMaxBasePixels) / qreal(px));
            f = std::min({f, qreal(kMaxBaseSide) / full.width(), qreal(kMaxBaseSide) / full.height()});
            base = (QSizeF(full) * f).toSize().expandedTo(QSize(1, 1));
        }
        RenderKey key;
        key.doc = docId;
        key.page = page;
        key.rotation = rot;
        key.size = base;
        // A imagem na tela fica guardada na própria vista: mesmo que saia do cache (zoom alto,
        // páginas grandes), não precisa ser renderizada de novo
        const auto shown = m_shown.constFind(page);
        const bool haveShown = shown != m_shown.cend() && shown->first == key;
        // Pré-carga só de páginas pequenas: com zoom alto uma página passa de 16 MB e expulsaria
        // a visível do cache
        const bool prefetchable = qint64(base.width()) * base.height() * 4 <= kMaxPrefetchBytes;
        if (!haveShown && !svc->contains(key) && (visible || prefetchable)) {
            RenderService::Request req{m_doc->handle(), key, visible ? 0 : 2};
            if (visible)
                visibleReqs << qMakePair(std::abs(rect.center().y() - centerY), req);
            else
                requests << req;
        }
        if (!visible)
            continue;

        DrawPage d;
        d.page = page;
        d.rect = rect;
        if (haveShown) {
            d.base = shown->second;
        } else {
            d.base = svc->cached(key);
            if (!d.base.isNull())
                m_shown.insert(page, qMakePair(key, d.base));
            else if (shown != m_shown.cend() && shown->first.rotation == rot)
                d.base = shown->second;                  // outro zoom, esticada até a nova chegar
            else
                d.base = svc->anyCached(docId, page, rot);
        }
        visiblePages.insert(page);

        // Destaques
        if (m_hasSelection && page >= m_selStart.page && page <= m_selEnd.page)
            d.selection = toContent(page, selectionRects(page));
        const QPair<int, int> hits = search->hitsOnPage(page);
        for (int i = hits.first; i <= hits.second && i - hits.first < 500; ++i) {
            const QList<QRectF> rr = toContent(page, search->hitRects(i));
            if (i == currentHit)
                d.current << rr;
            else
                d.search << rr;
        }
        m_draw << d;
    }

    // Esquece as imagens de páginas que saíram da tela
    for (auto it = m_shown.begin(); it != m_shown.end();) {
        if (!visiblePages.contains(it.key()))
            it = m_shown.erase(it);
        else
            ++it;
    }

    std::sort(visibleReqs.begin(), visibleReqs.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QList<RenderService::Request> ordered;
    for (const auto &p : std::as_const(visibleReqs))
        ordered << p.second;
    ordered << requests;
    // Durante um zoom contínuo (Ctrl+roda), espera um instante antes de pedir as imagens novas
    if (!batching)
        svc->submit(this, ordered);
    update();
}

QList<QRectF> PageView::toContent(int page, const QList<QRectF> &pageRects) const
{
    QList<QRectF> out;
    out.reserve(pageRects.size());
    for (const QRectF &r : pageRects)
        out << pageRectToContent(page, r);
    return out;
}

QSGNode *PageView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *root = static_cast<RootNode *>(old);
    if (!root)
        root = new RootNode;
    while (QSGNode *c = root->firstChild()) {
        root->removeChildNode(c);
        delete c;
    }
    QQuickWindow *win = window();
    if (!win)
        return root;

    QSet<qint64> used;
    auto textureFor = [&](const QImage &img) -> QSGTexture * {
        if (img.isNull())
            return nullptr;
        const qint64 k = img.cacheKey();
        used.insert(k);
        QSGTexture *t = root->textures.value(k);
        if (!t) {
            t = win->createTextureFromImage(img, QQuickWindow::TextureIsOpaque);
            if (t)
                root->textures.insert(k, t);
        }
        return t;
    };
    auto rectNode = [&](const QRectF &r, const QColor &c) {
        auto *n = new QSGSimpleRectNode(r, c);
        root->appendChildNode(n);
    };

    for (const DrawPage &d : std::as_const(m_draw)) {
        // Borda fina e fundo branco (a página é sempre opaca: nada de vidro sobre o texto)
        rectNode(d.rect.adjusted(-1, -1, 1, 1), m_borderColor);
        rectNode(d.rect, Qt::white);
        if (QSGTexture *t = textureFor(d.base)) {
            QSGImageNode *n = win->createImageNode();
            n->setTexture(t);
            n->setOwnsTexture(false);
            n->setRect(d.rect);
            n->setFiltering(QSGTexture::Linear);
            root->appendChildNode(n);
        }
        for (const QRectF &r : d.search)
            rectNode(r.adjusted(-1, -1, 1, 1), m_searchColor);
        for (const QRectF &r : d.current)
            rectNode(r.adjusted(-2, -2, 2, 2), m_currentSearchColor);
        for (const QRectF &r : d.selection)
            rectNode(r, m_selectionColor);
    }
    // Texturas que saíram da tela
    for (auto it = root->textures.begin(); it != root->textures.end();) {
        if (!used.contains(it.key())) {
            delete it.value();
            it = root->textures.erase(it);
        } else {
            ++it;
        }
    }
    return root;
}

void PageView::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemDevicePixelRatioHasChanged || change == ItemSceneChange)
        polish();
    QQuickItem::itemChange(change, data);
}

// ---------- Seleção de texto ----------

PageView::TextPos PageView::hitTest(const QPointF &p, bool clampToPage) const
{
    TextPos t;
    if (!m_layoutReady)
        return t;
    const int page = m_layout.pageAtY(p.y());
    if (page < 0)
        return t;
    const QRectF r = m_layout.pageRect(page);
    if (!clampToPage && !r.contains(p))
        return t;
    const QPointF local(std::clamp(p.x(), r.left(), r.right()) - r.left(),
                        std::clamp(p.y(), r.top(), r.bottom()) - r.top());
    t.page = page;
    t.pt = PageGeometry::viewToPage(local, m_layout.pageSize(page), m_layout.rotation(), m_layout.scale());
    return t;
}

void PageView::updateSelection(const QPointF &itemPos)
{
    if (!m_doc || m_anchor.page < 0)
        return;
    const TextPos cur = hitTest(itemPos, true);
    if (cur.page < 0)
        return;
    TextPos a = m_anchor, b = cur;
    a.pt = TextGeometry::snap(m_doc->lineRects(a.page), a.pt);
    b.pt = TextGeometry::snap(m_doc->lineRects(b.page), b.pt);
    // Na mesma página o Qt PDF ordena pelo texto (vale para qualquer direção de escrita);
    // entre páginas, a de número menor vem primeiro
    if (a.page > b.page)
        std::swap(a, b);
    m_selStart = a;
    m_selEnd = b;
    m_hasSelection = !(a.page == b.page && a.pt == b.pt);
    m_selRects.clear();
    emit selectionChanged();
    polish();
}

QList<QRectF> PageView::selectionRects(int page)
{
    auto it = m_selRects.constFind(page);
    if (it != m_selRects.cend())
        return *it;
    QList<QRectF> rects;
    const bool fromStart = page != m_selStart.page || m_selStart.pt == kEdge;
    const bool toEnd = page != m_selEnd.page || m_selEnd.pt == kEdge;
    QList<QPolygonF> polys;
    if (fromStart && toEnd) {
        polys = m_doc->pdf()->getAllText(page).bounds();
    } else {
        const QPair<QPointF, QPointF> ends = m_doc->textEnds(page);
        const QPointF a = fromStart ? ends.first : m_selStart.pt;
        const QPointF b = toEnd ? ends.second : m_selEnd.pt;
        polys = m_doc->pdf()->getSelection(page, a, b).bounds();
    }
    for (const QPolygonF &p : polys)
        rects << p.boundingRect();
    m_selRects.insert(page, rects);
    return rects;
}

void PageView::clearSelection()
{
    if (!m_hasSelection)
        return;
    m_hasSelection = false;
    m_selRects.clear();
    emit selectionChanged();
    polish();
}

void PageView::selectAll()
{
    if (!m_doc || !m_layoutReady)
        return;
    m_selStart = {0, kEdge};
    m_selEnd = {m_layout.count() - 1, kEdge};
    m_hasSelection = true;
    m_selRects.clear();
    emit selectionChanged();
    polish();
}

void PageView::copySelection()
{
    if (!m_doc || !m_hasSelection)
        return;
    m_copyJob = TextService::instance()->extract(m_doc->handle(), m_selStart.page, m_selStart.pt, m_selEnd.page,
                                                 m_selEnd.pt);
}

// ---------- Mouse ----------

bool PageView::linkAtPoint(const QPointF &p, int *page, QPointF *location, QString *url) const
{
    if (!m_doc || !m_layoutReady)
        return false;
    const TextPos t = hitTest(p, false);
    if (t.page < 0)
        return false;
    const QList<Document::Link> &links = m_doc->links(t.page);
    for (const Document::Link &l : links) {
        for (const QRectF &r : l.rects) {
            if (r.normalized().adjusted(-1, -1, 1, 1).contains(t.pt)) {
                if (page)
                    *page = l.page;
                if (location)
                    *location = l.location;
                if (url)
                    *url = l.url;
                return true;
            }
        }
    }
    return false;
}

void PageView::mousePressEvent(QMouseEvent *e)
{
    forceActiveFocus(Qt::MouseFocusReason);     // tira o foco de campos de texto (atalhos voltam a valer)
    if (e->button() == Qt::RightButton) {
        emit contextMenuRequested(e->position());
        e->accept();
        return;
    }
    if (e->button() != Qt::LeftButton || !m_doc || !m_layoutReady) {
        e->ignore();
        return;
    }
    setKeepMouseGrab(true);
    m_pressed = true;
    m_dragging = false;
    m_pressPos = e->position();
    m_lastScenePos = e->scenePosition();
    if ((e->modifiers() & Qt::ShiftModifier) && m_hasSelection) {
        // Shift+clique: estende a seleção atual até aqui
        m_anchor = m_selStart;
        m_dragging = true;
        updateSelection(e->position());
    } else {
        m_anchor = hitTest(e->position(), true);
    }
    e->accept();
}

void PageView::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_pressed)
        return;
    m_lastScenePos = e->scenePosition();
    if (!m_dragging && QLineF(e->position(), m_pressPos).length() > 4) {
        m_dragging = true;
        QGuiApplication::setOverrideCursor(Qt::IBeamCursor);
    }
    if (!m_dragging)
        return;
    updateSelection(e->position());
    // Perto da borda de cima ou de baixo: rola sozinho para continuar a seleção
    const qreal y = e->position().y() - m_viewport.top();
    const qreal edge = 36;
    if (y < edge)
        m_autoScrollSpeed = -std::min<qreal>(40, (edge - y) / 2 + 2);
    else if (y > m_viewport.height() - edge)
        m_autoScrollSpeed = std::min<qreal>(40, (y - (m_viewport.height() - edge)) / 2 + 2);
    else
        m_autoScrollSpeed = 0;
    if (m_autoScrollSpeed != 0 && !m_autoScroll.isActive())
        m_autoScroll.start();
}

void PageView::mouseReleaseEvent(QMouseEvent *e)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    m_autoScroll.stop();
    setKeepMouseGrab(false);
    if (m_dragging) {
        QGuiApplication::restoreOverrideCursor();
        m_dragging = false;
        // Seleção pronta: vai também para a seleção primária do Linux (colar com o botão do meio)
        e->accept();
        return;
    }
    clearSelection();
    int page = -1;
    QPointF location;
    QString url;
    if (linkAtPoint(e->position(), &page, &location, &url)) {
        if (!url.isEmpty())
            emit externalLinkRequested(url);
        else if (page >= 0)
            emit navigateRequested(page, location);
    }
    e->accept();
}

void PageView::mouseDoubleClickEvent(QMouseEvent *e)
{
    // Clique duplo não faz nada especial (o clique simples já foi tratado)
    e->accept();
}

void PageView::hoverMoveEvent(QHoverEvent *e)
{
    const bool overLink = linkAtPoint(e->position(), nullptr, nullptr, nullptr);
    if (overLink)
        setCursor(Qt::PointingHandCursor);
    else
        unsetCursor();
    QQuickItem::hoverMoveEvent(e);
}

void PageView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        const qreal steps = e->angleDelta().y() / 120.0;
        if (steps != 0)
            emit zoomRequested(steps, e->position());
        e->accept();
        return;
    }
    e->ignore();          // rolagem normal: fica com o Flickable
}
