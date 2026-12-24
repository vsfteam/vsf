/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/test/vsf_test/vsf_test.h"

void vsf_usbh_desc_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *__vsf_unit_usbh_malloc(uint_fast32_t size)
{
    return malloc((size_t)size);
}

void *__vsf_unit_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return malloc((size_t)size);
}

void __vsf_unit_usbh_free(void *buffer)
{
    free(buffer);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    return VSF_ERR_NONE;
}

bool vsf_arch_low_level_init(void)
{
    return true;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    (void)msg;
    return VSF_ERR_NONE;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return NULL;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)this_ptr;
    (void)cur_value;
    (void)max_value;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

#define TEST_USB_DT_SS_EP_COMP_SIZE 6u

static void __test_next_ep_basic_and_ss_comp(void)
{
    uint8_t buf[USB_DT_ENDPOINT_SIZE + TEST_USB_DT_SS_EP_COMP_SIZE + USB_DT_ENDPOINT_SIZE] = {
        /* EP1 */
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_BULK, 0x00u, 0x04u, 0u,
        /* SS EP Companion for EP1 */
        TEST_USB_DT_SS_EP_COMP_SIZE, USB_DT_SS_ENDPOINT_COMP, 3u, 0u, 0u, 0u,
        /* EP2 */
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x02u, USB_ENDPOINT_XFER_BULK, 0x00u, 0x04u, 0u,
    };

    struct usb_endpoint_desc_t *ep1 = (struct usb_endpoint_desc_t *)&buf[0];
    struct usb_endpoint_desc_t *ep2 = vk_usbh_get_next_ep_descriptor(ep1, sizeof(buf));
    VSF_TEST_ASSERT(ep2 == (struct usb_endpoint_desc_t *)&buf[USB_DT_ENDPOINT_SIZE + TEST_USB_DT_SS_EP_COMP_SIZE]);
    VSF_TEST_ASSERT_EQ(ep2->bEndpointAddress, 0x02u);

    /* Without SS_ENDPOINT_COMP between two EPs */
    uint8_t plain_buf[USB_DT_ENDPOINT_SIZE * 2u] = {
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x81u, USB_ENDPOINT_XFER_INT, 8u, 0u, 1u,
        USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT, 0x01u, USB_ENDPOINT_XFER_INT, 8u, 0u, 1u,
    };
    ep1 = (struct usb_endpoint_desc_t *)&plain_buf[0];
    ep2 = vk_usbh_get_next_ep_descriptor(ep1, sizeof(plain_buf));
    VSF_TEST_ASSERT(ep2 == (struct usb_endpoint_desc_t *)&plain_buf[USB_DT_ENDPOINT_SIZE]);
    VSF_TEST_ASSERT_EQ(ep2->bEndpointAddress, 0x01u);

    /* Walking past the last EP returns NULL */
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor(ep2, USB_DT_ENDPOINT_SIZE) == NULL);
}

static void __test_next_ep_malformed_and_truncated_bounds(void)
{
    uint8_t buf[32];
    memset(buf, 0, sizeof(buf));

    /* NULL input or size < 2 */
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor(NULL, 16u) == NULL);
    buf[0] = USB_DT_ENDPOINT_SIZE;
    buf[1] = USB_DT_ENDPOINT;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, 1u) == NULL);

    /* Zero/invalid first bLength < 2 must be rejected (no infinite loop or underflow) */
    buf[0] = 0u;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, 16u) == NULL);
    buf[0] = 1u;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, 16u) == NULL);

    /* size == bLength (no following descriptor) */
    buf[0] = USB_DT_ENDPOINT_SIZE;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, USB_DT_ENDPOINT_SIZE) == NULL);

    /* Only 1 trailing byte left (< 2 header bytes) */
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, USB_DT_ENDPOINT_SIZE + 1u) == NULL);

    /* Next descriptor has bLength < 2 or extends past remaining size */
    buf[USB_DT_ENDPOINT_SIZE] = 0u;
    buf[USB_DT_ENDPOINT_SIZE + 1u] = USB_DT_ENDPOINT;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, USB_DT_ENDPOINT_SIZE + 7u) == NULL);

    buf[USB_DT_ENDPOINT_SIZE] = USB_DT_ENDPOINT_SIZE;
    buf[USB_DT_ENDPOINT_SIZE + 1u] = USB_DT_ENDPOINT;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf, USB_DT_ENDPOINT_SIZE + 4u) == NULL);

    /* Trailing SS_ENDPOINT_COMP with no following descriptor or truncated EP after SS_ENDPOINT_COMP */
    buf[USB_DT_ENDPOINT_SIZE] = TEST_USB_DT_SS_EP_COMP_SIZE;
    buf[USB_DT_ENDPOINT_SIZE + 1u] = USB_DT_SS_ENDPOINT_COMP;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf,
                    USB_DT_ENDPOINT_SIZE + TEST_USB_DT_SS_EP_COMP_SIZE) == NULL);

    buf[USB_DT_ENDPOINT_SIZE + TEST_USB_DT_SS_EP_COMP_SIZE] = USB_DT_ENDPOINT_SIZE;
    buf[USB_DT_ENDPOINT_SIZE + TEST_USB_DT_SS_EP_COMP_SIZE + 1u] = USB_DT_ENDPOINT;
    VSF_TEST_ASSERT(vk_usbh_get_next_ep_descriptor((struct usb_endpoint_desc_t *)buf,
                    USB_DT_ENDPOINT_SIZE + TEST_USB_DT_SS_EP_COMP_SIZE + 3u) == NULL);
}

static void __usbh_desc_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_next_ep_basic_and_ss_comp();
    } else {
        __test_next_ep_malformed_and_truncated_bounds();
    }
}

static const vsf_test_suite_t s_usbh_desc_suite = {
    .name       = "usbh_desc",
    .tags       = "unit,usb,usbh,desc",
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .run_fn     = __usbh_desc_suite_run,
};

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_ASSERT(vsf_test_register_suite(&engine, &s_usbh_desc_suite));
    return vsf_test_cli_run(&engine, argc, argv);
}
