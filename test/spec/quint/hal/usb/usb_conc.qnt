// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_usb_conc_fixed", "main": "usb_conc_fixed_evt_guard", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 16"}, {"id": "hal_usb_conc_current", "main": "usb_conc_current_unguarded", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 16"}]}
// USB 并发：线程重提交 vs 未交付完成事件（保护区拆分 + 请求代次）
// C 事实基线：i_usb_dc_t 无保护区概念；完成事件经 Irq → evthandler 交付（vsf_template_usb.h:325,404）。
// 硬件完成（actHwDone）清忙但事件待交付的窗口内，同端点 ep_transfer_send 重提交将使旧事件误终结新传输。
// usb_evt_t 事件仅携带 (evt, value)（:325-327），无请求代次字段。
module usb_conc_core {
  const GUARD_EVT: bool

  var inited: bool
  var configured: bool
  var xferDir: str        // "none" | "send"
  var bufHeld: bool       // 缓冲区归驱动（armed 或完成事件待交付）
  var evtPending: str     // "none" | "in"
  var inCallback: bool
  // ISR 交付进行中（P1 与 P2 之间）
  var delivering: bool
  // 请求代次：send 递增；完成事件锁定交付时刻的代次
  var ep: int
  var evtEp: int
  // 观察位
  var staleCpl: bool
  var resubWithPending: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def flagNot(a: bool): bool = not(a)
  pure def intsEq(a: int, b: int): bool = a == b
  pure def flagImplies(a: bool, b: bool): bool = a implies b
  pure def intsLt(a: int, b: int): bool = a < b

  action init =
    all {
      inited' = false, configured' = false, xferDir' = "none", bufHeld' = false,
      evtPending' = "none", inCallback' = false, delivering' = false,
      ep' = 0, evtEp' = 0, staleCpl' = false, resubWithPending' = false,
    }

  action actUsbInit: bool =
    all {
      flagNot(inited),
      inited' = true,
      configured' = true,
      xferDir' = "none", bufHeld' = false,
      evtPending' = "none", inCallback' = false, delivering' = delivering,
      ep' = ep, evtEp' = evtEp, staleCpl' = staleCpl, resubWithPending' = resubWithPending,
    }

  // ep_transfer_send：GUARD_EVT=true（推荐契约）时前一完成事件必须已交付
  action actEpSend: bool =
    all {
      inited,
      configured,
      xferDir == "none",
      flagNot(bufHeld),
      intsLt(ep, 3),
      flagOr(evtPending == "none", flagNot(GUARD_EVT)),
      xferDir' = "send",
      bufHeld' = true,
      ep' = ep + 1,
      resubWithPending' = flagOr(resubWithPending, evtPending != "none"),
      inited' = inited, configured' = configured,
      evtPending' = evtPending, inCallback' = inCallback, delivering' = delivering,
      evtEp' = evtEp, staleCpl' = staleCpl,
    }

  // 硬件完成：清忙、置 ON_IN 待交付、锁定代次
  action actHwDone: bool =
    all {
      xferDir == "send",
      flagNot(inCallback),
      xferDir' = "none",
      evtPending' = "in",
      evtEp' = ep,
      inited' = inited, configured' = configured,
      bufHeld' = bufHeld, inCallback' = inCallback, delivering' = delivering,
      ep' = ep, staleCpl' = staleCpl, resubWithPending' = resubWithPending,
    }

  // ISR 交付阶段 1（Irq 内）：硬件级归还缓冲区
  action actDeliverP1: bool =
    all {
      evtPending != "none",
      flagNot(delivering),
      bufHeld' = false,
      delivering' = true,
      inited' = inited, configured' = configured,
      xferDir' = xferDir, evtPending' = evtPending, inCallback' = inCallback,
      ep' = ep, evtEp' = evtEp, staleCpl' = staleCpl, resubWithPending' = resubWithPending,
    }

  // ISR 交付阶段 2：调用 evthandler；代次不符 = 陈旧完成误交付
  action actDeliverP2: bool =
    all {
      evtPending != "none",
      delivering,
      flagNot(inCallback),
      evtPending' = "none",
      inCallback' = true,
      delivering' = false,
      staleCpl' = flagOr(staleCpl, flagNot(intsEq(evtEp, ep))),
      inited' = inited, configured' = configured,
      xferDir' = xferDir, bufHeld' = bufHeld, ep' = ep, evtEp' = evtEp, resubWithPending' = resubWithPending,
    }

  action actCbReturn: bool =
    all {
      inCallback,
      inCallback' = false,
      inited' = inited, configured' = configured,
      xferDir' = xferDir, bufHeld' = bufHeld, evtPending' = evtPending,
      ep' = ep, evtEp' = evtEp, staleCpl' = staleCpl, resubWithPending' = resubWithPending,
      delivering' = delivering,
    }

  action step = any {
    actUsbInit,
    actEpSend,
    actHwDone,
    actDeliverP1,
    actDeliverP2,
    actCbReturn,
  }

  // [UC-1] 交付的完成事件必须属于当前请求（无代次字段时靠「事件未交付前禁止重提交」纪律达成）
  invariant invNoStaleCpl = flagNot(staleCpl)

  // [UC-2] 事件未交付前不得重提交同端点传输（现行无守卫即违例）
  invariant invNoResubmitWithPendingEvt = flagNot(resubWithPending)

  // [UC-3] 缓冲区所有权：armed 或事件待交付期间归驱动（P1 归还时机与事件交付的关系为待裁决项）
  invariant invBufOwnershipStruct =
    flagImplies(bufHeld, flagOr(xferDir != "none", evtPending != "none"))

  // [IND] 保护区拆分下的并发合取
  invariant invInductive =
    invNoStaleCpl and invNoResubmitWithPendingEvt and invBufOwnershipStruct

  // [WIT] 完成事件待交付窗口与新传输并存可达
  invariant noWitUsbConcResub = not(flagAnd(flagAnd(evtPending != "none", xferDir == "send"), intsLt(1, ep)))
}

module usb_conc_current_unguarded {
  import usb_conc_core(GUARD_EVT = false).*
}

module usb_conc_fixed_evt_guard {
  import usb_conc_core(GUARD_EVT = true).*
}
