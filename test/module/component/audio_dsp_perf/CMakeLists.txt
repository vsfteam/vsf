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

vsf_add_host_suite_exe(test_audio_dsp_perf_host
    TEST_NAME audio_dsp_perf
    CFG_PROFILE standalone
    SOURCES
        ${_audio_dsp_suite_sources}
        ${_audio_dsp_3rd_party_sources}
    INCLUDE_DIRS ${_audio_dsp_include_dirs}
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1 ${_audio_dsp_defs}
    LIBRARIES ${_audio_dsp_libs}
    LABELS module component audio perf
)
