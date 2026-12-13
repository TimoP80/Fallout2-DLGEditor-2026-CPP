# Example plugin: built with the editor, installed next to it.
add_library(json_io MODULE json_io.cpp)

target_include_directories(json_io PRIVATE "${CMAKE_SOURCE_DIR}/plugin")
set_target_properties(json_io PROPERTIES
    PREFIX ""
    OUTPUT_NAME "json_io"
)

install(TARGETS json_io
    LIBRARY DESTINATION dialogue-plugins
    RUNTIME DESTINATION dialogue-plugins
)
