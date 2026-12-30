// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "document.h"

#include "core/pagegeometry.h"
#include "core/textservice.h"
#include "core/textgeometry.h"

#include <QFileInfo>
#include <QPdfDocument>
#include <QPdfLink>
#include <QPdfLinkModel>
#include <QPdfSelection>

#include <cmath>

namespace {
constexpr qreal kMinZoom = 0.1;
constexpr qreal kMaxZoom = 4.0;      // 400%: ver o limite de resolução em PageView
}

Document::Document(const QString &path, QObject *parent)
    : QObject(parent)
    , m_path(path)
    , m_pdf(new QPdfDocument(this))
    , m_handle(std::make_shared<DocHandle>())
{
    m_handle->doc = m_pdf;
    m_handle->id = DocHandle::nextId();
}

Document::~Document()
{
    // Espera o trabalho em andamento (no máximo uma página) e impede os próximos
    {
        QMutexLocker locker(&m_handle->mutex);
        m_handle->alive = false;
        m_handle->doc = nullptr;
    }
}

QString Document::fileName() const
{
    return QFileInfo(m_path).fileName();
}

QString Document::title() const
{
    return m_title.isEmpty() ? fileName() : m_title;
}

int Document::pageCount() const
{
    return int(m_sizes.size());
}

void Document::setState(const QString &s)
{
    m_state = s;
    emit stateChanged();
}

void Document::load()
{
    const QFileInfo fi(m_path);
    if (!fi.exists()) {
        m_error = tr("O arquivo não existe mais.");
        setState(QStringLiteral("error"));
        return;
    }
    if (!fi.isReadable()) {
        m_error = tr("Sem permissão para ler este arquivo.");
        setState(QStringLiteral("error"));
        return;
    }
    QPdfDocument::Error err;
    {
        QMutexLocker locker(&m_handle->mutex);
        if (!m_password.isEmpty())
            m_pdf->setPassword(m_password);
        err = m_pdf->load(m_path);
    }
    finishLoad(int(err));
}

void Document::finishLoad(int error)
{
    switch (QPdfDocument::Error(error)) {
    case QPdfDocument::Error::None:
        break;
    case QPdfDocument::Error::IncorrectPassword:
        m_passwordRejected = !m_password.isEmpty();
        setState(QStringLiteral("password"));
        return;
    case QPdfDocument::Error::FileNotFound:
        m_error = tr("O arquivo não foi encontrado.");
        setState(QStringLiteral("error"));
        return;
    case QPdfDocument::Error::InvalidFileFormat:
        m_error = tr("O arquivo não é um PDF válido ou está corrompido.");
        setState(QStringLiteral("error"));
        return;
    case QPdfDocument::Error::UnsupportedSecurityScheme:
        m_error = tr("O documento usa um tipo de proteção que não é suportado.");
        setState(QStringLiteral("error"));
        return;
    default:
        m_error = tr("Não foi possível abrir o documento.");
        setState(QStringLiteral("error"));
        return;
    }

    const int n = m_pdf->pageCount();
    if (n <= 0) {
        m_error = tr("O documento não tem páginas.");
        setState(QStringLiteral("error"));
        return;
    }
    m_sizes.resize(n);
    for (int i = 0; i < n; ++i) {
        QSizeF s = m_pdf->pagePointSize(i);
        if (!(s.width() > 1 && s.height() > 1) || s.width() > 200000 || s.height() > 200000)
            s = QSizeF(595, 842);       // página com tamanho inválido: A4
        m_sizes[i] = s;
    }
    {
        QMutexLocker locker(&m_handle->mutex);
        m_handle->pageCount = n;
    }
    m_title = m_pdf->metaData(QPdfDocument::MetaDataField::Title).toString().simplified();
    m_outline.build(m_pdf);
    m_search.setDocument(m_handle, m_pdf);
    m_passwordRejected = false;
    if (!m_password.isEmpty()) {     // não guarda a senha depois de abrir
        m_password.clear();
        m_pdf->setPassword(QString());
    }
    if (m_initialPage >= n)
        m_initialPage = n - 1;
    m_currentPage = std::max(0, m_initialPage);
    setState(QStringLiteral("ready"));
    emit currentPageChanged();
    emit loaded();
}

