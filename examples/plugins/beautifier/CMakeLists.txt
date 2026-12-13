# Example plugin: built with the editor, installed next to it.
add_library(beautifier MODULE beautifier.cpp)

target_include_directories(beautifier PRIVATE "${CMAKE_SOURCE_DIR}/plugin")
set_target_properties(beautifier PROPERTIES
    PREFIX ""
    OUTPUT_NAME "beautifier"
)

install(TARGETS beautifier
    LIBRARY DESTINATION dialogue-plugins
    RUNTIME DESTINATION dialogue-plugins
)
