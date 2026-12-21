cmake_minimum_required(VERSION 3.19)
project(ArmControlPanel LANGUAGES CXX)

if(WIN32)
    enable_language(RC)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Multimedia)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/ui)

qt_add_executable(ArmControlPanel
    WIN32 MACOSX_BUNDLE
    ui/mainWidget.ui

    include/clickSoundFilter.h src/clickSoundFilter.cpp
    include/MCLabel.h src/MCLabel.cpp
    include/MCLineEdit.h src/MCLineEdit.cpp
    include/MCPushButton.h src/MCPushButton.cpp
    include/MCSlider.h src/MCSlider.cpp
    include/netStatusIcon.h src/netStatusIcon.cpp

    src/main.cpp
    include/mainWidget.h src/mainWidget.cpp
    res.qrc
)

if(WIN32)
    target_sources(ArmControlPanel PRIVATE res/app.rc)
endif()

target_include_directories(ArmControlPanel
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(ArmControlPanel
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Multimedia
)

install(TARGETS ArmControlPanel
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET ArmControlPanel
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
