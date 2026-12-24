/* @acsl-json {"unit": "utilities_compiler", "description": "Core compiler vsf_sign and __paritysi2 WP/RTE + mutants", "mode": "wp", "cpp_args": ["-Isource/utilities/compiler"], "wp_args": ["-acsl-import", "test/spec/acsl/utilities/compiler/compiler_proof.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_sign", "__paritysi2"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "parity_wrong_mask", "file": "source/utilities/compiler/vsf_compiler.c", "old": "    return (0x6996 >> (x & 0xF)) & 1;", "new": "    return (0x6996 >> (x & 0xF)) & 3;"}]} */
#define VSF_APPLET_USE_COMPILER ENABLED

#include "utilities/compiler/compiler.h"
#include "utilities/compiler/vsf_compiler.c"
