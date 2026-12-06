cmake_minimum_required(VERSION 3.21)
project(tessera-shell VERSION 0.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Quick DBus Network Svg ShaderTools WaylandClient)
find_package(LayerShellQt QUIET)
qt_standard_project_setup(REQUIRES 6.5)

include(GNUInstallDirs)

# Плагин декораций Wayfire (tessera-decor). Собирается только если в системе
# есть заголовки/библиотеки Wayfire, wlroots, cairo и pangocairo.
option(TESSERA_WAYFIRE_PLUGINS "Build Wayfire plugins" ON)
set(TESSERA_WAYFIRE_PLUGIN_FOUND FALSE)
if(TESSERA_WAYFIRE_PLUGINS)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(TESSERA_WAYFIRE QUIET wayfire wlroots-0.20 cairo pangocairo)
    endif()
    if(TESSERA_WAYFIRE_FOUND)
        set(TESSERA_WAYFIRE_PLUGIN_FOUND TRUE)
    else()
        message(STATUS "Tessera Wayfire plugins skipped: wayfire/wlroots-0.20/cairo/pangocairo not found")
    endif()
endif()

# Полный путь установленного плагина — его проверяет tessera-shell, чтобы
# откатиться на встроенный decoration, если пакет плагина не установлен.
if(TESSERA_WAYFIRE_PLUGIN_FOUND)
    set(TESSERA_DECOR_PLUGIN_PATH "${CMAKE_INSTALL_FULL_LIBDIR}/wayfire/libtessera-decor.so")
    set(TESSERA_SNAP_PLUGIN_PATH "${CMAKE_INSTALL_FULL_LIBDIR}/wayfire/libtessera-snap.so")
else()
    set(TESSERA_DECOR_PLUGIN_PATH "/usr/lib/wayfire/libtessera-decor.so")
    set(TESSERA_SNAP_PLUGIN_PATH "/usr/lib/wayfire/libtessera-snap.so")
endif()

qt_add_executable(tessera
    src/main.cpp src/singleton.h
    src/appmodel.cpp src/appmodel.h
    src/iconprovider.cpp src/iconprovider.h
    src/launcher.cpp src/launcher.h
    src/store.cpp src/store.h
    src/sysinfo.cpp src/sysinfo.h
    src/media.cpp src/media.h
    src/shell.cpp src/shell.h src/uiscale.h
    src/livedata.cpp src/livedata.h
    src/pixelart.cpp src/pixelart.h
    src/updates.cpp src/updates.h
    src/quicksettings.cpp src/quicksettings.h
    src/audiolevel.cpp src/audiolevel.h
    src/notifications.cpp src/notifications.h
    src/toplevels.cpp src/toplevels.h
    src/inputsettings.cpp src/inputsettings.h
    src/inifile.cpp src/inifile.h
    src/keyboardlayouts.cpp src/keyboardlayouts.h
    src/labwcconfig.cpp src/labwcconfig.h
    src/wayfireconfig.cpp src/wayfireconfig.h
    src/displays.cpp src/displays.h
    src/wayfireipc.cpp src/wayfireipc.h
    src/audiomixer.cpp src/audiomixer.h
    src/networkcontrol.cpp src/networkcontrol.h
    src/bluetoothcontrol.cpp src/bluetoothcontrol.h
    src/statusnotifier.cpp src/statusnotifier.h
    src/themesync.cpp src/themesync.h
    src/defaultapps.cpp src/defaultapps.h
    src/autostart.cpp src/autostart.h
    src/drives.cpp src/drives.h
    src/screensaver.cpp src/screensaver.h
    src/clipboard.cpp src/clipboard.h
)

