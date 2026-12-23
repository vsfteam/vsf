#ifndef __ACSL_SOUND_CORE_H__
#define __ACSL_SOUND_CORE_H__

#include <stddef.h>
#include <stdint.h>

struct module { int dummy; };
struct device { struct device *parent; };

struct snd_card {
    int number;
    struct module *module;
    struct device *dev;
    void *private_data;
    char id[16];
    struct device card_dev;
};

struct page { int dummy; };

/*@ assigns \nothing; */
extern void put_device(struct device *dev);

/*@ requires \valid(dst + (0 .. sz - 1));
    requires \valid_read(src);
    assigns dst[0 .. sz - 1];
*/
extern size_t strscpy(char *dst, const char *src, size_t sz);

#endif
