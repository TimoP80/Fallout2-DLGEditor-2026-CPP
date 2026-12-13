cmake_minimum_required(VERSION 3.21)
project(fallout2-dialogue-editor VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt needs moc for the Q_OBJECT classes
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")

# Find Qt 6 - REQUIRED components for the application
find_package(Qt6 COMPONENTS Widgets Gui Core Xml Network Test REQUIRED)

# Create executable
add_executable(${PROJECT_NAME}
    app/main.cpp
    app/main_window.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
    editors/text_editor.cpp
    preview/preview_window.cpp
    graph/scene/dialogue_scene.cpp
    graph/view/dialogue_view.cpp
    fallout2/fallout2_compat.cpp
    fallout2/fmf_import.cpp
    scripts/script_integrator.cpp
    validation/validator.cpp
    storage/project_storage.cpp
    tests/test_dialogue_model.cpp
    resources/app.qrc
)

# Windows icon for the exe (Explorer, task bar)
if(WIN32)
    target_sources(${PROJECT_NAME} PRIVATE app/app.rc)
endif()

# Source tree root on the include path (sources use paths like "core/model/node.h")
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Target link libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Widgets
    Qt6::Gui
    Qt6::Core
    Qt6::Xml
    Qt6::Network
    Qt6::Test
)

# Set output name
set_target_properties(${PROJECT_NAME} PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/app/Info.plist"
    WIN32_EXECUTABLE ON
)

# Install target: the exe goes to bin, where the Qt deploy script puts the DLLs
install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)

# Copy the Qt runtime (DLLs and plugins) next to the exe at install time
qt_generate_deploy_app_script(
    TARGET ${PROJECT_NAME}
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
    NO_TRANSLATIONS
)
install(SCRIPT ${deploy_script})

# CPack: a Windows installer (NSIS), or a ZIP archive on other systems
set(CPACK_PACKAGE_NAME "Fallout 2 Dialogue Editor")
set(CPACK_PACKAGE_VENDOR "Codebuff ModTools")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Editor for Fallout 2 dialogue trees")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_EXECUTABLES "fallout2-dialogue-editor" "Fallout 2 Dialogue Editor")

if(WIN32)
    set(CPACK_GENERATOR "NSIS")
    set(CPACK_PACKAGE_FILE_NAME "Fallout2DialogueEditor-${PROJECT_VERSION}-win64")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "Fallout 2 Dialogue Editor")
    set(CPACK_NSIS_DISPLAY_NAME "Fallout 2 Dialogue Editor")
    set(CPACK_NSIS_PACKAGE_NAME "Fallout 2 Dialogue Editor")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_MODIFY_PATH OFF)
    set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app.ico")
    set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app.ico")
    set(CPACK_PACKAGE_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app.ico")
else()
    set(CPACK_GENERATOR "ZIP")
endif()

include(CPack)