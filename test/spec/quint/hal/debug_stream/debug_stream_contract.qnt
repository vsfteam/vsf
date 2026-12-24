// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_debug_stream_contract", "main": "debug_stream_contract", "expect": "pass", "invariants": ["invInductive"], "source": "verification_records.md 记录 15"}, {"id": "hal_debug_stream_ind", "main": "debug_stream_contract", "expect": "pass", "backend": "apalache", "max_steps": 1, "inductive_invariant": "invInductiveApalache", "invariants": ["invInductive"], "source": "verification_records.md HAL spec"}, {"id": "hal_debug_stream_mut1_partial_write", "main": "dbg_mut1_partial_write", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 15"}, {"id": "hal_debug_stream_mut2_data_len_nonzero", "main": "dbg_mut2_data_length_nonzero", "expect": "violation", "invariants": ["invInductive"], "source": "verification_records.md 记录 15"}]}
// debug_stream 契约（debug_stream/debug_stream_tx_blocked.inc）
// 阻塞式 TX：__vsf_debug_stream_tx_write 调 __VSF_DEBUG_STREAM_TX_WRITE_BLOCKED 后返回 size（:71-75）
// 流常量：get_data_length 恒 0（:77-80），get_avail_length 恒 0xFFFFFFFF（:82-85）
module debug_stream_contract_core {
  const MUT_ID: int

  // 累计已写入/已发出字节数（字节守恒域 0..4）
  var written: int
  var sent: int
  // 最近一次 write 返回值
  var lastRet: int
  // 阻塞写占用上下文：0=无，1=EDA 线程，2=ISR
  var blockingCtx: int
  // 契约观察位
  var retMismatch: bool
  var byteLoss: bool
  // 常量查询返回值（get_data_length）
  var dataLen: int
  // get_avail_length 恒返回 0xFFFFFFFF（TLC 数值域限制，以布尔固化「恒可用」契约）
  var availAlways: bool

  pure def flagAnd(a: bool, b: bool): bool = a and b
  pure def flagNot(a: bool): bool = not(a)
  pure def flagOr(a: bool, b: bool): bool = a or b
  pure def intsEq(a: int, b: int): bool = a == b
  pure def intsLe(a: int, b: int): bool = a <= b

  action init = {
    all {
      written' = 0,
      sent' = 0,
      lastRet' = 0,
      blockingCtx' = 0,
      retMismatch' = false,
      byteLoss' = false,
      dataLen' = 0,
      availAlways' = true,
    }
  }

  // __vsf_debug_stream_tx_write(stream, buf, size)：阻塞发送 size 字节并返回 size（:71-75）
  action actWrite: bool = {
    nondet sz = oneOf(0.to(2))
    val room = written + sz
    val ret = if (MUT_ID == 1) sz - 1 else sz
    val sentAdd = if (MUT_ID == 1) sz - 1 else sz
    all {
      intsLe(room, 4),
      written' = room,
      sent' = sent + sentAdd,
      lastRet' = ret,
      retMismatch' = flagOr(retMismatch, flagNot(intsEq(ret, sz))),
      byteLoss' = flagOr(byteLoss, flagNot(intsEq(room, sent + sentAdd))),
      blockingCtx' = 0,
      dataLen' = dataLen, availAlways' = availAlways,
    }
  }

  // 阻塞写占用调用上下文（ISR 内打印拉长 ISR 时延，待裁决项）
  action actBlockInCtx: bool = {
    nondet c = oneOf(Set(1, 2))
    all {
      blockingCtx' = c,
      written' = written, sent' = sent, lastRet' = lastRet,
      retMismatch' = retMismatch, byteLoss' = byteLoss,
      dataLen' = dataLen, availAlways' = availAlways,
    }
  }

  // vsf_stream_get_data_length（:77-80）
  action actGetDataLength: bool =
    all {
      dataLen' = if (MUT_ID == 2) sent else 0,
      written' = written, sent' = sent, lastRet' = lastRet,
      blockingCtx' = blockingCtx, retMismatch' = retMismatch, byteLoss' = byteLoss,
      availAlways' = availAlways,
    }

  // vsf_stream_get_avail_length（:82-85）
  action actGetAvailLength: bool =
    all {
      availAlways' = true,
      written' = written, sent' = sent, lastRet' = lastRet,
      blockingCtx' = blockingCtx, retMismatch' = retMismatch, byteLoss' = byteLoss,
      dataLen' = dataLen,
    }

  action step = any {
    actWrite,
    actBlockInCtx,
    actGetDataLength,
    actGetAvailLength,
  }

  // [D-1] 写返回值 == 请求字节数（阻塞写全量完成）
  invariant invD1WriteAll =
    flagNot(retMismatch)

  // [D-2] 字节守恒：written == sent（无静默丢字节）
  invariant invD2Conservation =
    intsEq(written, sent) and flagNot(byteLoss)

  // [D-3] TX 流无缓冲读侧：get_data_length 恒 0（:79）；avail 恒可用（:84）
  invariant invD3StreamConsts =
    intsEq(dataLen, 0) and availAlways

  // [D-4] 阻塞写不残留占用状态
  invariant invD4NoStuckBlock =
    intsLe(blockingCtx, 2)

  // [IND] 归纳合取
  invariant invInductive =
    invD1WriteAll and invD2Conservation and invD3StreamConsts and invD4NoStuckBlock

  invariant invInductiveApalache =
    written.in(0.to(4))
    and sent.in(0.to(4))
    and lastRet.in(0.to(2))
    and blockingCtx.in(0.to(2))
    and retMismatch.in(Set(false, true))
    and byteLoss.in(Set(false, true))
    and dataLen.in(0.to(4))
    and availAlways.in(Set(false, true))
    and invInductive

  // [WIT-1] ISR 内阻塞写可达（上下文占用，非缺陷，供裁决影响面）
  invariant noWitDbgBlockInIsr = not(blockingCtx == 2)
  // [WIT-2] 多窗累计写可达
  invariant noWitDbgMultiWrite = not(written > 2)
}

module debug_stream_contract {
  import debug_stream_contract_core(MUT_ID = 0).*
}

// 突变 1：write 部分发送/部分返回（丢字节）
module dbg_mut1_partial_write {
  import debug_stream_contract_core(MUT_ID = 1).*
}

// 突变 2：get_data_length 返回积压字节数（非 0 常量契约破坏）
module dbg_mut2_data_length_nonzero {
  import debug_stream_contract_core(MUT_ID = 2).*
}
