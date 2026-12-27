cmake_minimum_required(VERSION 3.16)
project(vsf_usbd_hid_qa_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_usbd_hid_qa_unit
    TEST_NAME vsf_usbd_hid_qa_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_hid_qa.c"
        "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
        "${VSF_ROOT}/source/component/usb/device/class/HID/vsf_usbd_HID.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)

vsf_add_host_suite_exe(test_usbd_dfu_unit
    TEST_NAME vsf_usbd_dfu_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_dfu.c"
        "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
        "${VSF_ROOT}/source/component/usb/device/class/DFU/vsf_usbd_DFU.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)

vsf_add_host_suite_exe(test_usbd_uac_unit
    TEST_NAME vsf_usbd_uac_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_uac.c"
        "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
        "${VSF_ROOT}/source/component/usb/device/class/UAC/vsf_usbd_UAC.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)

vsf_add_host_suite_exe(test_usbd_midi_unit
    TEST_NAME vsf_usbd_midi_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_midi.c"
        "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
        "${VSF_ROOT}/source/component/usb/device/class/MIDI/vsf_usbd_MIDI.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)

vsf_add_host_suite_exe(test_usbd_ifs_oob_unit
    TEST_NAME vsf_usbd_ifs_oob_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_ifs_oob.c"
        "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)

vsf_add_host_suite_exe(test_usbd_stream_zlp_unit
    TEST_NAME vsf_usbd_stream_zlp_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_stream_zlp.c"
        "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/service/simple_stream/fifo_stream/vsf_fifo_stream.c"
        "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)
