// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QList>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>

// O Qt PDF só seleciona texto quando os dois pontos caem bem em cima de letras. Para a seleção
// com o mouse funcionar de qualquer lugar (margem, espaço entre linhas, entre colunas), cada
// ponto é "encaixado" na linha de texto mais próxima antes de pedir a seleção.
namespace TextGeometry {

QList<QRectF> lineRects(const QList<QPolygonF> &bounds);
// Ponto dentro da linha mais próxima: no meio da "altura" da linha (o lado curto; serve para
// linhas horizontais e verticais, como numa página girada) e o mais perto possível ao longo dela
QPointF snap(const QList<QRectF> &lines, const QPointF &p);

}   // namespace TextGeometry
