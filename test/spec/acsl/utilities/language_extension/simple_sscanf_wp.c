/* @acsl-json {"unit": "utilities_simple_sscanf", "description": "simple_sscanf __skip_space and __is_in_seq WP/RTE + off-by-one mutants", "mode": "wp", "cpp_args": ["-Isource/utilities/language_extension"], "wp_args": ["-acsl-import", "test/spec/acsl/utilities/language_extension/simple_sscanf_proof.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["__skip_space", "__is_in_seq"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "is_in_seq_off_by_one", "file": "source/utilities/language_extension/simple_sscanf.c", "old": "    for (int i = 0; i < seq_len; i++) {", "new": "    for (int i = 0; i < seq_len - 1; i++) {"}]} */
#define VSF_USE_SIMPLE_SSCANF ENABLED

#include "utilities/language_extension/simple_sscanf.c"
