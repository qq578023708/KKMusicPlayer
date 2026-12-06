#include "TrayManager.h"

#include <QAction>
#include <QApplication>
#include <QIcon>
#include <QMenu>

TrayManager::TrayManager(QObject *parent)
    : QObject(parent)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;

    m_tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/icons/app.png")), this);
    m_tray->setToolTip(QStringLiteral("KKMusicPlayer"));

    m_menu = new QMenu();
    QAction *showAction = m_menu->addAction(QStringLiteral("显示 / 隐藏窗口"));
    QAction *quitAction = m_menu->addAction(QStringLiteral("退出"));
    connect(showAction, &QAction::triggered, this, &TrayManager::toggleWindow);
    connect(quitAction, &QAction::triggered, this, &TrayManager::quit);
    m_tray->setContextMenu(m_menu);

    connect(m_tray, &QSystemTrayIcon::activated,
            this, &TrayManager::onActivated);
    m_tray->show();
}

TrayManager::~TrayManager()
{
    delete m_menu;
    m_menu = nullptr;
}

bool TrayManager::isAvailable() const
{
    return m_tray != nullptr;
}

void TrayManager::showWindow()
{
    emit showWindowRequested();
}

void TrayManager::hideWindow()
{
    emit hideWindowRequested();
}

void TrayManager::toggleWindow()
{
    emit showWindowRequested();
}

void TrayManager::quit()
{
    emit quitRequested();
}

void TrayManager::onActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
    case QSystemTrayIcon::Trigger:
    case QSystemTrayIcon::DoubleClick:
        emit showWindowRequested();
        break;
    default:
        break;
    }
}
