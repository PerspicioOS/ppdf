// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/history.h"
#include "document.h"

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

// As abas: documentos abertos, o atual, abrir/fechar/reordenar, e o histórico (recentes e
// última página lida).
class DocumentManager : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Documents)
    QML_SINGLETON

    Q_PROPERTY(QList<Document *> documents READ documents NOTIFY documentsChanged)
    Q_PROPERTY(int count READ count NOTIFY documentsChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentChanged)
    Q_PROPERTY(Document *current READ current NOTIFY currentChanged)
    Q_PROPERTY(QVariantList recentFiles READ recentFiles NOTIFY recentChanged)

public:
    explicit DocumentManager(History *history, QObject *parent = nullptr);
    ~DocumentManager() override;
    static DocumentManager *instance();
    static DocumentManager *create(QQmlEngine *, QJSEngine *);

    QList<Document *> documents() const { return m_docs; }
    int count() const { return int(m_docs.size()); }
    int currentIndex() const { return m_current; }
    void setCurrentIndex(int i);
    Document *current() const;

    // page: página pedida (0 = primeira); -1 = última lida (se lembrar estiver ligado)
    Q_INVOKABLE Document *openFile(const QString &pathOrUrl, int page = -1);
    Q_INVOKABLE void openFiles(const QStringList &pathsOrUrls);
    Q_INVOKABLE void closeDocument(Document *doc);
    Q_INVOKABLE void closeOthers(Document *keep);
    Q_INVOKABLE void moveDocument(int from, int to);
    Q_INVOKABLE Document *at(int i) const;
    Q_INVOKABLE int indexOf(Document *doc) const;

    QVariantList recentFiles() const;
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void removeRecent(const QString &path);

    void saveAll();           // grava a página atual de todos (ao sair)

signals:
    void documentsChanged();
    void currentChanged();
    void recentChanged();
    void opened(Document *doc, int restoredPage);

private:
    void remember(Document *doc);
    QList<Document *> m_docs;
    int m_current = -1;
    History *m_history;
};
