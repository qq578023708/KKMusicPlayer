#pragma once

#include <QObject>
#include <QSettings>

class AppSettings : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(int closeAction READ closeAction WRITE setCloseAction NOTIFY closeActionChanged)
    Q_PROPERTY(bool floatingBarOnTop READ floatingBarOnTop WRITE setFloatingBarOnTop NOTIFY floatingBarOnTopChanged)

public:
    enum Theme { Light = 0, Dark = 1 };
    Q_ENUM(Theme)

    enum CloseAction { Exit = 0, MinimizeToTray = 1 };
    Q_ENUM(CloseAction)

    explicit AppSettings(QObject *parent = nullptr);

    int theme() const;
    int closeAction() const;
    bool floatingBarOnTop() const;

    void setTheme(int value);
    void setCloseAction(int value);
    void setFloatingBarOnTop(bool value);

    bool pluginEnabled(const QString &id, bool defaultValue = true) const;
    void setPluginEnabled(const QString &id, bool enabled);

    int pluginPriority(const QString &id, int defaultValue = 100) const;
    void setPluginPriority(const QString &id, int priority);

signals:
    void themeChanged();
    void closeActionChanged();
    void floatingBarOnTopChanged();

private:
    QSettings m_settings;
};
