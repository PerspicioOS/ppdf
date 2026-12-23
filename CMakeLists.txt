cmake_minimum_required(VERSION 3.21)
project(PPDF VERSION 0.1.1 LANGUAGES CXX
        DESCRIPTION "Native, lightweight and minimalist PDF viewer for Perspicio OS")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(PPDF_BUILD_TESTS "Compilar os testes automáticos" ON)

# Qt PDF (módulo oficial do Qt, LGPLv3/GPL; usa o PDFium, BSD) lê e renderiza os documentos.
# Widgets e PrintSupport só para o diálogo de impressão do sistema; a interface é toda QML.
find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Widgets PrintSupport Pdf Qml Quick QuickControls2)
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.7)
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

# ---------- Núcleo (sem interface) ----------
add_library(ppdfcore STATIC
    src/core/pagegeometry.h src/core/pagegeometry.cpp
    src/core/documentlayout.h src/core/documentlayout.cpp
    src/core/dochandle.h
    src/core/renderservice.h src/core/renderservice.cpp
    src/core/textsearch.h src/core/textsearch.cpp
    src/core/textgeometry.h src/core/textgeometry.cpp
    src/core/textservice.h src/core/textservice.cpp
    src/core/history.h src/core/history.cpp
    src/core/printrenderer.h src/core/printrenderer.cpp
)
target_include_directories(ppdfcore PUBLIC src)
target_link_libraries(ppdfcore PUBLIC Qt6::Core Qt6::Gui Qt6::Pdf)
target_compile_definitions(ppdfcore PUBLIC PPDF_VERSION="${PROJECT_VERSION}"
                                           QT_NO_CAST_FROM_ASCII QT_NO_URL_CAST_FROM_STRING)

# ---------- Aplicativo ----------
qt_add_executable(ppdf src/main.cpp)

qt_add_qml_module(ppdf
    URI PPDF
    VERSION 1.0
    DEPENDENCIES QtQuick
    SOURCES
        src/app/settings.h src/app/settings.cpp
        src/app/outlinemodel.h src/app/outlinemodel.cpp
        src/app/searchcontroller.h src/app/searchcontroller.cpp
        src/app/document.h src/app/document.cpp
        src/app/documentmanager.h src/app/documentmanager.cpp
        src/app/application.h src/app/application.cpp
        src/app/singleinstance.h src/app/singleinstance.cpp
        src/ui/pageview.h src/ui/pageview.cpp
        src/ui/thumbnailitem.h src/ui/thumbnailitem.cpp
        src/ui/iconprovider.h src/ui/iconprovider.cpp
    QML_FILES
        qml/Main.qml
        qml/TabStrip.qml
        qml/DocumentPane.qml
        qml/NavigationSidebar.qml
        qml/SearchBar.qml
        qml/PasswordPrompt.qml
        qml/ScrollTrack.qml
        qml/ZoomLabel.qml
        qml/PageField.qml
)

qt_add_resources(ppdf icons
    PREFIX "/ppdf/icons"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons"
    FILES assets/icons/ppdf.svg
)

target_include_directories(ppdf PRIVATE src src/app src/core src/ui)
target_link_libraries(ppdf PRIVATE
    ppdfcore Qt6::Core Qt6::Gui Qt6::Widgets Qt6::PrintSupport Qt6::Pdf Qt6::Qml Qt6::Quick Qt6::QuickControls2)

# A aparência (tema, janela Liquid Glass com desfoque do KWin, barra de título, botões, menus,
# diálogos, avisos, barra lateral) vem do módulo QML Perspicio.UI (pacote
# qml6-module-perspicio-ui), instalado no sistema. O PPDF não leva cópia da biblioteca.

# ---------- Instalação ----------
install(TARGETS ppdf RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/ppdf.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/org.perspicioos.ppdf.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES docs/ppdf.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES assets/icons/ppdf.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
foreach(size 16 22 24 32 48 64 128 256)
    if(EXISTS ${CMAKE_SOURCE_DIR}/assets/icons/ppdf-${size}.png)
        install(FILES assets/icons/ppdf-${size}.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
                RENAME ppdf.png)
    endif()
endforeach()

# ---------- Testes ----------
if(PPDF_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
