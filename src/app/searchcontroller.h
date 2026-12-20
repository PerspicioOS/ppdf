// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/dochandle.h"

#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QRectF>
#include <QVector>

class QPdfDocument;

// Pesquisa num documento. A procura roda em segundo plano (TextService) começando pela página
// atual; os resultados entram ordenados conforme chegam. A primeira ocorrência encontrada vira
// a atual (a vista rola até ela). Ignora maiúsculas/minúsculas e acentos.
class SearchController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Vem do Document")

    Q_PROPERTY(QString query READ query NOTIFY queryChanged)
    Q_PROPERTY(int count READ count NOTIFY resultsChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentChanged)     // -1 = nenhum
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY progressChanged)          // 0..1

public:
    struct Hit
    {
        int page;
        int start;
        int length;
    };

    explicit SearchController(QObject *parent = nullptr);
    ~SearchController() override;

    void setDocument(const DocHandlePtr &handle, QPdfDocument *doc);

    QString query() const { return m_query; }
    int count() const { return int(m_hits.size()); }
    int currentIndex() const;
    bool busy() const { return m_busy; }
    qreal progress() const { return m_progress; }

    Q_INVOKABLE void setQuery(const QString &query, int fromPage);
    Q_INVOKABLE void next(int fromPage);
    Q_INVOKABLE void previous(int fromPage);
    Q_INVOKABLE void clear();
    Q_INVOKABLE int currentPage() const;

    // Índices (em ordem) das ocorrências numa página e seus retângulos (pontos da página)
    QPair<int, int> hitsOnPage(int page) const;      // [primeiro, último]; vazio se primeiro > último
    QList<QRectF> hitRects(int index);
    const QVector<Hit> &hits() const { return m_hits; }

signals:
    void queryChanged();
    void resultsChanged();
    void currentChanged();
    void busyChanged();
    void progressChanged();
    // Pedido para a vista mostrar a ocorrência atual
    void revealRequested(int page, const QRectF &rect);

private:
    void onResults(quint64 search, int page, const QVector<int> &starts, int length);
    void onProgress(quint64 search, int done, int total);
    void onFinished(quint64 search);
    void setCurrent(int index, bool reveal);
    void setBusy(bool b);
    int lowerBound(int page, int start) const;

    DocHandlePtr m_handle;
    QPdfDocument *m_doc = nullptr;
    QString m_query;
    quint64 m_search = 0;
    QVector<Hit> m_hits;
    // Ocorrência atual guardada pela posição (não pelo índice, que muda quando chegam outras)
    int m_curPage = -1;
    int m_curStart = -1;
    bool m_busy = false;
    qreal m_progress = 0;
    QHash<quint64, QList<QRectF>> m_rectCache;
};
