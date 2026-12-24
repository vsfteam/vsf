cmake_minimum_required(VERSION 3.16)
project(vsf_sim_clock C)

add_library(vsf_sim_clock STATIC
    sim_clock.c
)

target_include_directories(vsf_sim_clock PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}"
)

target_compile_features(vsf_sim_clock PUBLIC c_std_99)

if(NOT MSVC)
    target_compile_options(vsf_sim_clock PRIVATE -Wall -Wextra)
    if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE)
        target_compile_options(vsf_sim_clock PRIVATE -O2)
    endif()
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(vsf_sim_clock PRIVATE
            -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
        )
        target_link_options(vsf_sim_clock PRIVATE
            -fsanitize=address,undefined -fno-sanitize-recover=all
        )
    endif()
    if(VSF_HAL_TEST_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
        target_compile_options(vsf_sim_clock PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(vsf_sim_clock PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()