set_source_files_properties(qml/Theme.qml qml/Weather.qml qml/Pomodoro.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(tessera
    URI Tessera
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/Weather.qml
        qml/Pomodoro.qml
        qml/Pack.js
        qml/StartView.qml
        qml/Tile.qml
        qml/AppsView.qml
        qml/AppBar.qml
        qml/SettingsPane.qml
        qml/TileEditor.qml
        qml/UserMenu.qml
        qml/RoundButton.qml
        qml/Backdrop.qml
        qml/StackPanel.qml
        qml/Snow.qml
        qml/SnowCap.qml
        qml/Wallpaper.qml
        qml/Sounds.qml
        qml/PopupMenu.qml
        qml/Charms.qml
        qml/QuickPanel.qml
        qml/GlanceScreen.qml
        qml/NotificationToast.qml
        qml/ClipboardPanel.qml
        qml/NotificationCenter.qml
        qml/Osd.qml
        qml/Taskbar.qml
        qml/TaskbarPopover.qml
        qml/DesktopWallpaper.qml
        qml/WindowSwitcher.qml
        qml/effects/GlassTile.qml
        qml/tiles/AppTile.qml
        qml/tiles/ClockTile.qml
        qml/tiles/PhotosTile.qml
        qml/tiles/MusicTile.qml
        qml/tiles/SystemTile.qml
        qml/tiles/FolderTile.qml
        qml/tiles/StackTile.qml
        qml/tiles/UpdatesTile.qml
        qml/tiles/NotificationsTile.qml
        qml/tiles/WeatherTile.qml
        qml/tiles/WeatherIcon.qml
        qml/tiles/PomodoroTile.qml
        qml/tiles/CustomTile.qml
        qml/PcSettings.qml
        qml/pcsettings/PersonalizationPage.qml
        qml/pcsettings/InputPage.qml
        qml/pcsettings/WindowsPage.qml
        qml/pcsettings/SoundPage.qml
        qml/pcsettings/NetworkPage.qml
        qml/pcsettings/BluetoothPage.qml
        qml/pcsettings/DisplayPage.qml
        qml/pcsettings/PowerPage.qml
        qml/pcsettings/DefaultAppsPage.qml
        qml/pcsettings/AboutPage.qml
        qml/controls/Toggle.qml
        qml/controls/Choice.qml
        qml/controls/Slider.qml
        qml/controls/MetroButton.qml
        qml/controls/Heading.qml
        qml/controls/SettingRow.qml
        qml/controls/SettingsCard.qml
        qml/controls/Dropdown.qml
        qml/controls/TextBox.qml
        qml/controls/GlyphButton.qml
        qml/controls/MuteButton.qml
    RESOURCES
        fonts/FiraSans-Light.ttf
        fonts/FiraSans-Regular.ttf
        fonts/FiraSans-Medium.ttf
        fonts/FiraSans-SemiBold.ttf
        data/sounds/start-open.wav
        data/sounds/launch.wav
        data/sounds/click.wav
        data/sounds/apps.wav
        data/sounds/edit.wav
)

qt_add_shaders(tessera "tessera_shaders"
    PREFIX "/qt/qml/Tessera"
    FILES shaders/ascii.frag shaders/retro.frag shaders/glass.frag
)


add_library(tessera-wlr-toplevel OBJECT)
target_include_directories(tessera-wlr-toplevel PUBLIC ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(tessera-wlr-toplevel PRIVATE Qt6::Core Qt6::WaylandClient)
qt6_generate_wayland_protocol_client_sources(tessera-wlr-toplevel PRIVATE_CODE FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-foreign-toplevel-management-unstable-v1.xml
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/virtual-keyboard-unstable-v1.xml
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/ext-data-control-v1.xml
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-data-control-unstable-v1.xml
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/idle-inhibit-unstable-v1.xml
)

set_target_properties(tessera PROPERTIES OUTPUT_NAME tessera-shell)
target_include_directories(tessera PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(tessera PRIVATE TESSERA_VERSION="${PROJECT_VERSION}")
target_compile_definitions(tessera PRIVATE TESSERA_DECOR_PLUGIN_PATH="${TESSERA_DECOR_PLUGIN_PATH}"
    TESSERA_SNAP_PLUGIN_PATH="${TESSERA_SNAP_PLUGIN_PATH}")
target_link_libraries(tessera PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::DBus Qt6::Network Qt6::Svg Qt6::WaylandClient tessera-wlr-toplevel)
if(LayerShellQt_FOUND)
    target_compile_definitions(tessera PRIVATE TESSERA_HAS_LAYER_SHELL=1)
    target_link_libraries(tessera PRIVATE LayerShellQt::Interface)
endif()

install(TARGETS tessera RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/io.github.systemdfan.Tessera.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.systemdfan.Tessera.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/io.github.systemdfan.Tessera.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
# Сеанс Tessera на Wayland (Wayfire с анимациями и запасной labwc): пункт в экране входа, скрипт и конфиги композиторов
install(PROGRAMS data/session/tessera-session data/session/tessera-screenshot DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS data/session/tessera-session-services DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/session/wayland-sessions/tessera.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/wayland-sessions)
# Порталы: gtk — файловые диалоги и настройки, wlr — ScreenCast/Screenshot в wlroots
install(FILES data/session/portals/tessera-portals.conf
        DESTINATION ${CMAKE_INSTALL_DATADIR}/xdg-desktop-portal)
install(FILES data/session/wayfire/wayfire.ini
        DESTINATION ${CMAKE_INSTALL_DATADIR}/tessera-shell/wayfire)
install(FILES data/session/labwc/rc.xml data/session/labwc/menu.xml data/session/labwc/themerc-override
        DESTINATION ${CMAKE_INSTALL_DATADIR}/tessera-shell/labwc)
install(PROGRAMS data/session/labwc/autostart DESTINATION ${CMAKE_INSTALL_DATADIR}/tessera-shell/labwc)
install(DIRECTORY data/session/themes/Tessera/openbox-3
        DESTINATION ${CMAKE_INSTALL_DATADIR}/tessera-shell/themes/Tessera)
# Загрузочная заставка Plymouth (включается вручную: plymouth-set-default-theme -R tessera)
install(DIRECTORY data/plymouth/tessera DESTINATION ${CMAKE_INSTALL_DATADIR}/plymouth/themes)
install(FILES fonts/OFL-FiraSans.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tessera-shell RENAME OFL-FiraSans.txt)
# Шрифт нужен и композитору (заголовки окон Wayfire берут его через fontconfig)
install(FILES fonts/FiraSans-Light.ttf fonts/FiraSans-Regular.ttf fonts/FiraSans-Medium.ttf fonts/FiraSans-SemiBold.ttf
        DESTINATION ${CMAKE_INSTALL_DATADIR}/fonts/tessera-shell)

# Плагин декораций Wayfire: libtessera-decor.so + метаданные с опциями.
if(TESSERA_WAYFIRE_PLUGIN_FOUND)
    add_library(tessera-decor MODULE
        plugins/tessera-decor/decoration.cpp
        plugins/tessera-decor/deco-subsurface.cpp
        plugins/tessera-decor/deco-subsurface.hpp
        plugins/tessera-decor/deco-button.cpp
        plugins/tessera-decor/deco-button.hpp
        plugins/tessera-decor/deco-layout.cpp
        plugins/tessera-decor/deco-layout.hpp
        plugins/tessera-decor/deco-theme.cpp
        plugins/tessera-decor/deco-theme.hpp
    )
    target_include_directories(tessera-decor PRIVATE
        ${TESSERA_WAYFIRE_INCLUDE_DIRS}
        ${CMAKE_CURRENT_SOURCE_DIR}/plugins/tessera-decor)
    target_compile_options(tessera-decor PRIVATE ${TESSERA_WAYFIRE_CFLAGS_OTHER})
    target_link_libraries(tessera-decor PRIVATE ${TESSERA_WAYFIRE_LIBRARIES})
    # Отдельный каталог сборки удобен для запуска с WAYFIRE_PLUGIN_PATH без установки.
    set_target_properties(tessera-decor PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/tessera-decor")
    install(TARGETS tessera-decor LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/wayfire)
    install(FILES plugins/tessera-decor/tessera-decor.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/wayfire/metadata)
    install(FILES plugins/tessera-decor/LICENSE
            DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tessera-shell RENAME LICENSE.tessera-decor)
    message(STATUS "Tessera Wayfire decoration plugin: ${TESSERA_DECOR_PLUGIN_PATH}")

    # Super+стрелки в духе Windows (поверх grid): libtessera-snap.so.
    add_library(tessera-snap MODULE
        plugins/tessera-snap/snap.cpp
        plugins/tessera-snap/snap-logic.hpp)
    target_include_directories(tessera-snap PRIVATE ${TESSERA_WAYFIRE_INCLUDE_DIRS})
    target_compile_options(tessera-snap PRIVATE ${TESSERA_WAYFIRE_CFLAGS_OTHER})
    target_link_libraries(tessera-snap PRIVATE ${TESSERA_WAYFIRE_LIBRARIES})
    set_target_properties(tessera-snap PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/tessera-snap")
    install(TARGETS tessera-snap LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/wayfire)
    install(FILES plugins/tessera-snap/tessera-snap.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/wayfire/metadata)
endif()

# Проверка, что программа запускается и QML-модуль собран (без экрана)
include(CTest)
if(BUILD_TESTING)
    add_test(NAME tessera-version COMMAND tessera --version)
    if(TARGET tessera-decor)
        add_test(NAME tessera-decor-symbols
                 COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DPLUGIN=$<TARGET_FILE:tessera-decor>
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_plugin_symbols.cmake)
    endif()
    if(TARGET tessera-snap)
        add_test(NAME tessera-snap-symbols
                 COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DPLUGIN=$<TARGET_FILE:tessera-snap>
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_plugin_symbols.cmake)
    endif()
    # Таблица переходов Super+стрелок не зависит от Wayfire и проверяется всегда.
    add_executable(snap-logic-test tests/snap_logic_test.cpp)
    target_include_directories(snap-logic-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/plugins/tessera-snap)
    add_test(NAME snap-logic COMMAND snap-logic-test)
    add_executable(uiscale-test tests/uiscale_test.cpp src/uiscale.h)
    target_include_directories(uiscale-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(uiscale-test PRIVATE Qt6::Core)
    add_test(NAME uiscale COMMAND uiscale-test)
    add_executable(inifile-test tests/inifile_test.cpp src/inifile.cpp src/inifile.h)
    target_include_directories(inifile-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(inifile-test PRIVATE Qt6::Core)
    add_test(NAME inifile COMMAND inifile-test)
    add_executable(keyboardlayouts-test tests/keyboardlayouts_test.cpp src/keyboardlayouts.cpp src/keyboardlayouts.h)
    target_include_directories(keyboardlayouts-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(keyboardlayouts-test PRIVATE Qt6::Core)
    add_test(NAME keyboardlayouts COMMAND keyboardlayouts-test)
    add_executable(labwcconfig-test tests/labwcconfig_test.cpp
        src/labwcconfig.cpp src/labwcconfig.h
        src/inifile.cpp src/inifile.h
        src/keyboardlayouts.cpp src/keyboardlayouts.h)
    target_include_directories(labwcconfig-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(labwcconfig-test PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME labwcconfig COMMAND labwcconfig-test)
    add_executable(wayfireconfig-test tests/wayfireconfig_test.cpp
        src/wayfireconfig.cpp src/wayfireconfig.h
        src/labwcconfig.cpp src/labwcconfig.h
        src/inifile.cpp src/inifile.h
        src/keyboardlayouts.cpp src/keyboardlayouts.h)
    target_include_directories(wayfireconfig-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(wayfireconfig-test PRIVATE TESSERA_DECOR_PLUGIN_PATH="${TESSERA_DECOR_PLUGIN_PATH}"
    TESSERA_SNAP_PLUGIN_PATH="${TESSERA_SNAP_PLUGIN_PATH}")
    target_link_libraries(wayfireconfig-test PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME wayfireconfig COMMAND wayfireconfig-test)
    add_executable(sysinfo-test tests/sysinfo_test.cpp src/sysinfo.cpp src/sysinfo.h)
    target_include_directories(sysinfo-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(sysinfo-test PRIVATE Qt6::Core Qt6::Qml)
    add_test(NAME sysinfo COMMAND sysinfo-test)
    add_test(NAME tessera-screenshot COMMAND tessera --screenshot ${CMAKE_CURRENT_BINARY_DIR}/smoke.png --size 1280x720 --delay 800)
    add_test(NAME tessera-pcsettings COMMAND tessera --screenshot ${CMAKE_CURRENT_BINARY_DIR}/pcsettings.png --view pcsettings --size 1280x720 --delay 800)
    add_executable(pixelart-test tests/pixelart_test.cpp src/pixelart.cpp src/pixelart.h)
    target_include_directories(pixelart-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(pixelart-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick)
    add_test(NAME pixelart COMMAND pixelart-test)
    add_executable(updates-test tests/updates_test.cpp src/updates.cpp src/updates.h)
    target_include_directories(updates-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(updates-test PRIVATE Qt6::Core Qt6::Qml)
    add_test(NAME updates COMMAND updates-test)
    add_executable(quicksettings-test tests/quicksettings_test.cpp src/quicksettings.cpp src/quicksettings.h)
    target_include_directories(quicksettings-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(quicksettings-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick)
    add_test(NAME quicksettings COMMAND quicksettings-test)
    add_executable(audiolevel-test tests/audiolevel_test.cpp src/audiolevel.cpp src/audiolevel.h)
    target_include_directories(audiolevel-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(audiolevel-test PRIVATE Qt6::Core Qt6::Qml)
    add_test(NAME audiolevel COMMAND audiolevel-test)
    add_executable(notifications-test tests/notifications_test.cpp src/notifications.cpp src/notifications.h)
    target_include_directories(notifications-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(notifications-test PRIVATE TESSERA_VERSION="${PROJECT_VERSION}")
    target_link_libraries(notifications-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::DBus Qt6::Qml)
    add_test(NAME notifications COMMAND notifications-test)
    add_executable(toplevels-test tests/toplevels_test.cpp src/toplevels.cpp src/toplevels.h src/appmodel.cpp src/appmodel.h)
    target_include_directories(toplevels-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(toplevels-test PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::WaylandClient tessera-wlr-toplevel)
    if(LayerShellQt_FOUND)
        target_compile_definitions(toplevels-test PRIVATE TESSERA_HAS_LAYER_SHELL=1)
        target_link_libraries(toplevels-test PRIVATE LayerShellQt::Interface)
    endif()
    add_test(NAME toplevels COMMAND toplevels-test)
    add_executable(inputsettings-test tests/inputsettings_test.cpp src/inputsettings.cpp src/inputsettings.h src/inifile.cpp src/inifile.h src/keyboardlayouts.cpp src/keyboardlayouts.h src/labwcconfig.cpp src/labwcconfig.h src/wayfireconfig.cpp src/wayfireconfig.h src/wayfireipc.cpp src/wayfireipc.h src/toplevels.cpp src/toplevels.h src/appmodel.cpp src/appmodel.h)
    target_include_directories(inputsettings-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(inputsettings-test PRIVATE TESSERA_DECOR_PLUGIN_PATH="${TESSERA_DECOR_PLUGIN_PATH}"
    TESSERA_SNAP_PLUGIN_PATH="${TESSERA_SNAP_PLUGIN_PATH}")
    target_link_libraries(inputsettings-test PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::WaylandClient tessera-wlr-toplevel)
    if(LayerShellQt_FOUND)
        target_compile_definitions(inputsettings-test PRIVATE TESSERA_HAS_LAYER_SHELL=1)
        target_link_libraries(inputsettings-test PRIVATE LayerShellQt::Interface)
    endif()
    add_test(NAME inputsettings COMMAND inputsettings-test)
    add_executable(displays-test tests/displays_test.cpp
        src/displays.cpp src/displays.h
        src/inputsettings.cpp src/inputsettings.h
        src/inifile.cpp src/inifile.h
        src/keyboardlayouts.cpp src/keyboardlayouts.h
        src/labwcconfig.cpp src/labwcconfig.h
        src/wayfireconfig.cpp src/wayfireconfig.h
        src/wayfireipc.cpp src/wayfireipc.h
        src/toplevels.cpp src/toplevels.h
        src/appmodel.cpp src/appmodel.h)
    target_include_directories(displays-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(displays-test PRIVATE TESSERA_DECOR_PLUGIN_PATH="${TESSERA_DECOR_PLUGIN_PATH}"
    TESSERA_SNAP_PLUGIN_PATH="${TESSERA_SNAP_PLUGIN_PATH}")
    target_link_libraries(displays-test PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::WaylandClient tessera-wlr-toplevel)
    if(LayerShellQt_FOUND)
        target_compile_definitions(displays-test PRIVATE TESSERA_HAS_LAYER_SHELL=1)
        target_link_libraries(displays-test PRIVATE LayerShellQt::Interface)
    endif()
    add_test(NAME displays COMMAND displays-test)
    add_executable(wayfireipc-test tests/wayfireipc_test.cpp src/wayfireipc.cpp src/wayfireipc.h)
    target_include_directories(wayfireipc-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(wayfireipc-test PRIVATE Qt6::Core Qt6::Network)
    add_test(NAME wayfireipc COMMAND wayfireipc-test)
    add_executable(audiomixer-test tests/audiomixer_test.cpp src/audiomixer.cpp src/audiomixer.h)
    target_include_directories(audiomixer-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(audiomixer-test PRIVATE Qt6::Core Qt6::Gui Qt6::Qml)
    add_test(NAME audiomixer COMMAND audiomixer-test)
    add_executable(networkcontrol-test tests/networkcontrol_test.cpp src/networkcontrol.cpp src/networkcontrol.h)
    target_include_directories(networkcontrol-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(networkcontrol-test PRIVATE Qt6::Core Qt6::Gui Qt6::DBus Qt6::Qml)
    add_test(NAME networkcontrol COMMAND networkcontrol-test)
    add_executable(bluetoothcontrol-test tests/bluetoothcontrol_test.cpp src/bluetoothcontrol.cpp src/bluetoothcontrol.h)
    target_include_directories(bluetoothcontrol-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(bluetoothcontrol-test PRIVATE Qt6::Core Qt6::Gui Qt6::DBus Qt6::Qml)
    add_test(NAME bluetoothcontrol COMMAND bluetoothcontrol-test)
    add_executable(statusnotifier-test tests/statusnotifier_test.cpp src/statusnotifier.cpp src/statusnotifier.h src/toplevels.cpp src/toplevels.h src/appmodel.cpp src/appmodel.h)
    target_include_directories(statusnotifier-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(statusnotifier-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::DBus Qt6::Qml Qt6::WaylandClient tessera-wlr-toplevel)
    if(LayerShellQt_FOUND)
        target_compile_definitions(statusnotifier-test PRIVATE TESSERA_HAS_LAYER_SHELL=1)
        target_link_libraries(statusnotifier-test PRIVATE LayerShellQt::Interface)
    endif()
    add_test(NAME statusnotifier COMMAND statusnotifier-test)
    add_executable(themesync-test tests/themesync_test.cpp src/themesync.cpp src/themesync.h src/toplevels.cpp src/toplevels.h src/appmodel.cpp src/appmodel.h)
    target_include_directories(themesync-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(themesync-test PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::WaylandClient tessera-wlr-toplevel)
    if(LayerShellQt_FOUND)
        target_compile_definitions(themesync-test PRIVATE TESSERA_HAS_LAYER_SHELL=1)
        target_link_libraries(themesync-test PRIVATE LayerShellQt::Interface)
    endif()
    add_test(NAME themesync COMMAND themesync-test)
    add_executable(defaultapps-test tests/defaultapps_test.cpp src/defaultapps.cpp src/defaultapps.h src/appmodel.cpp src/appmodel.h)
    target_include_directories(defaultapps-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(defaultapps-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick)
    add_test(NAME defaultapps COMMAND defaultapps-test)
    add_executable(autostart-test tests/autostart_test.cpp src/autostart.cpp src/autostart.h)
    target_include_directories(autostart-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(autostart-test PRIVATE Qt6::Core Qt6::Qml)
    add_test(NAME autostart COMMAND autostart-test)
    add_executable(drives-test tests/drives_test.cpp
        src/drives.cpp src/drives.h
        src/notifications.cpp src/notifications.h
        src/launcher.cpp src/launcher.h
        src/appmodel.cpp src/appmodel.h)
    target_include_directories(drives-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(drives-test PRIVATE TESSERA_VERSION="${PROJECT_VERSION}")
    target_link_libraries(drives-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::DBus Qt6::Qml)
    add_test(NAME drives COMMAND drives-test)
    add_executable(clipboard-test tests/clipboard_test.cpp src/clipboard.cpp src/clipboard.h src/store.cpp src/store.h)
    target_include_directories(clipboard-test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(clipboard-test PRIVATE Qt6::Core Qt6::Gui Qt6::Quick Qt6::Qml Qt6::WaylandClient tessera-wlr-toplevel)
    if(LayerShellQt_FOUND)
        target_compile_definitions(clipboard-test PRIVATE TESSERA_HAS_LAYER_SHELL=1)
        target_link_libraries(clipboard-test PRIVATE LayerShellQt::Interface)
    endif()
    add_test(NAME clipboard COMMAND clipboard-test)
    set_tests_properties(clipboard PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    set_tests_properties(tessera-version tessera-screenshot tessera-pcsettings PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;TESSERA_CONFIG=${CMAKE_CURRENT_BINARY_DIR}/smoke-layout.json")
endif()
