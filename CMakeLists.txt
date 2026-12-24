cmake_minimum_required(VERSION 3.21)

set(LEKTEUR_VERSION_NUMERIC "2026.12.0")
set(LEKTEUR_VERSION_PRERELEASE "alpha") # Leave empty for stable releases (e.g. "alpha", "alpha.1", "beta.1")

project(Lekteur VERSION ${LEKTEUR_VERSION_NUMERIC} LANGUAGES CXX)

if(APPLE)
    enable_language(OBJCXX)
endif()

if(LEKTEUR_VERSION_PRERELEASE)
    set(LEKTEUR_VERSION_FULL "${PROJECT_VERSION}-${LEKTEUR_VERSION_PRERELEASE}")
else()
    set(LEKTEUR_VERSION_FULL "${PROJECT_VERSION}")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(LEKTEUR_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer (Clang/GCC)" OFF)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Network
    Quick
    QuickControls2
    OpenGL
)
if(UNIX AND NOT APPLE)
    find_package(Qt6 QUIET COMPONENTS DBus)
endif()
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
endif()

if(Qt6_VERSION VERSION_GREATER_EQUAL 6.5.0)
    qt_standard_project_setup(REQUIRES 6.5)
else()
    qt_standard_project_setup()
endif()
if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

# Locate libmpv via pkg-config first (Linux/macOS), falling back to find_path/find_library
# if pkg-config is unavailable or fails on keg-only Requires.private entries (e.g. Homebrew libarchive).
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(MPV QUIET IMPORTED_TARGET mpv)
endif()

if(TARGET PkgConfig::MPV AND MPV_LINK_LIBRARIES)
    set(MPV_TARGET PkgConfig::MPV)
else()
    find_path(MPV_INCLUDE_DIR
        NAMES mpv/client.h
        HINTS /opt/homebrew/include /usr/local/include
    )
    find_library(MPV_LIBRARY
        NAMES mpv libmpv
        HINTS /opt/homebrew/lib /usr/local/lib
    )
    if(NOT MPV_INCLUDE_DIR OR NOT MPV_LIBRARY)
        message(FATAL_ERROR "libmpv not found. Install mpv/libmpv development headers and libraries.")
    endif()
    add_library(MPV::mpv UNKNOWN IMPORTED)
    set_target_properties(MPV::mpv PROPERTIES
        IMPORTED_LOCATION "${MPV_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${MPV_INCLUDE_DIR}"
    )
    set(MPV_TARGET MPV::mpv)
endif()

set(LEKTEUR_CORE_SOURCES
    src/AppSettings.h
    src/AppSettings.cpp
    src/MediaScanner.h
    src/MediaScanner.cpp
    src/MediaSession.h
    src/MediaSession.cpp
    src/PlayerEngine.h
    src/PlayerEngine.cpp
    src/PlaylistModel.h
    src/PlaylistModel.cpp
    src/SingleInstance.h
    src/SingleInstance.cpp
    src/SleepInhibitor.h
    src/SleepInhibitor.cpp
    src/VideoSurface.h
    src/VideoSurface.cpp
    src/WindowController.h
    src/WindowController.cpp
)
if(APPLE)
    list(APPEND LEKTEUR_CORE_SOURCES src/MediaSessionMac.mm)
    set_source_files_properties(src/MediaSessionMac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()

set(LEKTEUR_QML_FILES
    qml/Main.qml
    qml/ControlBar.qml
    qml/PlayerIcon.qml
    qml/OsdOverlay.qml
    qml/PlaylistPanel.qml
    qml/AudioView.qml
    qml/TrackMenu.qml
    qml/NativeMenuBar.qml
    qml/OpenUrlDialog.qml
    qml/PreferencesDialog.qml
    qml/ShortcutsOverlay.qml
    qml/VideoContextMenu.qml
)
foreach(qml_file IN LISTS LEKTEUR_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

qt_add_library(lekteur_core STATIC)

qt_add_qml_module(lekteur_core
    URI Lekteur
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Lekteur"
    SOURCES
        ${LEKTEUR_CORE_SOURCES}
    QML_FILES
        ${LEKTEUR_QML_FILES}
)

target_compile_definitions(lekteur_core PUBLIC
    LEKTEUR_VERSION_STRING="${LEKTEUR_VERSION_FULL}"
)

target_include_directories(lekteur_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(lekteur_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::OpenGL
    ${MPV_TARGET}
)

if(APPLE)
    target_link_libraries(lekteur_core PUBLIC
        "-framework Foundation"
        "-framework IOKit"
        "-framework MediaPlayer"
    )
elseif(UNIX AND TARGET Qt6::DBus)
    target_link_libraries(lekteur_core PUBLIC Qt6::DBus)
    target_compile_definitions(lekteur_core PUBLIC LEKTEUR_HAS_DBUS=1)
elseif(WIN32)
    target_link_libraries(lekteur_core PUBLIC user32 ole32)
endif()

if(LEKTEUR_ENABLE_SANITIZERS AND (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU"))
    target_compile_options(lekteur_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(lekteur_core PUBLIC -fsanitize=address,undefined)
endif()

set(LEKTEUR_APP_SOURCES src/main.cpp)
if(APPLE)
    set(LEKTEUR_MAC_ICON "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/lekteur.icns")
    set_source_files_properties("${LEKTEUR_MAC_ICON}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
    list(APPEND LEKTEUR_APP_SOURCES "${LEKTEUR_MAC_ICON}")
elseif(WIN32)
    set(LEKTEUR_WIN_ICON "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/lekteur.ico")
    set(LEKTEUR_WIN_RC "${CMAKE_CURRENT_BINARY_DIR}/lekteur.rc")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/lekteur.rc.in"
        "${LEKTEUR_WIN_RC}"
        @ONLY
    )
    list(APPEND LEKTEUR_APP_SOURCES "${LEKTEUR_WIN_RC}")
endif()

qt_add_executable(lekteur
    ${LEKTEUR_APP_SOURCES}
)

target_link_libraries(lekteur PRIVATE
    lekteur_core
    lekteur_coreplugin
)

if(APPLE)
    set_target_properties(lekteur PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "Lekteur"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.sebastienguillon.lekteur"
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    )
elseif(WIN32)
    set_target_properties(lekteur PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()

include(GNUInstallDirs)
install(TARGETS lekteur
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/lekteur.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES packaging/assets/lekteur.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
    )
endif()

if(BUILD_TESTING)
    qt_add_executable(test_lekteur
        tests/test_lekteur.cpp
    )
    target_link_libraries(test_lekteur PRIVATE
        lekteur_core
        lekteur_coreplugin
        Qt6::Test
    )
    add_test(NAME lekteur_core_tests COMMAND test_lekteur)
endif()
