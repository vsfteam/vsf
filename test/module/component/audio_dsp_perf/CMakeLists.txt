cmake_minimum_required(VERSION 3.16)
project(vsf_audio_dsp_perf C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

# Optional overrides for external third-party DSP / resampler locations
set(VSF_AUDIO_SPEEXDSP_DIR "" CACHE PATH "Path to speexdsp raw directory (contains include/speex/speex_resampler.h and libspeexdsp/resample.c)")

# --- Auto-detect speexdsp ---
set(_speex_dir "")
foreach(_cand IN ITEMS
    "${VSF_AUDIO_SPEEXDSP_DIR}"
    "${VSF_ROOT}/source/component/3rd-party/speexdsp/raw"
)
    if(_cand AND
       EXISTS "${_cand}/include/speex/speex_resampler.h" AND
       EXISTS "${_cand}/libspeexdsp/resample.c")
        set(_speex_dir "${_cand}")
        break()
    endif()
endforeach()

# Collect DSP benchmark sources & definitions
set(_audio_dsp_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_dsp_common.c"
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_dsp.c"
)
set(_audio_dsp_3rd_party_sources "")
set(_audio_dsp_include_dirs "${CMAKE_CURRENT_LIST_DIR}")
set(_audio_dsp_defs "")
set(_audio_dsp_libs "")

if(NOT WIN32)
    list(APPEND _audio_dsp_libs m)
endif()

if(_speex_dir)
    message(STATUS "audio_dsp_perf: enabling SpeexDSP resampler from ${_speex_dir}")
    set(_speex_resample_c "${_speex_dir}/libspeexdsp/resample.c")
    list(APPEND _audio_dsp_suite_sources "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_resampler.c")
    list(APPEND _audio_dsp_3rd_party_sources "${_speex_resample_c}")
    list(APPEND _audio_dsp_include_dirs
        "${_speex_dir}/include"
        "${_speex_dir}/include/speex"
        "${_speex_dir}/libspeexdsp"
    )
    list(APPEND _audio_dsp_defs VSF_TEST_AUDIO_HAS_SPEEXDSP=1)

    set_source_files_properties("${_speex_resample_c}" PROPERTIES
        COMPILE_DEFINITIONS "OUTSIDE_SPEEX;RANDOM_PREFIX=vsf_speex;FIXED_POINT"
    )
    if(NOT MSVC)
        if(VSF_HAL_TEST_SANITIZERS)
            set_source_files_properties("${_speex_resample_c}" PROPERTIES
                COMPILE_OPTIONS "-w;-fno-sanitize=undefined"
            )
        else()
            set_source_files_properties("${_speex_resample_c}" PROPERTIES
                COMPILE_OPTIONS "-w"
            )
        endif()
    endif()
endif()

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories(${_audio_dsp_include_dirs})
    vsf_add_sources(${_audio_dsp_suite_sources} ${_audio_dsp_3rd_party_sources})
    if(_audio_dsp_defs AND COMMAND vsf_add_compile_definitions)
        vsf_add_compile_definitions(${_audio_dsp_defs})
    endif()
    return()
endif()

# --- Host standalone benchmark executable ---
enable_testing()
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(_perf_engine_sources ${VSF_TEST_ENGINE_SOURCES})
if(EXISTS "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_perf.c")
    list(APPEND _perf_engine_sources "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_perf.c")
endif()

add_executable(test_audio_dsp_perf_host
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_dsp_host_main.c"
    ${_audio_dsp_suite_sources}
    ${_audio_dsp_3rd_party_sources}
    ${_perf_engine_sources}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_audio_dsp_perf_host
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/host" ${_audio_dsp_include_dirs}
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1 VSF_TEST_CFG_NO_SECTION_SCAN=1 ${_audio_dsp_defs}
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

if(_audio_dsp_libs)
    target_link_libraries(test_audio_dsp_perf_host PRIVATE ${_audio_dsp_libs})
endif()

add_test(NAME audio_dsp_perf COMMAND test_audio_dsp_perf_host --run "*")
set_tests_properties(audio_dsp_perf PROPERTIES TIMEOUT 60 LABELS "module;component;audio;perf")
