// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QMutex>
#include <QString>
#include <QVector>

#include <atomic>
#include <memory>

class QPdfDocument;

// Ponte segura entre o documento (que vive na linha principal) e os trabalhadores em segundo
// plano (renderização e texto). Quem trabalha trava o mutex e confere "alive"; ao fechar a aba,
// a linha principal trava, marca alive = false e só então apaga o documento. Assim nenhum
// trabalhador usa um documento já fechado.
//
// O Qt PDF (PDFium) já serializa as chamadas internamente; este mutex só protege a vida útil.
struct DocHandle
{
    QMutex mutex;
    QPdfDocument *doc = nullptr;
    bool alive = true;
    quint64 id = 0;
    int pageCount = 0;

    // Texto de cada página, guardado depois da primeira pesquisa (acelera as seguintes).
    // Protegido pelo mutex. Limite de memória em DocHandle::kTextCacheLimit.
    QVector<QString> pageText;
    QVector<bool> hasPageText;
    qint64 textCacheBytes = 0;
    static constexpr qint64 kTextCacheLimit = 24ll * 1024 * 1024;

    static quint64 nextId()
    {
        static std::atomic<quint64> counter{0};
        return ++counter;
    }
};

using DocHandlePtr = std::shared_ptr<DocHandle>;
