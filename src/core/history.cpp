// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "history.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

History::History(QObject *parent)
    : History(defaultFile(), parent)
{
}

History::History(const QString &file, QObject *parent)
    : QObject(parent)
    , m_file(file)
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(800);
    connect(&m_saveTimer, &QTimer::timeout, this, &History::flush);
    load();
}

History::~History()
{
    flush();
}

QString History::defaultFile()
{
    QString base = qEnvironmentVariable("XDG_STATE_HOME");
    if (base.isEmpty() || !QDir::isAbsolutePath(base))
        base = QDir::homePath() + QStringLiteral("/.local/state");
    return base + QStringLiteral("/ppdf/history.json");
}

void History::load()
{
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly))
        return;
    if (f.size() > 8 * 1024 * 1024)      // arquivo estranho: ignora
        return;
    const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("entries")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Entry e;
        e.path = o.value(QStringLiteral("path")).toString();
        e.page = std::max(0, o.value(QStringLiteral("page")).toInt());
        e.lastOpened = qint64(o.value(QStringLiteral("opened")).toDouble());
        if (QDir::isAbsolutePath(e.path) && indexOf(e.path) < 0)
            m_entries << e;
        if (m_entries.size() >= kMaxEntries)
            break;
    }
}

void History::flush()
{
    m_saveTimer.stop();
    if (!m_dirty)
        return;
    m_dirty = false;
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QJsonArray arr;
    for (const Entry &e : std::as_const(m_entries)) {
        QJsonObject o;
        o.insert(QStringLiteral("path"), e.path);
        o.insert(QStringLiteral("page"), e.page);
        o.insert(QStringLiteral("opened"), double(e.lastOpened));
        arr.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("entries"), arr);
    QSaveFile f(m_file);
    if (f.open(QIODevice::WriteOnly)) {
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);   // só o usuário lê
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.commit();
    }
}

void History::scheduleSave()
{
    m_dirty = true;
    m_saveTimer.start();
    emit changed();
}

int History::indexOf(const QString &path) const
{
    for (int i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].path == path)
            return i;
    return -1;
}

QList<History::Entry> History::recent(int limit) const
{
    return m_entries.mid(0, limit);
}

int History::lastPage(const QString &path) const
{
    const int i = indexOf(path);
    return i < 0 ? -1 : m_entries[i].page;
}

void History::touch(const QString &path)
{
    Entry e;
    const int i = indexOf(path);
    if (i >= 0)
        e = m_entries.takeAt(i);
    e.path = path;
    e.lastOpened = QDateTime::currentSecsSinceEpoch();
    m_entries.prepend(e);
    while (m_entries.size() > kMaxEntries)
        m_entries.removeLast();
    scheduleSave();
}

void History::setPage(const QString &path, int page)
{
    const int i = indexOf(path);
    if (i < 0) {
        touch(path);
        m_entries.first().page = std::max(0, page);
    } else {
        if (m_entries[i].page == page)
            return;
        m_entries[i].page = std::max(0, page);
    }
    scheduleSave();
}

void History::remove(const QString &path)
{
    const int i = indexOf(path);
    if (i < 0)
        return;
    m_entries.removeAt(i);
    scheduleSave();
}

void History::clear()
{
    m_entries.clear();
    scheduleSave();
    flush();
}
