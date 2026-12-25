#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"

#undef sscanf
#undef vsscanf
#undef snscanf
#undef vsnscanf

#define sscanf   vsf_sscanf
#define vsscanf  vsf_vsscanf
#define snscanf  vsf_snscanf
#define vsnscanf vsf_vsnscanf

#include "utilities/language_extension/simple_sscanf.c"
