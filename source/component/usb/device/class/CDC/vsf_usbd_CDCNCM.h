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

#ifndef __VSF_USBD_CDCNCM_H__
#define __VSF_USBD_CDCNCM_H__

/*============================ INCLUDES ======================================*/

#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_CDCNCM == ENABLED

#if VSF_USE_TCPIP == ENABLED
#   include "component/tcpip/vsf_tcpip.h"
#endif
#include "component/usb/common/class/CDC/vsf_usb_CDCECM.h"
#include "component/usb/common/class/CDC/vsf_usb_CDCNCM.h"
#include "./vsf_usbd_CDCNCM_desc.h"

#if     defined(__VSF_USBD_CDCNCM_CLASS_IMPLEMENT)
#   undef __VSF_USBD_CDCNCM_CLASS_IMPLEMENT
#   define __VSF_CLASS_IMPLEMENT__
#endif
#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_USBD_CDCNCM_SUPPORT_NTB32
#   define VSF_USBD_CDCNCM_SUPPORT_NTB32                ENABLED
#endif
#ifndef VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE
#   define VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE          (4 * 1024)
#endif
#ifndef VSF_USBD_CDCNCM_CFG_MAX_NTB_OUT_SIZE
#   define VSF_USBD_CDCNCM_CFG_MAX_NTB_OUT_SIZE         (4 * 1024)
#endif
#ifndef VSF_USBD_CDCNCM_CFG_MAX_NDPS
#   define VSF_USBD_CDCNCM_CFG_MAX_NDPS                 16u
#endif
#ifndef VSF_USBD_CDCNCM_CFG_MAX_DATAGRAMS_PER_NDP
#   define VSF_USBD_CDCNCM_CFG_MAX_DATAGRAMS_PER_NDP    64u
#endif

#define VSF_USBD_CDCNCM_NTB_FORMAT_16                   0u
#define VSF_USBD_CDCNCM_NTB_FORMAT_32                   1u

#define VSF_USBD_CDCNCM_MIN_NTB_IN_SIZE                 2048u
#define VSF_USBD_CDCNCM_ETH_HEADSIZE                    14u
#define VSF_USBD_CDCNCM_DEFAULT_MAX_DATAGRAM_SIZE       1514u
#define VSF_USBD_CDCNCM_NTH16_LEN                       12u
#define VSF_USBD_CDCNCM_NDP16_HDR_LEN                   8u
#define VSF_USBD_CDCNCM_NDP16_ENTRY_LEN                 4u
#define VSF_USBD_CDCNCM_NDP16_MIN_LEN                   12u
#define VSF_USBD_CDCNCM_TX_NDP16_LEN                    16u
#define VSF_USBD_CDCNCM_TX_DATAGRAM_OFFSET              32u
#define VSF_USBD_CDCNCM_NTH32_LEN                       16u
#define VSF_USBD_CDCNCM_NDP32_HDR_LEN                   16u
#define VSF_USBD_CDCNCM_NDP32_ENTRY_LEN                 8u
#define VSF_USBD_CDCNCM_NDP32_MIN_LEN                   24u
#define VSF_USBD_CDCNCM_TX_NDP32_LEN                    32u
#define VSF_USBD_CDCNCM_TX_DATAGRAM32_OFFSET            48u

#define USB_CDC_NCM_PARAM(__INT_IN_EP, __BULK_IN_EP, __BULK_OUT_EP)             \
            .ep = {                                                             \
                .notify         = (__INT_IN_EP),                                \
                .out            = (__BULK_OUT_EP),                              \
                .in             = (__BULK_IN_EP),                               \
            },

#define USB_CDC_NCM_IFS_NUM     USB_CDC_IFS_NUM
#define USB_CDC_NCM_IFS_CONTROL(__CDC_NCM_PARAM)                                \
            USB_IFS(&vk_usbd_cdcncm_control, &__CDC_NCM_PARAM)
#define USB_CDC_NCM_IFS_DATA(__CDC_NCM_PARAM)                                   \
            USB_IFS(&vk_usbd_cdcncm_data, &__CDC_NCM_PARAM)



