#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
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

    // 无边框窗口 + 透明背景 + MultiEffect 圆角遮罩依赖窗口具备 alpha 通道，
    // 否则 Windows 上圆角外的透明区会被合成成白色边角。必须在创建任何窗口前设置。
    QQuickWindow::setDefaultAlphaBuffer(true);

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

    // 下载完成后直接登记已知元数据；不再用 QMediaPlayer 读取文件，
    // 避免与正在播放的 QMediaPlayer 同时进入 FFmpeg 后端导致崩溃。
    QObject::connect(&downloads, &DownloadManager::downloadFinished,
                     [&](const QString &path, const QString &title,
                         const QString &artist, const QString &album) {
        library.addDownloadedTrack(path, title, artist, album);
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
