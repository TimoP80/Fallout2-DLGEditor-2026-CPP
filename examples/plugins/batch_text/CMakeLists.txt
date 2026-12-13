# Example plugin: built with the editor, installed next to it.
add_library(batch_text MODULE batch_text.cpp)

target_include_directories(batch_text PRIVATE "${CMAKE_SOURCE_DIR}/plugin")
set_target_properties(batch_text PROPERTIES
    PREFIX ""
    OUTPUT_NAME "batch_text"
)

install(TARGETS batch_text
    LIBRARY DESTINATION dialogue-plugins
    RUNTIME DESTINATION dialogue-plugins
)
