# Example plugin: built with the editor, installed next to it.
add_library(statistics MODULE statistics.cpp)

target_include_directories(statistics PRIVATE "${CMAKE_SOURCE_DIR}/plugin")
set_target_properties(statistics PROPERTIES
    PREFIX ""
    OUTPUT_NAME "statistics"
)

install(TARGETS statistics
    LIBRARY DESTINATION dialogue-plugins
    RUNTIME DESTINATION dialogue-plugins
)
