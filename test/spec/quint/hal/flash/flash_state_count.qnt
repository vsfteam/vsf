// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_flash_state_count_reach", "main": "flash_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 5"}, {"id": "hal_flash_state_count_inv", "main": "flash_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 5"}]}
module flash_state_count {
  import flash_abstract_types.* from "./flash_contract"
  import flash_contract_core(
    P_CAP_UNALIGNED_WRITE = false,
    P_CAP_UNALIGNED_READ = true,
    P_DISABLE_INFLIGHT = "abort",
    P_ALLOW_SYNC_CB = false,
    P_SYNC_ERR_NO_IRQ = true,
    P_REENTER_REJECT = true,
    P_MULTI_NEED_IRQ = true,
    P_BUSY_HONEST = true,
    P_REQUIRE_ERASE_BEFORE_WRITE = true,
    P_STRICT_PRECOND = true,
    P_EPOCH_GUARD = true,
    MUT_ID = 0
  ).* from "./flash_contract"

  action stepSmall = any {
    actInit,
    actFini,
    actEnableStep,
    actDisableStep,
    actSubmitErase,
    actSubmitWrite,
    actSubmitRead,
    actOpStepOk,
    actOpStepErr,
  }

  invariant invSmallInductive =
    invInductive
    and not(irqErase) and not(irqWrite) and not(irqRead) and not(irqErr)
    and lastEv == "none"
    and not(inCallback)
    and not(lastCbResubmit)
    and (lastReject implies life == "enabled")

  action initAllInv = {
    nondet l = oneOf(Set("uninit", "inited", "enabling", "enabled", "disabling"))
    nondet s0 = oneOf(Set("erased", "written", "corrupt"))
    nondet s1 = oneOf(Set("erased", "written", "corrupt"))
    nondet os = oneOf(Set("idle", "active", "done_cpl", "done_err", "aborted"))
    nondet ot = oneOf(Set("none", "erase", "write", "read"))
    nondet cur = oneOf(0.to(NUM_SECTORS))
    nondet endS = oneOf(0.to(NUM_SECTORS))
    nondet multi = oneOf(Set(false, true))
    nondet ep = oneOf(0.to(2))
    nondet rej = oneOf(Set(false, true))
    all {
      life' = l,
      inited' = (l != "uninit"),
      sec0' = s0,
      sec1' = s1,
      opState' = os,
      opType' = ot,
      opCurSec' = cur,
      opEndSec' = endS,
      opMulti' = multi,
      bufOwned' = (os == "active" and ot.in(Set("write", "read"))),
      inCallback' = false,
      irqErase' = false,
      irqWrite' = false,
      irqRead' = false,
      irqErr' = false,
      lastEv' = "none",
      reqEpoch' = ep,
      stalePending' = false,
      staleEpoch' = 0,
      lastReject' = rej,
      lastCbResubmit' = false,
      syncCbHappened' = false,
      paramViolation' = false,
      bufViolation' = false,
      irqViolation' = false,
      busyViolation' = false,
      eraseOrderViolation' = false,
      disableLeakViolation' = false,
      staleViolation' = false,
      stepRefines' = true,
      cur <= endS,
      (os == "active" implies l == "enabled"),
      (l == "uninit" implies (os == "idle" and ot == "none" and cur == 0 and endS == 0 and not(multi) and ep == 0 and not(rej))),
      ((os == "idle") iff (ot == "none")),
      (os == "idle" implies (cur == 0 and endS == 0 and not(multi) and ep == 0)),
      (os != "idle" implies (endS >= 1 and ep.in(Set(1, 2)))),
      (os == "active" implies cur < endS),
      (os == "done_cpl" implies cur == endS),
      (os == "aborted" implies cur == endS),
      (os == "done_err" implies cur < endS),
      (multi implies endS == 2),
      (rej implies l == "enabled"),
    }
  }

  action stepNoop = all {
    life' = life, inited' = inited, sec0' = sec0, sec1' = sec1,
    opState' = opState, opType' = opType, opCurSec' = opCurSec, opEndSec' = opEndSec, opMulti' = opMulti,
    bufOwned' = bufOwned, inCallback' = inCallback,
    irqErase' = irqErase, irqWrite' = irqWrite, irqRead' = irqRead, irqErr' = irqErr,
    lastEv' = lastEv, reqEpoch' = reqEpoch, stalePending' = stalePending, staleEpoch' = staleEpoch,
    lastReject' = lastReject, lastCbResubmit' = lastCbResubmit,
    syncCbHappened' = syncCbHappened, paramViolation' = paramViolation,
    bufViolation' = bufViolation, irqViolation' = irqViolation,
    busyViolation' = busyViolation, eraseOrderViolation' = eraseOrderViolation,
    disableLeakViolation' = disableLeakViolation, staleViolation' = staleViolation,
    stepRefines' = stepRefines,
  }
}
