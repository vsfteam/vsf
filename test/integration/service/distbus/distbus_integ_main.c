#include "component/test/vsf_test/vsf_test.h"
#include "./distbus_integ_host_stub.h"

extern const vsf_test_suite_t vsf_test_service_distbus_integ;

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    distbus_integ_host_boot();
    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_service_distbus_integ);
    return vsf_test_cli_run(&engine, argc, argv);
}

#else

int main(void)
{
    return 0;
}

#endif
