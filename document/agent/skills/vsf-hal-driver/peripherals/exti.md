# EXTI (External Interrupt)

Template: `common/template/vsf_template_exti.h`, `common/exti/exti_template.inc`.
Real reference: `Artery/AT32F402_405/common/exti/exti.{h,c}`.

## API Surface (`VSF_EXTI_APIS`)

- **Lifecycle**: `init`, `fini`, `status`, `capability`, `ctrl`
- **Channels & IRQ**: `config_channels`, `irq_enable`, `irq_disable`, `irq_clear`, `trigger`

## Modes (`vsf_exti_mode_t`) & Capability

- Mandatory modes: `VSF_EXTI_MODE_NONE`, `VSF_EXTI_MODE_RISING`, `VSF_EXTI_MODE_FALLING`, `VSF_EXTI_MODE_RISING_FALLING`.
- Optional level modes (define同名 macro if supported): `VSF_EXTI_MODE_LOW_LEVEL`, `VSF_EXTI_MODE_HIGH_LEVEL`.
- **Honest capability**: `vsf_exti_capability_t` reports `support_level_trigger`, `support_edge_trigger`, `support_sw_trigger`, `irq_num`, `channel_mask`, and `irq_channel_mask[irq_num]`. Only set `support_level_trigger = 1` if hardware genuinely supports level detection (e.g. AT32 EXINT is edge-only -> `support_level_trigger = 0`).

## Multi-IRQ Channel Routing

Many MCUs multiplex EXTI lines across multiple NVIC IRQs (e.g. EXTI0..4 dedicated, EXTI5..9 shared, EXTI10..15 shared).
- Parameterize `VSF_HW_EXTI_IRQ_NUM`, `VSF_HW_EXTI0_IRQn_MASK`, and `VSF_HW_EXTI0_IRQn_IRQN` in `device.h`.
- In `config_channels(exti_ptr, channel_mask, cfg_ptr)`:
  1. Assert `!(channel_mask & ~VSF_HW_EXTI_CHANNEL_MASK)`.
  2. Program rising/falling edge polarity registers atomically (`vsf_atom32_op`).
  3. Iterate `exti_ptr->irq[]`; for each IRQ slot whose `irq->channel_mask & channel_mask` is non-zero, store `handler_fn`/`target_ptr` and call `NVIC_SetPriority` + `NVIC_EnableIRQ` (or `NVIC_DisableIRQ` if `handler_fn == NULL`).
- **ISR & `irq_clear`**:
  - Read active status masked by `irq->channel_mask & reg->inten`, clear **only** the handled edge-triggered bits (write-1-to-clear on pending/intsts register), and return the cleared mask.
  - Never clear read-only level bits in `irq_clear()`.
  - Beware shared-IRQ races: do not clear pending bits belonging to other EXTI lines sharing the same NVIC vector unless enabled and owned by this IRQ pass.

## Relationship with GPIO & Dual-Board IRQ

- Pin-to-EXTI port muxing (`SCFG->exintcfg` / `AFIO->EXTICR`) belongs either to GPIO `VSF_GPIO_EXTI` configuration or board pinmux — document clearly which owns mux selection, and keep peripheral clock (`VSF_HW_EN_SCFG`) enabled in `exti_init()`.
- In cross-chip topologies (T2/T3/T4/T5, `SPI + IRQ`), EXTI delivers slave-ready / data-ready edges from the peer MCU to wake an async task or start an SPI transaction. Keep the EXTI callback non-blocking.

## Three-Track Notes

| Track | EXTI Implementation Model |
|---|---|
| `baremetal` | `EXINT` / `EXTI` registers + multi-vector `VSF_MREPEAT` IRQ handlers |
| `rtos_hosted` | `gpio_isr_handler_add()` / `gpio_set_intr_type()`; ISR callback runs in SDK GPIO ISR service (use `*FromISR` / `xPortInIsrContext`, never block) |
| `host_sim` | Virtual edge event over IPC/pipe from peer process (`vsf_sim_exti`); no NVIC, no `REIMPLEMENT_TYPE_*` |

## Verification

```bash
python scripts/check/structure.py --periph exti --side header <path>/exti.h
python scripts/check/structure.py --periph exti --side source <path>/exti.c
python scripts/check/quality.py <path>/exti.c
```
