// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "settings.h"

namespace {
Settings *g_instance = nullptr;
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_s(QStringLiteral("Perspicio"), QStringLiteral("PPDF"))
{
    if (!g_instance)
        g_instance = this;
}

Settings::Settings(const QString &file, QObject *parent)
    : QObject(parent)
    , m_s(file, QSettings::IniFormat)
{
}

Settings *Settings::instance()
{
    return g_instance;
}

Settings *Settings::create(QQmlEngine *, QJSEngine *)
{
    if (!g_instance)
        g_instance = new Settings;
    QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
    return g_instance;
}

void Settings::set(const char *key, const QVariant &value)
{
    const QString k = QString::fromLatin1(key);
    if (m_s.value(k) == value)
        return;
    m_s.setValue(k, value);
    emit changed();
}

bool Settings::sidebarVisible() const { return m_s.value(QStringLiteral("view/sidebarVisible"), false).toBool(); }
void Settings::setSidebarVisible(bool v) { set("view/sidebarVisible", v); }

QString Settings::sidebarMode() const
{
    const QString v = m_s.value(QStringLiteral("view/sidebarMode")).toString();
    return v == QLatin1String("outline") ? v : QStringLiteral("thumbnails");
}
void Settings::setSidebarMode(const QString &v)
{
    set("view/sidebarMode", v == QLatin1String("outline") ? v : QStringLiteral("thumbnails"));
}

QString Settings::defaultZoom() const
{
    const QString v = m_s.value(QStringLiteral("view/defaultZoom")).toString();
    return v == QLatin1String("page") ? v : QStringLiteral("width");
}
void Settings::setDefaultZoom(const QString &v)
{
    set("view/defaultZoom", v == QLatin1String("page") ? v : QStringLiteral("width"));
}

bool Settings::rememberPosition() const { return m_s.value(QStringLiteral("history/rememberPosition"), true).toBool(); }
void Settings::setRememberPosition(bool v) { set("history/rememberPosition", v); }
