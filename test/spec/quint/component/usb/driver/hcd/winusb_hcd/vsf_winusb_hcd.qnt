// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_winusb_hcd_free_after_complete_hang", "vsf_winusb_hcd_mut_early_msg_processed"], "entries": [{"id": "vsf_winusb_hcd_safety", "main": "vsf_winusb_hcd", "expect": "pass", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c", "smoke": true}, {"id": "vsf_winusb_hcd_mut_no_fifo_order", "main": "vsf_winusb_hcd_no_fifo_order", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c", "smoke": true}, {"id": "vsf_winusb_hcd_mut_early_msg_processed", "main": "vsf_winusb_hcd_early_msg_processed", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c"}, {"id": "vsf_winusb_hcd_mut_no_io_lock", "main": "vsf_winusb_hcd_no_io_lock", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c"}, {"id": "vsf_winusb_hcd_mut_free_dev_early", "main": "vsf_winusb_hcd_free_dev_early", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c"}, {"id": "vsf_winusb_hcd_mut_sync_free_uaf", "main": "vsf_winusb_hcd_sync_free_uaf", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c"}, {"id": "vsf_winusb_hcd_mut_urb_list_wrong_node", "main": "vsf_winusb_hcd_urb_list_wrong_node", "expect": "violation", "invariants": ["invAll"], "source": "source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c"}]}
module vsf_winusb_hcd_core {
  const MODE: str

  pure val IDS = 1.to(2)
  pure val MAX_SUBMITS = 3

  type Urb = {
    upper: str,
    threadPc: str,
    irqPending: bool,
    isToFree: bool,
    isIrqEnabled: bool,
    isMsgProcessed: bool,
    isInOrdered: bool,
    isInDone: bool,
    readDone: bool,
    busFailed: bool,
    bufSeq: int,
    msgPending: int,
  }

  type Hcd = {
    urbs: int -> Urb,
    urbList: List[int],
    inOrderList: List[int],
    busQueue: List[int],
    hcdMsgQueue: List[int],
    hcdReaping: bool,
    devState: str,
    devPrivNull: bool,
    nextBusSeq: int,
    deliveredLog: List[int],
    submittedWaves: int,
    activeGen: int -> int,
    completedGen: int -> int,
    bufferRace: bool,
    accessedAfterFree: bool,
    duplicateDelivery: bool,
    detachMinDelivered: int,
  }

  var hcd: Hcd
  val vars = hcd

  pure val initialUrb: Urb = {
    upper: "idle",
    threadPc: "pend",
    irqPending: false,
    isToFree: false,
    isIrqEnabled: true,
    isMsgProcessed: true,
    isInOrdered: false,
    isInDone: false,
    readDone: false,
    busFailed: false,
    bufSeq: 0,
    msgPending: 0,
  }

  pure def popHead(xs: List[int]): List[int] =
    if (xs.length() <= 1) [] else xs.slice(1, xs.length())

  pure def removeFirst(xs: List[int], target: int): List[int] =
    xs.foldl(([], false), (acc, x) =>
      if (not(acc._2) and x == target) (acc._1, true)
      else (acc._1.append(x), acc._2)
    )._1

  pure def listContains(xs: List[int], target: int): bool =
    xs.foldl(false, (acc, x) => acc or x == target)

  pure def listCount(xs: List[int], target: int): int =
    xs.foldl(0, (acc, x) => if (x == target) acc + 1 else acc)

  pure def listUnique(xs: List[int]): bool =
    IDS.forall(id => listCount(xs, id) <= 1)

  pure def isStrictlyIncreasing(xs: List[int]): bool =
    if (xs.length() <= 1) true
    else range(0, xs.length() - 1).foldl(true, (acc, i) => acc and xs[i] < xs[i + 1])

  pure def isStrictSeq(xs: List[int]): bool =
    range(0, xs.length()).foldl(true, (acc, i) => acc and xs[i] == i + 1)

