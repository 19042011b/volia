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

# Standalone interpreter CLI / Окремий CLI-інтерпретатор.
add_executable(volia_run src/volia_run.cpp)
target_include_directories(volia_run PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(volia_run PRIVATE cxx_std_17)
if(WIN32)
    target_link_libraries(volia_run PRIVATE shell32)
endif()

enable_testing()

# Exact fixed-width integer primitive tests used by cryptographic consumers.
add_executable(volia_u32_primitives_test tests/u32_primitives.cpp)
target_include_directories(volia_u32_primitives_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(volia_u32_primitives_test PRIVATE cxx_std_17)
add_test(NAME volia_u32_primitives COMMAND volia_u32_primitives_test)

function(add_volia_runtime_smoke target_name source_name test_name)
    set(generated_cpp ${CMAKE_CURRENT_BINARY_DIR}/${target_name}.cpp)
    add_custom_command(
        OUTPUT ${generated_cpp}
        COMMAND ${CMAKE_COMMAND}
            -DFRONTEND=$<TARGET_FILE:volia_frontend>
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${source_name}
            -DOUTPUT=${generated_cpp}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/generate_cpp.cmake
        DEPENDS volia_frontend
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/${source_name}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/generate_cpp.cmake
        VERBATIM
    )
    add_executable(${target_name} ${generated_cpp})
    target_include_directories(${target_name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(${target_name} PRIVATE cxx_std_17)
    add_test(NAME ${test_name} COMMAND ${target_name})
endfunction()

add_volia_runtime_smoke(volia_runtime_smoke smoke.volia volia_generated_cpp_runtime)
add_volia_runtime_smoke(volia_u32_language_smoke u32_language_smoke.volia volia_u32_language_runtime)
add_volia_runtime_smoke(volia_reject_invalid_u32 reject_invalid_u32_conversion.volia volia_rejects_invalid_u32_conversion)
set_tests_properties(volia_rejects_invalid_u32_conversion PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_builtins_smoke builtins_smoke.volia volia_stable_builtins_runtime)
add_volia_runtime_smoke(volia_collections_smoke collections_smoke.volia volia_stable_collections_runtime)
add_volia_runtime_smoke(volia_text_numeric_extended_smoke text_numeric_extended_smoke.volia volia_stable_text_numeric_extended_runtime)
add_volia_runtime_smoke(volia_collection_mutation_smoke collection_mutation_smoke.volia volia_stable_collection_mutation_runtime)
add_volia_runtime_smoke(volia_filesystem_smoke filesystem_smoke.volia volia_stable_filesystem_runtime)
add_volia_runtime_smoke(volia_core_helpers_smoke core_helpers_smoke.volia volia_stable_core_helpers_runtime)
add_volia_runtime_smoke(volia_random_integer_codegen_smoke random_integer_codegen_smoke.volia volia_random_integer_codegen_runtime)

# Runtime rejection tests for invalid stable built-in arguments / Runtime-тести відхилення некоректних аргументів стабільних функцій.
add_volia_runtime_smoke(volia_reject_invalid_number_conversion reject_invalid_number_conversion.volia volia_rejects_invalid_number_conversion)
set_tests_properties(volia_rejects_invalid_number_conversion PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_negative_square_root reject_negative_square_root.volia volia_rejects_negative_square_root)
set_tests_properties(volia_rejects_negative_square_root PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_reversed_random_bounds reject_reversed_random_bounds.volia volia_rejects_reversed_random_bounds)
set_tests_properties(volia_rejects_reversed_random_bounds PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_random_lower_bound_above_int reject_random_lower_bound_above_int.volia volia_rejects_random_lower_bound_above_int)
set_tests_properties(volia_rejects_random_lower_bound_above_int PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_random_upper_bound_below_int reject_random_upper_bound_below_int.volia volia_rejects_random_upper_bound_below_int)
set_tests_properties(volia_rejects_random_upper_bound_below_int PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_nonpositive_logarithm reject_nonpositive_logarithm.volia volia_rejects_nonpositive_logarithm)
set_tests_properties(volia_rejects_nonpositive_logarithm PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_negative_logarithm reject_negative_logarithm.volia volia_rejects_negative_logarithm)
set_tests_properties(volia_rejects_negative_logarithm PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_sort_boolean_singleton reject_sort_boolean_singleton.volia volia_rejects_sort_boolean_singleton)
set_tests_properties(volia_rejects_sort_boolean_singleton PROPERTIES WILL_FAIL TRUE)
add_volia_runtime_smoke(volia_reject_oversized_text_split reject_oversized_text_split.volia volia_rejects_oversized_text_split)
set_tests_properties(volia_rejects_oversized_text_split PROPERTIES WILL_FAIL TRUE)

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

# Standalone interpreter smoke test / Перевірка окремого інтерпретатора.
add_test(
    NAME volia_run_u32_language_smoke
    COMMAND volia_run ${CMAKE_CURRENT_SOURCE_DIR}/tests/u32_language_smoke.volia
)

add_test(
    NAME volia_run_cli_smoke
    COMMAND volia_run ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_smoke.volia
)

add_test(
    NAME volia_run_cli_indent_smoke
    COMMAND volia_run --syntax=indent ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke_indent.volia
)

if(MSVC)
    target_compile_options(volia_frontend PRIVATE /W4 /permissive-)
else()
    target_compile_options(volia_frontend PRIVATE -Wall -Wextra -Wpedantic)
endif()
