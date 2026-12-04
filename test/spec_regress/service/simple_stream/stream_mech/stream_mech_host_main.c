#include "component/test/vsf_test/vsf_test.h"
#include "vsf_test_stream_mech.unit.h"

int main(void)
{
    vsf_test_stream_mech_register();
    return (vsf_test_simple_case_run("stream mech host test") != 0) ? 1 : 0;
}
