cmake_minimum_required(VERSION 3.20)

project(gxde-autotrash
    VERSION 2.0.0
    DESCRIPTION "Configure automatic cleanup of the GXDE trash"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

include(GNUInstallDirs)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets DBus LinguistTools)
find_package(PkgConfig REQUIRED)
pkg_check_modules(DTK2WIDGET REQUIRED IMPORTED_TARGET dtk2widget)

qt_add_executable(gxde-autotrash
    src/main.cpp
    src/autotrashcore.cpp
    src/autotrashcore.h
    src/autotrashwindow.cpp
    src/autotrashwindow.h
    data/resources.qrc
)

target_compile_definitions(gxde-autotrash PRIVATE
    GXDE_AUTOTRASH_VERSION="${PROJECT_VERSION}"
    QT_DEPRECATED_WARNINGS
)

target_link_libraries(gxde-autotrash PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
    PkgConfig::DTK2WIDGET
)

# Build the translation catalogs and install them next to the application data.
set(GXDE_AUTOTRASH_TS_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/translations/gxde-autotrash_zh_CN.ts
)

qt_add_lrelease(gxde-autotrash
    TS_FILES ${GXDE_AUTOTRASH_TS_FILES}
    QM_FILES_OUTPUT_VARIABLE GXDE_AUTOTRASH_QM_FILES
)
add_dependencies(gxde-autotrash gxde-autotrash_lrelease)

install(TARGETS gxde-autotrash
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${GXDE_AUTOTRASH_QM_FILES}
    DESTINATION ${CMAKE_INSTALL_DATADIR}/gxde-autotrash/translations
)

# Entry shown in the GXDE system assistant.
install(FILES data/gxde-autotrash.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/GXDE/gxde-system-assistant/tool-extensions
)

# Keep the icon in the historical path and register it in the icon theme.
install(FILES data/icons/gxde-autotrash.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons
)
install(FILES data/icons/gxde-autotrash.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
)

install(FILES data/gxde-autotrash.1
    DESTINATION ${CMAKE_INSTALL_MANDIR}/man1
)

# Convenience target for maintainers: refresh the .ts catalogs from src/.
if(TARGET Qt6::lupdate)
    get_target_property(GXDE_AUTOTRASH_LUPDATE Qt6::lupdate IMPORTED_LOCATION)
    if(GXDE_AUTOTRASH_LUPDATE)
        add_custom_target(update_translations
            COMMAND "${GXDE_AUTOTRASH_LUPDATE}" -no-obsolete -locations relative
                    "${CMAKE_CURRENT_SOURCE_DIR}/src"
                    -ts ${GXDE_AUTOTRASH_TS_FILES}
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            COMMENT "Updating translation catalogs (lupdate)"
            VERBATIM
        )
    endif()
endif()
