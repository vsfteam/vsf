cmake_minimum_required(VERSION 3.16)
project(vsf_linux_socket_diff C)

enable_testing()


option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
    add_compile_options(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        add_compile_options(-fno-sanitize=function)
        add_link_options(-fno-sanitize=function)
    endif()
endif()

if(VSF_HAL_TEST_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate -fcoverage-mapping)
endif()
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../../.." ABSOLUTE)

add_executable(vsf_linux_socket_diff
    linux_socket_diff.c
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/vsf_linux_socket.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(vsf_linux_socket_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/stubs"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/shell/sys/linux/kernel"
)
target_compile_features(vsf_linux_socket_diff PRIVATE c_std_11)
target_compile_definitions(vsf_linux_socket_diff PRIVATE
    VSF_DRIVER_HEADER="vsf_usr_cfg.h"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_linux_socket_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_linux_socket_diff PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_linux_socket_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_linux_socket_diff PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_linux_socket_diff PRIVATE
        -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG -Wall -Wextra -Werror
    )
    set_source_files_properties(
        "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/vsf_linux_socket.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        PROPERTIES COMPILE_OPTIONS
        "-Wno-unused-parameter;-Wno-sign-compare;-Wno-unused-function;-Wno-implicit-fallthrough"
    )
endif()

add_test(NAME vsf_linux_socket_diff COMMAND vsf_linux_socket_diff)
