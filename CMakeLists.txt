cmake_minimum_required(VERSION 3.24)

# La versión vive en el archivo VERSION para que los workflows de release
# puedan actualizarla sin tocar este CMakeLists.txt. Formato: AÑO.MES.PATCH.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" QSPANISHTV_VERSION
         LIMIT_COUNT 1)
    string(STRIP "${QSPANISHTV_VERSION}" QSPANISHTV_VERSION)
endif()
if(NOT QSPANISHTV_VERSION)
    set(QSPANISHTV_VERSION "0.1.0")
endif()

project(QSpanishTV
    VERSION ${QSPANISHTV_VERSION}
    DESCRIPTION "Televisión española en directo, con plugins y PiP nativo para KDE"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Los literales de cadena del proyecto están en UTF-8. MSVC necesita que se lo
# indiquemos explícitamente para no interpretarlos con la página de códigos
# local y romper los acentos.
if(MSVC)
    add_compile_options(/utf-8)
endif()

# D-Bus solo se usa para cargar el script de KWin en Linux. En Windows y macOS
# la ventana PiP funciona con los flags estándar de Qt.
set(QSPANISHTV_QT_COMPONENTS
    Core
    Gui
    Widgets
    Network
    Multimedia
    MultimediaWidgets
    Svg
)
if(UNIX AND NOT APPLE)
    list(APPEND QSPANISHTV_QT_COMPONENTS DBus)
    set(QSPANISHTV_HAS_DBUS ON)
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS ${QSPANISHTV_QT_COMPONENTS})

qt_standard_project_setup(REQUIRES 6.10)

# La aplicación enlaza dinámicamente contra la Qt 6 compartida del sistema.
# Una Qt estática incrustaría el runtime en el ejecutable y rompería la carga
# en caliente de los plugins (.so), que deben usar la misma instancia de Qt.
if(DEFINED QT6_IS_SHARED_LIBS_BUILD AND NOT QT6_IS_SHARED_LIBS_BUILD)
    message(FATAL_ERROR
        "QSpanishTV requiere una compilación compartida de Qt 6. "
        "Instala los paquetes del sistema (qt6-base, qt6-multimedia, qt6-svg) "
        "en lugar de una Qt estática.")
endif()

set(APP_SOURCES
    src/main.cpp
    src/plugins/PluginManager.cpp
    src/plugins/PluginManager.h
    src/plugins/ChannelPluginInterface.h
    src/pip/PipController.cpp
    src/pip/PipController.h
    src/settings/SettingsStore.cpp
    src/settings/SettingsStore.h

    src/ui/Theme.cpp
    src/ui/Theme.h
    src/ui/LogoCache.cpp
    src/ui/LogoCache.h
    src/ui/IconWidget.cpp
    src/ui/IconWidget.h
    src/ui/IconButton.cpp
    src/ui/IconButton.h
    src/ui/PillButton.cpp
    src/ui/PillButton.h
    src/ui/FlowLayout.cpp
    src/ui/FlowLayout.h
    src/ui/ChannelBadge.cpp
    src/ui/ChannelBadge.h
    src/ui/ChannelCard.cpp
    src/ui/ChannelCard.h
    src/ui/SidebarChannelItem.cpp
    src/ui/SidebarChannelItem.h
    src/ui/ToggleSwitch.cpp
    src/ui/ToggleSwitch.h
    src/ui/VolumeSlider.cpp
    src/ui/VolumeSlider.h
    src/ui/Spinner.cpp
    src/ui/Spinner.h
    src/ui/VideoSurface.cpp
    src/ui/VideoSurface.h
    src/ui/SearchField.cpp
    src/ui/SearchField.h
    src/ui/Toast.cpp
    src/ui/Toast.h
    src/ui/TopBar.cpp
    src/ui/TopBar.h
    src/ui/Sidebar.cpp
    src/ui/Sidebar.h
    src/ui/DiscoverView.cpp
    src/ui/DiscoverView.h
    src/ui/PlayerView.cpp
    src/ui/PlayerView.h
    src/ui/PipWindow.cpp
    src/ui/PipWindow.h
    src/ui/SettingsDialog.cpp
    src/ui/SettingsDialog.h
    src/ui/TrayIcon.cpp
    src/ui/TrayIcon.h
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h

    resources.qrc
)

qt_add_executable(qspanishtv
    ${APP_SOURCES}
)

target_include_directories(qspanishtv PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(qspanishtv PRIVATE
    QSPANISHTV_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(qspanishtv PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::Svg
)

if(QSPANISHTV_HAS_DBUS)
    target_link_libraries(qspanishtv PRIVATE Qt6::DBus)
    target_compile_definitions(qspanishtv PRIVATE QSPANISHTV_HAS_DBUS=1)
endif()

# ---------------------------------------------------------------------------
# Plugins de canales
#
# Cada plugin es una biblioteca compartida independiente. Se puede compilar e
# instalar por separado: la aplicación no necesita ser recompilada.
# ---------------------------------------------------------------------------
add_subdirectory(plugins/atresplayer)
add_subdirectory(plugins/rtve)
add_subdirectory(plugins/autonomicas)

# Los plugins se cargan desde <bin>/plugins. Para desarrollo, el ejecutable y
# los plugins quedan juntos en el directorio de compilación.
set_target_properties(qspanishtv PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "QSpanishTV"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.qspanishtv.QSpanishTV"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
)

if(APPLE)
    # El .app se llama QSpanishTV.app; en Linux y Windows el ejecutable sigue
    # llamándose qspanishtv para que coincida con el archivo .desktop.
    set_target_properties(qspanishtv PROPERTIES OUTPUT_NAME "QSpanishTV")
endif()

include(GNUInstallDirs)

if(APPLE)
    # Dentro del .app los plugins deben quedar junto al ejecutable, que es
    # donde PluginManager los busca (applicationDirPath()/plugins).
    set(QSPANISHTV_PLUGIN_INSTALL_DIR "QSpanishTV.app/Contents/MacOS/plugins")
elseif(WIN32)
    set(QSPANISHTV_PLUGIN_INSTALL_DIR "${CMAKE_INSTALL_BINDIR}/plugins")
else()
    set(QSPANISHTV_PLUGIN_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/qspanishtv/plugins")
endif()

install(TARGETS qspanishtv
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

foreach(plugin_target
        qspanishtv_atresplayer
        qspanishtv_rtve
        qspanishtv_autonomicas)
    install(TARGETS ${plugin_target}
        RUNTIME DESTINATION ${QSPANISHTV_PLUGIN_INSTALL_DIR}
        LIBRARY DESTINATION ${QSPANISHTV_PLUGIN_INSTALL_DIR}
    )
endforeach()

if(UNIX AND NOT APPLE)
    install(FILES
        qspanishtv.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )

    install(FILES
        LICENSE
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/qspanishtv
    )

    install(FILES
        assets/icons/app.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME qspanishtv.svg
    )

    install(DIRECTORY
        assets/kwin/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/qspanishtv/kwin
    )
endif()
