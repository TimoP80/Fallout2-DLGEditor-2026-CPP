cmake_minimum_required(VERSION 3.21)
project(vaultscript VERSION 1.1.0 LANGUAGES CXX)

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
    plugin/plugin_manager.cpp
    plugin/plugin_dialog.cpp
    plugin/qt_dialogue_document.cpp
    plugin/document_transaction.cpp
    plugin/legacy_transformer.cpp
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

# Example plugins: built with the app and installed into dialogue-plugins
add_subdirectory(examples/plugins/tidy_text)
add_subdirectory(examples/plugins/beautifier)
add_subdirectory(examples/plugins/statistics)
add_subdirectory(examples/plugins/dialogue_validator)
add_subdirectory(examples/plugins/batch_text)
add_subdirectory(examples/plugins/json_io)

# One folder with every example plugin, for the headless test
set(F2_PLUGIN_TEST_DIR "${CMAKE_BINARY_DIR}/plugins-test")
add_custom_target(copy-example-plugins ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${F2_PLUGIN_TEST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:tidy_text>
        $<TARGET_FILE:beautifier>
        $<TARGET_FILE:statistics>
        $<TARGET_FILE:dialogue_validator>
        $<TARGET_FILE:batch_text>
        $<TARGET_FILE:json_io>
        "${F2_PLUGIN_TEST_DIR}"
    DEPENDS tidy_text beautifier statistics dialogue_validator batch_text json_io
    COMMENT "Copying the example plugins for the tests"
)

# Plugin creation tool: writes a ready-to-build plugin project
add_executable(vaultscript-plugin-wizard WIN32
    plugin_wizard/main.cpp
    plugin_wizard/wizard_window.cpp
    plugin_wizard/plugin_project_writer.cpp
    plugin_wizard/wizard.qrc
    resources/app.qrc
)

target_include_directories(vaultscript-plugin-wizard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(vaultscript-plugin-wizard PRIVATE Qt6::Widgets Qt6::Gui Qt6::Core)

if(WIN32)
    target_sources(vaultscript-plugin-wizard PRIVATE app/app.rc)
endif()

install(TARGETS vaultscript-plugin-wizard RUNTIME DESTINATION bin)

# VaultScript Generator: writes a .f2dialogue project from a short brief
add_executable(vaultscript-generator WIN32
    generator/main.cpp
    generator/generator_wizard.cpp
    generator/dialogue_generator.cpp
    generator/dialogue_spec.cpp
    generator/ai_client.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
    storage/project_storage.cpp
    resources/app.qrc
)

target_include_directories(vaultscript-generator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(vaultscript-generator PRIVATE
    Qt6::Widgets
    Qt6::Gui
    Qt6::Core
    Qt6::Network
)

if(WIN32)
    target_sources(vaultscript-generator PRIVATE app/app.rc)
endif()

install(TARGETS vaultscript-generator RUNTIME DESTINATION bin)

# Headless plugin check: build it on demand with
#   cmake --build build --target test-plugin-manager
add_executable(test-plugin-manager EXCLUDE_FROM_ALL
    tests/test_plugin_manager.cpp
    plugin/plugin_manager.cpp
    plugin/qt_dialogue_document.cpp
    plugin/document_transaction.cpp
    plugin/legacy_transformer.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
)
target_include_directories(test-plugin-manager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test-plugin-manager PRIVATE
    PLUGIN_TEST_DIR="${F2_PLUGIN_TEST_DIR}")
target_link_libraries(test-plugin-manager PRIVATE Qt6::Core)
add_dependencies(test-plugin-manager copy-example-plugins)

# GUI check for the generator and the project round-trip: build it with
#   cmake --build build --target test-gui-generator
add_executable(test-gui-generator EXCLUDE_FROM_ALL
    tests/test_gui_generator.cpp
    app/main_window.cpp
    generator/generator_wizard.cpp
    generator/dialogue_generator.cpp
    generator/dialogue_spec.cpp
    generator/ai_client.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
    editors/text_editor.cpp
    preview/preview_window.cpp
    graph/scene/dialogue_scene.cpp
    graph/view/dialogue_view.cpp
    fallout2/fallout2_compat.cpp
    fallout2/fmf_import.cpp
    plugin/plugin_manager.cpp
    plugin/plugin_dialog.cpp
    plugin/qt_dialogue_document.cpp
    plugin/document_transaction.cpp
    plugin/legacy_transformer.cpp
    scripts/script_integrator.cpp
    validation/validator.cpp
    storage/project_storage.cpp
    resources/app.qrc
)
target_include_directories(test-gui-generator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test-gui-generator PRIVATE
    Qt6::Widgets
    Qt6::Gui
    Qt6::Core
    Qt6::Xml
    Qt6::Network
    Qt6::Test
)

# Headless check for the dialogue generator: build it on demand with
#   cmake --build build --target test-dialogue-generator
add_executable(test-dialogue-generator EXCLUDE_FROM_ALL
    tests/test_dialogue_generator.cpp
    generator/dialogue_spec.cpp
    generator/dialogue_generator.cpp
    generator/ai_client.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
)
target_include_directories(test-dialogue-generator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test-dialogue-generator PRIVATE Qt6::Core Qt6::Network)

# Headless check for the Fallout 2 .ssl export: build it on demand with
#   cmake --build build --target test-ssl-export
add_executable(test-ssl-export EXCLUDE_FROM_ALL
    tests/test_ssl_export.cpp
    fallout2/fallout2_compat.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
    storage/project_storage.cpp
    resources/app.qrc
)
target_include_directories(test-ssl-export PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test-ssl-export PRIVATE Qt6::Core Qt6::Widgets)

# Regression check for the .ssl export against the Pascal FMF Dialogue Tool output:
#   cmake --build build --target test-ssl-regression
add_executable(test-ssl-regression EXCLUDE_FROM_ALL
    tests/test_ssl_regression.cpp
    fallout2/fallout2_compat.cpp
    fallout2/fmf_import.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
    storage/project_storage.cpp
    resources/app.qrc
)
target_include_directories(test-ssl-regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test-ssl-regression PRIVATE
    TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/pascal_ssl")
target_link_libraries(test-ssl-regression PRIVATE Qt6::Core Qt6::Widgets)

# Headless check for the plugin API version 2 and the example plugins:
#   cmake --build build --target test-plugin-api
add_executable(test-plugin-api EXCLUDE_FROM_ALL
    tests/test_plugin_api.cpp
    plugin/plugin_manager.cpp
    plugin/qt_dialogue_document.cpp
    plugin/document_transaction.cpp
    plugin/legacy_transformer.cpp
    core/model/dialogue_model.cpp
    core/model/node.cpp
)
target_include_directories(test-plugin-api PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test-plugin-api PRIVATE
    PLUGIN_TEST_DIR="${F2_PLUGIN_TEST_DIR}")
target_link_libraries(test-plugin-api PRIVATE Qt6::Core)
add_dependencies(test-plugin-api copy-example-plugins)

# Headless check for the plugin creation tool
add_executable(test-plugin-wizard EXCLUDE_FROM_ALL
    tests/test_plugin_wizard.cpp
    plugin_wizard/plugin_project_writer.cpp
    plugin_wizard/wizard.qrc
)
target_include_directories(test-plugin-wizard PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(test-plugin-wizard PRIVATE Qt6::Core)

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
set(CPACK_PACKAGE_NAME "VaultScript")
set(CPACK_PACKAGE_VENDOR "Codebuff ModTools")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Dialogue editor for Fallout 2 with SSL export and plugins")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_EXECUTABLES
    "vaultscript" "VaultScript"
    "vaultscript-plugin-wizard" "VaultScript Plugin Wizard"
    "vaultscript-generator" "VaultScript Generator")

if(WIN32)
    set(CPACK_GENERATOR "NSIS")
    set(CPACK_PACKAGE_FILE_NAME "VaultScript-${PROJECT_VERSION}-win64")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "VaultScript")
    set(CPACK_NSIS_DISPLAY_NAME "VaultScript")
    set(CPACK_NSIS_PACKAGE_NAME "VaultScript")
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