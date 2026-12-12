cmake_minimum_required(VERSION 3.16)
project(vsf_audio_codec_perf C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

# Optional overrides for external third-party codec locations
set(VSF_AUDIO_BTSTACK_3RD_PARTY_DIR "" CACHE PATH "Path to btstack raw/3rd-party directory (contains bluedroid and lc3-google)")
set(VSF_AUDIO_SBC_DIR "" CACHE PATH "Path to bluedroid SBC directory (contains encoder/ and decoder/)")
set(VSF_AUDIO_LC3_DIR "" CACHE PATH "Path to lc3-google directory (contains include/ and src/)")
set(VSF_AUDIO_OPUS_INCLUDE_DIR "" CACHE PATH "Path to Opus include directory (contains opus.h)")
set(VSF_AUDIO_OPUS_LIBRARY "" CACHE FILEPATH "Path to Opus library")
set(VSF_AUDIO_MINIMP3_DIR "" CACHE PATH "Path to minimp3 include directory (contains minimp3.h)")
set(VSF_AUDIO_DR_FLAC_DIR "" CACHE PATH "Path to dr_flac include directory (contains dr_flac.h)")

# --- Auto-detect bluedroid SBC ---
set(_sbc_dir "")
foreach(_cand IN ITEMS
    "${VSF_AUDIO_SBC_DIR}"
    "${VSF_AUDIO_BTSTACK_3RD_PARTY_DIR}/bluedroid"
    "${VSF_ROOT}/source/component/3rd-party/btstack/raw/3rd-party/bluedroid"
)
    if(_cand AND EXISTS "${_cand}/encoder/include/sbc_encoder.h" AND EXISTS "${_cand}/decoder/include/oi_codec_sbc.h")
        set(_sbc_dir "${_cand}")
        break()
    endif()
endforeach()

# --- Auto-detect lc3-google ---
set(_lc3_dir "")
foreach(_cand IN ITEMS
    "${VSF_AUDIO_LC3_DIR}"
    "${VSF_AUDIO_BTSTACK_3RD_PARTY_DIR}/lc3-google"
    "${VSF_ROOT}/source/component/3rd-party/btstack/raw/3rd-party/lc3-google"
)
    if(_cand AND EXISTS "${_cand}/include/lc3.h" AND EXISTS "${_cand}/src/lc3.c")
        set(_lc3_dir "${_cand}")
        break()
    endif()
endforeach()

# --- Auto-detect Opus ---
set(_opus_inc "")
set(_opus_lib "")
set(_opus_raw_dir "")
if(EXISTS "${VSF_ROOT}/source/component/3rd-party/opus/raw/CMakeLists.txt" AND
   EXISTS "${VSF_ROOT}/source/component/3rd-party/opus/raw/include/opus.h")
    set(_opus_raw_dir "${VSF_ROOT}/source/component/3rd-party/opus/raw")
endif()

if(VSF_AUDIO_OPUS_INCLUDE_DIR AND VSF_AUDIO_OPUS_LIBRARY)
    if(EXISTS "${VSF_AUDIO_OPUS_INCLUDE_DIR}/opus.h")
        set(_opus_inc "${VSF_AUDIO_OPUS_INCLUDE_DIR}")
        set(_opus_lib "${VSF_AUDIO_OPUS_LIBRARY}")
    endif()
elseif(_opus_raw_dir)
    if(NOT TARGET opus)
        set(OPUS_BUILD_SHARED_LIBRARY OFF CACHE BOOL "" FORCE)
        set(OPUS_BUILD_TESTING OFF CACHE BOOL "" FORCE)
        set(OPUS_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
        set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
        set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
        set(OPUS_FIXED_POINT ON CACHE BOOL "" FORCE)
        set(OPUS_DISABLE_INTRINSICS ON CACHE BOOL "" FORCE)
        set(OPUS_ENABLE_FLOAT_API OFF CACHE BOOL "" FORCE)
        set(OPUS_DRED OFF CACHE BOOL "" FORCE)
        set(OPUS_OSCE OFF CACHE BOOL "" FORCE)
        set(OPUS_DEEP_PLC OFF CACHE BOOL "" FORCE)
        set(_vsf_saved_build_testing "${BUILD_TESTING}")
        set(BUILD_TESTING OFF)
        # Prevent OpusBuildtype.cmake from FORCE-overwriting global CMAKE_BUILD_TYPE=Release
        set(__opus_buildtype INCLUDED)
        add_subdirectory("${_opus_raw_dir}" "${CMAKE_CURRENT_BINARY_DIR}/opus_raw" EXCLUDE_FROM_ALL)
        set(BUILD_TESTING "${_vsf_saved_build_testing}")
        # Ensure Opus builds cleanly under strict host sanitizers without compiler warning noise
        if(TARGET opus)
            target_compile_options(opus PRIVATE
                $<$<NOT:$<C_COMPILER_ID:MSVC>>:-O2 -w>
            )
            if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
                target_compile_options(opus PRIVATE -fno-sanitize=undefined)
            endif()
        endif()
    endif()
    if(TARGET opus)
        set(_opus_inc "${_opus_raw_dir}/include")
        set(_opus_lib opus)
    endif()
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PC_OPUS QUIET opus)
        if(PC_OPUS_FOUND)
            set(_opus_inc ${PC_OPUS_INCLUDE_DIRS})
            set(_opus_lib ${PC_OPUS_LINK_LIBRARIES})
        endif()
    endif()
    if(NOT _opus_inc)
        find_path(_found_opus_inc NAMES opus.h PATH_SUFFIXES opus)
        find_library(_found_opus_lib NAMES opus)
        if(_found_opus_inc AND _found_opus_lib)
            set(_opus_inc "${_found_opus_inc}")
            set(_opus_lib "${_found_opus_lib}")
        endif()
    endif()
endif()

# --- Auto-detect minimp3 ---
set(_minimp3_inc "")
if(VSF_AUDIO_MINIMP3_DIR AND EXISTS "${VSF_AUDIO_MINIMP3_DIR}/minimp3.h")
    set(_minimp3_inc "${VSF_AUDIO_MINIMP3_DIR}")
else()
    find_path(_found_minimp3_inc NAMES minimp3.h)
    if(_found_minimp3_inc)
        set(_minimp3_inc "${_found_minimp3_inc}")
    endif()
endif()

# --- Auto-detect dr_flac ---
set(_dr_flac_inc "")
if(VSF_AUDIO_DR_FLAC_DIR AND EXISTS "${VSF_AUDIO_DR_FLAC_DIR}/dr_flac.h")
    set(_dr_flac_inc "${VSF_AUDIO_DR_FLAC_DIR}")
else()
    find_path(_found_dr_flac_inc NAMES dr_flac.h)
    if(_found_dr_flac_inc)
        set(_dr_flac_inc "${_found_dr_flac_inc}")
    endif()
endif()

# Collect codec sources & definitions
set(_audio_perf_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_codec_common.c"
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_adpcm.c"
)
set(_audio_perf_codec_sources "")
set(_audio_perf_include_dirs "${CMAKE_CURRENT_LIST_DIR}")
set(_audio_perf_defs "")
set(_audio_perf_libs "")

if(_sbc_dir)
    message(STATUS "audio_codec_perf: enabling bluedroid SBC from ${_sbc_dir}")
    list(APPEND _audio_perf_suite_sources "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_sbc.c")
    list(APPEND _audio_perf_codec_sources
        "${_sbc_dir}/encoder/srce/sbc_analysis.c"
        "${_sbc_dir}/encoder/srce/sbc_dct.c"
        "${_sbc_dir}/encoder/srce/sbc_dct_coeffs.c"
        "${_sbc_dir}/encoder/srce/sbc_enc_bit_alloc_mono.c"
        "${_sbc_dir}/encoder/srce/sbc_enc_bit_alloc_ste.c"
        "${_sbc_dir}/encoder/srce/sbc_enc_coeffs.c"
        "${_sbc_dir}/encoder/srce/sbc_encoder.c"
        "${_sbc_dir}/encoder/srce/sbc_packing.c"
        "${_sbc_dir}/decoder/srce/alloc.c"
        "${_sbc_dir}/decoder/srce/bitalloc.c"
        "${_sbc_dir}/decoder/srce/bitalloc-sbc.c"
        "${_sbc_dir}/decoder/srce/bitstream-decode.c"
        "${_sbc_dir}/decoder/srce/decoder-oina.c"
        "${_sbc_dir}/decoder/srce/decoder-private.c"
        "${_sbc_dir}/decoder/srce/decoder-sbc.c"
        "${_sbc_dir}/decoder/srce/dequant.c"
        "${_sbc_dir}/decoder/srce/framing.c"
        "${_sbc_dir}/decoder/srce/framing-sbc.c"
        "${_sbc_dir}/decoder/srce/oi_codec_version.c"
        "${_sbc_dir}/decoder/srce/synthesis-sbc.c"
        "${_sbc_dir}/decoder/srce/synthesis-dct8.c"
        "${_sbc_dir}/decoder/srce/synthesis-8-generated.c"
    )
    list(APPEND _audio_perf_include_dirs
        "${_sbc_dir}/encoder/include"
        "${_sbc_dir}/decoder/include"
    )
    list(APPEND _audio_perf_defs VSF_TEST_AUDIO_HAS_SBC=1 USE_NATIVE_MEMCPY=1)
endif()

if(_lc3_dir)
    message(STATUS "audio_codec_perf: enabling lc3-google from ${_lc3_dir}")
    list(APPEND _audio_perf_suite_sources "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_lc3.c")
    list(APPEND _audio_perf_codec_sources
        "${_lc3_dir}/src/attdet.c"
        "${_lc3_dir}/src/bits.c"
        "${_lc3_dir}/src/bwdet.c"
        "${_lc3_dir}/src/energy.c"
        "${_lc3_dir}/src/lc3.c"
        "${_lc3_dir}/src/ltpf.c"
        "${_lc3_dir}/src/mdct.c"
        "${_lc3_dir}/src/plc.c"
        "${_lc3_dir}/src/sns.c"
        "${_lc3_dir}/src/spec.c"
        "${_lc3_dir}/src/tables.c"
        "${_lc3_dir}/src/tns.c"
    )
    list(APPEND _audio_perf_include_dirs "${_lc3_dir}/include")
    list(APPEND _audio_perf_defs VSF_TEST_AUDIO_HAS_LC3=1)
    if(NOT WIN32)
        list(APPEND _audio_perf_libs m)
    endif()
endif()

if(_opus_inc AND _opus_lib)
    message(STATUS "audio_codec_perf: enabling Opus from ${_opus_inc}")
    list(APPEND _audio_perf_suite_sources "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_opus.c")
    list(APPEND _audio_perf_include_dirs "${_opus_inc}")
    list(APPEND _audio_perf_defs VSF_TEST_AUDIO_HAS_OPUS=1)
    list(APPEND _audio_perf_libs ${_opus_lib})
endif()

if(_minimp3_inc)
    message(STATUS "audio_codec_perf: enabling minimp3 from ${_minimp3_inc}")
    list(APPEND _audio_perf_suite_sources "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_minimp3.c")
    list(APPEND _audio_perf_include_dirs "${_minimp3_inc}")
    list(APPEND _audio_perf_defs VSF_TEST_AUDIO_HAS_MINIMP3=1)
endif()

if(_dr_flac_inc)
    message(STATUS "audio_codec_perf: enabling dr_flac from ${_dr_flac_inc}")
    list(APPEND _audio_perf_suite_sources "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_dr_flac.c")
    list(APPEND _audio_perf_include_dirs "${_dr_flac_inc}")
    list(APPEND _audio_perf_defs VSF_TEST_AUDIO_HAS_DR_FLAC=1)
endif()

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories(${_audio_perf_include_dirs})
    vsf_add_sources(${_audio_perf_suite_sources} ${_audio_perf_codec_sources})
    if(_audio_perf_defs AND COMMAND vsf_add_compile_definitions)
        vsf_add_compile_definitions(${_audio_perf_defs})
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

add_executable(test_audio_codec_perf_host
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_audio_codec_host_main.c"
    ${_audio_perf_suite_sources}
    ${_audio_perf_codec_sources}
    ${_perf_engine_sources}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_audio_codec_perf_host
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/host" ${_audio_perf_include_dirs}
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1 VSF_TEST_CFG_NO_SECTION_SCAN=1 ${_audio_perf_defs}
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

if(_audio_perf_libs)
    target_link_libraries(test_audio_codec_perf_host PRIVATE ${_audio_perf_libs})
endif()

if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC AND _audio_perf_codec_sources)
    set_source_files_properties(${_audio_perf_codec_sources} PROPERTIES
        COMPILE_OPTIONS "-fno-sanitize=undefined"
    )
endif()

add_test(NAME audio_codec_perf COMMAND test_audio_codec_perf_host --run "*")
set_tests_properties(audio_codec_perf PROPERTIES TIMEOUT 60 LABELS "module;component;audio;perf")
