#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utilities/vsf_utilities_cfg.h"
#include "utilities/compiler/compiler.h"

#undef vsnprintf
#undef snprintf
#undef vsprintf
#undef sprintf
#define vsnprintf   vsf_uut_vsnprintf
#define snprintf    vsf_uut_snprintf
#define vsprintf    vsf_uut_vsprintf
#define sprintf     vsf_uut_sprintf

#include "utilities/language_extension/simple_sprintf.c"
