// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QAbstractListModel>
#include <QPointF>
#include <QQmlEngine>

class QPdfDocument;

// Sumário do documento como lista simples (com o nível de cada item, para recuar o texto).
// Itens com subitens podem ser recolhidos.
class OutlineModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Vem do Document")
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles { TitleRole = Qt::UserRole + 1, LevelRole, PageRole, LocationRole, HasChildrenRole, ExpandedRole };
    struct Item
    {
        QString title;
        int level = 0;
        int page = 0;
        QPointF location;
        bool hasChildren = false;
        bool expanded = true;
    };

    using QAbstractListModel::QAbstractListModel;

    void build(QPdfDocument *doc);
    void setItems(const QList<Item> &items);      // testes
    const QList<Item> &allItems() const { return m_all; }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void toggle(int row);
    // Item do sumário que corresponde à página (o último que começa nela ou antes)
    Q_INVOKABLE int rowForPage(int page) const;

signals:
    void countChanged();

private:
    void rebuildVisible();
    QList<Item> m_all;
    QList<int> m_visible;      // índices em m_all
};