void Document::requestPage(int page)
{
    m_initialPage = std::max(0, page);
    if (m_state != QLatin1String("ready"))
        return;                      // vale quando terminar de abrir (o limite é conferido lá)
    m_initialPage = std::min(m_initialPage, pageCount() - 1);
    m_view = {};                     // a posição guardada da aba não vence o pedido
    setCurrentPage(m_initialPage);
    emit pageRequested(m_initialPage);
}

void Document::unlock(const QString &password)
{
    if (m_state != QLatin1String("password"))
        return;
    m_password = password;
    load();
}

void Document::setCurrentPage(int page)
{
    page = std::clamp(page, 0, std::max(0, pageCount() - 1));
    if (page == m_currentPage)
        return;
    m_currentPage = page;
    emit currentPageChanged();
}

void Document::setZoom(qreal zoom)
{
    zoom = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (qFuzzyCompare(zoom, m_zoom) && m_zoomMode == QLatin1String("custom"))
        return;
    m_zoom = zoom;
    m_zoomMode = QStringLiteral("custom");
    emit zoomChanged();
}

void Document::setFitZoom(qreal zoom)
{
    zoom = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (qFuzzyCompare(zoom, m_zoom))
        return;
    m_zoom = zoom;
    emit zoomChanged();
}

void Document::setZoomMode(const QString &mode)
{
    const QString m = (mode == QLatin1String("page") || mode == QLatin1String("custom")) ? mode
                                                                                        : QStringLiteral("width");
    if (m == m_zoomMode)
        return;
    m_zoomMode = m;
    emit zoomChanged();
}

void Document::setRotation(int r)
{
    r = PageGeometry::normalizedRotation(r);
    if (r == m_rotation)
        return;
    m_rotation = r;
    emit rotationChanged();
}

QString Document::pageLabel(int page) const
{
    if (!m_pdf || page < 0 || page >= pageCount())
        return {};
    return m_pdf->pageLabel(page);
}

qreal Document::pageAspect(int page) const
{
    if (page < 0 || page >= pageCount())
        return 1.414;
    const QSizeF s = PageGeometry::rotatedSize(m_sizes[page], m_rotation);
    return s.height() / s.width();
}

QList<QRectF> Document::lineRects(int page)
{
    if (page < 0 || page >= pageCount())
        return {};
    auto it = m_lines.constFind(page);
    if (it != m_lines.cend())
        return *it;
    const QList<QRectF> lines = TextGeometry::lineRects(m_pdf->getAllText(page).bounds());
    if (m_lines.size() > 64)
        m_lines.clear();
    m_lines.insert(page, lines);
    return lines;
}

const QList<Document::Link> &Document::links(int page)
{
    static const QList<Link> empty;
    if (page < 0 || page >= pageCount())
        return empty;
    auto it = m_links.find(page);
    if (it != m_links.end())
        return *it;
    if (!m_linkModel) {
        m_linkModel = new QPdfLinkModel(this);
        m_linkModel->setDocument(m_pdf);
    }
    m_linkModel->setPage(page);
    QList<Link> list;
    const int rows = m_linkModel->rowCount(QModelIndex());
    for (int r = 0; r < rows && r < 2000; ++r) {
        const QPdfLink l = m_linkModel->data(m_linkModel->index(r), int(QPdfLinkModel::Role::Link)).value<QPdfLink>();
        Link link;
        link.rects = l.rectangles();
        if (l.url().isValid() && !l.url().isEmpty()) {
            link.url = l.url().toString();
        } else {
            link.page = l.page();
            link.location = l.location();
            if (!std::isfinite(link.location.x()) || !std::isfinite(link.location.y())
                || std::abs(link.location.x()) > 1e6 || std::abs(link.location.y()) > 1e6)
                link.location = QPointF();
        }
        if (!link.rects.isEmpty() && (link.page >= 0 || !link.url.isEmpty()))
            list << link;
    }
    if (m_links.size() > 64)
        m_links.clear();
    return *m_links.insert(page, list);
}

QPair<QPointF, QPointF> Document::textEnds(int page)
{
    if (page < 0 || page >= pageCount())
        return {};
    const auto it = m_ends.constFind(page);
    if (it != m_ends.cend())
        return *it;
    const QPair<QPointF, QPointF> ends = TextService::pageTextEnds(m_pdf, page);
    if (m_ends.size() > 256)
        m_ends.clear();
    m_ends.insert(page, ends);
    return ends;
}
