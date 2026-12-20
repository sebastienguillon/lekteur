cmake_minimum_required(VERSION 3.21)

set(LEKTEUR_VERSION_NUMERIC "2026.12.0")
set(LEKTEUR_VERSION_PRERELEASE "alpha") # Leave empty for stable releases (e.g. "alpha", "alpha.1", "beta.1")

project(Lekteur VERSION ${LEKTEUR_VERSION_NUMERIC} LANGUAGES CXX)

if(LEKTEUR_VERSION_PRERELEASE)
    set(LEKTEUR_VERSION_FULL "${PROJECT_VERSION}-${LEKTEUR_VERSION_PRERELEASE}")
else()
    set(LEKTEUR_VERSION_FULL "${PROJECT_VERSION}")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Quick
    QuickControls2
    OpenGL
)
if(UNIX AND NOT APPLE)
    find_package(Qt6 QUIET COMPONENTS DBus)
endif()

qt_standard_project_setup(REQUIRES 6.5)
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

qt_add_executable(lekteur
    src/main.cpp
)

set(LEKTEUR_QML_FILES
    qml/Main.qml
    qml/ControlBar.qml
    qml/OsdOverlay.qml
    qml/PlaylistPanel.qml
    qml/AudioView.qml
    qml/TrackMenu.qml
)
foreach(qml_file IN LISTS LEKTEUR_QML_FILES)
    get_filename_component(qml_name "${qml_file}" NAME)
    set_source_files_properties("${qml_file}" PROPERTIES QT_RESOURCE_ALIAS "${qml_name}")
endforeach()

qt_add_qml_module(lekteur
    URI Lekteur
    VERSION 1.0
    SOURCES
        src/AppSettings.h
        src/AppSettings.cpp
        src/MediaScanner.h
        src/MediaScanner.cpp
        src/PlayerEngine.h
        src/PlayerEngine.cpp
        src/PlaylistModel.h
        src/PlaylistModel.cpp
        src/SleepInhibitor.h
        src/SleepInhibitor.cpp
        src/VideoSurface.h
        src/VideoSurface.cpp
    QML_FILES
        ${LEKTEUR_QML_FILES}
)

target_compile_definitions(lekteur PRIVATE
    LEKTEUR_VERSION_STRING="${LEKTEUR_VERSION_FULL}"
)

target_include_directories(lekteur PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(lekteur PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::OpenGL
    ${MPV_TARGET}
)

if(APPLE)
    target_link_libraries(lekteur PRIVATE "-framework IOKit")
elseif(UNIX AND TARGET Qt6::DBus)
    target_link_libraries(lekteur PRIVATE Qt6::DBus)
    target_compile_definitions(lekteur PRIVATE LEKTEUR_HAS_DBUS=1)
endif()

if(APPLE)
    set_target_properties(lekteur PROPERTIES
        MACOSX_BUNDLE TRUE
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
