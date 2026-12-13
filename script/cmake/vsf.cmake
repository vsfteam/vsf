cmake_policy(SET CMP0076 NEW)
cmake_policy(SET CMP0079 NEW)

if(DEFINED ENV{VSF_PATH})
    get_filename_component(__vsf_path "$ENV{VSF_PATH}" ABSOLUTE)
elseif(VSF_PATH)
    get_filename_component(__vsf_path "${VSF_PATH}" ABSOLUTE)
else()
    message(FATAL_ERROR "Please define VSF_PATH")
endif()
message(STATUS "VSF_PATH: ${__vsf_path}")
set(VSF_SRC_PATH "${__vsf_path}/source")
set(VSF_CMAKE_ROOT "${__vsf_path}/script/cmake")

include(${VSF_CMAKE_ROOT}/extensions.cmake)
include(${VSF_CMAKE_ROOT}/vsf_qa.cmake)

if(NOT DEFINED VSF_LIB_NAME)
    set(VSF_LIB_NAME vsf)
endif()
if(NOT TARGET ${VSF_LIB_NAME})
    add_library(${VSF_LIB_NAME} INTERFACE)
endif()

function(vsf_add_sources)
    target_sources(${VSF_LIB_NAME} INTERFACE ${ARGN})
endfunction()
function(vsf_add_include_directories)
    target_include_directories(${VSF_LIB_NAME} INTERFACE ${ARGN})
endfunction()
function(vsf_add_compile_definitions)
    target_compile_definitions(${VSF_LIB_NAME} INTERFACE ${ARGN})
endfunction()
function(vsf_add_libraries)
    target_link_libraries(${VSF_LIB_NAME} INTERFACE ${ARGN})
endfunction()

if(NOT DEFINED VSF_TARGET_NAME)
    set(VSF_TARGET_NAME ${CMAKE_PROJECT_NAME})
endif()
if(NOT TARGET ${VSF_TARGET_NAME})
    add_executable(${VSF_TARGET_NAME} "")
endif()
target_link_libraries(${VSF_TARGET_NAME} PUBLIC
    ${VSF_LIB_NAME}
)

if(DEFINED VSF_CONFIG_PATH)
    get_filename_component(VSF_CONFIG_PATH ${VSF_CONFIG_PATH} ABSOLUTE)
endif()

if(DEFINED VSF_CMAKE_TARGETS)
    message(STATUS "using target: ${VSF_CMAKE_TARGETS}")
    include(${VSF_CMAKE_TARGETS})
else()
    include(${VSF_CMAKE_ROOT}/targets.cmake)
endif()

set(VSF_COMMON_INCLUDE_DIRECTORIES
    ${VSF_CONFIG_PATH}
    ${VSF_SRC_PATH}
    ${VSF_TARGET_INCLUDE_DIRECTORIES}
)

target_compile_definitions(${VSF_TARGET_NAME} PUBLIC
    ${VSF_TARGET_DEFINITIONS}
    __VSF__
)
if(VSF_CPP)
    target_compile_definitions(${VSF_TARGET_NAME} PUBLIC
        __VSF_CPP__
    )
endif()
if(VSF_APPLET)
    target_compile_definitions(${VSF_TARGET_NAME} PUBLIC
        __VSF_APPLET__
    )
endif()
target_include_directories(${VSF_TARGET_NAME} PUBLIC
    ${VSF_COMMON_INCLUDE_DIRECTORIES}
)

if(NOT VSF_APPLET AND VSF_HOST_SYSTEM)
    set(VSF_HOST_SYSTEM_LIB_NAME ${VSF_LIB_NAME}_host_${VSF_HOST_SYSTEM})
    add_library(${VSF_HOST_SYSTEM_LIB_NAME} STATIC)
    target_include_directories(${VSF_HOST_SYSTEM_LIB_NAME} PRIVATE
        ${VSF_COMMON_INCLUDE_DIRECTORIES}
        ${VSF_HOST_SYSTEM_INCLUDE_DIRECTORIES}
    )
    target_compile_definitions(${VSF_HOST_SYSTEM_LIB_NAME} PRIVATE
        ${VSF_TARGET_DEFINITIONS}
        ${VSF_HOST_SYSTEM_DEFINITIONS}
    )

    vsf_add_libraries("$<LINK_ONLY:${VSF_HOST_SYSTEM_LIB_NAME}>")
endif()

include(${VSF_CMAKE_ROOT}/compilers.cmake)

if(NOT VSF_APPLET)
    if(NOT VSF_SKIP_SOURCE_SUBDIR)
        add_subdirectory(${VSF_SRC_PATH} ${CMAKE_CURRENT_BINARY_DIR}/vsf_bin)
        link_directories(${CMAKE_CURRENT_BINARY_DIR}/vsf_bin)
    endif()

    # libraries are not always suitable for xip elfloader, because relocate to .text sections will maybe generated.
    #   So do not use libraries in applet mode.
    # libraries MUST be placed at the end
    if(NOT MSVC AND NOT CMAKE_C_SIMULATE_ID STREQUAL "MSVC" AND NOT CMAKE_C_COMPILER_ID MATCHES "^(ARMClang|IAR)$")
        vsf_add_libraries(m)
    endif()
