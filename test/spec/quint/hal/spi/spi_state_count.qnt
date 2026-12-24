// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_spi_state_count_reach", "main": "spi_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 1"}, {"id": "hal_spi_state_count_inv", "main": "spi_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 1"}]}
module spi_state_count {
  import spi_abstract_bus_types.* from "./spi_abstract_bus"
  import spi_contract_core(
    P_CANCEL_MODE = "sync_complete", P_REENTER_REJECT = true, P_DISABLE_INFLIGHT = "must_cancel",
    P_FORBID_MIXED_IRQ = true, P_ALLOW_SYNC_CB = false, P_ALLOW_COUNT_ZERO = false,
    P_ALLOW_BOTH_NULL = false, P_EPOCH_GUARD = true, MUT_ID = 0
  ).* from "./spi_contract"

  // [COUNT-PROBE] 小界子模型：固定 IRQ 与观测位，比较可达态与满足归纳不变式态
  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actCsToggle,
    actFifoTransfer,
    actRequestTransfer,
    actTransferStep,
    actTransferErr,
    actCancelTransfer,
    actLateEvent,
  }

  // [COUNT-INV] 小界精确归纳不变式
  invariant invSmallInductive =
    invInductive
    and not(irqCpl) and not(irqTxCpl) and not(irqFifo) and not(irqErr)
    and lastEv.in(Set("none", "fifo"))
    and not(lastReject) and not(lastCbResubmit)
    and (reqState == "none" implies reqEpoch == 0)
    and (reqState != "none" implies reqEpoch.in(Set(1, 2)))
    and (reqState == "done_cpl" implies (transferred == reqCount and reqCount > 0))
    and (reqState.in(Set("done_err", "cancelled")) implies reqCount > 0)
    and (not(softCs) implies (csActive == (reqState == "active")))

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet scs = oneOf(Set(false, true))
    nondet cs = oneOf(Set(false, true))
    nondet tf = oneOf(0.to(SPI_FIFO_CAP))
    nondet rf = oneOf(0.to(SPI_FIFO_CAP))
    nondet rs = oneOf(Set("none", "active", "done_cpl", "done_err", "cancelled"))
    nondet rc = oneOf(0.to(SPI_MAX_COUNT))
    nondet tr = oneOf(0.to(SPI_MAX_COUNT))
    nondet ev = oneOf(Set("none", "fifo"))
    nondet ep = oneOf(0.to(2))
    nondet sp = oneOf(Set(false, true))
    nondet sep = oneOf(0.to(2))
    all {
      life' = l, inited' = (l != "uninit"), softCs' = scs, csActive' = cs,
      txFifo' = tf, rxFifo' = rf,
      reqState' = rs, reqCount' = rc, transferred' = tr, reportedCount' = tr,
      bufOwned' = (rs == "active"),
      irqCpl' = false, irqTxCpl' = false, irqFifo' = false, irqErr' = false,
      lastEv' = ev, reqEpoch' = ep, stalePending' = sp, staleEpoch' = sep,
      lastReject' = false, lastCbResubmit' = false,
      syncCbHappened' = false, bufViolation' = false, irqViolation' = false,
      paramViolation' = false, countViolation' = false, staleViolation' = false, stepRefines' = true,
      (rs == "active" implies l == "enabled"),
      0 <= tr and tr <= rc,
      (rs == "active" implies (tr < rc and rc > 0 and ep.in(Set(1, 2)))),
      (rs == "none" implies (rc == 0 and tr == 0 and ep == 0)),
      (rs != "none" implies ep.in(Set(1, 2))),
      (rs == "done_cpl" implies (tr == rc and rc > 0)),
      (rs.in(Set("done_err", "cancelled")) implies rc > 0),
      (not(scs) implies (cs == (rs == "active"))),
      (not(sp) implies sep == 0),
      (sp implies (sep.in(Set(1, 2)) and l == "enabled")),
      (l == "uninit" implies (not(scs) and not(cs) and tf == 0 and rf == 0 and rs == "none" and rc == 0 and tr == 0 and ev == "none" and ep == 0 and not(sp) and sep == 0)),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited, softCs' = softCs, csActive' = csActive,
    txFifo' = txFifo, rxFifo' = rxFifo,
    reqState' = reqState, reqCount' = reqCount, transferred' = transferred, reportedCount' = reportedCount, bufOwned' = bufOwned,
    irqCpl' = irqCpl, irqTxCpl' = irqTxCpl, irqFifo' = irqFifo, irqErr' = irqErr,
    lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    syncCbHappened' = syncCbHappened, bufViolation' = bufViolation, irqViolation' = irqViolation,
    paramViolation' = paramViolation, countViolation' = countViolation, staleViolation' = staleViolation, stepRefines' = stepRefines,
  }
}
