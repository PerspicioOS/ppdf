// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>
#include <QVector>

// Pesquisa de texto simples e previsível: ignora maiúsculas/minúsculas e acentos
// ("pagina" encontra "Página"). A conversão é de um caractere para um caractere, então as
// posições encontradas valem direto no texto original da página.
namespace TextSearch {

QString fold(const QString &text);
// Posições (no texto original) de cada ocorrência de foldedQuery, sem sobreposição
QVector<int> findAll(const QString &foldedText, const QString &foldedQuery);

}   // namespace TextSearch
