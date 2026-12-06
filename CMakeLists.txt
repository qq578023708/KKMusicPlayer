cmake_minimum_required(VERSION 3.16)

project(ModernMusicPlayer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Quick Multimedia Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Quick Qml Multimedia Widgets)

set(APP_SOURCES
    src/main.cpp
    src/AppSettings.cpp
    src/FavoritesModel.cpp
    src/TrayManager.cpp
    src/PlayerController.cpp
    src/PlaylistModel.cpp
    src/RecentPlaylistModel.cpp
    src/PluginHost.cpp
    src/PluginModel.cpp
    src/LyricsController.cpp
    src/SpectrumAnalyzer.cpp
    src/LocalLibrary.cpp
)

set(APP_HEADERS
    include/musicplayer_plugin.h
    src/AppSettings.h
    src/FavoritesModel.h
    src/TrayManager.h
    src/PlayerController.h
    src/PlaylistModel.h
    src/RecentPlaylistModel.h
    src/PluginHost.h
    src/PluginModel.h
    src/LyricsController.h
    src/SpectrumAnalyzer.h
    src/LocalLibrary.h
)

set(APP_QML
    qml/main.qml
    qml/components/HomeView.qml
    qml/components/MiniPlayer.qml
    qml/components/NowPlaying.qml
    qml/components/LyricsView.qml
    qml/components/SpectrumCanvas.qml
    qml/components/IconButton.qml
    qml/components/CircleImage.qml
    qml/components/TitleBar.qml
    qml/components/LocalLibraryView.qml
    qml/components/Sidebar.qml
    qml/components/NavItem.qml
    qml/components/PlayerIconButton.qml
    qml/components/SettingsView.qml
    qml/components/SectionTitle.qml
    qml/components/ThemeCard.qml
    qml/components/SmallButton.qml
    qml/components/SeekBar.qml
    qml/components/OnlineView.qml
    qml/components/PlaylistDetailView.qml
    qml/components/PlaylistPanel.qml
    qml/components/RankView.qml
    qml/components/RecentView.qml
    qml/components/FavoritesView.qml
)

if(WIN32)
    enable_language(RC)
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/qml/icons/app.ico" APP_ICON_PATH)
    # rc.exe treats backslashes inside quoted strings as escapes; double them.
    string(REPLACE "\\" "\\\\" APP_ICON_PATH "${APP_ICON_PATH}")
    configure_file(cmake/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)
    set(APP_RC "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
endif()

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_add_executable(ModernMusicPlayer ${APP_SOURCES} ${APP_HEADERS} ${APP_RC} qml/qml.qrc)
else()
    add_executable(ModernMusicPlayer ${APP_SOURCES} ${APP_HEADERS} ${APP_RC} qml/qml.qrc)
endif()

target_include_directories(ModernMusicPlayer PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(ModernMusicPlayer PRIVATE
    Qt${QT_VERSION_MAJOR}::Quick
    Qt${QT_VERSION_MAJOR}::Qml
    Qt${QT_VERSION_MAJOR}::Multimedia
    Qt${QT_VERSION_MAJOR}::Widgets
)

if(MSVC)
    target_compile_options(ModernMusicPlayer PRIVATE /utf-8)
endif()

set_target_properties(ModernMusicPlayer PROPERTIES
    WIN32_EXECUTABLE TRUE
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
)

add_library(example_chart_plugin MODULE
    plugins/example_chart/example_chart.cpp
    include/musicplayer_plugin.h
)
target_include_directories(example_chart_plugin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(example_chart_plugin PRIVATE MP_PLUGIN_BUILD)
if(MSVC)
    target_compile_options(example_chart_plugin PRIVATE /utf-8)
endif()
set_target_properties(example_chart_plugin PROPERTIES
    PREFIX ""
    OUTPUT_NAME "example_chart"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin/plugins"
)

# Kuwo real-data source plugin (ABI v2).
add_library(kuwo_plugin MODULE
    plugins/kuwo/kuwo_plugin.cpp
    plugins/kuwo/mini_json.h
    include/musicplayer_plugin.h
)
target_include_directories(kuwo_plugin PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/kuwo
)
target_compile_definitions(kuwo_plugin PRIVATE MP_PLUGIN_BUILD)
if(MSVC)
    target_compile_options(kuwo_plugin PRIVATE /utf-8)
endif()
set_target_properties(kuwo_plugin PROPERTIES
    PREFIX ""
    OUTPUT_NAME "kuwo"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin/plugins"
)

# QQ Music real-data source plugin (ABI v2).
# Reuses the Kuwo plugin's mini_json.h; only network APIs/parameters differ.
add_library(qq_plugin MODULE
    plugins/qq/qq_plugin.cpp
    plugins/kuwo/mini_json.h
    include/musicplayer_plugin.h
)
target_include_directories(qq_plugin PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/kuwo
)
target_compile_definitions(qq_plugin PRIVATE MP_PLUGIN_BUILD)
if(MSVC)
    target_compile_options(qq_plugin PRIVATE /utf-8)
endif()
set_target_properties(qq_plugin PROPERTIES
    PREFIX ""
    OUTPUT_NAME "qq"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin/plugins"
)

# Real-data source plugins share the WinHTTP/JSON/backend helper header.
set(SOURCE_PLUGIN_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/common
    ${CMAKE_CURRENT_SOURCE_DIR}/plugins/kuwo
)
set(SOURCE_PLUGIN_OUTPUT "${CMAKE_BINARY_DIR}/bin/plugins")

function(add_source_plugin target output_file source_file)
    add_library(${target} MODULE ${source_file} plugins/kuwo/mini_json.h include/musicplayer_plugin.h)
    target_include_directories(${target} PRIVATE ${SOURCE_PLUGIN_INCLUDES})
    target_compile_definitions(${target} PRIVATE MP_PLUGIN_BUILD)
    if(MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()
    set_target_properties(${target} PROPERTIES
        PREFIX ""
        OUTPUT_NAME "${output_file}"
        LIBRARY_OUTPUT_DIRECTORY "${SOURCE_PLUGIN_OUTPUT}"
        LIBRARY_OUTPUT_DIRECTORY_DEBUG "${SOURCE_PLUGIN_OUTPUT}"
        LIBRARY_OUTPUT_DIRECTORY_RELEASE "${SOURCE_PLUGIN_OUTPUT}"
        LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${SOURCE_PLUGIN_OUTPUT}"
        RUNTIME_OUTPUT_DIRECTORY "${SOURCE_PLUGIN_OUTPUT}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${SOURCE_PLUGIN_OUTPUT}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${SOURCE_PLUGIN_OUTPUT}"
        RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${SOURCE_PLUGIN_OUTPUT}"
    )
endfunction()

add_source_plugin(netease_plugin netease plugins/netease/netease_plugin.cpp)
add_source_plugin(kugou_plugin kugou plugins/kugou/kugou_plugin.cpp)
add_source_plugin(migu_plugin migu plugins/migu/migu_plugin.cpp)

# Dev-only harness to verify the plugin returns real data (not shipped).
add_executable(test_kuwo_plugin plugins/kuwo/test_plugin.cpp)
target_include_directories(test_kuwo_plugin PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
set_target_properties(test_kuwo_plugin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/bin"
)
