// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QPair>
#include <QRectF>
#include <QSizeF>
#include <QVector>

// Disposição das páginas em rolagem contínua (uma coluna, centralizada na tela). Guarda só números:
// o tamanho de cada página e a posição calculada. Nada é desenhado nem carregado aqui.
// Busca da página por posição em O(log n), para documentos com milhares de páginas.
class DocumentLayout
{
public:
    void setPageSizes(const QVector<QSizeF> &sizesInPoints);
    // scale = pixels lógicos por ponto PDF (zoom × 96/72)
    void setParameters(qreal scale, int rotation, qreal viewportWidth, qreal spacing, qreal margin);

    int count() const { return int(m_sizes.size()); }
    QSizeF pageSize(int page) const;                 // em pontos, sem rotação
    QRectF pageRect(int page) const;                 // posição na área de rolagem
    qreal contentWidth() const { return m_contentWidth; }
    qreal contentHeight() const { return m_contentHeight; }
    qreal scale() const { return m_scale; }
    int rotation() const { return m_rotation; }
    qreal margin() const { return m_margin; }

    // Página que contém (ou está mais perto de) uma altura da área de rolagem
    int pageAtY(qreal y) const;
    // Páginas que cruzam o intervalo [y0, y1]; first > last quando vazio
    QPair<int, int> pagesInRange(qreal y0, qreal y1) const;

    // Zoom (1.0 = 100%) para "ajustar à largura" e "ajustar à página", pelo tamanho típico
    // das páginas (mediana), para uma página fora do padrão não mudar o documento todo.
    qreal fitWidthZoom(qreal viewportWidth, int rotation, qreal margin) const;
    qreal fitPageZoom(qreal viewportWidth, qreal viewportHeight, int rotation, qreal margin) const;
    QSizeF typicalPageSize() const { return m_typical; }

private:
    void relayout();

    QVector<QSizeF> m_sizes;
    QVector<qreal> m_top;          // topo de cada página
    QVector<qreal> m_heights;
    QVector<qreal> m_widths;
    QSizeF m_typical;
    qreal m_maxWidthPts = 0;       // maior largura (com rotação) em pontos
    qreal m_scale = 1;
    int m_rotation = 0;
    qreal m_viewportWidth = 0;
    qreal m_spacing = 12;
    qreal m_margin = 16;
    qreal m_contentWidth = 0;
    qreal m_contentHeight = 0;
};
