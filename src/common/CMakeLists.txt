add_library(common STATIC
    list.c
    queue.c
)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Optional: mark it globally visible
set_property(GLOBAL PROPERTY COMMON_LIB_TARGET common)