#define __usbd_cdc_ncm_desc_iad(__name, __ifs_start, __i_func,                  \
        __int_in_ep, __bulk_in_ep, __bulk_out_ep,                               \
        __bulk_ep_size, __int_ep_interval, __i_mac, __max_datagram_size, ...)   \
            USB_DESC_CDC_NCM_IAD((__ifs_start), (__i_func),                     \
                (__int_in_ep), (__bulk_in_ep), (__bulk_out_ep),                 \
                (__bulk_ep_size), (__int_ep_interval), (__i_mac),               \
                (__max_datagram_size), ##__VA_ARGS__)

#define __usbd_cdc_ncm_func1(__name, __func_id, __str_func, __i_func, __ifs_start,\
        __int_in_ep, __bulk_in_ep, __bulk_out_ep, __bulk_ep_size, __int_ep_interval,\
        __i_mac, __str_mac, __max_datagram_size)                                \
            enum {                                                              \
                __##__name##_CDCNCM##__func_id##_IFS_START  = (__ifs_start),    \
                __##__name##_CDCNCM##__func_id##_I_FUNC     = (__i_func),       \
                __##__name##_CDCNCM##__func_id##_INTIN_EP   = (__int_in_ep),    \
                __##__name##_CDCNCM##__func_id##_BULKIN_EP  = (__bulk_in_ep),   \
                __##__name##_CDCNCM##__func_id##_BULKOUT_EP = (__bulk_out_ep),  \
                __##__name##_CDCNCM##__func_id##_BULK_EP_SIZE = (__bulk_ep_size),\
                __##__name##_CDCNCM##__func_id##_BULK_EP_INTERVAL = (__int_ep_interval),\
                __##__name##_CDCNCM##__func_id##_I_MAC      = (__i_mac),        \
                __##__name##_CDCNCM##__func_id##_MAX_DATAGRAM_SIZE = (__max_datagram_size),\
            };                                                                  \
            usbd_func_str_desc(__name, __func_id, __str_func)                   \
            usbd_func_str_desc(__name, __func_id ## _mac, __str_mac)            \
            vk_usbd_cdcncm_t __##__name##_CDCNCM##__func_id = {                 \
                USB_CDC_NCM_PARAM((__int_in_ep), (__bulk_in_ep), (__bulk_out_ep))\
                .max_datagram_size = (__max_datagram_size),                     \
                .str_mac = (const usb_unicode_t *)(const void *)        \
                    ((const uint8_t *)&__##__name##_str_func##__func_id##_mac + 2),\
            };
#define __usbd_cdc_ncm_func0(__name, __func_id, __str_func, __i_func, __ifs_start,\
        __int_in_ep, __bulk_in_ep, __bulk_out_ep, __bulk_ep_size, __int_ep_interval,\
        __i_mac, __str_mac)                                                     \
            __usbd_cdc_ncm_func1(__name, __func_id, __str_func, __i_func, __ifs_start,\
                __int_in_ep, __bulk_in_ep, __bulk_out_ep, __bulk_ep_size, __int_ep_interval,\
                __i_mac, __str_mac, (14 + 1500))
