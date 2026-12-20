// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

// Histórico local: documentos recentes e a última página lida de cada um.
// Fica em $XDG_STATE_HOME/ppdf/history.json (normalmente ~/.local/state/ppdf), só no
// computador; nada sai dele. "Limpar histórico" apaga tudo.
class History : public QObject
{
    Q_OBJECT

public:
    struct Entry
    {
        QString path;
        int page = 0;
        qint64 lastOpened = 0;      // segundos desde 1970
    };

    explicit History(QObject *parent = nullptr);
    explicit History(const QString &file, QObject *parent = nullptr);   // testes
    ~History() override;

    static QString defaultFile();
    static constexpr int kMaxEntries = 200;

    QList<Entry> recent(int limit) const;
    int lastPage(const QString &path) const;       // -1 = nunca aberto
    void touch(const QString &path);               // abriu agora: vai para o topo
    void setPage(const QString &path, int page);
    void remove(const QString &path);
    void clear();
    void flush();                                  // grava agora (ao sair)

signals:
    void changed();

private:
    void load();
    void scheduleSave();
    int indexOf(const QString &path) const;

    QString m_file;
    QList<Entry> m_entries;    // mais recente primeiro
    QTimer m_saveTimer;
    bool m_dirty = false;
};
