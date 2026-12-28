#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"

#undef snprintf
#undef vsnprintf
#undef sprintf
#undef vsprintf

#define snprintf  vsf_snprintf
#define vsnprintf vsf_vsnprintf
#define sprintf   vsf_sprintf
#define vsprintf  vsf_vsprintf

#include "utilities/language_extension/simple_sprintf.c"
