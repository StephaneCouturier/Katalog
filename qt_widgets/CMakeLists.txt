project(Katalog VERSION 2.13 LANGUAGES CXX)

set(KATALOG_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(KATALOG_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(KATALOG_VERSION_STRING "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")

# Generate build timestamp
string(TIMESTAMP KATALOG_BUILD_DATE "%Y-%m-%d %H:%M:%S" UTC)
string(TIMESTAMP KATALOG_BUILD_YEAR "%Y" UTC)

# Configure version header
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/version.h"
    @ONLY
)

# ALL mainwindow implementation files
set(MAINWINDOW_IMPL_SOURCES
    mainwindow_setup.cpp
    mainwindow_tab_backup.cpp
    mainwindow_tab_create.cpp
    mainwindow_tab_device_pr.cpp
    mainwindow_tab_device_ui.cpp
    mainwindow_tab_explore.cpp
    mainwindow_tab_filters.cpp
    mainwindow_tab_search_pr.cpp
    mainwindow_tab_search_ui.cpp
    mainwindow_tab_settings.cpp
    mainwindow_tab_settings_exp.cpp
    mainwindow_tab_statistics.cpp
    mainwindow_tab_tags.cpp
)

set(MAIN_SOURCES
    devicemappingview.cpp
    devicetreeview.cpp
    directorytreeitem.cpp
    directorytreemodel.cpp
    exploretreeitem.cpp
    exploretreemodel.cpp
    exploretreeview.cpp
    filesview.cpp
    main.cpp
    mainwindow.cpp
    mainwindow_ui_wrapper_device.cpp
    mainwindow_ui_wrapper_storage.cpp
    mainwindow_ui_wrapper_catalog.cpp
    widgets/treecombobox.cpp
    ${MAINWINDOW_IMPL_SOURCES}
)

set(MAIN_HEADERS
    devicemappingview.h
    devicetreeview.h
    directorytreeitem.h
    directorytreemodel.h
    exploretreeitem.h
    exploretreemodel.h
    exploretreeview.h
    filesview.h
    mainwindow.h
    mainwindow_ui_wrapper_device.h
    mainwindow_ui_wrapper_storage.h
    mainwindow_ui_wrapper_catalog.h
    widgets/treecombobox.h
    version.h.in
)

set(UI_FILES
    mainwindow.ui
)

set(QRC_FILES
    icons.qrc
    images.qrc
    styles.qrc
    translations.qrc
)

# Add custom target for refreshing timestamps
add_custom_target(refresh_timestamps
    COMMAND ${CMAKE_COMMAND} -E remove -f CMakeCache.txt
    COMMAND ${CMAKE_COMMAND} -E remove -f qt_widgets/version.h
    COMMENT "Clearing cache to refresh build timestamps"
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# Create the main executable
qt6_add_executable(Katalog
    ${MAIN_SOURCES}
    ${MAIN_HEADERS}
    ${UI_FILES}
    ${QRC_FILES}
)

target_link_libraries(Katalog PRIVATE
    katalog-core
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
    Qt6::Sql
    Qt6::Charts
    Qt6::Network
    KF6::CoreAddons
    #KF6::I18n
    KF6::XmlGui
    KF6::ConfigCore
    #KF6::IconThemes
    KF6::FileMetaData
)

target_include_directories(Katalog PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
    ${KF6XmlGui_INCLUDE_DIRS}
    ${KF6Config_INCLUDE_DIRS}
)

# To avoid threat detection of a separate freetype dll on Windows
if(WIN32)
    target_compile_definitions(Katalog PRIVATE
        QT_NO_FREETYPE
        -DNOMINMAX
        -DWIN32_LEAN_AND_MEAN
    )
endif()

# Platform-specific settings
if(WIN32)
    enable_language(RC)

    set_target_properties(Katalog PROPERTIES
        WIN32_EXECUTABLE TRUE
    )

    set_target_properties(Katalog PROPERTIES
        ADDITIONAL_CLEAN_FILES "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/Katalog.dir"
    )

    set(CMAKE_DEPENDS_CHECK_CXX 1)

    target_compile_definitions(Katalog PRIVATE
        -DNOMINMAX
        -DWIN32_LEAN_AND_MEAN
    )

    if(EXISTS "${CMAKE_SOURCE_DIR}/assets/Katalog_logo_64.ico")
        set(RC_CONTENT "IDI_ICON1 ICON \"${CMAKE_SOURCE_DIR}/assets/Katalog_logo_64.ico\"")
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/katalog.rc" ${RC_CONTENT})
        target_sources(Katalog PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/katalog.rc")
    endif()
endif()

if(APPLE)
    # The bundle icon must be an .icns and must also be copied into
    # Contents/Resources: naming it alone leaves Finder with no icon at all.
    # See SpecApplicationIcon.md, ICO-F5 and ICO-C10.
    if(EXISTS "${CMAKE_SOURCE_DIR}/assets/Katalog.icns")
        target_sources(Katalog PRIVATE "${CMAKE_SOURCE_DIR}/assets/Katalog.icns")
        set_source_files_properties("${CMAKE_SOURCE_DIR}/assets/Katalog.icns"
            PROPERTIES MACOSX_PACKAGE_LOCATION "Resources"
        )
        set_target_properties(Katalog PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_ICON_FILE "Katalog.icns"
        )
    endif()
endif()

# Installation
install(TARGETS Katalog
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)

install(FILES ${CMAKE_SOURCE_DIR}/LICENSE.md
    DESTINATION share/licenses/io.github.stephanecouturier.Katalog
    RENAME LICENSE)

install(FILES ${CMAKE_SOURCE_DIR}/packaging/linux/Katalog.desktop
    DESTINATION share/applications
    RENAME io.github.stephanecouturier.Katalog.desktop)

install(FILES ${CMAKE_SOURCE_DIR}/packaging/linux/io.github.stephanecouturier.katalog.appdata.xml
    DESTINATION share/metainfo
    RENAME io.github.stephanecouturier.Katalog.metainfo.xml)

# Application icon, installed at every size a desktop asks for so launchers and
# the window manager find an exact match instead of rescaling the 256 master.
# The size list is fixed by SpecApplicationIcon.md (ICO-F4); the files are
# pre-generated PNGs, never a build-time conversion (ICO-C5).
foreach(katalog_icon_size 16 22 24 32 48 64 128)
    install(FILES ${CMAKE_SOURCE_DIR}/assets/icons/katalog_${katalog_icon_size}.png
        DESTINATION share/icons/hicolor/${katalog_icon_size}x${katalog_icon_size}/apps
        RENAME io.github.stephanecouturier.Katalog.png)
endforeach()

# The 256 entry is the master itself, which is also the Linux window icon
# (ICO-F1) — kept as one file so a copy cannot drift from it.
install(FILES ${CMAKE_SOURCE_DIR}/assets/Katalog_logo_256.png
    DESTINATION share/icons/hicolor/256x256/apps
    RENAME io.github.stephanecouturier.Katalog.png)

# Debug information
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(STATUS "Building Katalog in Debug mode")
    target_compile_definitions(Katalog PRIVATE DEBUG_BUILD)

    if(WIN32)
        add_custom_command(TARGET Katalog PRE_BUILD
            COMMAND ${CMAKE_COMMAND} -E echo "Checking dependencies..."
            COMMENT "Force dependency check on Windows"
        )
    endif()
endif()

message(STATUS "Katalog (qt_widgets) Configuration Summary:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  Qt6 Version: ${Qt6_VERSION}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
