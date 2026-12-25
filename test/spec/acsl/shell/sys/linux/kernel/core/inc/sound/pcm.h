#ifndef __ACSL_SOUND_PCM_H__
#define __ACSL_SOUND_PCM_H__

#include <stddef.h>
#include <stdint.h>

#define SNDRV_PCM_STREAM_PLAYBACK 0
#define SNDRV_PCM_STREAM_CAPTURE  1

struct snd_pcm;
struct snd_pcm_str;
struct snd_pcm_ops { int dummy; };

struct snd_pcm_runtime {
    unsigned char *dma_area;
    size_t dma_bytes;
};

struct snd_pcm_substream {
    struct snd_pcm *pcm;
    struct snd_pcm_str *pstr;
    int stream;
    int number;
    const struct snd_pcm_ops *ops;
    struct snd_pcm_runtime *runtime;
    struct snd_pcm_substream *list_node;
};

struct snd_pcm_str {
    int stream;
    struct snd_pcm *pcm;
    int substream_count;
    struct snd_pcm_substream *substream_list;
};

struct snd_pcm {
    struct snd_card *card;
    int device;
    char id[16];
    struct snd_pcm_str streams[2];
};

#define snd_pcm_stream_lock_irqsave(s, f)      ((void)(s), (f) = 0u)
#define snd_pcm_stream_unlock_irqrestore(s, f) ((void)(s), (void)(f))
#define __vsf_slist_foreach_next_unsafe(t, n, l) for (t *_ = *(l); _ != NULL; _ = _->n)
#define vsf_slist_remove(t, n, l, item)        (*(l) = (item)->n)
#define vsf_slist_add_to_head(t, n, l, item)   do { (item)->n = *(l); *(l) = (item); } while (0)

int snd_pcm_lib_free_vmalloc_buffer(struct snd_pcm_substream *substream);

#endif
