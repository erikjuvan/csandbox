cmake_minimum_required(VERSION 3.25)
project(sandbox C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Put executables into build/bin/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)

# --- Add common library first (if it exists)
if(EXISTS ${SRC_DIR}/common/CMakeLists.txt)
    add_subdirectory(${SRC_DIR}/common)
endif()

# --- Helper function to build .c files individually as executables
function(build_individual_sources DIR)
    file(GLOB SOURCES "${DIR}/*.c")
    foreach(SRC ${SOURCES})
        get_filename_component(EXE_NAME ${SRC} NAME_WE)
        add_executable(${EXE_NAME} ${SRC})
        if(TARGET common)
            target_link_libraries(${EXE_NAME} PRIVATE common)
        endif()
    endforeach()
endfunction()

# --- Step 1: top-level .c files
build_individual_sources(${SRC_DIR})

# --- Step 2: handle subfolders (but skip 'common/')
file(GLOB SUBDIRS RELATIVE ${SRC_DIR} ${SRC_DIR}/*)
foreach(SUB ${SUBDIRS})
    if(IS_DIRECTORY ${SRC_DIR}/${SUB} AND NOT ${SUB} STREQUAL "common")
        if(EXISTS ${SRC_DIR}/${SUB}/CMakeLists.txt)
            add_subdirectory(${SRC_DIR}/${SUB})
        else()
            build_individual_sources("${SRC_DIR}/${SUB}")
        endif()
    endif()
endforeach()