  action init = {
    nondet detachMin = oneOf(Set(0, 2, 3))
    hcd' = {
      urbs: IDS.mapBy(_ => initialUrb),
      urbList: [],
      inOrderList: [],
      busQueue: [],
      hcdMsgQueue: [],
      hcdReaping: false,
      devState: "attached",
      devPrivNull: false,
      nextBusSeq: 0,
      deliveredLog: [],
      submittedWaves: 0,
      activeGen: IDS.mapBy(_ => 0),
      completedGen: IDS.mapBy(_ => 0),
      bufferRace: false,
      accessedAfterFree: false,
      duplicateDelivery: false,
      detachMinDelivered: detachMin,
    }
  }

  // 上层提交 IN URB: __vk_winusb_hcd_submit_urb (vsf_winusb_hcd.c:1262-1281)
  action upperSubmit(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      not(hcd.hcdReaping),
      hcd.devState == "attached",
      hcd.submittedWaves < MAX_SUBMITS,
      u.upper == "idle",
      not(u.isToFree),
      val nextGen = hcd.activeGen.get(id) + 1
      val u2 = { ...u, upper: "submitted", isMsgProcessed: true }
      hcd' = {
        ...hcd,
        urbs: hcd.urbs.set(id, u2),
        urbList: hcd.urbList.append(id),
        submittedWaves: hcd.submittedWaves + 1,
        activeGen: hcd.activeGen.set(id, nextGen),
      },
    }
  }

  // 上层消费完成通知并读取 buffer/actual_length (vsf_usbh_BTHCI.c:334-342)
  action upperConsume(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      not(hcd.hcdReaping),
      u.upper == "notified",
      hcd' = {
        ...hcd,
        urbs: hcd.urbs.set(id, { ...u, upper: "idle" }),
      },
    }
  }

  // 上层释放 URB: __vk_winusb_hcd_free_urb (vsf_winusb_hcd.c:1250-1260)
  action upperFreeUrb(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      not(hcd.hcdReaping),
      hcd.devState != "attached",
      u.upper == "idle" or u.upper == "submitted" or u.upper == "notified",
      not(u.isToFree),
      val u2 = {
        ...u,
        upper: "freeing",
        isToFree: true,
        irqPending: if (u.isIrqEnabled) true else u.irqPending,
      }
      hcd' = { ...hcd, urbs: hcd.urbs.set(id, u2) },
    }
  }

  // HCD EDA VSF_EVT_SYNC: 弹出 urb_list 队首并唤醒 urb_thread (vsf_winusb_hcd.c:980-1037)
  action hcdSync = all {
    not(hcd.hcdReaping),
    hcd.urbList.length() > 0,
    val id = hcd.urbList[0]
    val rest = popHead(hcd.urbList)
    val u = hcd.urbs.get(id)
    val badFree = u.upper == "freed"
    if (u.isToFree) {
      if (u.isIrqEnabled) {
        val u2 = { ...u, irqPending: true }
        hcd' = { ...hcd, urbList: rest, urbs: hcd.urbs.set(id, u2),
          accessedAfterFree: hcd.accessedAfterFree or badFree }
      } else if (MODE == "sync_free_uaf" or u.msgPending == 0) {
        val u2 = { ...u, upper: "freed" }
        hcd' = { ...hcd, urbList: rest, urbs: hcd.urbs.set(id, u2),
          accessedAfterFree: hcd.accessedAfterFree or badFree }
      } else {
        // 合同约束: urb_thread 已投递最终 VSF_EVT_MESSAGE 时，由 VSF_EVT_MESSAGE 释放
        hcd' = { ...hcd, urbList: rest, accessedAfterFree: hcd.accessedAfterFree or badFree }
      }
    } else if (hcd.devPrivNull) {
      hcd' = { ...hcd, urbList: rest, accessedAfterFree: hcd.accessedAfterFree or badFree }
    } else {
      val u2 = { ...u, irqPending: true }
      hcd' = { ...hcd, urbList: rest, urbs: hcd.urbs.set(id, u2),
        accessedAfterFree: hcd.accessedAfterFree or badFree }
    },
  }

  // URB 线程唤醒: __vsf_arch_irq_request_pend -> while (!is_msg_processed) (vsf_winusb_hcd.c:822-826)
  action urbThreadWake(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      u.threadPc == "pend",
      u.irqPending,
      val badFree = u.upper == "freed"
      hcd' = {
        ...hcd,
        urbs: hcd.urbs.set(id, { ...u, threadPc: "wait_msg_proc", irqPending: false }),
        accessedAfterFree: hcd.accessedAfterFree or badFree,
      },
    }
  }

  // URB 线程通过 is_msg_processed 门控并分流 free / submit (vsf_winusb_hcd.c:824-851)
  action urbThreadCheckGate(id: int): bool = {
    val u = hcd.urbs.get(id)
    val contractUnblock =
      MODE != "free_after_complete_hang" and u.isToFree and u.msgPending == 0 and not(u.isInOrdered)
    all {
      u.threadPc == "wait_msg_proc",
      u.isMsgProcessed or contractUnblock,
      val badFree = u.upper == "freed"
      if (u.isToFree) {
        val u2 = {
          ...u,
          isIrqEnabled: false,
          isMsgProcessed: false,
          msgPending: u.msgPending + 1,
          threadPc: "exited",
        }
        hcd' = {
          ...hcd,
          urbs: hcd.urbs.set(id, u2),
          hcdMsgQueue: hcd.hcdMsgQueue.append(id),
          accessedAfterFree: hcd.accessedAfterFree or badFree,
        }
      } else {
        hcd' = {
          ...hcd,
          urbs: hcd.urbs.set(id, { ...u, threadPc: "ready_io" }),
          accessedAfterFree: hcd.accessedAfterFree or badFree,
        }
      },
    }
  }

  // 正常 io_lock: 原子追加 in_order_list 并调用 WinUsb_ReadPipe (vsf_winusb_hcd.c:630-645)
  action urbThreadSubmitIoAtomic(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      MODE != "no_io_lock",
      u.threadPc == "ready_io",
      val badFree = u.upper == "freed"
      val race = u.upper == "notified"
      if (hcd.devState != "attached") {
        // 设备已拔出: WinUsb_ReadPipe 同步失败，从 in_order_list 摘除并投递完成失败消息
        val u2 = {
          ...u,
          isInOrdered: false,
          isInDone: false,
          busFailed: true,
          readDone: true,
          threadPc: "post_msg",
        }
        hcd' = {
          ...hcd,
          urbs: hcd.urbs.set(id, u2),
          bufferRace: hcd.bufferRace or race,
          accessedAfterFree: hcd.accessedAfterFree or badFree,
        }
      } else {
        val u2 = {
          ...u,
          isInOrdered: true,
          isInDone: false,
          readDone: false,
          busFailed: false,
          threadPc: "in_bus",
        }
        hcd' = {
          ...hcd,
          urbs: hcd.urbs.set(id, u2),
          inOrderList: hcd.inOrderList.append(id),
          busQueue: hcd.busQueue.append(id),
          bufferRace: hcd.bufferRace or race,
          accessedAfterFree: hcd.accessedAfterFree or badFree,
        }
      },
    }
  }

  // 反例 MODE == "no_io_lock": 去掉 io_lock 后先追加 in_order_list 再被抢占后调用 WinUsb_ReadPipe
  action urbThreadAppendOrderUnlocked(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      MODE == "no_io_lock",
      u.threadPc == "ready_io",
      val badFree = u.upper == "freed"
      val race = u.upper == "notified"
      val u2 = { ...u, isInOrdered: true, isInDone: false, threadPc: "read_unlocked" }
      hcd' = {
        ...hcd,
        urbs: hcd.urbs.set(id, u2),
        inOrderList: hcd.inOrderList.append(id),
        bufferRace: hcd.bufferRace or race,
        accessedAfterFree: hcd.accessedAfterFree or badFree,
      },
    }
  }

  action urbThreadSubmitBusUnlocked(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      MODE == "no_io_lock",
      u.threadPc == "read_unlocked",
      val badFree = u.upper == "freed"
      if (hcd.devState != "attached") {
        val u2 = { ...u, isInOrdered: false, busFailed: true, readDone: true, threadPc: "post_msg" }
        hcd' = {
          ...hcd,
          urbs: hcd.urbs.set(id, u2),
          inOrderList: removeFirst(hcd.inOrderList, id),
          accessedAfterFree: hcd.accessedAfterFree or badFree,
        }
      } else {
        val u2 = { ...u, readDone: false, busFailed: false, threadPc: "in_bus" }
        hcd' = {
          ...hcd,
          urbs: hcd.urbs.set(id, u2),
          busQueue: hcd.busQueue.append(id),
          accessedAfterFree: hcd.accessedAfterFree or badFree,
        }
      },
    }
  }

  // RAW_IO=1 总线按 busQueue 提交序完成队首 IRP (xHCI -> wait_overlapped 返回)
  action busCompletePacket = all {
    hcd.devState == "attached",
    hcd.busQueue.length() > 0,
    val id = hcd.busQueue[0]
    val rest = popHead(hcd.busQueue)
    val u = hcd.urbs.get(id)
    val nextSeq = hcd.nextBusSeq + 1
    val badFree = u.upper == "freed"
    val race = u.upper == "notified"
    val u2 = {
      ...u,
      bufSeq: nextSeq,
      busFailed: false,
      readDone: true,
      threadPc: "post_msg",
    }
    hcd' = {
      ...hcd,
      urbs: hcd.urbs.set(id, u2),
      busQueue: rest,
      nextBusSeq: nextSeq,
      bufferRace: hcd.bufferRace or race,
      accessedAfterFree: hcd.accessedAfterFree or badFree,
    },
  }

  // 拔出导致总线上挂起的 IRP 中止失败
  action busAbortOnDetach = all {
    hcd.devState != "attached",
    hcd.busQueue.length() > 0,
    val id = hcd.busQueue[0]
    val rest = popHead(hcd.busQueue)
    val u = hcd.urbs.get(id)
    val badFree = u.upper == "freed"
    val u2 = {
      ...u,
      busFailed: true,
      readDone: true,
      threadPc: "post_msg",
    }
    hcd' = {
      ...hcd,
      urbs: hcd.urbs.set(id, u2),
      busQueue: rest,
      accessedAfterFree: hcd.accessedAfterFree or badFree,
    },
  }

  // URB 线程 wait_overlapped 返回后、vsf_eda_post_msg 前可任意交错抢占 (vsf_winusb_hcd.c:839-845)
  action urbThreadPostMsg(id: int): bool = {
    val u = hcd.urbs.get(id)
    all {
      u.threadPc == "post_msg",
      u.readDone,
      val badFree = u.upper == "freed"
      val u2 = {
        ...u,
        isMsgProcessed: false,
        msgPending: u.msgPending + 1,
        readDone: false,
        threadPc: "pend",
      }
      hcd' = {
        ...hcd,
        urbs: hcd.urbs.set(id, u2),
        hcdMsgQueue: hcd.hcdMsgQueue.append(id),
        accessedAfterFree: hcd.accessedAfterFree or badFree,
      },
    }
  }

  pure def deliverUrb(s: Hcd, id: int, freeIfNeed: bool): Hcd = {
    val u = s.urbs.get(id)
    val badFree = u.upper == "freed"
    if (freeIfNeed and u.isToFree) {
      if (u.isIrqEnabled) {
        val u2 = { ...u, irqPending: true, isMsgProcessed: true }
        { ...s, urbs: s.urbs.set(id, u2), accessedAfterFree: s.accessedAfterFree or badFree }
      } else {
        val u2 = { ...u, upper: "freed" }
        val nextUrbList =
          if (MODE == "urb_list_wrong_node") s.urbList
          else removeFirst(s.urbList, id)
        { ...s, urbs: s.urbs.set(id, u2), urbList: nextUrbList, accessedAfterFree: s.accessedAfterFree or badFree }
      }
    } else {
      val gen = s.activeGen.get(id)
      val dup = s.completedGen.get(id) >= gen
      val nextCompleted = s.completedGen.set(id, gen)
      val nextLog = if (u.busFailed) s.deliveredLog else s.deliveredLog.append(u.bufSeq)
      val u2 = {
        ...u,
        upper: "notified",
        isMsgProcessed: if (MODE == "early_msg_processed") true else u.isMsgProcessed,
      }
      {
        ...s,
        urbs: s.urbs.set(id, u2),
        deliveredLog: nextLog,
        completedGen: nextCompleted,
        duplicateDelivery: s.duplicateDelivery or dup,
        accessedAfterFree: s.accessedAfterFree or badFree,
      }
    }
  }

  // HCD EDA VSF_EVT_MESSAGE 入口 (vsf_winusb_hcd.c:1055-1140)
  action hcdHandleMsg = all {
    not(hcd.hcdReaping),
    hcd.hcdMsgQueue.length() > 0,
    val id = hcd.hcdMsgQueue[0]
    val rest = popHead(hcd.hcdMsgQueue)
    val u = hcd.urbs.get(id)
    val badFree = u.upper == "freed"
    val uDec = { ...u, msgPending: u.msgPending - 1 }
    val base = {
      ...hcd,
      urbs: hcd.urbs.set(id, uDec),
      hcdMsgQueue: rest,
      accessedAfterFree: hcd.accessedAfterFree or badFree,
    }
    if (MODE != "no_fifo_order" and uDec.isInOrdered) {
      if (not(base.devPrivNull)) {
        val uDone = { ...uDec, isInDone: true }
        hcd' = {
          ...base,
          urbs: base.urbs.set(id, uDone),
          hcdReaping: true,
        }
      } else {
        // vsf_winusb_hcd.c:1116-1117: dev_priv == NULL 时仅清标志，未从 in_order_list 摘除
        val uCleared = { ...uDec, isInOrdered: false, isInDone: false }
        hcd' = deliverUrb({ ...base, urbs: base.urbs.set(id, uCleared) }, id, true)
      }
    } else {
      val uDirect = { ...uDec, isInOrdered: false, isInDone: false }
      val nextInOrder =
        if (MODE == "no_fifo_order" and uDec.isInOrdered) removeFirst(base.inOrderList, id)
        else base.inOrderList
      hcd' = deliverUrb({ ...base, urbs: base.urbs.set(id, uDirect), inOrderList: nextInOrder }, id, true)
    },
  }

  // while (1) 从 in_order_list 队首弹出连续已完成的节点 (vsf_winusb_hcd.c:1086-1112)
  action hcdReapHead = all {
    hcd.hcdReaping,
    hcd.inOrderList.length() > 0,
    val headId = hcd.inOrderList[0]
    val headUrb = hcd.urbs.get(headId)
    val badFree = headUrb.upper == "freed"
    val headPopped = { ...headUrb, isInOrdered: false, isInDone: false }
    val base = {
      ...hcd,
      urbs: hcd.urbs.set(headId, headPopped),
      inOrderList: popHead(hcd.inOrderList),
      accessedAfterFree: hcd.accessedAfterFree or badFree,
    }
    all {
      headUrb.isInDone,
      hcd' = deliverUrb(base, headId, true),
    },
  }

  action hcdReapStop = all {
    hcd.hcdReaping,
    if (hcd.inOrderList.length() == 0) true else not(hcd.urbs.get(hcd.inOrderList[0]).isInDone),
    hcd' = { ...hcd, hcdReaping: false },
  }

  // 设备拔出: VSF_EVT_WINUSB_HCD_DETACH (vsf_winusb_hcd.c:1153-1164)
  action triggerDetach = all {
    not(hcd.hcdReaping),
    hcd.devState == "attached",
    hcd.deliveredLog.length() >= hcd.detachMinDelivered,
    hcd' = { ...hcd, devState: "detaching" },
  }

  // 驱动卸载 / 宿主主动停机 (未经历物理 USB 拔出): 停止接收新 URB 并中止在途总线 IRP
  action triggerForcedUnload = all {
    not(hcd.hcdReaping),
    hcd.devState == "attached",
    hcd.deliveredLog.length() >= hcd.detachMinDelivered,
    hcd' = { ...hcd, devState: "unloading" },
  }

  // 清理设备私有指针: __vk_winusb_hcd_free_device (vsf_winusb_hcd.c:1222-1225)
  action freeDevice = all {
    not(hcd.hcdReaping),
    hcd.devState.in(Set("detaching", "unloading")),
    not(hcd.devPrivNull),
    if (MODE == "free_dev_early") true
    else (hcd.inOrderList.length() == 0 and hcd.busQueue.length() == 0 and IDS.forall(id => hcd.urbs.get(id).upper == "freed")),
    hcd' = { ...hcd, devPrivNull: true, devState: "detached" },
  }

  action step = any {
    upperSubmit(1),
    upperSubmit(2),
    upperConsume(1),
    upperConsume(2),
    upperFreeUrb(1),
    upperFreeUrb(2),
    hcdSync,
    urbThreadWake(1),
    urbThreadWake(2),
    urbThreadCheckGate(1),
    urbThreadCheckGate(2),
    urbThreadSubmitIoAtomic(1),
    urbThreadSubmitIoAtomic(2),
    urbThreadAppendOrderUnlocked(1),
    urbThreadAppendOrderUnlocked(2),
    urbThreadSubmitBusUnlocked(1),
    urbThreadSubmitBusUnlocked(2),
    busCompletePacket,
    busAbortOnDetach,
    urbThreadPostMsg(1),
    urbThreadPostMsg(2),
    hcdHandleMsg,
    hcdReapHead,
    hcdReapStop,
    triggerDetach,
    triggerForcedUnload,
    freeDevice,
  }

  // 安全不变量
  val invOrder = isStrictlyIncreasing(hcd.deliveredLog) and (
    (hcd.devState == "attached") implies isStrictSeq(hcd.deliveredLog)
  )

  val invNoDuplicate = not(hcd.duplicateDelivery) and IDS.forall(id =>
    hcd.completedGen.get(id) <= hcd.activeGen.get(id)
  )

  val invNoBufferRace = not(hcd.bufferRace) and IDS.forall(id => {
    val u = hcd.urbs.get(id)
    (u.upper == "notified") implies (not(u.isMsgProcessed) and (u.threadPc == "pend" or u.threadPc == "wait_msg_proc"))
  })

  val invNoUseAfterFree = not(hcd.accessedAfterFree) and IDS.forall(id => {
    val u = hcd.urbs.get(id)
    (u.upper == "freed") implies (
      u.threadPc == "exited"
        and not(listContains(hcd.urbList, id))
        and not(listContains(hcd.inOrderList, id))
        and not(listContains(hcd.busQueue, id))
        and not(listContains(hcd.hcdMsgQueue, id))
    )
  })

  val invQueueUniqueness = all {
    listUnique(hcd.urbList),
    listUnique(hcd.inOrderList),
    listUnique(hcd.busQueue),
    listUnique(hcd.hcdMsgQueue),
  }

  val invDevPrivNullListClean =
    hcd.devPrivNull implies (
      hcd.inOrderList.length() == 0
        and hcd.busQueue.length() == 0
        and IDS.forall(id => not(hcd.urbs.get(id).isInOrdered))
    )

  invariant invAll =
    invOrder and invNoDuplicate and invNoBufferRace and invNoUseAfterFree
      and invQueueUniqueness and invDevPrivNullListClean

  // 活性: 弱公平下，每条已入队(submitted/freeing) URB 最终完成或取消回收
  temporal propAllUrbsTerminated = (
    hcdSync.weakFair(vars)
    and hcdHandleMsg.weakFair(vars)
    and hcdReapHead.weakFair(vars)
    and hcdReapStop.weakFair(vars)
    and busCompletePacket.weakFair(vars)
    and busAbortOnDetach.weakFair(vars)
    and urbThreadWake(1).weakFair(vars)
    and urbThreadWake(2).weakFair(vars)
    and urbThreadCheckGate(1).weakFair(vars)
    and urbThreadCheckGate(2).weakFair(vars)
    and urbThreadSubmitIoAtomic(1).weakFair(vars)
    and urbThreadSubmitIoAtomic(2).weakFair(vars)
    and urbThreadPostMsg(1).weakFair(vars)
    and urbThreadPostMsg(2).weakFair(vars)
  ) implies always(IDS.forall(id => all {
    (hcd.urbs.get(id).upper == "submitted") implies eventually(
      hcd.urbs.get(id).upper == "notified"
        or hcd.urbs.get(id).upper == "idle"
        or hcd.urbs.get(id).upper == "freed"
    ),
    (hcd.urbs.get(id).upper == "freeing") implies eventually(
      hcd.urbs.get(id).upper == "freed"
    ),
  }))

  temporal propUnloadExitsAllThreads = (
    hcdSync.weakFair(vars)
    and hcdHandleMsg.weakFair(vars)
    and hcdReapHead.weakFair(vars)
    and hcdReapStop.weakFair(vars)
    and busAbortOnDetach.weakFair(vars)
    and upperFreeUrb(1).weakFair(vars)
    and upperFreeUrb(2).weakFair(vars)
    and urbThreadWake(1).weakFair(vars)
    and urbThreadWake(2).weakFair(vars)
    and urbThreadCheckGate(1).weakFair(vars)
    and urbThreadCheckGate(2).weakFair(vars)
    and urbThreadSubmitIoAtomic(1).weakFair(vars)
    and urbThreadSubmitIoAtomic(2).weakFair(vars)
    and urbThreadPostMsg(1).weakFair(vars)
    and urbThreadPostMsg(2).weakFair(vars)
  ) implies always(
    (hcd.devState == "unloading") implies eventually(
      IDS.forall(id => hcd.urbs.get(id).threadPc == "exited" and hcd.urbs.get(id).upper == "freed")
    )
  )

  // 见证谓词
  val witnessReorderedHold =
    if (hcd.inOrderList.length() == 2)
      hcd.urbs.get(hcd.inOrderList[1]).isInDone and not(hcd.urbs.get(hcd.inOrderList[0]).isInDone)
    else false
  val witnessMultiWave = hcd.deliveredLog.length() == 3
  val witnessDetachFreeAll = hcd.devState == "detached" and IDS.forall(id => hcd.urbs.get(id).upper == "freed")
}

