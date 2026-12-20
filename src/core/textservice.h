// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "dochandle.h"

#include <QList>
#include <QPair>
#include <QObject>
#include <QPointF>
#include <QVector>

#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

// Trabalho com texto em segundo plano: pesquisa no documento todo e extração do texto
// selecionado (copiar). Uma linha de trabalho; cada pesquisa nova cancela a anterior do mesmo
// documento. Os resultados chegam por página, assim a contagem aparece enquanto procura.
class QPdfDocument;

class TextService : public QObject
{
    Q_OBJECT

public:
    static TextService *instance();
    explicit TextService(QObject *parent = nullptr);
    ~TextService() override;

    // Procura a partir de startPage e dá a volta no documento. Devolve o número da pesquisa.
    quint64 search(const DocHandlePtr &doc, const QString &query, int startPage);
    void cancel(quint64 docId);

    // Texto da seleção: de (firstPage, a) até (lastPage, b), pontos já "encaixados" no texto.
    // Páginas do meio entram inteiras.
    quint64 extract(const DocHandlePtr &doc, int firstPage, QPointF a, int lastPage, QPointF b);

    // Texto de uma página (usa o cache do documento). Chamar com o mutex do documento travado.
    static QString pageText(DocHandle *h, int page);
    // Centro do primeiro e do último caractere da página (vale para texto em qualquer direção)
    static QPair<QPointF, QPointF> pageTextEnds(QPdfDocument *doc, int page);

signals:
    void searchResults(quint64 search, int page, const QVector<int> &starts, int length);
    void searchProgress(quint64 search, int pagesDone, int pageCount);
    void searchFinished(quint64 search);
    void extracted(quint64 job, const QString &text);

private:
    struct Job
    {
        quint64 id = 0;
        DocHandlePtr doc;
        bool isSearch = true;
        QString query;
        int startPage = 0;
        int firstPage = 0, lastPage = 0;
        QPointF a, b;
    };
    void run();
    void runSearch(const Job &job);
    void runExtract(const Job &job);
    bool canceled(quint64 id) const;

    mutable std::mutex m_mutex;
    std::condition_variable m_wake;
    QList<Job> m_jobs;
    QList<quint64> m_canceled;
    quint64 m_current = 0;
    quint64 m_counter = 0;
    bool m_quit = false;
    std::thread m_thread;
};
