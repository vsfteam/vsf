// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_gpio_conc_fixed", "main": "gpio_conc_fixed_atomic", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 11", "smoke": true}, {"id": "hal_gpio_conc_current", "main": "gpio_conc_current_rmw", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 11"}]}
// GPIO 读改写（toggle）与 ISR 置位/清零并发：保护区拆分模型
// C 事实基线：gpio_common.c、gpio_template.inc 及各硬件 GPIO 驱动 common 层无 vsf_protect；
// toggle 语义 = 读 outReg → 异或 → 写回（vsf_template_gpio.h:1375）。是否原子由硬件寄存器
// （BSRR/SCR 类单指令写、vsf_atom32_op）或驱动内 vsf_protect（如 vsf_gpio_74hc595.c:35-36）决定。
// 单核 2 上下文：EDA_LOW(线程) < ISR；无保护区 → RMW 读-写窗口可被 ISR 抢占。
module gpio_conc_core {
  const ATOMIC: bool

  pure val PIN: Set[int] = Set(1)
  pure val MASKS: Set[Set[int]] = Set(Set(), Set(0), Set(1), Set(2), Set(0, 1), Set(0, 2), Set(1, 2), Set(0, 1, 2))

  var out: Set[int]
  var saved: Set[int]
  // 线程程序计数器：0 = 空闲，1 = toggle 已读未写
  var lowPc: int
  // 静默覆写已发生（写段基于过期快照）
  var lost: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def flagNot(a: bool): bool = not(a)
  pure def setsEq(a: Set[int], b: Set[int]): bool = a == b
  pure def setsNe(a: Set[int], b: Set[int]): bool = a != b
  pure def intsEq(a: int, b: int): bool = a == b
  pure def flagImplies(a: bool, b: bool): bool = a implies b

  action init =
    all {
      out' = Set(),
      saved' = Set(),
      lowPc' = 0,
      lost' = false,
    }

  // 线程 toggle 读段（无保护区）
  action lowTglRead: bool =
    all {
      flagNot(ATOMIC),
      lowPc == 0,
      lowPc' = 1,
      saved' = out,
      out' = out,
      lost' = lost,
    }

  // 线程 toggle 写段：out' = saved ^ PIN；读后 out 已被 ISR 修改则覆写丢失
  action lowTglWrite: bool = {
    val nextOut = saved.union(PIN).exclude(saved.intersect(PIN))
    all {
      lowPc == 1,
      lowPc' = 0,
      out' = nextOut,
      saved' = saved,
      lost' = flagOr(lost, setsNe(out, saved)),
    }
  }

  // 线程 toggle 原子版（硬件异或寄存器 / 驱动内保护区间）：无读-写窗口
  action lowTglAtomic: bool =
    all {
      ATOMIC,
      lowPc == 0,
      out' = out.union(PIN).exclude(out.intersect(PIN)),
      saved' = saved,
      lowPc' = 0,
      lost' = lost,
    }

  // ISR 置位/清零：单寄存器原子写（BSRR 类），可抢占保护区外线程段
  action isrSet: bool =
    all {
      out' = out.union(PIN),
      saved' = saved, lowPc' = lowPc, lost' = lost,
    }
  action isrClr: bool =
    all {
      out' = out.exclude(PIN),
      saved' = saved, lowPc' = lowPc, lost' = lost,
    }

  action step = any {
    lowTglRead,
    lowTglWrite,
    lowTglAtomic,
    isrSet,
    isrClr,
  }

  // [C-1] 静默覆写：RMW 写段必须基于当前 outReg（读-写窗口内高优写入不得丢失）
  invariant invNoSilentOverwrite = flagNot(lost)

  // [C-2] 形状：快照仅在线程读段持有；out 封域
  invariant invWindowShape =
    flagImplies(intsEq(lowPc, 0), setsEq(saved, Set()))
    and setsEq(out.exclude(Set(0, 1, 2)), Set())

  // [IND]
  invariant invInductive = invNoSilentOverwrite and invWindowShape

  // [WIT] ISR 写入与线程 RMW 窗口交错可达
  invariant noWitConcWindow = not(flagAnd(intsEq(lowPc, 1), setsNe(out, saved)))
}

module gpio_conc_current_rmw {
  import gpio_conc_core(ATOMIC = false).*
}

module gpio_conc_fixed_atomic {
  import gpio_conc_core(ATOMIC = true).*
}
