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

/* Real vk_fs_op_t in-memory writable filesystem for VSF Linux fs integration */

#define __VSF_FS_CLASS_INHERIT__
#include "vsf.h"
#include "linux_fs_integ_ramfs.h"

#include <string.h>

#define RAMFS_MAX_FILES         8u
#define RAMFS_MAX_FILE_SIZE     4096u
#define RAMFS_MAX_NAME_LEN      64u

typedef struct ramfs_file_t {
    implement(vk_file_t)
    bool used;
    char name_buf[RAMFS_MAX_NAME_LEN];
    uint8_t data[RAMFS_MAX_FILE_SIZE];
} ramfs_file_t;

typedef struct ramfs_info_t {
    vk_file_t root;
    ramfs_file_t files[RAMFS_MAX_FILES];
} ramfs_info_t;

dcl_vsf_peda_methods(static, __ramfs_mount)
dcl_vsf_peda_methods(static, __ramfs_lookup)
dcl_vsf_peda_methods(static, __ramfs_create)
dcl_vsf_peda_methods(static, __ramfs_read)
dcl_vsf_peda_methods(static, __ramfs_write)
dcl_vsf_peda_methods(static, __ramfs_setpos)
dcl_vsf_peda_methods(static, __ramfs_setsize)

static ramfs_info_t g_ramfs_info;

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wcast-function-type"
#endif

const vk_fs_op_t g_linux_fs_ramfs_op = {
    .fn_mount       = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_mount),
    .fn_unmount     = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_succeed),
    .fn_rename      = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
    .fop            = {
        .fn_read    = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_read),
        .fn_write   = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_write),
        .fn_close   = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_succeed),
        .fn_setsize = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_setsize),
        .fn_setpos  = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_setpos),
    },
    .dop            = {
        .fn_lookup  = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_lookup),
        .fn_create  = (vsf_peda_evthandler_t)vsf_peda_func(__ramfs_create),
        .fn_unlink  = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
        .fn_chmod   = (vsf_peda_evthandler_t)vsf_peda_func(vk_fsop_not_support),
    },
};

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic pop
#endif

void *linux_fs_ramfs_get_info(void)
{
    return &g_ramfs_info;
}

void linux_fs_ramfs_reset(void)
{
    memset(g_ramfs_info.files, 0, sizeof(g_ramfs_info.files));
}

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wcast-align"
#elif __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic push
#   pragma clang diagnostic ignored "-Wcast-align"
#endif

__vsf_component_peda_ifs_entry(__ramfs_mount, vk_fs_mount)
{
    vsf_peda_begin();
    vk_vfs_file_t *dir = (vk_vfs_file_t *)&vsf_this;
    ramfs_info_t *info = (ramfs_info_t *)dir->subfs.data;
    memset(info, 0, sizeof(*info));
    info->root.attr = VSF_FILE_ATTR_DIRECTORY | VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE;
    info->root.fsop = &g_linux_fs_ramfs_op;
    info->root.fsinfo = (vk_fs_info_t *)info;
    dir->subfs.root = &info->root;
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__ramfs_lookup, vk_file_lookup)
{
    vsf_peda_begin();
    vk_file_t *dir = (vk_file_t *)&vsf_this;
    ramfs_info_t *info = (ramfs_info_t *)dir->fsinfo;
    const char *name = vsf_local.name;
    uint_fast32_t idx = (uint_fast32_t)dir->pos;

    for (uint32_t i = 0u; i < RAMFS_MAX_FILES; i++) {
        ramfs_file_t *f = &info->files[i];
        if (!f->used) {
            continue;
        }
        if ((name != NULL && vk_file_is_match((char *)name, f->name_buf)) ||
            (name == NULL && idx == 0u)) {
            if (name == NULL) {
                dir->pos++;
            }
            *vsf_local.result = &f->use_as__vk_file_t;
            vsf_eda_return(VSF_ERR_NONE);
            return;
        }
        if (name == NULL) {
            idx--;
        }
    }
    if (name == NULL) {
        dir->pos = 0;
    }
    *vsf_local.result = NULL;
    vsf_eda_return(VSF_ERR_NOT_AVAILABLE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__ramfs_create, vk_file_create)
{
    vsf_peda_begin();
    vk_file_t *dir = (vk_file_t *)&vsf_this;
    ramfs_info_t *info = (ramfs_info_t *)dir->fsinfo;
    const char *name = vsf_local.name;
    size_t len = strlen(name);

    if ((len == 0u) || (len >= RAMFS_MAX_NAME_LEN)) {
        vsf_eda_return(VSF_ERR_INVALID_PARAMETER);
        return;
    }
    for (uint32_t i = 0u; i < RAMFS_MAX_FILES; i++) {
        if (info->files[i].used && (strcmp(info->files[i].name_buf, name) == 0)) {
            vsf_eda_return(VSF_ERR_ALREADY_EXISTS);
            return;
        }
    }
    for (uint32_t i = 0u; i < RAMFS_MAX_FILES; i++) {
        ramfs_file_t *f = &info->files[i];
        if (!f->used) {
            memset(f, 0, sizeof(*f));
            f->used = true;
            memcpy(f->name_buf, name, len + 1u);
            f->name = f->name_buf;
            f->attr = vsf_local.attr | VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE;
            f->fsop = &g_linux_fs_ramfs_op;
            f->fsinfo = (vk_fs_info_t *)info;
            vsf_eda_return(VSF_ERR_NONE);
            return;
        }
    }
    vsf_eda_return(VSF_ERR_NOT_ENOUGH_RESOURCES);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__ramfs_read, vk_file_read)
{
    vsf_peda_begin();
    ramfs_file_t *file = (ramfs_file_t *)&vsf_this;
    int32_t rsize = 0;
    if (file->pos < file->size) {
        uint64_t avail = file->size - file->pos;
        uint32_t n = (vsf_local.size < avail) ? vsf_local.size : (uint32_t)avail;
        memcpy(vsf_local.buff, &file->data[file->pos], n);
        rsize = (int32_t)n;
    }
    vsf_eda_return(rsize);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__ramfs_write, vk_file_write)
{
    vsf_peda_begin();
    ramfs_file_t *file = (ramfs_file_t *)&vsf_this;
    int32_t wsize = 0;
    if (file->pos < RAMFS_MAX_FILE_SIZE) {
        uint64_t cap = RAMFS_MAX_FILE_SIZE - file->pos;
        uint32_t n = (vsf_local.size < cap) ? vsf_local.size : (uint32_t)cap;
        memcpy(&file->data[file->pos], vsf_local.buff, n);
        if (file->pos + n > file->size) {
            file->size = file->pos + n;
        }
        wsize = (int32_t)n;
    }
    vsf_eda_return(wsize);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__ramfs_setpos, vk_file_setpos)
{
    vsf_peda_begin();
    ramfs_file_t *file = (ramfs_file_t *)&vsf_this;
    *vsf_local.result = file->pos = vsf_local.offset;
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

__vsf_component_peda_ifs_entry(__ramfs_setsize, vk_file_setsize)
{
    vsf_peda_begin();
    ramfs_file_t *file = (ramfs_file_t *)&vsf_this;
    if (vsf_local.size > RAMFS_MAX_FILE_SIZE) {
        vsf_eda_return(VSF_ERR_NOT_ENOUGH_RESOURCES);
        return;
    }
    if (vsf_local.size > file->size) {
        memset(&file->data[file->size], 0, (size_t)(vsf_local.size - file->size));
    }
    file->size = vsf_local.size;
    vsf_eda_return(VSF_ERR_NONE);
    vsf_peda_end();
}

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic pop
#elif __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic pop
#endif
