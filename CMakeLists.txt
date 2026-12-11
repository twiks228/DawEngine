cmake_minimum_required(VERSION 3.20)
project(DawEngine CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# 1. GLFW
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(libs/glfw EXCLUDE_FROM_ALL)

# 2. Libsamplerate
set(LIBSAMPLERATE_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LIBSAMPLERATE_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(libs/libsamplerate EXCLUDE_FROM_ALL)

find_package(OpenGL REQUIRED)

# 3. PortAudio
set(PORTAUDIO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs/portaudio)
file(GLOB PORTAUDIO_COMMON_SOURCES "${PORTAUDIO_DIR}/src/common/*.c")
file(GLOB PORTAUDIO_WIN_SOURCES "${PORTAUDIO_DIR}/src/os/win/*.c")
set(PORTAUDIO_API_SOURCES
    "${PORTAUDIO_DIR}/src/hostapi/wmme/pa_win_wmme.c"
    "${PORTAUDIO_DIR}/src/hostapi/wasapi/pa_win_wasapi.c"
)

add_library(portaudio_lib STATIC
    ${PORTAUDIO_COMMON_SOURCES}
    ${PORTAUDIO_WIN_SOURCES}
    ${PORTAUDIO_API_SOURCES}
)

target_include_directories(portaudio_lib PUBLIC
    ${PORTAUDIO_DIR}/include
    ${PORTAUDIO_DIR}/src/common
    ${PORTAUDIO_DIR}/src/os/win
)

target_compile_definitions(portaudio_lib PRIVATE PA_USE_WASAPI=1 PA_USE_WMME=1)

# 4. Dear ImGui
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/libs/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

# 5. Основное приложение DawEngine
set(SOURCES
    src/main.cpp
    src/audio_engine.cpp
    ${IMGUI_SOURCES}
)

add_executable(${PROJECT_NAME} ${SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    include
    src
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    libs/glfw/include
    ${PORTAUDIO_DIR}/include
    libs/dr_libs
    libs/libsamplerate/include
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    glfw
    portaudio_lib
    samplerate
    OpenGL::GL
)

if (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE 
        winmm ole32 uuid setupapi ksuser comdlg32
    )
endif()

# 6. СБОРКА ВНЕШНИХ ПЛАГИНОВ (.DLL)
add_library(BitcrusherPlugin SHARED plugins/bitcrusher_plugin.cpp)
target_include_directories(BitcrusherPlugin PRIVATE include)
set_target_properties(BitcrusherPlugin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_library(SpaceFilterPlugin SHARED plugins/space_filter_plugin.cpp)
target_include_directories(SpaceFilterPlugin PRIVATE include)
set_target_properties(SpaceFilterPlugin PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)