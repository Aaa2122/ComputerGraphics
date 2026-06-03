cmake_minimum_required(VERSION 3.20)

project(opengl_project LANGUAGES CXX)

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

add_executable(opengl_project
    src/main.cpp
    third_party/tinyobjloader/tiny_obj_loader.cc
)

target_include_directories(opengl_project PRIVATE
    third_party/tinyobjloader
)

target_compile_definitions(opengl_project PRIVATE
    GLFW_INCLUDE_NONE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

target_link_libraries(opengl_project PRIVATE
    OpenGL::GL
    GLEW::GLEW
    ${GLFW_TARGET}
)
