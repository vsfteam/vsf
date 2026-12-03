module vsf_list_core {
  const MUT: str
  const ENV: str
  const MAXOPS: int

  pure val SN = 3
  pure val SL = 2
  pure val HQ = 3
  pure val TQ = 4

  type St = {
    sNxt: int -> int,
    sHead: int -> int,
    dNext: int -> int,
    dPrev: int -> int,
    dHead: int -> int,
    dTail: int -> int,
    refS: int -> List[int],
    refQ: List[int],
    refD: int -> List[int],
    epoch: int -> int,
    pushEpoch: int -> int,
    ret: int,
    retExp: int,
    fList: int,
    fNxt: int,
    visiting: bool,
    cur: int,
    visit: List[int],
    foreachStage: int,
    ops: int,
  }

  var st: St

  pure val NEG: int = -1

  action init = all {
    st' = {
      sNxt: 0.to(TQ).mapBy(_ => NEG),
      sHead: 0.to(SL - 1).mapBy(_ => NEG),
      dNext: 0.to(SN - 1).mapBy(_ => NEG),
      dPrev: 0.to(SN - 1).mapBy(_ => NEG),
      dHead: 0.to(SL - 1).mapBy(_ => NEG),
      dTail: 0.to(SL - 1).mapBy(_ => NEG),
      refS: 0.to(SL - 1).mapBy(_ => []),
      refQ: [],
      refD: 0.to(SL - 1).mapBy(_ => []),
      epoch: 0.to(SL - 1).mapBy(_ => 0),
      pushEpoch: 0.to(SL - 1).mapBy(_ => 0),
      ret: NEG,
      retExp: NEG,
      fList: 0,
      fNxt: NEG,
      visiting: false,
      cur: NEG,
      visit: [],
      foreachStage: 0,
      ops: 0,
    },
  }

  pure def sameList(a: List[int], b: List[int]): bool =
    a.length() == b.length() and 0.to(a.length() - 1).forall(k => a[k] == b[k])

  pure def walkBounded(s: St, h: int, useD: bool): List[int] = {
    val r = range(0, SN + 3).foldl({ cur: h, out: [] }, (acc, k) => {
      if (acc.cur == NEG) acc
      else {
        val nx = if (useD) s.dNext.get(acc.cur) else s.sNxt.get(acc.cur)
        { cur: nx, out: acc.out.append(acc.cur) }
      }
    })
    r.out
  }

  pure def dropHead(l: List[int]): List[int] =
    range(1, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def dropLast(l: List[int]): List[int] =
    range(0, l.length() - 1).foldl([], (acc, k) => acc.append(l[k]))

  pure def fromIdx(l: List[int], p: int): List[int] =
    range(p, l.length()).foldl([], (acc, k) => acc.append(l[k]))

  pure def headIdx(l: List[int], p: int): List[int] =
    range(0, p).foldl([], (acc, k) => acc.append(l[k]))

  pure def insertAt(l: List[int], p: int, x: int): List[int] =
    headIdx(l, p).append(x).concat(fromIdx(l, p))

  pure def removeOne(l: List[int], x: int): List[int] =
    range(0, l.length()).foldl([], (acc, k) =>
      if (l[k] == x and range(0, k).foldl(true, (seen, j) => seen and l[j] != x)) acc
      else acc.append(l[k]))

  pure def idxOf(l: List[int], x: int): int =
    range(0, l.length()).foldl(l.length(), (acc, k) =>
      if (l[k] == x and acc == l.length()) k else acc)

  pure def qSeq(s: St): List[int] = walkBounded(s, s.sNxt.get(HQ), false)

  pure def sInSeq(l: List[int], i: int): bool =
    l.foldl(false, (a, x) => a or x == i)

  pure def sInChain(s: St, i: int): bool =
    0.to(SL - 1).exists(l => sInSeq(s.refS.get(l), i)) or sInSeq(s.refQ, i)

  pure def dInList(s: St, l: int, i: int): bool = sInSeq(s.refD.get(l), i)

  pure def sUnlinkedChk(s: St, i: int): bool = not(sInChain(s, i)) or ENV == "bad_slink"

  pure def dUnlinkedChk(s: St, i: int): bool =
    0.to(SL - 1).forall(l => not(dInList(s, l, i))) or ENV == "bad_dadd"

  pure def dRemoveMember(s: St, l: int, i: int): St = {
    val nx = s.dNext.get(i)
    val prv = s.dPrev.get(i)
    val dn0 = s.dNext.set(i, NEG)
    val dp0 = s.dPrev.set(i, NEG)
    {
      ...s,
      dNext: if (prv != NEG) dn0.set(prv, nx) else dn0,
      dPrev: if (nx != NEG) dp0.set(nx, prv) else dp0,
      dHead: if (prv == NEG) s.dHead.set(l, nx) else s.dHead,
      dTail: if (nx == NEG) s.dTail.set(l, prv) else s.dTail,
      refD: s.refD.set(l, removeOne(s.refD.get(l), i)),
    }
  }

  pure def removeImpStale(s: St, l: int, i: int): St = {
    val nx = s.dNext.get(i)
    val prv = s.dPrev.get(i)
    val dn0 = s.dNext.set(i, NEG)
    val dp0 = s.dPrev.set(i, NEG)
    {
      ...s,
      dNext: if (prv != NEG) dn0.set(prv, nx) else dn0,
      dPrev: if (nx != NEG) dp0.set(nx, prv) else dp0,
      dHead: if (prv == NEG) s.dHead.set(l, nx) else s.dHead,
      dTail: if (nx == NEG) s.dTail.set(l, prv) else s.dTail,
    }
  }

  pure def refOut(old: int, out: int): int =
    if (MUT == "alias_ref") old else out

  pure def postForeach(s: St): int =
    if (s.foreachStage == 1) 2 else s.foreachStage

  action sInit(l: int): bool = all {
    st.ops < MAXOPS,
    not(st.visiting),
    st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
      sHead: st.sHead.set(l, NEG), refS: st.refS.set(l, []),
      epoch: st.epoch.set(l, st.epoch.get(l) + 1) },
  }

  action stackInit(l: int): bool = all {
    st.ops < MAXOPS,
    not(st.visiting),
    if (MUT == "stack_init_stale") {
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        epoch: st.epoch.set(l, st.epoch.get(l) + 1) }
    } else {
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sHead: st.sHead.set(l, NEG), refS: st.refS.set(l, []),
        epoch: st.epoch.set(l, st.epoch.get(l) + 1) }
    },
  }

  action sInsert(l: int, i: int): bool = {
    val free = sUnlinkedChk(st, i)
    val len = st.refS.get(l).length()
    nondet p = oneOf(0.to(len))
    val prevPtr = if (p == 0) NEG else st.refS.get(l)[p - 1]
    val nxtPtr = if (p == len) NEG else st.refS.get(l)[p]
    val sN = if (p == 0) st.sNxt.set(i, nxtPtr) else st.sNxt.set(prevPtr, i).set(i, nxtPtr)
    val hN = if (p == 0) st.sHead.set(l, i) else st.sHead
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sNxt: sN,
        sHead: hN,
        refS: st.refS.set(l, insertAt(st.refS.get(l), p, i)),
        pushEpoch: st.pushEpoch.set(l, st.epoch.get(l)) },
    }
  }

  action sAppend(l: int, i: int): bool = {
    val free = sUnlinkedChk(st, i)
    val len = st.refS.get(l).length()
    val last = if (len == 0) NEG else st.refS.get(l)[len - 1]
    val sN = if (last == NEG) st.sNxt.set(i, NEG) else st.sNxt.set(last, i).set(i, NEG)
    val hN = if (last == NEG) st.sHead.set(l, i) else st.sHead
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sNxt: sN, sHead: hN,
        refS: st.refS.set(l, st.refS.get(l).append(i)),
        pushEpoch: st.pushEpoch.set(l, st.epoch.get(l)) },
    }
  }

  action sRemove(l: int, i: int): bool = {
    val member = sInSeq(st.refS.get(l), i)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      member or ENV == "bad_slink",
      if (member) {
        val p = idxOf(st.refS.get(l), i)
        val prevPtr = if (p == 0) NEG else st.refS.get(l)[p - 1]
        val nxtPtr = if (p == st.refS.get(l).length() - 1) NEG else st.refS.get(l)[p + 1]
        val sN = if (p == 0) st.sNxt.set(i, NEG) else st.sNxt.set(prevPtr, nxtPtr).set(i, NEG)
        val hN = if (p == 0) st.sHead.set(l, nxtPtr) else st.sHead
        st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
          sNxt: sN, sHead: hN,
          refS: st.refS.set(l, removeOne(st.refS.get(l), i)),
          ret: refOut(st.ret, i), retExp: i }
      } else {
        st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st), ret: refOut(st.ret, NEG), retExp: NEG }
      }
    }
  }

  action qEnq(i: int): bool = {
    val free = sUnlinkedChk(st, i)
    val last = st.sNxt.get(TQ)
    val sN = if (last == NEG) st.sNxt.set(HQ, i).set(TQ, i).set(i, NEG)
      else st.sNxt.set(last, i).set(TQ, i).set(i, NEG)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sNxt: sN,
        refQ: st.refQ.append(i) },
    }
  }

  action qDeq(): bool = {
    val out = st.sNxt.get(HQ)
    val nh = if (out == NEG) NEG else st.sNxt.get(out)
    val sN = if (out == NEG) st.sNxt
      else if (nh == NEG) st.sNxt.set(HQ, NEG).set(out, NEG).set(TQ, NEG)
      else st.sNxt.set(HQ, nh).set(out, NEG)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sNxt: sN,
        refQ: if (out == NEG) st.refQ else dropHead(st.refQ),
        ret: refOut(st.ret, out), retExp: out },
    }
  }

  action qPeek(): bool = {
    val out = st.sNxt.get(HQ)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        ret: refOut(st.ret, out), retExp: out },
    }
  }

  action qAddHead(i: int): bool = {
    val free = sUnlinkedChk(st, i)
    val first = st.sNxt.get(HQ)
    val sN = if (first == NEG) st.sNxt.set(i, NEG).set(HQ, i).set(TQ, i)
      else st.sNxt.set(i, first).set(HQ, i)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sNxt: sN,
        refQ: [i].concat(st.refQ) },
    }
  }

  action sPush(l: int, i: int): bool = {
    val free = sUnlinkedChk(st, i)
    val oldHead = st.sHead.get(l)
    val sN = if (oldHead == NEG) st.sNxt.set(i, NEG) else st.sNxt.set(i, oldHead)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sNxt: sN, sHead: st.sHead.set(l, i),
        refS: st.refS.set(l, [i].concat(st.refS.get(l))),
        pushEpoch: st.pushEpoch.set(l, st.epoch.get(l)) },
    }
  }

  action sPop(l: int): bool = {
    val out = st.sHead.get(l)
    val sN = if (out == NEG) st.sNxt else st.sNxt.set(out, NEG)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      st' = { ...st, ops: st.ops + 1, foreachStage: postForeach(st),
        sHead: if (out == NEG) st.sHead else st.sHead.set(l, st.sNxt.get(out)),
        sNxt: sN,
        refS: st.refS.set(l, if (out == NEG) st.refS.get(l) else dropHead(st.refS.get(l))),
        ret: refOut(st.ret, out), retExp: out },
    }
  }

  action foreachInit(l: int): bool = all {
    st.ops < MAXOPS,
    not(st.visiting),
    st' = { ...st, ops: st.ops + 1,
      visiting: true, cur: st.sHead.get(l),
      fNxt: if (st.sHead.get(l) == NEG) NEG else st.sNxt.get(st.sHead.get(l)),
      visit: [], fList: l },
  }

  action foreachStep(): bool = {
    val cur = st.cur
    val hd = st.sHead.get(st.fList)
    val nx = if (MUT == "foreach_stuck")
      if (hd == NEG) NEG else st.sNxt.get(hd)
    else
      st.fNxt
    all {
      st.visiting,
      cur != NEG,
      st.visit.length() <= SN,
      st' = { ...st, ops: st.ops + 1,
        visit: st.visit.append(cur),
        cur: nx,
        fNxt: if (nx == NEG) NEG else st.sNxt.get(nx) },
    }
  }

  action foreachEnd(): bool = all {
    st.visiting,
    st.cur == NEG,
    st' = { ...st, ops: st.ops + 1,
      visiting: false, cur: NEG, fNxt: NEG, visit: [], fList: 0,
      foreachStage: if (st.foreachStage == 0 and st.visit.length() >= 2) 1 else st.foreachStage },
  }

  action dInit(l: int): bool = all {
    st.ops < MAXOPS,
    not(st.visiting),
    st' = { ...st, ops: st.ops + 1,
      dHead: st.dHead.set(l, NEG), dTail: st.dTail.set(l, NEG),
      refD: st.refD.set(l, []) },
  }

  action dAddHead(l: int, i: int): bool = {
    val free = dUnlinkedChk(st, i)
    val old = st.dHead.get(l)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1,
        dNext: st.dNext.set(i, old),
        dPrev: if (old == NEG) st.dPrev.set(i, NEG) else st.dPrev.set(i, NEG).set(old, i),
        dHead: st.dHead.set(l, i),
        dTail: if (old == NEG) st.dTail.set(l, i) else st.dTail,
        refD: st.refD.set(l, [i].concat(st.refD.get(l))) },
    }
  }

  action dAddTail(l: int, i: int): bool = {
    val free = dUnlinkedChk(st, i)
    val old = st.dTail.get(l)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      st' = { ...st, ops: st.ops + 1,
        dPrev: st.dPrev.set(i, old),
        dNext: if (old == NEG) st.dNext.set(i, NEG) else st.dNext.set(i, NEG).set(old, i),
        dTail: st.dTail.set(l, i),
        dHead: if (old == NEG) st.dHead.set(l, i) else st.dHead,
        refD: st.refD.set(l, st.refD.get(l).append(i)) },
    }
  }

  action dInsAfter(l: int, p: int, i: int): bool = {
    val free = dUnlinkedChk(st, i)
    val pOk = dInList(st, l, p) or ENV == "bad_ref"
    val nx = st.dNext.get(p)
    val ipos = idxOf(st.refD.get(l), p) + 1
    val dn = if (nx == NEG) st.dNext.set(p, i).set(i, NEG) else st.dNext.set(p, i).set(i, nx)
    val dp = if (nx == NEG) st.dPrev.set(i, p) else st.dPrev.set(i, p).set(nx, i)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      pOk,
      st' = { ...st, ops: st.ops + 1,
        dNext: dn, dPrev: dp,
        dTail: if (nx == NEG) st.dTail.set(l, i) else st.dTail,
        refD: st.refD.set(l, insertAt(st.refD.get(l), ipos, i)) },
    }
  }

  action dInsBefore(l: int, n: int, i: int): bool = {
    val free = dUnlinkedChk(st, i)
    val nOk = dInList(st, l, n) or ENV == "bad_ref"
    val prv = st.dPrev.get(n)
    val ipos = idxOf(st.refD.get(l), n)
    val dp = if (prv == NEG) st.dPrev.set(n, i).set(i, NEG) else st.dPrev.set(n, i).set(i, prv)
    val dn = if (prv == NEG) st.dNext.set(i, n) else st.dNext.set(i, n).set(prv, i)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      free,
      nOk,
      st' = { ...st, ops: st.ops + 1,
        dNext: dn, dPrev: dp,
        dHead: if (prv == NEG) st.dHead.set(l, i) else st.dHead,
        refD: st.refD.set(l, insertAt(st.refD.get(l), ipos, i)) },
    }
  }

  action dRemove(l: int, i: int): bool = {
    val member = dInList(st, l, i)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      member or ENV == "bad_dremove",
      if (member) {
        val s1 = dRemoveMember(st, l, i)
        st' = { ...s1, ops: st.ops + 1,
          ret: refOut(st.ret, i), retExp: i }
      } else {
        val s1 = removeImpStale(st, l, i)
        st' = { ...s1, ops: st.ops + 1, ret: refOut(st.ret, NEG), retExp: NEG }
      }
    }
  }

  action dRmHead(l: int): bool = {
    val out = st.dHead.get(l)
    val nx = if (out == NEG) NEG else st.dNext.get(out)
    val s1 = if (out == NEG) st else dRemoveMember(st, l, out)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      st' = { ...s1, ops: st.ops + 1,
        ret: refOut(st.ret, out), retExp: out },
    }
  }

  action dRmTail(l: int): bool = {
    val out = st.dTail.get(l)
    val s1 = if (out == NEG) st else dRemoveMember(st, l, out)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      st' = { ...s1, ops: st.ops + 1,
        ret: refOut(st.ret, out), retExp: out },
    }
  }

  action dRmAfter(l: int, n: int): bool = {
    val nx = st.dNext.get(n)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      dInList(st, l, n),
      if (nx == NEG) {
        st' = { ...st, ops: st.ops + 1, ret: refOut(st.ret, NEG), retExp: NEG }
      } else if (MUT == "rm_after_wrong"
          and 0.to(SN - 1).exists(k => not(dInList(st, l, k)))) {
        nondet j = oneOf(0.to(SN - 1).filter(k => not(dInList(st, l, k))))
        val s1 = removeImpStale(st, l, j)
        st' = { ...s1, ops: st.ops + 1, ret: refOut(st.ret, nx), retExp: nx }
      } else {
        val s1 = dRemoveMember(st, l, nx)
        st' = { ...s1, ops: st.ops + 1,
          ret: refOut(st.ret, nx), retExp: nx }
      }
    }
  }

  action dRmBefore(l: int, n: int): bool = {
    val prv = st.dPrev.get(n)
    all {
      st.ops < MAXOPS,
      not(st.visiting),
      dInList(st, l, n),
      if (prv == NEG) {
        st' = { ...st, ops: st.ops + 1, ret: refOut(st.ret, NEG), retExp: NEG }
      } else {
        val s1 = dRemoveMember(st, l, prv)
        st' = { ...s1, ops: st.ops + 1,
          ret: refOut(st.ret, prv), retExp: prv }
      }
    }
  }

  action drainStep(): bool = all {
    not(st.visiting) or ENV != "clean",
    {
      val s0 = st.refS.get(0).length() > 0
      val s1 = st.refS.get(1).length() > 0
      val q = st.refQ.length() > 0
      val d0 = st.refD.get(0).length() > 0
      val d1 = st.refD.get(1).length() > 0
      nondet t = oneOf(Set("s0", "s1", "q", "d0", "d1").filter(k =>
        (k == "s0" and s0) or (k == "s1" and s1) or (k == "q" and q)
          or (k == "d0" and d0) or (k == "d1" and d1)))
      if (t == "q") {
        val out = st.sNxt.get(HQ)
        val nh = if (out == NEG) NEG else st.sNxt.get(out)
        val sN = if (nh == NEG) st.sNxt.set(HQ, NEG).set(out, NEG).set(TQ, NEG)
          else st.sNxt.set(HQ, nh).set(out, NEG)
        all {
          out != NEG,
          st' = { ...st, sNxt: sN, refQ: dropHead(st.refQ) }
        }
      } else if (t == "s0" or t == "s1") {
        val l = if (t == "s0") 0 else 1
        val out = st.sHead.get(l)
        all {
          out != NEG,
          st' = { ...st,
            sHead: st.sHead.set(l, st.sNxt.get(out)),
            sNxt: st.sNxt.set(out, NEG),
            refS: st.refS.set(l, dropHead(st.refS.get(l))) }
        }
      } else {
        val l = if (t == "d0") 0 else 1
        val out = st.dHead.get(l)
        if (out == NEG) {
          all { false, st' = st }
        } else {
          val s1 = dRemoveMember(st, l, out)
          all {
            st' = { ...s1 }
          }
        }
      }
    }
  }

  action step = any {
    sInit(0), sInit(1),
    stackInit(0), stackInit(1),
    sInsert(0, 0), sInsert(0, 1), sInsert(0, 2),
    sInsert(1, 0), sInsert(1, 1), sInsert(1, 2),
    sAppend(0, 0), sAppend(0, 1), sAppend(0, 2),
    sAppend(1, 0), sAppend(1, 1), sAppend(1, 2),
    sRemove(0, 0), sRemove(0, 1), sRemove(0, 2),
    sRemove(1, 0), sRemove(1, 1), sRemove(1, 2),
    qEnq(0), qEnq(1), qEnq(2),
    qDeq, qPeek, qAddHead(0), qAddHead(1), qAddHead(2),
    sPush(0, 0), sPush(0, 1), sPush(0, 2),
    sPush(1, 0), sPush(1, 1), sPush(1, 2),
    sPop(0), sPop(1),
    foreachInit(0), foreachInit(1),
    foreachStep, foreachEnd,
    dInit(0), dInit(1),
    dAddHead(0, 0), dAddHead(0, 1), dAddHead(0, 2),
    dAddHead(1, 0), dAddHead(1, 1), dAddHead(1, 2),
    dAddTail(0, 0), dAddTail(0, 1), dAddTail(0, 2),
    dAddTail(1, 0), dAddTail(1, 1), dAddTail(1, 2),
    dInsAfter(0, 0, 1), dInsAfter(0, 1, 2),
    dInsAfter(1, 0, 1), dInsAfter(1, 1, 0),
    dInsBefore(0, 1, 0), dInsBefore(0, 2, 1),
    dInsBefore(1, 0, 1), dInsBefore(1, 2, 0),
    dRemove(0, 0), dRemove(0, 1), dRemove(0, 2),
    dRemove(1, 0), dRemove(1, 1), dRemove(1, 2),
    dRmHead(0), dRmHead(1), dRmTail(0), dRmTail(1),
    dRmAfter(0, 0), dRmAfter(0, 1), dRmAfter(0, 2),
    dRmAfter(1, 0), dRmAfter(1, 1), dRmAfter(1, 2),
    dRmBefore(0, 1), dRmBefore(0, 2),
    dRmBefore(1, 0), dRmBefore(1, 2),
    drainStep,
  }

  val invSlistStruct = all {
    0.to(SL - 1).forall(l => all {
      sameList(walkBounded(st, st.sHead.get(l), false), st.refS.get(l)),
      st.refS.get(l).length() <= SN,
    }),
    sameList(qSeq(st), st.refQ),
    0.to(SN - 1).forall(i => all {
      range(0, (SL - 1) + 1).foldl(0, (a, l) => a + st.refS.get(l).foldl(0, (b, x) => if (x == i) b + 1 else b))
        + st.refQ.foldl(0, (b, x) => if (x == i) b + 1 else b) <= 1,
    }),
    st.sNxt.get(HQ) != NEG implies st.refQ.length() > 0,
    st.sNxt.get(TQ) == NEG implies st.refQ.length() == 0,
  }

  val invDlistStruct = all {
    0.to(SL - 1).forall(l => all {
      sameList(walkBounded(st, st.dHead.get(l), true), st.refD.get(l)),
      st.refD.get(l).length() <= SN,
      (st.dHead.get(l) == NEG) == (st.refD.get(l).length() == 0),
      (st.dTail.get(l) == NEG) == (st.refD.get(l).length() == 0),
      st.refD.get(l).length() > 0 implies all {
        st.dPrev.get(st.dHead.get(l)) == NEG,
        st.dNext.get(st.dTail.get(l)) == NEG,
      },
      st.refD.get(l).length() > 1 implies
        0.to(st.refD.get(l).length() - 2).forall(k => all {
          st.dNext.get(st.refD.get(l)[k]) == st.refD.get(l)[k + 1],
          st.dPrev.get(st.refD.get(l)[k + 1]) == st.refD.get(l)[k],
        }),
    }),
    0.to(SN - 1).forall(i =>
      range(0, (SL - 1) + 1).foldl(0, (a, l) => a + st.refD.get(l).foldl(0, (b, x) => if (x == i) b + 1 else b)) <= 1),
  }

  val invRet = st.ret == st.retExp

  val invForeachNoDup =
    st.visit.foldl(true, (acc, x) =>
      acc and st.visit.foldl(0, (b, y) => if (y == x) b + 1 else b) == 1)

  val invInitEffect = 0.to(SL - 1).forall(l =>
    st.sHead.get(l) == NEG or st.epoch.get(l) == st.pushEpoch.get(l))

  invariant invAll = all {
    invSlistStruct, invDlistStruct, invRet,
    invForeachNoDup, invInitEffect,
  }

  val witnessForeachWalk = st.visit.length() >= 2
  val witnessForeachResume = st.foreachStage == 2
  val witnessQueueCycle = st.refQ.length() == SN
  val witnessRemoveAfter = st.retExp != NEG

  val busy =
    0.to(SL - 1).exists(l => st.refS.get(l).length() > 0 or st.refD.get(l).length() > 0)
      or st.refQ.length() > 0

  val vars = (st)

  temporal propDrain =
    (foreachStep.weakFair(vars) and foreachEnd.weakFair(vars) and drainStep.weakFair(vars)) implies
    always(st.ops == MAXOPS implies eventually(not(busy)))
}

module vsf_list {
  import vsf_list_core(MUT = "current", ENV = "clean", MAXOPS = 10).*
}

module vsf_list_live {
  import vsf_list_core(MUT = "current", ENV = "clean", MAXOPS = 6).*
}

module vsf_list_bad_dremove {
  import vsf_list_core(MUT = "current", ENV = "bad_dremove", MAXOPS = 10).*
}

module vsf_list_bad_slink {
  import vsf_list_core(MUT = "current", ENV = "bad_slink", MAXOPS = 10).*
}

module vsf_list_bad_dadd {
  import vsf_list_core(MUT = "current", ENV = "bad_dadd", MAXOPS = 10).*
}

module vsf_list_m_foreach {
  import vsf_list_core(MUT = "foreach_stuck", ENV = "clean", MAXOPS = 10).*
}

module vsf_list_m_stack_init {
  import vsf_list_core(MUT = "stack_init_stale", ENV = "clean", MAXOPS = 10).*
}

module vsf_list_m_rm_after {
  import vsf_list_core(MUT = "rm_after_wrong", ENV = "clean", MAXOPS = 10).*
}

module vsf_list_m_alias {
  import vsf_list_core(MUT = "alias_ref", ENV = "clean", MAXOPS = 10).*
}