else()
    if(NOT VSF_USE_LINUX)
        message(WARNING "VSF_APPLET is for vsf.linux, so VSF_USE_LINUX MUST be enabled")
        set(VSF_USE_LINUX 1)
        set(VSF_LINUX_USE_SIMPLE_LIBC 1)
    endif()

    vsf_add_compile_definitions(
        # itoa is non-standard API, so remove it for applet
        VSF_LINUX_LIBC_HAS_ITOA=0
    )
    vsf_add_include_directories(
        # linux include directories
        ${VSF_SRC_PATH}/shell/sys/linux/include
        ${VSF_SRC_PATH}/shell/sys/linux/include/simple_libc
        ${VSF_SRC_PATH}/shell/sys/linux/include/simple_libc/inttypes
        # use original math.h for better compatibility
        #${VSF_SRC_PATH}/shell/sys/linux/include/simple_libc/math
        ${VSF_SRC_PATH}/shell/sys/linux/include/simple_libc/stdint
        ${VSF_SRC_PATH}/shell/sys/linux/include/simple_libc/assert
    )
    if((${VSF_ARCH_SERIES} STREQUAL "arm") OR (${VSF_ARCH_SERIES} STREQUAL "x64")
        OR (${VSF_ARCH_SERIES} STREQUAL "rv"))
        # setjmp implementation only supports arm, x64 and rv
        vsf_add_include_directories(
            ${VSF_SRC_PATH}/shell/sys/linux/include/simple_libc/setjmp
        )
    endif()
    if(VSF_APPLET_USE_GETOPT)
        vsf_add_sources(
            ${VSF_SRC_PATH}/shell/sys/linux/lib/3rd-party/getopt/getopt_long.c
        )
    endif()
    if(VSF_APPLET_USE_REGEX)
        vsf_add_sources(
            ${VSF_SRC_PATH}/shell/sys/linux/lib/3rd-party/regex/regcomp.c
            ${VSF_SRC_PATH}/shell/sys/linux/lib/3rd-party/regex/regerror.c
            ${VSF_SRC_PATH}/shell/sys/linux/lib/3rd-party/regex/regexec.c
            ${VSF_SRC_PATH}/shell/sys/linux/lib/3rd-party/regex/regfree.c
        )
    endif()
    if(VSF_APPLET_USE_CTYPE)
        vsf_add_sources(
            # for __vsf_linux_ctype used in ctype.h
            ${VSF_SRC_PATH}/shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c
        )
    endif()
#    vsf_add_sources(
#        ${VSF_SRC_PATH}/shell/sys/linux/lib/vsf_linux_applet_lib.c
#    )

    if(VSF_APPLET_SUFFIX)
        set_target_properties(${VSF_TARGET_NAME} PROPERTIES
            SUFFIX ${VSF_APPLET_SUFFIX}
        )
    else()
        set_target_properties(${VSF_TARGET_NAME} PROPERTIES
            SUFFIX ".elf"
        )
    endif()

    if(VSF_APPLET_SUFFIX STREQUAL ".bc")
        # CMake script to link LLVM bitcode files (replaces Python dependency)
        set(LLVM_LINK_SCRIPT ${CMAKE_BINARY_DIR}/llvm_link_bc.cmake)
        file(WRITE ${LLVM_LINK_SCRIPT} [=[
# LLVM bitcode linker script
# Arguments: LLVM_LINK, OUTPUT, OBJECTS, OBJECTS_FILE

if(NOT OBJECTS)
    message(FATAL_ERROR "No objects found")
endif()

# Remove potential surrounding quotes from OBJECTS
string(REGEX REPLACE "^\"(.*)\"$" "\\1" OBJECTS "${OBJECTS}")

# Convert semicolon-separated list to newline-separated file content
string(REPLACE ";" "\n" FILE_CONTENT "${OBJECTS}")
file(WRITE "${OBJECTS_FILE}" "${FILE_CONTENT}\n")

# Execute llvm-link with response file
execute_process(
    COMMAND ${LLVM_LINK} -o "${OUTPUT}" "@${OBJECTS_FILE}"
    RESULT_VARIABLE LINK_RESULT
)

# Clean up temporary file
file(REMOVE "${OBJECTS_FILE}")

if(LINK_RESULT)
    message(FATAL_ERROR "llvm-link failed with error code: ${LINK_RESULT}")
endif()
]=])
        add_custom_command(TARGET ${VSF_TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E echo "Linking bitcode..."
            COMMAND ${CMAKE_COMMAND}
                -DLLVM_LINK=${LLVM_LINK}
                -DOUTPUT=$<TARGET_FILE:${VSF_TARGET_NAME}>
                -DOBJECTS=$<TARGET_OBJECTS:${VSF_TARGET_NAME}>
                -DOBJECTS_FILE=${CMAKE_BINARY_DIR}/${VSF_TARGET_NAME}.bc.files
                -P ${LLVM_LINK_SCRIPT}
            COMMENT "Linking LLVM bitcode files"
            VERBATIM
        )
    elseif(CMAKE_SIZE)
        # none bitcode target, show size
        add_custom_command(TARGET ${VSF_TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${VSF_TARGET_NAME}>
        )
    endif()
endif()
