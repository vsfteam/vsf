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

/*============================ INCLUDES ======================================*/

#include "usbip_e2e_harness.h"

#include <stdio.h>
#include <string.h>

/*============================ PROTOTYPES ====================================*/

extern bool dfu_e2e_server_start(usbip_e2e_t **out_e2e);
extern void dfu_e2e_server_stop(void);

/*============================ IMPLEMENTATION ================================*/

static int __dfu_run_server(void)
{
    usbip_e2e_t *e2e = NULL;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!dfu_e2e_server_start(&e2e) || (e2e == NULL)) {
        fprintf(stderr, "USBIP_DFU_SERVER_START_FAIL\n");
        return 1;
    }

    printf("USBIP_READY port=%u\n", (unsigned)e2e->tcp_port);
    fflush(stdout);

    char line[64];
    while (fgets(line, sizeof(line), stdin) != NULL) {
        if (strncmp(line, "QUIT", 4u) == 0) {
            break;
        }
    }

    dfu_e2e_server_stop();
    return 0;
}

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    if ((argc >= 2) && (strcmp(argv[1], "--server") == 0)) {
        return __dfu_run_server();
    }

    vsf_test_init(&engine, NULL);
    return vsf_test_cli_run(&engine, argc, argv);
}