module vsf_winusb_hcd {
  import vsf_winusb_hcd_core(MODE = "contract").*
}

module vsf_winusb_hcd_no_fifo_order {
  import vsf_winusb_hcd_core(MODE = "no_fifo_order").*
}

module vsf_winusb_hcd_early_msg_processed {
  import vsf_winusb_hcd_core(MODE = "early_msg_processed").*
}

module vsf_winusb_hcd_no_io_lock {
  import vsf_winusb_hcd_core(MODE = "no_io_lock").*
}

module vsf_winusb_hcd_free_after_complete_hang {
  import vsf_winusb_hcd_core(MODE = "free_after_complete_hang").*
}

module vsf_winusb_hcd_free_dev_early {
  import vsf_winusb_hcd_core(MODE = "free_dev_early").*
}

module vsf_winusb_hcd_sync_free_uaf {
  import vsf_winusb_hcd_core(MODE = "sync_free_uaf").*
}

module vsf_winusb_hcd_urb_list_wrong_node {
  import vsf_winusb_hcd_core(MODE = "urb_list_wrong_node").*
}

// Negative mutation: mark is_msg_processed=true on delivery before upper layer consumes buffer (violates invAll / invNoBufferRace).
module vsf_winusb_hcd_mut_early_msg_processed {
  import vsf_winusb_hcd_core(MODE = "early_msg_processed").*
}
