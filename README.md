# KKMusicPlayer

基于 Qt 6 / QML 的跨平台桌面音乐播放器（当前主要在 Windows 上开发和验证）。支持本地曲库、在线音源插件、歌单 / 排行榜 / 搜索、歌词与系统托盘。

## 功能

- **本地音乐与下载**：添加音频文件或文件夹，本地曲库浏览与播放；"下载管理"标签页可查看下载进度、重试失败任务、取消下载、打开所在文件夹、移除记录，下载记录持久化保存于 `下载/KKMusicPlayer`。
- **在线音源**：通过插件获取真实推荐歌单、歌单详情、搜索、排行榜、歌词与播放地址。
- **插件管理**：设置页可启用 / 禁用插件、调整优先级。数字越大越优先；优先级相同时 ABI v2 插件排在 v1 之前。未指定音源的操作（搜索、歌单、榜单、取链、歌词）按排序选择默认插件。
- **播放体验**：独立播放列表面板、单曲 / 全部播放、下载到本地曲库、播放进度与音量控制、浅色 / 深色主题、关闭时最小化到托盘。
- **歌词与封面**：在线歌词自动加载


## 环境要求

- Windows 10 / 11
- Visual Studio 2022（MSVC x64）
- Qt 6.8.3 MSVC 2022 64-bit（如需其他版本，设置 `QT_ROOT` 指向对应 Qt 安装目录）
- CMake 3.16+

## 构建与运行

```bat
build.bat
run.bat
```

`build.bat` 会配置并编译 `RelWithDebInfo` 版本，输出：

- 主程序：`build/bin/ModernMusicPlayer.exe`
- 插件：`build/bin/plugins/*.dll`

## 发布 Release

推送 `v*` 标签会自动触发 GitHub Actions：在 Windows 上安装 Qt 6.8.3 + MSVC 2022，编译主程序和全部音源插件，使用 `windeployqt` 复制 Qt 运行时，打包为 `KKMusicPlayer-windows-x64.zip` 并创建 GitHub Release。

```bash
git tag v0.1.0
git push origin v0.1.0
```

也可以在 Actions 页面手动运行 `Release` 工作流，并指定要发布的已有标签。

## 目录结构

```
cmake/app.rc.in          Windows 图标与版本资源模板
include/                 音源插件 ABI 头文件
plugins/                 各音源插件实现
qml/                     界面（QML 与图标资源）
src/                     播放器核心、插件宿主、模型与设置
build.bat / run.bat      构建与启动脚本
```

## 说明

在线音源依赖第三方公开接口，网络不可用或上游接口变更时相关功能可能失效。示例插件只返回演示数据，正式使用请在设置页降低其优先级或禁用。本项目仅用于学习和个人使用，请遵守各平台的服务条款。
