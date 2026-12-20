// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QSettings>

// Preferências do PPDF em ~/.config/Perspicio/PPDF.conf ($XDG_CONFIG_HOME respeitado).
// Poucas e só de interface; o histórico fica à parte (History, em ~/.local/state/ppdf).
class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool sidebarVisible READ sidebarVisible WRITE setSidebarVisible NOTIFY changed)
    Q_PROPERTY(QString sidebarMode READ sidebarMode WRITE setSidebarMode NOTIFY changed)   // thumbnails, outline
    Q_PROPERTY(QString defaultZoom READ defaultZoom WRITE setDefaultZoom NOTIFY changed)   // width, page
    Q_PROPERTY(bool rememberPosition READ rememberPosition WRITE setRememberPosition NOTIFY changed)

public:
    explicit Settings(QObject *parent = nullptr);
    explicit Settings(const QString &file, QObject *parent = nullptr);   // testes
    static Settings *instance();
    static Settings *create(QQmlEngine *, QJSEngine *);

    bool sidebarVisible() const;
    void setSidebarVisible(bool v);
    QString sidebarMode() const;
    void setSidebarMode(const QString &v);
    QString defaultZoom() const;
    void setDefaultZoom(const QString &v);
    bool rememberPosition() const;
    void setRememberPosition(bool v);

signals:
    void changed();

private:
    void set(const char *key, const QVariant &value);
    QSettings m_s;
};
