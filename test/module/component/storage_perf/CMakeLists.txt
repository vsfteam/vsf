cmake_minimum_required(VERSION 3.16)
project(vsf_storage_perf C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

set(VSF_STORAGE_LITTLEFS_DIR "" CACHE PATH "Path to littlefs raw directory (contains lfs.h and lfs.c)")

set(_littlefs_dir "")
foreach(_cand IN ITEMS
    "${VSF_STORAGE_LITTLEFS_DIR}"
    "${VSF_ROOT}/source/component/3rd-party/littlefs/raw"
)
    if(_cand AND EXISTS "${_cand}/lfs.h" AND EXISTS "${_cand}/lfs.c" AND EXISTS "${_cand}/lfs_util.c")
        set(_littlefs_dir "${_cand}")
        break()
    endif()
endforeach()

if(NOT _littlefs_dir)
    message(WARNING "storage_perf: littlefs raw directory not found; skipping target")
    return()
endif()

set(_storage_perf_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_storage_littlefs.c"
)

set(_littlefs_sources
    "${_littlefs_dir}/lfs.c"
    "${_littlefs_dir}/lfs_util.c"
)

set_source_files_properties(${_littlefs_sources} PROPERTIES
    COMPILE_DEFINITIONS "LFS_NO_DEBUG;LFS_NO_WARN;LFS_NO_ERROR"
)

if(NOT MSVC)
    set(_lfs_compile_opts "-w")
    if(VSF_HAL_TEST_SANITIZERS)
        list(APPEND _lfs_compile_opts "-fno-sanitize=undefined")
    endif()
    set_source_files_properties(${_littlefs_sources} PROPERTIES
        COMPILE_OPTIONS "${_lfs_compile_opts}"
    )
endif()

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}" "${_littlefs_dir}")
    vsf_add_sources(${_storage_perf_suite_sources} ${_littlefs_sources})
    return()
endif()

# --- Host standalone benchmark executable ---
enable_testing()
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_storage_perf_host
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_storage_host_main.c"
    ${_storage_perf_suite_sources}
    ${_littlefs_sources}
    ${VSF_TEST_ENGINE_SOURCES}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_storage_perf_host
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/host" "${CMAKE_CURRENT_LIST_DIR}" "${_littlefs_dir}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1 VSF_TEST_CFG_NO_SECTION_SCAN=1
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

add_test(NAME storage_perf COMMAND test_storage_perf_host --run "*")
set_tests_properties(storage_perf PROPERTIES TIMEOUT 60 LABELS "module;component;storage;perf")
