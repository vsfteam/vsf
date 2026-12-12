#!/usr/bin/env python3
"""RTOS-hosted track quality rules (ESP-IDF / FreeRTOS / Zephyr SDK wrappers)."""

from __future__ import annotations

import re
from pathlib import Path

from ..checker import Finding

_ISR_FUNC_NAME_RE = re.compile(
    r"(?:_isr\b|_irqhandler\b|_irq_handler\b|_on_isr\b|_isr_cb\b|_callback\b)",
    re.IGNORECASE,
)

# Blocking FreeRTOS / RTOS / libc calls forbidden in ISR context
_BLOCKING_CALL_RE = re.compile(
    r"\b("
    r"vTaskDelay|vTaskDelayUntil|xTaskDelayUntil|"
    r"xSemaphoreTake|xSemaphoreTakeRecursive|xSemaphoreGive|"
    r"xQueueSend|xQueueSendToBack|xQueueSendToFront|xQueueReceive|xQueuePeek|"
    r"xEventGroupWaitBits|xEventGroupSetBits|ulTaskNotifyTake|"
    r"esp_rom_delay_us|usleep|sleep|msleep|"
    r"malloc|calloc|realloc|free"
    r")\s*\("
)

_FROM_ISR_GUARD_RE = re.compile(r"\bxPortInIsrContext\s*\(")
_SUPPRESS_RE = re.compile(r"//\s*quality:\s*allow-([a-z][a-z0-9-]*)")


def _line_suppressed(line: str, rule_id: str) -> bool:
    return rule_id in _SUPPRESS_RE.findall(line)


def check_rtos_isr_blocking_api(
    funcs: list[dict], path: Path
) -> tuple[list[Finding], list[Finding]]:
    """ISR callbacks must not call blocking RTOS/SDK/heap APIs."""
    errors: list[Finding] = []
    for func in funcs:
        name = func["name"]
        body = func["body"]
        is_isr_func = bool(_ISR_FUNC_NAME_RE.search(name)) or "IRAM_ATTR" in body.splitlines()[0]
        if not is_isr_func:
            continue

        # If function explicitly branches on xPortInIsrContext(), only lines outside
        # the ISR branch would be safe; flag unguarded blocking calls.
        has_isr_dispatch = bool(_FROM_ISR_GUARD_RE.search(body))

        for i, line in enumerate(func["lines"]):
            stripped = line.strip()
            if stripped.startswith("//") or stripped.startswith("/*"):
                continue
            if _line_suppressed(line, "rtos-isr-blocking-api"):
                continue
            m = _BLOCKING_CALL_RE.search(line)
            if not m:
                continue
            api = m.group(1)
            # If xPortInIsrContext() is used and the call is a non-FromISR FreeRTOS
            # call paired with FromISR in the same function, allow the task-context branch.
            if has_isr_dispatch and f"{api}FromISR" in body:
                continue
            errors.append(Finding(
                path,
                func["start_line"] + i,
                "rtos-isr-blocking-api",
                f"{name} calls blocking/unsafe API `{api}()` in ISR context — "
                f"use `*FromISR()` or guard with `xPortInIsrContext()`",
                reference="Track B: rtos_hosted ISR-safe delivery",
            ))
    return errors, []


def check_rtos_dma_heap_cap(
    funcs: list[dict], path: Path
) -> tuple[list[Finding], list[Finding]]:
    """DMA buffers in RTOS-hosted drivers must use DMA-capable internal DRAM, not SPIRAM/plain malloc."""
    warnings: list[Finding] = []
    for func in funcs:
        body = func["body"]
        if "dma" not in body.lower():
            continue
        for i, line in enumerate(func["lines"]):
            stripped = line.strip()
            if stripped.startswith("//") or _line_suppressed(line, "rtos-dma-heap-cap"):
                continue
            if "MALLOC_CAP_SPIRAM" in line:
                warnings.append(Finding(
                    path,
                    func["start_line"] + i,
                    "rtos-dma-heap-cap",
                    f"{func['name']} allocates with MALLOC_CAP_SPIRAM in DMA path — "
                    f"use MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL DRAM",
                    reference="Track B: rtos_hosted internal DMA DRAM",
                    severity="warn",
                ))
            elif re.search(r"\b(?:malloc|calloc)\s*\(", line) and "heap_caps_" not in line:
                warnings.append(Finding(
                    path,
                    func["start_line"] + i,
                    "rtos-dma-heap-cap",
                    f"{func['name']} uses plain malloc/calloc in DMA path — "
                    f"prefer heap_caps_malloc(..., MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)",
                    reference="Track B: rtos_hosted internal DMA DRAM",
                    severity="warn",
                ))
    return [], warnings
