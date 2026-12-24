#include "component/test/vsf_test/vsf_test.h"

extern void tgui_system_shutdown(void);

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;
    int rc;

    vsf_test_init(&engine, NULL);
    rc = vsf_test_cli_run(&engine, argc, argv);
    tgui_system_shutdown();
    return rc;
}

#else

int main(void)
{
    return 0;
}

#endif
