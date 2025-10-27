cmake_minimum_required(VERSION 3.25)
project(state_machine C)

include(FetchContent)

# --- Define freertos_config interface
#     This tells FreeRTOS where to find FreeRTOSConfig.h
add_library(freertos_config INTERFACE)
target_include_directories(freertos_config SYSTEM
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/config
)
target_compile_definitions(freertos_config INTERFACE projCOVERAGE_TEST=0)

# --- Tell FreeRTOS which port to use (important!)
set(FREERTOS_PORT MSVC_MINGW)

FetchContent_Declare(
    freertos_kernel
    GIT_REPOSITORY https://github.com/FreeRTOS/FreeRTOS-Kernel.git
    GIT_TAG        main
)

FetchContent_MakeAvailable(freertos_kernel)


add_executable(${PROJECT_NAME}
    main.c
    pb/pb_communication.c
)

target_include_directories(${PROJECT_NAME} PRIVATE
    pb/
    ${freertos_kernel_SOURCE_DIR}/portable/MSVC-MingW
)

target_sources(${PROJECT_NAME} PRIVATE
    ${freertos_kernel_SOURCE_DIR}/portable/MSVC-MingW/port.c
    ${freertos_kernel_SOURCE_DIR}/portable/MemMang/heap_4.c
)

# --- Link the FreeRTOS kernel
target_link_libraries(${PROJECT_NAME} PRIVATE freertos_kernel common)
