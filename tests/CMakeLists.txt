find_package(Qt6 REQUIRED COMPONENTS Test)

set(PPDF_TEST_DATA "${CMAKE_CURRENT_SOURCE_DIR}/data")

# Núcleo (sem interface)
function(ppdf_core_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE ppdfcore Qt6::Test)
    target_compile_definitions(${name} PRIVATE PPDF_TEST_DATA="${PPDF_TEST_DATA}")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_LOGGING_RULES=qt.pdf.*=false")
endfunction()

ppdf_core_test(tst_geometry)
ppdf_core_test(tst_text)
ppdf_core_test(tst_history)
ppdf_core_test(tst_render)

# Camada do aplicativo (documentos, pesquisa, vista de páginas, impressão), sem tela
set(APP_SOURCES
    ${PROJECT_SOURCE_DIR}/src/app/settings.cpp ${PROJECT_SOURCE_DIR}/src/app/settings.h
    ${PROJECT_SOURCE_DIR}/src/app/outlinemodel.cpp ${PROJECT_SOURCE_DIR}/src/app/outlinemodel.h
    ${PROJECT_SOURCE_DIR}/src/app/searchcontroller.cpp ${PROJECT_SOURCE_DIR}/src/app/searchcontroller.h
    ${PROJECT_SOURCE_DIR}/src/app/document.cpp ${PROJECT_SOURCE_DIR}/src/app/document.h
    ${PROJECT_SOURCE_DIR}/src/app/documentmanager.cpp ${PROJECT_SOURCE_DIR}/src/app/documentmanager.h
    ${PROJECT_SOURCE_DIR}/src/app/application.cpp ${PROJECT_SOURCE_DIR}/src/app/application.h
    ${PROJECT_SOURCE_DIR}/src/ui/pageview.cpp ${PROJECT_SOURCE_DIR}/src/ui/pageview.h
)
function(ppdf_app_test name)
    add_executable(${name} ${name}.cpp ${APP_SOURCES})
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/src/app)
    target_link_libraries(${name} PRIVATE ppdfcore Qt6::Test Qt6::Widgets Qt6::PrintSupport Qt6::Qml Qt6::Quick)
    target_compile_definitions(${name} PRIVATE PPDF_TEST_DATA="${PPDF_TEST_DATA}")
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_LOGGING_RULES=qt.pdf.*=false")
endfunction()

ppdf_app_test(tst_document)
ppdf_app_test(tst_search)
ppdf_app_test(tst_pageview)
ppdf_app_test(tst_print)

# Linha de comando (--help, --version, erros) do executável de verdade
add_test(NAME tst_cli COMMAND ${CMAKE_COMMAND}
         -DPPDF=$<TARGET_FILE:ppdf> -DVERSION=${PROJECT_VERSION} -DDESKTOP=${PROJECT_SOURCE_DIR}/data/ppdf.desktop
         -P ${CMAKE_CURRENT_SOURCE_DIR}/tst_cli.cmake)