#define __usbd_cdc_ncm_func(__name, __func_id, __str_func, __i_func, __ifs_start,\
        __int_in_ep, __bulk_in_ep, __bulk_out_ep, __bulk_ep_size, __int_ep_interval,\
        __i_mac, __str_mac, ...)                                                \
            __PLOOC_EVAL(__usbd_cdc_ncm_func, __VA_ARGS__)(__name, __func_id, __str_func, __i_func, __ifs_start,\
                __int_in_ep, __bulk_in_ep, __bulk_out_ep, __bulk_ep_size, __int_ep_interval,\
                __i_mac, __str_mac, ##__VA_ARGS__)

#define __usbd_cdc_ncm_ifs(__name, __func_id)                                   \
            USB_CDC_NCM_IFS_CONTROL(__##__name##_CDCNCM##__func_id)             \
            USB_CDC_NCM_IFS_DATA(__##__name##_CDCNCM##__func_id)

// prototype: usbd_cdc_ncm_desc_iad(__name, __func_id,                          \
//          __network_cap = 0, __multicast_filter_num = 0, __power_filter_num = 0)
#define usbd_cdc_ncm_desc_iad(__name, __func_id, ...)                           \
            __usbd_cdc_ncm_desc_iad(__name,                                     \
                __##__name##_CDCNCM##__func_id##_IFS_START,                     \
                4 + __##__name##_CDCNCM##__func_id##_I_FUNC,                    \
                __##__name##_CDCNCM##__func_id##_INTIN_EP,                      \
                __##__name##_CDCNCM##__func_id##_BULKIN_EP,                     \
                __##__name##_CDCNCM##__func_id##_BULKOUT_EP,                    \
                __##__name##_CDCNCM##__func_id##_BULK_EP_SIZE,                  \
                __##__name##_CDCNCM##__func_id##_BULK_EP_INTERVAL,              \
                __##__name##_CDCNCM##__func_id##_I_MAC,                         \
                __##__name##_CDCNCM##__func_id##_MAX_DATAGRAM_SIZE, ##__VA_ARGS__)
#define usbd_cdc_ncm_desc_table(__name, __func_id)                              \
            usbd_func_str_desc_table(__name, __func_id)                         \
            VSF_USBD_DESC_STRING(0x0409, __##__name##_CDCNCM##__func_id##_I_MAC,\
                &__##__name##_str_func##__func_id##_mac, sizeof(__##__name##_str_func##__func_id##_mac)),
#define usbd_cdc_ncm_func(__name, __func_id, __str_func, __i_func, __ifs_start, \
        __int_in_ep, __bulk_in_ep, __bulk_out_ep, __bulk_ep_size, __int_ep_interval,\
        __i_mac, __str_mac, ...)                                                \
            __usbd_cdc_ncm_func(__name, __func_id, (__str_func), (__i_func), (__ifs_start),\
                (__int_in_ep), (__bulk_in_ep), (__bulk_out_ep), (__bulk_ep_size), (__int_ep_interval),\
                    (__i_mac), (__str_mac), ##__VA_ARGS__)
#define usbd_cdc_ncm_ifs(__name, __func_id)                                     \
            __usbd_cdc_ncm_ifs(__name, __func_id)

#define usbd_cdcncm_desc_iad(...)       usbd_cdc_ncm_desc_iad(__VA_ARGS__)
#define usbd_cdcncm_desc_table(...)     usbd_cdc_ncm_desc_table(__VA_ARGS__)
#define usbd_cdcncm_func(...)           usbd_cdc_ncm_func(__VA_ARGS__)
#define usbd_cdcncm_ifs(...)            usbd_cdc_ncm_ifs(__VA_ARGS__)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef void (*vk_usbd_cdcncm_ntb16_cb_t)(void *ctx, const uint8_t *datagram, uint16_t size);

vsf_class(vk_usbd_cdcncm_t) {
    public_member(
        implement(vk_usbd_cdc_t)
        uint16_t max_datagram_size;
        const usb_unicode_t *str_mac;
        struct {
            void (*on_rx_frame)(void *param, const uint8_t *frame, uint16_t size);
            void (*on_tx_done)(void *param, vsf_err_t err);
            void (*on_connect)(void *param, bool connected);
            void (*on_rx_invalid)(void *param);
            void *param;
        } callback;
    )
    private_member(
        vk_usbd_dev_t *dev;
        vk_usbd_trans_t transact_in;
        vk_usbd_trans_t transact_out;
        vk_usbd_trans_t transact_notify;

#if VSF_USE_TCPIP == ENABLED
        vk_netdrv_t netdrv;
        bool is_netdrv_registered;
#endif

        uint16_t seq;
        uint16_t ntb_format;
        uint16_t crc_mode;
        uint16_t packet_filter;
        uint16_t cur_max_datagram_size;
        uint16_t ctrl_u16;
        uint8_t control_ifs_no;
        uint8_t data_alt;
        uint8_t notify_state;
        bool is_active;
        bool is_tx_busy;
        bool is_rx_armed;
        usb_cdcncm_ntb_input_size_t ntb_input_size;
        usb_cdcncm_ntb_input_size_t ctrl_ntb_input_size;
        union {
            usb_cdcecm_notification_network_connection_t conn;
            struct {
                usb_cdcecm_notification_network_connection_t hdr;
                uint32_t down;
                uint32_t up;
            } VSF_CAL_PACKED speed;
        } notify_buf;
        uint32_t ntb_in_buffer[VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE / 4];
        uint32_t ntb_out_buffer[VSF_USBD_CDCNCM_CFG_MAX_NTB_OUT_SIZE / 4];
    )
};

/*============================ GLOBAL VARIABLES ==============================*/

extern const vk_usbd_class_op_t vk_usbd_cdcncm_control;
extern const vk_usbd_class_op_t vk_usbd_cdcncm_data;

/*============================ PROTOTYPES ====================================*/

extern const usb_cdcncm_ntb_param_t * vk_usbd_cdcncm_get_ntb_parameters(void);
extern vsf_err_t vk_usbd_cdcncm_validate_ntb16(const uint8_t *buf, uint32_t rx_len,
        uint16_t max_datagram_size, bool allow_crc, uint16_t *out_datagram_count);
extern vsf_err_t vk_usbd_cdcncm_parse_ntb16(const uint8_t *buf, uint32_t rx_len,
        uint16_t max_datagram_size, bool allow_crc,
        vk_usbd_cdcncm_ntb16_cb_t on_datagram, void *ctx,
        uint16_t *out_datagram_count);
extern vsf_err_t vk_usbd_cdcncm_build_ntb16(uint8_t *buf, uint32_t buf_cap,
        uint16_t seq, const uint8_t *frame, uint16_t frame_len,
        uint16_t max_datagram_size, uint16_t *out_ntb_len);
#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
extern vsf_err_t vk_usbd_cdcncm_parse_ntb32(const uint8_t *buf, uint32_t rx_len,
        uint16_t max_datagram_size, bool allow_crc,
        vk_usbd_cdcncm_ntb16_cb_t on_datagram, void *ctx);
extern vsf_err_t vk_usbd_cdcncm_build_ntb32(uint8_t *buf, uint32_t buf_cap,
        uint16_t seq, const uint8_t *frame, uint16_t frame_len,
        uint16_t max_datagram_size, uint32_t *out_ntb_len);
#endif

extern bool vk_usbd_cdcncm_can_send(vk_usbd_cdcncm_t *ncm);
extern vsf_err_t vk_usbd_cdcncm_send_frame(vk_usbd_cdcncm_t *ncm,
        const uint8_t *frame, uint16_t size);

#ifdef __cplusplus
}
#endif

#endif  // VSF_USE_USB_DEVICE && VSF_USBD_USE_CDCNCM
#endif  // __VSF_USBD_CDCNCM_H__
