#!/usr/bin/env python3
"""Registry for all VSF HAL driver quality rule modules (multi-track aware)."""

from typing import Callable

from .pattern_rules import (
    rule_hardcoded_address,
    rule_macro_backslash_align,
    rule_spin_wait_comment,
    rule_chip_prefixed_define,
    rule_lv0_cross_periph_call,
    rule_flat_driver_struct,
)
from .nvic_priority import check_nvic_priority_order
from .init_clock_reset import check_init_has_clock, check_init_has_reset
from .fini_nvic import check_fini_nvic_order
from .irq_disable import check_irq_disable_nvic_leak
from .null_isr import check_init_null_isr
from .freq_default import check_silent_freq_default
from .mode_bits import check_mode_bits_translation
from .rtos_hosted import check_rtos_isr_blocking_api, check_rtos_dma_heap_cap
from .host_sim import check_host_sim_func_static, rule_host_sim_file_mutable_global

ALL_PATTERN_RULES: list[Callable] = [
    rule_hardcoded_address,
    rule_macro_backslash_align,
    rule_spin_wait_comment,
    rule_chip_prefixed_define,
    rule_lv0_cross_periph_call,
    rule_flat_driver_struct,
]

ALL_FUNC_RULES: list[Callable] = [
    check_nvic_priority_order,
    check_init_has_reset,
    check_init_has_clock,
    check_fini_nvic_order,
    check_irq_disable_nvic_leak,
    check_init_null_isr,
    check_silent_freq_default,
    check_mode_bits_translation,
]

_BAREMETAL_PATTERN_RULES: list[Callable] = [
    rule_hardcoded_address,
    rule_macro_backslash_align,
    rule_spin_wait_comment,
    rule_chip_prefixed_define,
    rule_lv0_cross_periph_call,
    rule_flat_driver_struct,
]

_RTOS_HOSTED_PATTERN_RULES: list[Callable] = [
    rule_macro_backslash_align,
    rule_spin_wait_comment,
    rule_lv0_cross_periph_call,
    rule_flat_driver_struct,
]

_HOST_SIM_PATTERN_RULES: list[Callable] = [
    rule_macro_backslash_align,
    rule_spin_wait_comment,
    rule_host_sim_file_mutable_global,
    rule_flat_driver_struct,
]

_BAREMETAL_FUNC_RULES: list[Callable] = ALL_FUNC_RULES

_RTOS_HOSTED_FUNC_RULES: list[Callable] = [
    check_silent_freq_default,
    check_mode_bits_translation,
    check_rtos_isr_blocking_api,
    check_rtos_dma_heap_cap,
]

_HOST_SIM_FUNC_RULES: list[Callable] = [
    check_silent_freq_default,
    check_mode_bits_translation,
    check_host_sim_func_static,
]


def get_pattern_rules(arch_type: str = "baremetal") -> list[Callable]:
    """Return pattern rules applicable to *arch_type*."""
    return {
        "baremetal": _BAREMETAL_PATTERN_RULES,
        "rtos_hosted": _RTOS_HOSTED_PATTERN_RULES,
        "host_sim": _HOST_SIM_PATTERN_RULES,
    }.get(arch_type, _BAREMETAL_PATTERN_RULES)


def get_func_rules(arch_type: str = "baremetal") -> list[Callable]:
    """Return function-level semantic rules applicable to *arch_type*."""
    return {
        "baremetal": _BAREMETAL_FUNC_RULES,
        "rtos_hosted": _RTOS_HOSTED_FUNC_RULES,
        "host_sim": _HOST_SIM_FUNC_RULES,
    }.get(arch_type, _BAREMETAL_FUNC_RULES)
