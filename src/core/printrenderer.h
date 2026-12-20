// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QRectF>

class QPainter;
class QPdfDocument;

// Desenha uma página do PDF numa área da folha (impressão). A página é girada quando a
// orientação dela não combina com a da folha, e centralizada sem distorcer.
namespace PrintRenderer {

// target: área imprimível em pixels do dispositivo; dpi: resolução do dispositivo
// Devolve false se a página não pôde ser renderizada.
bool drawPage(QPdfDocument *doc, int page, QPainter &painter, const QRectF &target, qreal dpi,
              qreal maxDpi = 300);

}   // namespace PrintRenderer
