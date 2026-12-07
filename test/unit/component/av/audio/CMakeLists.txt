cmake_minimum_required(VERSION 3.16)
project(vsf_audio_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

add_executable(test_audio
    test_audio.c
    "${VSF_ROOT}/source/component/av/audio/vsf_audio.c"
    "${VSF_ROOT}/source/component/av/audio/decoder/wav/vsf_wav.c"
    "${VSF_ROOT}/source/component/av/audio/driver/dummy/vsf_audio_dummy.c"
    "${VSF_ROOT}/source/component/av/audio/driver/i2s/vsf_audio_i2s.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(test_audio PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
)
target_compile_features(test_audio PRIVATE c_std_11)
target_compile_definitions(test_audio PRIVATE
    VSF_DRIVER_HEADER="audio_unit_driver.h"
)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_audio PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_audio PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_audio PRIVATE __WIN__)
else()
    target_compile_definitions(test_audio PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_audio PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_audio PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_audio PRIVATE -fsanitize=address,undefined)
        if(CMAKE_C_COMPILER_ID MATCHES "Clang")
            target_compile_options(test_audio PRIVATE -fno-sanitize=function)
            target_link_options(test_audio PRIVATE -fno-sanitize=function)
        endif()
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_audio PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_audio PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_audio_unit COMMAND test_audio)
set_tests_properties(vsf_audio_unit PROPERTIES TIMEOUT 30 LABELS "unit;audio")

if(WIN32 AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    add_executable(test_winsound
        winsound/test_winsound.c
        "${VSF_ROOT}/source/component/av/audio/vsf_audio.c"
        "${VSF_ROOT}/source/component/av/audio/driver/winsound/vsf_winsound.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    )
    target_include_directories(test_winsound PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/winsound"
        "${VSF_ROOT}/source"
    )
    target_compile_features(test_winsound PRIVATE c_std_11)
    target_compile_definitions(test_winsound PRIVATE __WIN__)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(test_winsound PRIVATE __CPU_X64__)
    else()
        target_compile_definitions(test_winsound PRIVATE __CPU_X86__)
    endif()
    if(NOT MSVC)
        target_compile_options(test_winsound PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    endif()
    target_link_libraries(test_winsound PRIVATE winmm)
    add_test(NAME vsf_winsound_unit COMMAND test_winsound)
    set_tests_properties(vsf_winsound_unit PROPERTIES TIMEOUT 30 LABELS "unit;audio")
endif()
