include("${BUILD_DIR}/coverage_config.cmake")

find_program(LLVM_PROFDATA llvm-profdata REQUIRED)
find_program(LLVM_COV llvm-cov REQUIRED)

set(PROFRAW_DIR "${BUILD_DIR}/profraw")
file(REMOVE_RECURSE "${PROFRAW_DIR}")
file(MAKE_DIRECTORY "${PROFRAW_DIR}")

set(ENV{LLVM_PROFILE_FILE} "${PROFRAW_DIR}/prof_%p_%m.profraw")

set(_ctest_args --test-dir "${BUILD_DIR}" --output-on-failure --timeout 30 -LE tsan -j "${JOBS}")
if(MODULE AND NOT MODULE STREQUAL "all")
    list(APPEND _ctest_args -L "${MODULE}")
endif()

execute_process(
    COMMAND "${CTEST_CMD}" ${_ctest_args}
    RESULT_VARIABLE _ctest_rc
)
if(NOT _ctest_rc EQUAL 0)
    message(FATAL_ERROR "ctest failed under coverage mode with exit code ${_ctest_rc}")
endif()

file(GLOB _profraw_files "${PROFRAW_DIR}/*.profraw")
if(NOT _profraw_files)
    message(FATAL_ERROR "No .profraw files generated in ${PROFRAW_DIR}")
endif()

set(PROFDATA "${PROFRAW_DIR}/merged.profdata")
execute_process(
    COMMAND "${LLVM_PROFDATA}" merge -sparse ${_profraw_files} -o "${PROFDATA}"
    RESULT_VARIABLE _merge_rc
)
if(NOT _merge_rc EQUAL 0)
    message(FATAL_ERROR "llvm-profdata merge failed with exit code ${_merge_rc}")
endif()

set(_objects "")
set(_sources "")
if(NOT MODULE OR MODULE STREQUAL "all")
    list(APPEND _objects ${VSF_COV_OBJECTS_hal} ${VSF_COV_OBJECTS_crypto} ${VSF_COV_OBJECTS_audio})
    list(APPEND _sources ${VSF_COV_SOURCES_hal} ${VSF_COV_SOURCES_crypto} ${VSF_COV_SOURCES_audio})
elseif(DEFINED VSF_COV_OBJECTS_${MODULE})
    list(APPEND _objects ${VSF_COV_OBJECTS_${MODULE}})
    list(APPEND _sources ${VSF_COV_SOURCES_${MODULE}})
else()
    message(STATUS "No coverage objects registered for module=${MODULE}")
    return()
endif()

list(GET _objects 0 _first_obj)
list(REMOVE_AT _objects 0)
set(_cov_args report "${_first_obj}")
foreach(_obj IN LISTS _objects)
    list(APPEND _cov_args -object "${_obj}")
endforeach()
list(APPEND _cov_args "-instr-profile=${PROFDATA}" ${_sources})

execute_process(
    COMMAND "${LLVM_COV}" ${_cov_args}
    WORKING_DIRECTORY "${REPO_ROOT}"
    OUTPUT_VARIABLE _cov_out
    RESULT_VARIABLE _cov_rc
)
if(NOT _cov_rc EQUAL 0)
    message(FATAL_ERROR "llvm-cov report failed with exit code ${_cov_rc}")
endif()

message("${_cov_out}")

if(DEFINED ENV{GITHUB_STEP_SUMMARY} AND NOT "$ENV{GITHUB_STEP_SUMMARY}" STREQUAL "")
    file(APPEND "$ENV{GITHUB_STEP_SUMMARY}" "## VSF Host C Coverage Report (llvm-cov)\n```\n${_cov_out}```\n")
endif()

if(BADGE_JSON)
    string(REGEX MATCH "TOTAL[^\r\n]*" _total_line "${_cov_out}")
    string(REGEX MATCHALL "[0-9]+\\.[0-9]+%" _pcts "${_total_line}")
    list(LENGTH _pcts _pct_len)
    if(_pct_len GREATER_EQUAL 3)
        list(GET _pcts 2 _line_pct)
        string(REPLACE "%" "" _pct_val "${_line_pct}")
        if(_pct_val GREATER_EQUAL 85.0)
            set(_color "brightgreen")
        elseif(_pct_val GREATER_EQUAL 70.0)
            set(_color "green")
        elseif(_pct_val GREATER_EQUAL 50.0)
            set(_color "yellow")
        else()
            set(_color "orange")
        endif()
        get_filename_component(_badge_dir "${BADGE_JSON}" DIRECTORY)
        if(_badge_dir)
            file(MAKE_DIRECTORY "${_badge_dir}")
        endif()
        file(WRITE "${BADGE_JSON}"
"{\n  \"schemaVersion\": 1,\n  \"label\": \"coverage\",\n  \"message\": \"${_line_pct}\",\n  \"color\": \"${_color}\"\n}\n")
    endif()
endif()
