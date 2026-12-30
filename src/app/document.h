// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/dochandle.h"
#include "outlinemodel.h"
#include "searchcontroller.h"

#include <QHash>
#include <QObject>
#include <QPointF>
#include <QQmlEngine>
#include <QRectF>
#include <QSizeF>
#include <QTimer>
#include <QVector>

class QPdfDocument;
class QPdfLinkModel;

// Um documento aberto (uma aba). Carrega o PDF, guarda o estado da leitura (página, zoom,
// rotação, posição) e oferece o sumário, a pesquisa, os links e as linhas de texto.
class Document : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Criado pelo DocumentManager")

    Q_PROPERTY(QString filePath READ filePath CONSTANT)
    Q_PROPERTY(QString fileName READ fileName CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY stateChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)              // loading, password, ready, error
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY stateChanged)
    Q_PROPERTY(bool passwordRejected READ passwordRejected NOTIFY stateChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY stateChanged)
    Q_PROPERTY(int currentPage READ currentPage WRITE setCurrentPage NOTIFY currentPageChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)                 // 1 = 100%
    Q_PROPERTY(QString zoomMode READ zoomMode WRITE setZoomMode NOTIFY zoomChanged)   // width, page, custom
    Q_PROPERTY(int rotation READ rotation WRITE setRotation NOTIFY rotationChanged)   // 0..3 (×90°)
    Q_PROPERTY(OutlineModel *outline READ outline CONSTANT)
    Q_PROPERTY(SearchController *search READ search CONSTANT)
    Q_PROPERTY(bool hasOutline READ hasOutline NOTIFY stateChanged)

public:
    explicit Document(const QString &path, QObject *parent = nullptr);
    ~Document() override;

    // Abre o arquivo (chamado logo depois de criar a aba, para ela aparecer antes)
    void load();

    QString filePath() const { return m_path; }
    QString fileName() const;
    QString title() const;
    QString state() const { return m_state; }
    QString errorMessage() const { return m_error; }
    bool passwordRejected() const { return m_passwordRejected; }
    int pageCount() const;
    int currentPage() const { return m_currentPage; }
    void setCurrentPage(int page);
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);                       // zoom manual (modo "custom")
    void setFitZoom(qreal zoom);                    // calculado pela vista nos modos de ajuste
    QString zoomMode() const { return m_zoomMode; }
    void setZoomMode(const QString &mode);
    int rotation() const { return m_rotation; }
    void setRotation(int r);
    OutlineModel *outline() { return &m_outline; }
    SearchController *search() { return &m_search; }
    bool hasOutline() const { return m_outline.rowCount() > 0; }

    Q_INVOKABLE void unlock(const QString &password);
    Q_INVOKABLE QString pageLabel(int page) const;
    Q_INVOKABLE qreal pageAspect(int page) const;   // altura / largura (com a rotação)
    Q_INVOKABLE void rotateBy(int quarterTurns) { setRotation(m_rotation + quarterTurns); }

    // Para a vista
    QPdfDocument *pdf() const { return m_pdf; }
    DocHandlePtr handle() const { return m_handle; }
    const QVector<QSizeF> &pageSizes() const { return m_sizes; }
    QList<QRectF> lineRects(int page);
    // Pontos no começo do primeiro e no fim do último caractere da página (seleção de páginas
    // inteiras; funciona com texto em qualquer direção)
    QPair<QPointF, QPointF> textEnds(int page);

    struct Link
    {
        QList<QRectF> rects;     // pontos da página
        int page = -1;           // destino interno (-1 = externo)
        QPointF location;
        QString url;
    };
    const QList<Link> &links(int page);

    // Onde a leitura parou (restaurado ao voltar para a aba e ao reabrir o arquivo)
    int initialPage() const { return m_initialPage; }
    void setInitialPage(int page) { m_initialPage = page; }
    // Vai para a página num documento que já está numa aba ("ppdf --page" com o PPDF aberto)
    void requestPage(int page);
    struct ViewState
    {
        bool valid = false;
        int page = 0;
        qreal offsetY = 0;      // fração da altura da página
        qreal centerX = 0.5;    // fração da largura do conteúdo
    };
    ViewState viewState() const { return m_view; }
    void setViewState(const ViewState &s) { m_view = s; }

signals:
    void pageRequested(int page);
    void stateChanged();
    void currentPageChanged();
    void zoomChanged();
    void rotationChanged();
    void loaded();

private:
    void finishLoad(int error);
    void setState(const QString &s);

    QString m_path;
    QPdfDocument *m_pdf = nullptr;
    DocHandlePtr m_handle;
    QString m_state = QStringLiteral("loading");
    QString m_error;
    QString m_title;
    QString m_password;
    bool m_passwordRejected = false;
    QVector<QSizeF> m_sizes;
    int m_currentPage = 0;
    qreal m_zoom = 1;
    QString m_zoomMode = QStringLiteral("width");
    int m_rotation = 0;
    int m_initialPage = -1;
    ViewState m_view;
    OutlineModel m_outline;
    SearchController m_search;
    QPdfLinkModel *m_linkModel = nullptr;
    QHash<int, QList<Link>> m_links;
    QHash<int, QList<QRectF>> m_lines;
    QHash<int, QPair<QPointF, QPointF>> m_ends;
};
