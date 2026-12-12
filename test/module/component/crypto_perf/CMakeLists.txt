cmake_minimum_required(VERSION 3.16)
project(vsf_crypto_perf C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

# Optional override for external Mbed TLS 2.x raw directory
set(VSF_CRYPTO_MBEDTLS_DIR "" CACHE PATH "Path to Mbed TLS raw directory (contains include/mbedtls and library/)")

# --- Auto-detect Mbed TLS ---
set(_mbedtls_dir "")
foreach(_cand IN ITEMS
    "${VSF_CRYPTO_MBEDTLS_DIR}"
    "${VSF_ROOT}/source/component/3rd-party/mbedtls/raw"
)
    if(_cand AND EXISTS "${_cand}/include/mbedtls/aes.h" AND EXISTS "${_cand}/library/aes.c")
        set(_mbedtls_dir "${_cand}")
        break()
    endif()
endforeach()

set(_crypto_perf_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_crypto_common.c"
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_crypto_hash.c"
)
set(_crypto_perf_mbedtls_sources "")
set(_crypto_perf_include_dirs "${CMAKE_CURRENT_LIST_DIR}")
set(_crypto_perf_defs "")

if(_mbedtls_dir)
    message(STATUS "crypto_perf: enabling Mbed TLS from ${_mbedtls_dir}")
    list(APPEND _crypto_perf_suite_sources
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_crypto_cipher.c"
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_crypto_pk.c"
    )
    list(APPEND _crypto_perf_mbedtls_sources
        "${_mbedtls_dir}/library/aes.c"
        "${_mbedtls_dir}/library/asn1parse.c"
        "${_mbedtls_dir}/library/asn1write.c"
        "${_mbedtls_dir}/library/bignum.c"
        "${_mbedtls_dir}/library/ccm.c"
        "${_mbedtls_dir}/library/cipher.c"
        "${_mbedtls_dir}/library/cipher_wrap.c"
        "${_mbedtls_dir}/library/constant_time.c"
        "${_mbedtls_dir}/library/ctr_drbg.c"
        "${_mbedtls_dir}/library/ecdsa.c"
        "${_mbedtls_dir}/library/ecp.c"
        "${_mbedtls_dir}/library/ecp_curves.c"
        "${_mbedtls_dir}/library/gcm.c"
        "${_mbedtls_dir}/library/md.c"
        "${_mbedtls_dir}/library/oid.c"
        "${_mbedtls_dir}/library/platform.c"
        "${_mbedtls_dir}/library/platform_util.c"
        "${_mbedtls_dir}/library/rsa.c"
        "${_mbedtls_dir}/library/rsa_internal.c"
        "${_mbedtls_dir}/library/sha256.c"
    )
    list(APPEND _crypto_perf_include_dirs "${_mbedtls_dir}/include")
    list(APPEND _crypto_perf_defs
        VSF_TEST_CRYPTO_HAS_MBEDTLS=1
        "MBEDTLS_CONFIG_FILE=\"mbedtls_perf_config.h\""
    )

    # Suppress compiler warnings and UBSan on third-party Mbed TLS sources only
    if(NOT MSVC)
        set(_mbedtls_src_opts -w)
        if(VSF_HAL_TEST_SANITIZERS)
            list(APPEND _mbedtls_src_opts -fno-sanitize=undefined)
        endif()
        set_source_files_properties(${_crypto_perf_mbedtls_sources} PROPERTIES
            COMPILE_OPTIONS "${_mbedtls_src_opts}"
        )
    endif()
endif()

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories(${_crypto_perf_include_dirs})
    vsf_add_sources(${_crypto_perf_suite_sources} ${_crypto_perf_mbedtls_sources})
    if(_crypto_perf_defs AND COMMAND vsf_add_compile_definitions)
        vsf_add_compile_definitions(${_crypto_perf_defs})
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

add_executable(test_crypto_perf_host
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_crypto_host_main.c"
    ${_crypto_perf_suite_sources}
    ${_crypto_perf_mbedtls_sources}
    ${_perf_engine_sources}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_crypto_perf_host
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/host" ${_crypto_perf_include_dirs}
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1 VSF_TEST_CFG_NO_SECTION_SCAN=1 ${_crypto_perf_defs}
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

add_test(NAME crypto_perf COMMAND test_crypto_perf_host --run "*")
set_tests_properties(crypto_perf PROPERTIES TIMEOUT 60 LABELS "module;component;crypto;perf")
