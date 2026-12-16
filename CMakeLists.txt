cmake_minimum_required(VERSION 3.28)
project(CompGraph12 LANGUAGES C CXX)

include(FetchContent)
find_package(OpenGL REQUIRED)

# Из SFML нужны только модули для окна и системных функций.
set(BUILD_SHARED_LIBS OFF)
set(SFML_BUILD_GRAPHICS OFF)
set(SFML_BUILD_AUDIO OFF)
set(SFML_BUILD_NETWORK OFF)
FetchContent_Declare(sfml
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.1.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(sfml)

# В архиве GLEW уже есть исходник загрузчика функций OpenGL.
FetchContent_Declare(glew
    URL https://github.com/nigels-com/glew/releases/download/glew-2.3.1/glew-2.3.1.tgz
    URL_HASH SHA256=b64790f94b926acd7e8f84c5d6000a86cb43967bd1e688b03089079799c9e889
)
FetchContent_MakeAvailable(glew)
add_library(glew STATIC "${glew_SOURCE_DIR}/src/glew.c")
target_include_directories(glew SYSTEM PUBLIC "${glew_SOURCE_DIR}/include")
target_compile_definitions(glew PUBLIC GLEW_STATIC GLEW_NO_GLU)
target_link_libraries(glew PUBLIC OpenGL::GL)

add_executable(tetrahedron src/main.cpp src/shaders.hpp)
target_compile_features(tetrahedron PRIVATE cxx_std_17)
target_link_libraries(tetrahedron PRIVATE SFML::Window glew)
if(MSVC)
    target_compile_options(tetrahedron PRIVATE /W4 /utf-8)
else()
    target_compile_options(tetrahedron PRIVATE -Wall -Wextra -Wpedantic)
endif()
