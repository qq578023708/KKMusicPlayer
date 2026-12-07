#include "AppSettings.h"

AppSettings::AppSettings(QObject *parent)
    : QObject(parent)
{
}

int AppSettings::theme() const
{
    return m_settings.value(QStringLiteral("appearance/theme"), Light).toInt();
}

int AppSettings::closeAction() const
{
    return m_settings.value(QStringLiteral("general/closeAction"), Exit).toInt();
}

bool AppSettings::floatingBarOnTop() const
{
    return m_settings.value(QStringLiteral("general/floatingBarOnTop"), true).toBool();
}

void AppSettings::setTheme(int value)
{
    if (value != Light && value != Dark)
        return;
    if (theme() == value)
        return;
    m_settings.setValue(QStringLiteral("appearance/theme"), value);
    m_settings.sync();
    emit themeChanged();
}

void AppSettings::setCloseAction(int value)
{
    if (value != Exit && value != MinimizeToTray)
        return;
    if (closeAction() == value)
        return;
    m_settings.setValue(QStringLiteral("general/closeAction"), value);
    m_settings.sync();
    emit closeActionChanged();
}

void AppSettings::setFloatingBarOnTop(bool value)
{
    if (floatingBarOnTop() == value)
        return;
    m_settings.setValue(QStringLiteral("general/floatingBarOnTop"), value);
    m_settings.sync();
    emit floatingBarOnTopChanged();
}

bool AppSettings::pluginEnabled(const QString &id, bool defaultValue) const
{
    if (id.isEmpty())
        return defaultValue;
    return m_settings.value(QStringLiteral("plugins/enabled/") + id, defaultValue).toBool();
}

void AppSettings::setPluginEnabled(const QString &id, bool enabled)
{
    if (id.isEmpty())
        return;
    m_settings.setValue(QStringLiteral("plugins/enabled/") + id, enabled);
    m_settings.sync();
}

int AppSettings::pluginPriority(const QString &id, int defaultValue) const
{
    if (id.isEmpty())
        return defaultValue;
    return m_settings.value(QStringLiteral("plugins/priority/") + id, defaultValue).toInt();
}

void AppSettings::setPluginPriority(const QString &id, int priority)
{
    if (id.isEmpty())
        return;
    m_settings.setValue(QStringLiteral("plugins/priority/") + id, priority);
    m_settings.sync();
}
