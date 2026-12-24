// @quint-json {"repo": "vsf", "suite": "hal", "entries": [{"id": "hal_mreq_i2c_state_count_reach", "main": "mrequest_i2c_state_count", "expect": "pass", "step": "stepSmall", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 19"}, {"id": "hal_mreq_i2c_state_count_inv", "main": "mrequest_i2c_state_count", "expect": "pass", "init": "initAllInv", "step": "stepNoop", "invariants": ["invSmallInductive"], "source": "verification_records.md 记录 19"}]}
module mrequest_i2c_state_count {
  import mrequest_i2c_core(MODE = "fixed", MUT_ID = 0).* from "./mrequest_i2c"

  // 小界子模型：禁错误路径/count==0 路径/irq 切换，聚焦两段合并事务主流程
  action stepSmall = any {
    actPassThru,
    actBufferFirst,
    actSecondSeg,
    actHwCplFirst,
    actHwCplFinal,
  }

  // [COUNT-PROBE] 小界状态数比对不变式
  invariant invSmallInductive =
    invInductive
    and not(errLatched)
    and (syncCplCount.in(0.to(1)))
    and (hwState != "first" or bufCnt != 0)
    and (hwState != "second" or bufCnt == 0)
    and (hwState.in(Set("idle", "passthru", "first", "second")))
    and (bufCnt == 0 or hwState.in(Set("idle", "first")))

  // 不变式域枚举
  action initAllInv = {
    nondet bc = oneOf(0.to(3))
    nondet br = oneOf(Set(false, true))
    nondet hs = oneOf(Set("idle", "passthru", "first", "second"))
    nondet hr = oneOf(Set(false, true))
    nondet uc = oneOf(Set(false, true))
    nondet ut = oneOf(Set(false, true))
    nondet sc = oneOf(0.to(1))
    all {
      bufCnt' = bc,
      bufIsRead' = br,
      hwState' = hs,
      hwIsRead' = hr,
      errLatched' = false,
      userIrqCpl' = uc,
      userIrqTx' = ut,
      wireBad' = false,
      busyCorrupt' = false,
      zeroAlias' = false,
      doubleSubmit' = false,
      unmaskedDeliver' = false,
      syncCplCount' = sc,
      invSmallInductive,
    }
  }

  action stepNoop = all {
    bufCnt' = bufCnt, bufIsRead' = bufIsRead,
    hwState' = hwState, hwIsRead' = hwIsRead, errLatched' = errLatched,
    userIrqCpl' = userIrqCpl, userIrqTx' = userIrqTx,
    wireBad' = wireBad, busyCorrupt' = busyCorrupt,
    zeroAlias' = zeroAlias, doubleSubmit' = doubleSubmit,
    unmaskedDeliver' = unmaskedDeliver, syncCplCount' = syncCplCount,
  }
}
