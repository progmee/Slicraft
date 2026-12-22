cmake_minimum_required(VERSION 3.19)
project(Slicraft LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets LinguistTools)

qt_standard_project_setup()

qt_add_resources(APP_RESOURCES assets/assets.qrc)

qt_add_executable(Slicraft
    WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/window.cpp
    include/window.h
    src/window.ui
    include/image.h
    src/image.cpp
    ${APP_RESOURCES}
    include/slic.h
    src/slic.cpp
)

qt_add_translations(Slicraft
    TS_FILES
        assets/i18n/Slicraft_en_US.ts
        assets/i18n/Slicraft_fr_FR.ts
    RESOURCE_PREFIX "/assets/i18n"
)

target_include_directories(Slicraft
    PRIVATE
        include
)

target_link_libraries(Slicraft
    PRIVATE
        Qt::Core
        Qt::Widgets
)

include(GNUInstallDirs)

install(TARGETS Slicraft
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET Slicraft
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
