# Example plugin: built with the editor, installed next to it.
add_library(tidy_text MODULE tidy_text.cpp)

target_include_directories(tidy_text PRIVATE "${CMAKE_SOURCE_DIR}/plugin")
set_target_properties(tidy_text PROPERTIES
    PREFIX ""
    OUTPUT_NAME "tidy_text"
)

install(TARGETS tidy_text
    LIBRARY DESTINATION dialogue-plugins
    RUNTIME DESTINATION dialogue-plugins
)
