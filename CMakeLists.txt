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

enable_testing()
set(VOLIA_SMOKE_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.volia)
add_test(NAME volia_frontend_tokens COMMAND volia_frontend --tokens ${VOLIA_SMOKE_SOURCE})
add_test(NAME volia_frontend_ast COMMAND volia_frontend --ast ${VOLIA_SMOKE_SOURCE})
add_test(NAME volia_frontend_check COMMAND volia_frontend --check ${VOLIA_SMOKE_SOURCE})
add_test(NAME volia_frontend_ir COMMAND volia_frontend --ir ${VOLIA_SMOKE_SOURCE})
add_test(NAME volia_frontend_cpp COMMAND volia_frontend --cpp ${VOLIA_SMOKE_SOURCE})
add_test(
    NAME volia_frontend_indent_check
    COMMAND volia_frontend --syntax=indent --check ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_indent.volia
)

if(MSVC)
    target_compile_options(volia_frontend PRIVATE /W4 /permissive-)
else()
    target_compile_options(volia_frontend PRIVATE -Wall -Wextra -Wpedantic)
endif()
