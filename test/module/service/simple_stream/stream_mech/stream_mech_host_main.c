#include "component/test/vsf_test/vsf_test.h"
#include "vsf_test_stream_mech.h"

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_service_stream_mech);
    if (argc <= 1) {
        vsf_test_run_summary_t summary = { 0 };
        vsf_test_run_filter(&engine, "*", NULL, &summary);
        return ((summary.fail > 0u) || (summary.fault > 0u)) ? 1 : 0;
    }
    return vsf_test_cli_run(&engine, argc, argv);
}
