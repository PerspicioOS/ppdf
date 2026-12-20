// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "dochandle.h"

#include <QCache>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>

#include <condition_variable>
#include <mutex>
#include <thread>

// Identifica uma imagem renderizada: página, rotação e tamanho da página em pixels.
struct RenderKey
{
    quint64 doc = 0;
    int page = -1;
    int rotation = 0;
    QSize size;          // pixels do dispositivo
    bool thumbnail = false;

    bool operator==(const RenderKey &o) const
    {
        return doc == o.doc && page == o.page && rotation == o.rotation && size == o.size
               && thumbnail == o.thumbnail;
    }
};
size_t qHash(const RenderKey &k, size_t seed = 0);

// Renderização em segundo plano com cache limitado.
//
// - Uma linha de trabalho só (o PDFium não renderiza em paralelo de qualquer forma).
// - Cada "dono" (a vista de páginas, cada miniatura) envia a lista do que precisa agora;
//   a nova lista substitui a anterior, então o que saiu da tela nunca chega a ser renderizado.
// - Prioridade: menor número primeiro (páginas visíveis antes de miniaturas).
// - Cache com limite em bytes (LRU): páginas e miniaturas separadas.
class RenderService : public QObject
{
    Q_OBJECT

public:
    struct Request
    {
        DocHandlePtr doc;
        RenderKey key;
        int priority = 0;
    };

    static RenderService *instance();
    explicit RenderService(qint64 pageBudgetBytes = 64ll << 20, qint64 thumbBudgetBytes = 16ll << 20,
                           QObject *parent = nullptr);
    ~RenderService() override;

    // Substitui os pedidos pendentes deste dono (os já prontos no cache são ignorados)
    void submit(const void *owner, const QList<Request> &requests);
    void cancel(const void *owner);
    // Remove do cache tudo de um documento (ao fechar a aba)
    void dropDocument(quint64 docId);

    QImage cached(const RenderKey &key) const;
    bool contains(const RenderKey &key) const;
    // Melhor imagem já pronta desta página (qualquer tamanho), para mostrar enquanto a certa
    // não fica pronta. Prefere a maior.
    QImage anyCached(quint64 doc, int page, int rotation, bool includeThumbnails = true) const;

    qint64 pageCacheBytes() const;
    qint64 thumbCacheBytes() const;
    int pendingCount() const;

    // Renderização direta (usada também pelos testes e pela impressão): fundo branco, opaco.
    static QImage renderNow(QPdfDocument *doc, const RenderKey &key);

signals:
    void rendered(const RenderKey &key);

private:
    struct Job
    {
        const void *owner;
        Request request;
        quint64 sequence;
    };
    void run();
    void store(const RenderKey &key, const QImage &image);

    QCache<RenderKey, QImage> m_pages;
    QCache<RenderKey, QImage> m_thumbs;

    mutable std::mutex m_mutex;
    std::condition_variable m_wake;
    QList<Job> m_jobs;
    RenderKey m_inFlight;
    bool m_busy = false;
    bool m_quit = false;
    quint64 m_sequence = 0;
    std::thread m_thread;
};
