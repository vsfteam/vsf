/* @acsl-json {"unit": "shell_linux_core", "description": "Linux shell core 80211 hdrlen and sound card/PCM vmalloc WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/shell/sys/linux/kernel/core/inc", "-Isource/shell/sys/linux", "-DVSF_USE_LINUX=ENABLED"], "wp_args": ["-acsl-import", "test/spec/acsl/shell/sys/linux/kernel/core/linux_core_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["ieee80211_hdrlen", "ieee80211_get_hdrlen_from_skb", "snd_card_free", "snd_card_free_when_closed", "snd_pcm_lib_free_vmalloc_buffer", "snd_pcm_lib_alloc_vmalloc_buffer"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "revert_80211_floor_10", "file": "source/shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c", "old": "if (skb->len < sizeof(fc)) {", "new": "if (skb->len < 10) {"}, {"name": "revert_sound_card_free", "file": "source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c", "old": "void snd_card_free(struct snd_card *card)\n{\n    kfree(card);\n}", "new": "void snd_card_free(struct snd_card *card)\n{\n}"}, {"name": "revert_sound_dma_bytes_reset", "file": "source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c", "old": "    runtime->dma_area = NULL;\n    runtime->dma_bytes = 0;", "new": "    runtime->dma_area = NULL;"}]} */

#define ENABLED     1
#define DISABLED    0
#define __VSF_LINUX_CFG_H__
#define __IS_COMPILER_GCC__ 0
#define __IS_COMPILER_LLVM__ 0
#define __IS_COMPILER_ARM_COMPILER_6__ 0
#define VSF_LINUX_ASSERT(x) do { (void)(x); } while (0)

#include "shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c"
#include "shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
