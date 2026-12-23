#ifndef __ACSL_NET_MAC80211_H__
#define __ACSL_NET_MAC80211_H__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef uint16_t __le16;

#define cpu_to_le16(x)              ((__le16)(x))
#define IEEE80211_FCTL_FTYPE        0x000cu
#define IEEE80211_FCTL_STYPE        0x00f0u
#define IEEE80211_FCTL_TODS         0x0100u
#define IEEE80211_FCTL_FROMDS       0x0200u
#define IEEE80211_FCTL_ORDER        0x8000u
#define IEEE80211_FTYPE_MGMT        0x0000u
#define IEEE80211_FTYPE_CTL         0x0004u
#define IEEE80211_FTYPE_DATA        0x0008u
#define IEEE80211_FTYPE_EXT         0x000cu
#define IEEE80211_STYPE_QOS_DATA    0x0080u
#define IEEE80211_QOS_CTL_LEN       2u
#define IEEE80211_HT_CTL_LEN        4u

#define ieee80211_is_ext(fc)        (((fc) & IEEE80211_FCTL_FTYPE) == IEEE80211_FTYPE_EXT)
#define ieee80211_is_data(fc)       (((fc) & IEEE80211_FCTL_FTYPE) == IEEE80211_FTYPE_DATA)
#define ieee80211_is_mgmt(fc)       (((fc) & IEEE80211_FCTL_FTYPE) == IEEE80211_FTYPE_MGMT)
#define ieee80211_is_ctl(fc)        (((fc) & IEEE80211_FCTL_FTYPE) == IEEE80211_FTYPE_CTL)
#define ieee80211_has_a4(fc)        (((fc) & (IEEE80211_FCTL_TODS | IEEE80211_FCTL_FROMDS)) == (IEEE80211_FCTL_TODS | IEEE80211_FCTL_FROMDS))
#define ieee80211_is_data_qos(fc)   (((fc) & (IEEE80211_FCTL_FTYPE | IEEE80211_STYPE_QOS_DATA)) == (IEEE80211_FTYPE_DATA | IEEE80211_STYPE_QOS_DATA))
#define ieee80211_has_order(fc)     (((fc) & IEEE80211_FCTL_ORDER) != 0u)

struct sk_buff {
    unsigned char *data;
    unsigned int len;
};

struct ieee80211_hdr {
    __le16 frame_control;
    uint8_t pad[8];
};

struct ieee80211_ops { int dummy; };
struct ieee80211_hw { void *priv; };
struct ieee80211_local {
    const struct ieee80211_ops *ops;
    struct ieee80211_hw hw;
};

/*@ logic __le16 acsl_skb_fc(unsigned char *p) =
      (__le16)((unsigned int)p[0] | ((unsigned int)p[1] << 8));
*/

/*@ requires n == 2u;
    requires \valid((__le16 *)dst);
    requires \valid_read((const unsigned char *)src + (0 .. 1));
    requires \separated((unsigned char *)dst + (0 .. 1), (const unsigned char *)src + (0 .. 1));
    assigns *(__le16 *)dst;
    ensures *(__le16 *)dst == acsl_skb_fc((unsigned char *)src);
    ensures \result == dst;
*/
extern void *memcpy(void *dst, const void *src, size_t n);

#endif
