// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QPdfDocumentRenderOptions>
#include <QPointF>
#include <QRectF>
#include <QSizeF>

// Conversões entre coordenadas da página (pontos PDF, origem no canto superior esquerdo, sem a
// rotação da visualização) e coordenadas da tela (pixels lógicos, já girados).
// rotation: quartos de volta no sentido horário (0, 1, 2 ou 3).
namespace PageGeometry {

// 100% = tamanho real: 1 ponto (1/72 pol.) = 96/72 pixels lógicos
constexpr qreal kPointsToPixels = 96.0 / 72.0;

int normalizedRotation(int rotation);
QSizeF rotatedSize(const QSizeF &size, int rotation);
QPointF pageToView(const QPointF &p, const QSizeF &pageSize, int rotation, qreal scale);
QPointF viewToPage(const QPointF &v, const QSizeF &pageSize, int rotation, qreal scale);
QRectF pageRectToView(const QRectF &r, const QSizeF &pageSize, int rotation, qreal scale);
QPdfDocumentRenderOptions::Rotation pdfRotation(int rotation);

}   // namespace PageGeometry
