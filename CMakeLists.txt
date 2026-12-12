cmake_minimum_required(VERSION 3.16)
project(Volia VERSION 0.1 LANGUAGES CXX)

# Volia public native frontend / Публічний нативний frontend Волі.
add_executable(volia_frontend
    src/volia_frontend.cpp
)

target_include_directories(volia_frontend PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_features(volia_frontend PRIVATE cxx_std_17)

if(MSVC)
    target_compile_options(volia_frontend PRIVATE /W4 /permissive-)
else()
    target_compile_options(volia_frontend PRIVATE -Wall -Wextra -Wpedantic)
endif()
