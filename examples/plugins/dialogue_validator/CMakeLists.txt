# Example plugin: built with the editor, installed next to it.
add_library(dialogue_validator MODULE dialogue_validator.cpp)

target_include_directories(dialogue_validator PRIVATE "${CMAKE_SOURCE_DIR}/plugin")
set_target_properties(dialogue_validator PROPERTIES
    PREFIX ""
    OUTPUT_NAME "dialogue_validator"
)

install(TARGETS dialogue_validator
    LIBRARY DESTINATION dialogue-plugins
    RUNTIME DESTINATION dialogue-plugins
)
