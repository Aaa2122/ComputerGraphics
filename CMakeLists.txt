cmake_minimum_required(VERSION 3.20)

project(OpenGLSceneRenderer LANGUAGES CXX)

set(APP_TARGET opengl_scene_renderer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 CONFIG REQUIRED)

if(TARGET glfw)
    set(GLFW_TARGET glfw)
elseif(TARGET glfw3)
    set(GLFW_TARGET glfw3)
elseif(TARGET glfw3::glfw)
    set(GLFW_TARGET glfw3::glfw)
else()
    message(FATAL_ERROR "GLFW target not found")
endif()

add_executable(${APP_TARGET}
    src/main.cpp
    src/GLShader.cpp
    third_party/tinyobjloader/tiny_obj_loader.cc
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_glfw.cpp
    third_party/imgui/backends/imgui_impl_opengl3.cpp
)

target_include_directories(${APP_TARGET} PRIVATE
    third_party/tinyobjloader
    third_party/imgui
    third_party/imgui/backends
)

target_compile_definitions(${APP_TARGET} PRIVATE
    GLFW_INCLUDE_NONE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(${APP_TARGET} PRIVATE
    OpenGL::GL
    GLEW::GLEW
    ${GLFW_TARGET}
    windowscodecs
    ole32
    uuid
)
