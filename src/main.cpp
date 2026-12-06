#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>

#include "AppSettings.h"
#include "DownloadManager.h"
#include "LyricsController.h"
#include "LocalLibrary.h"
#include "PlayerController.h"
#include "PluginHost.h"
#include "PluginModel.h"
#include "SpectrumAnalyzer.h"
#include "TrayManager.h"

int main(int argc, char *argv[])
{
    // 使用 Basic 风格，保证自绘深色控件（透明背景等）可正常定制
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");

    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("WorkBuddy"));
    app.setApplicationName(QStringLiteral("ModernMusicPlayer"));
    app.setApplicationDisplayName(QStringLiteral("KKMusicPlayer"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

    AppSettings settings;
    PlayerController player;
    PluginHost pluginHost(&settings);
    player.setPluginHost(&pluginHost);
    PluginModel pluginModel(&pluginHost);
    SpectrumAnalyzer spectrum;
    LyricsController lyrics(&player);
    LocalLibrary library;
    TrayManager tray;
    DownloadManager downloads;
    downloads.setPluginHost(&pluginHost);

    spectrum.attach(player.mediaPlayer());

    // 下载完成后自动加入本地曲库，方便在「本地与下载」里直接播放。
    QObject::connect(&downloads, &DownloadManager::downloadFinished,
                     [&](const QString &path) {
        if (!path.isEmpty())
            library.importFiles({QUrl::fromLocalFile(path)});
    });

    // When an online track starts, load its real lyrics via the best plugin.
    QObject::connect(&player, &PlayerController::currentTrackIdChanged,
                     [&](const QString &trackId) {
        if (trackId.isEmpty())
            return;
        const QString lrc = pluginHost.lyrics(player.currentTrackPluginId(), trackId);
        if (!lrc.isEmpty())
            lyrics.loadLrc(lrc);
    });
    lyrics.loadDemo();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("player"), &player);
    engine.rootContext()->setContextProperty(QStringLiteral("pluginHost"), &pluginHost);
    engine.rootContext()->setContextProperty(QStringLiteral("pluginModel"), &pluginModel);
    engine.rootContext()->setContextProperty(QStringLiteral("spectrum"), &spectrum);
    engine.rootContext()->setContextProperty(QStringLiteral("lyrics"), &lyrics);
    engine.rootContext()->setContextProperty(QStringLiteral("library"), &library);
    engine.rootContext()->setContextProperty(QStringLiteral("downloads"), &downloads);
    engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("tray"), &tray);

    engine.load(QUrl(QStringLiteral("qrc:/main.qml")));
    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
