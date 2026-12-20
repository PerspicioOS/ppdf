// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "outlinemodel.h"

#include <QPdfBookmarkModel>
#include <QPdfDocument>

#include <cmath>
#include <functional>

void OutlineModel::build(QPdfDocument *doc)
{
    QList<Item> items;
    QPdfBookmarkModel model;
    model.setDocument(doc);
    // Percorre a árvore em profundidade (limite de segurança para PDFs malformados)
    std::function<void(const QModelIndex &, int)> walk = [&](const QModelIndex &parent, int level) {
        const int rows = model.rowCount(parent);
        for (int r = 0; r < rows && items.size() < 20000; ++r) {
            const QModelIndex idx = model.index(r, 0, parent);
            Item it;
            it.title = model.data(idx, int(QPdfBookmarkModel::Role::Title)).toString().simplified();
            it.level = level;
            it.page = model.data(idx, int(QPdfBookmarkModel::Role::Page)).toInt();
            it.location = model.data(idx, int(QPdfBookmarkModel::Role::Location)).toPointF();
            // Destino sem posição (ou inválido): topo da página
            if (!std::isfinite(it.location.x()) || !std::isfinite(it.location.y())
                || std::abs(it.location.x()) > 1e6 || std::abs(it.location.y()) > 1e6)
                it.location = QPointF();
            it.hasChildren = model.rowCount(idx) > 0;
            // Começa recolhido a partir do segundo nível em sumários grandes
            it.expanded = level == 0 || rows < 20;
            items << it;
            if (level < 32)
                walk(idx, level + 1);
        }
    };
    walk(QModelIndex(), 0);
    setItems(items);
}

void OutlineModel::setItems(const QList<Item> &items)
{
    beginResetModel();
    m_all = items;
    for (int i = 0; i < m_all.size(); ++i) {
        // Um nível só (ou sumário curto): tudo aberto
        if (m_all.size() < 40)
            m_all[i].expanded = true;
    }
    m_visible.clear();
    rebuildVisible();
    endResetModel();
    emit countChanged();
}

void OutlineModel::rebuildVisible()
{
    m_visible.clear();
    int hideBelow = INT_MAX;      // nível a partir do qual os itens estão escondidos
    for (int i = 0; i < m_all.size(); ++i) {
        const Item &it = m_all[i];
        if (it.level > hideBelow)
            continue;
        hideBelow = INT_MAX;
        m_visible << i;
        if (it.hasChildren && !it.expanded)
            hideBelow = it.level;
    }
}

int OutlineModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_visible.size());
}

QVariant OutlineModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_visible.size())
        return {};
    const Item &it = m_all[m_visible[index.row()]];
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole: return it.title;
    case LevelRole: return it.level;
    case PageRole: return it.page;
    case LocationRole: return it.location;
    case HasChildrenRole: return it.hasChildren;
    case ExpandedRole: return it.expanded;
    default: return {};
    }
}

QHash<int, QByteArray> OutlineModel::roleNames() const
{
    return {{TitleRole, "title"}, {LevelRole, "level"}, {PageRole, "page"}, {LocationRole, "location"},
            {HasChildrenRole, "hasChildren"}, {ExpandedRole, "expanded"}};
}

void OutlineModel::toggle(int row)
{
    if (row < 0 || row >= m_visible.size())
        return;
    Item &it = m_all[m_visible[row]];
    if (!it.hasChildren)
        return;
    beginResetModel();
    it.expanded = !it.expanded;
    rebuildVisible();
    endResetModel();
    emit countChanged();
}

int OutlineModel::rowForPage(int page) const
{
    int best = -1;
    for (int r = 0; r < m_visible.size(); ++r) {
        const Item &it = m_all[m_visible[r]];
        if (it.page <= page && (best < 0 || it.page >= m_all[m_visible[best]].page))
            best = r;
    }
    return best;
}
