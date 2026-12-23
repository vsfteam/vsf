#include "component/test/vsf_test/vsf_test.h"
#include "./vsf_test_simple_shell_integ.h"

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    simple_shell_host_boot();
    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_kernel_simple_shell_integ);
    return vsf_test_cli_run(&engine, argc, argv);
}

#else

int main(void)
{
    return 0;
}

#endif
