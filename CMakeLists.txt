cmake_minimum_required(VERSION 3.19)
project(Slicraft LANGUAGES CXX)

# Svg is needed at runtime rather than in the sources: the stylesheet points
# QSS `image:` properties at .svg resources, which QImageReader can only decode
# once the qsvg image-format plugin is present. Linking the module is what makes
# the deploy scripts bundle that plugin.
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Concurrent Widgets Svg LinguistTools)

# The .rc below compiles the application icon into the executable so the
# Windows shell can draw it on the file. The project is otherwise C++ only, so
# the RC language has to be switched on explicitly, and only where it exists.
if(WIN32)
    enable_language(RC)
endif()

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
    include/theme.h
    src/theme.cpp
)

if(WIN32)
    target_sources(Slicraft PRIVATE assets/icons/Slicraft.rc)
endif()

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
        Qt::Concurrent
        Qt::Widgets
        Qt::Svg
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
