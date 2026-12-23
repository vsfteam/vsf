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

#include "usbip_std_main.h"

#include <stdio.h>
#include <string.h>

/*============================ IMPLEMENTATION ================================*/

static int __usbip_std_run_server(void)
{
    usbip_e2e_t *e2e = NULL;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!usbip_std_dev_start(&e2e) || (e2e == NULL)) {
        fprintf(stderr, "USBIP_SERVER_START_FAIL\n");
        return 1;
    }

    printf("USBIP_READY port=%u\n", (unsigned)e2e->tcp_port);
    fflush(stdout);

    char line[256];
    while (fgets(line, sizeof(line), stdin) != NULL) {
        size_t len = strlen(line);
        while ((len > 0u) && ((line[len - 1u] == '\n') || (line[len - 1u] == '\r'))) {
            line[--len] = '\0';
        }
        if (strcmp(line, "QUIT") == 0) {
            break;
        }
        if (len > 0u) {
            usbip_std_dev_handle_cmd(line);
            fflush(stdout);
        }
    }

    usbip_std_dev_stop();
    return 0;
}

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    if ((argc >= 2) && (strcmp(argv[1], "--server") == 0)) {
        return __usbip_std_run_server();
    }

    vsf_test_init(&engine, NULL);
    return vsf_test_cli_run(&engine, argc, argv);
}
