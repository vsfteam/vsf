// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_dwcotg_mut_dma_no_setup_rearm", "vsf_dwcotg_mut_zero_ep_size_div"], "entries": [{"id": "vsf_dwcotg_base", "main": "vsf_dwcotg", "expect": "pass", "invariants": ["invAll"], "source": "vsf_dwcotg"}, {"id": "vsf_dwcotg_mut_pio_unaligned_overrun", "main": "vsf_dwcotg_mut_pio_unaligned_overrun", "expect": "violation", "invariants": ["invNoBufferOverrun"], "source": "vsf_dwcotg"}, {"id": "vsf_dwcotg_mut_pwrdwn_mask", "main": "vsf_dwcotg_mut_pwrdwn_mask", "expect": "violation", "invariants": ["invPhyPwrdwnMask"], "source": "vsf_dwcotg"}, {"id": "vsf_dwcotg_mut_reset_keeps_daintmsk", "main": "vsf_dwcotg_mut_reset_keeps_daintmsk", "expect": "violation", "invariants": ["invResetClean"], "source": "vsf_dwcotg"}, {"id": "vsf_dwcotg_mut_fifo_underflow", "main": "vsf_dwcotg_mut_fifo_underflow", "expect": "violation", "invariants": ["invFifoNoUnderflow"], "source": "vsf_dwcotg"}, {"id": "vsf_dwcotg_mut_spurious_xfrc_notify", "main": "vsf_dwcotg_mut_spurious_xfrc_notify", "expect": "violation", "invariants": ["invNoSpuriousNotify"], "source": "vsf_dwcotg"}, {"id": "vsf_dwcotg_mut_pio_out_stays_armed", "main": "vsf_dwcotg_mut_pio_out_stays_armed", "expect": "violation", "invariants": ["invPioOutDisarmedOnDone"], "source": "vsf_dwcotg"}]}
module vsf_dwcotg_core {
  const MODE: str

  pure val FIFO_TOTAL_WORDS = 4

  type DwcotgState = {
    dmaEn: bool,
    ctrlState: str,
    ep0SetupArmed: bool,
    ep0InArmed: bool,
    ep0OutArmed: bool,
    ep1InAdded: bool,
    ep1OutAdded: bool,
    ep1InSize: int,
    ep1OutSize: int,
    ep1InArmed: bool,
    ep1InRemain: int,
    ep1InZlp: bool,
    ep1OutArmed: bool,
    ep1OutRemain: int,
    ep1OutDoneFlag: bool,
    bufferWordPos: int,
    daintMskIn: bool,
    daintMskOut: bool,
    fifoEmptyMsk: bool,
    address: int,
    spuriousNotify: bool,
    pioOverrun: bool,
    pioOutLeftArmed: bool,
    resetDirty: bool,
    pwrdwnCorrupt: bool,
    divByZero: bool,
    lastTransferErr: bool,
    lastOp: str,
  }

  var s: DwcotgState
  val vars = s

  pure def baseState(dma: bool): DwcotgState = {
    dmaEn: dma,
    ctrlState: "SETUP",
    ep0SetupArmed: dma,
    ep0InArmed: false,
    ep0OutArmed: false,
    ep1InAdded: false,
    ep1OutAdded: false,
    ep1InSize: 0,
    ep1OutSize: 0,
    ep1InArmed: false,
    ep1InRemain: 0,
    ep1InZlp: false,
    ep1OutArmed: false,
    ep1OutRemain: 0,
    ep1OutDoneFlag: false,
    bufferWordPos: FIFO_TOTAL_WORDS,
    daintMskIn: false,
    daintMskOut: false,
    fifoEmptyMsk: false,
    address: 0,
    spuriousNotify: false,
    pioOverrun: false,
    pioOutLeftArmed: false,
    resetDirty: false,
    pwrdwnCorrupt: false,
    divByZero: false,
    lastTransferErr: false,
    lastOp: "init",
  }

  action init = {
    nondet dma = oneOf(Bool)
    s' = baseState(dma)
  }

  action epAdd = {
    nondet isIn = oneOf(Bool)
    nondet words = oneOf(Set(2, 3))
    all {
      if (isIn) {
        if (MODE == "fifo_underflow") {
          s' = {
            ...s,
            ep1InAdded: true,
            ep1InSize: 64,
            daintMskIn: true,
            bufferWordPos: s.bufferWordPos - words,
            lastOp: "ep1_in_add_unchecked",
          }
        } else {
          all {
            not(s.ep1InAdded),
            s.bufferWordPos >= words,
            s' = {
              ...s,
              ep1InAdded: true,
              ep1InSize: 64,
              daintMskIn: true,
              bufferWordPos: s.bufferWordPos - words,
              lastOp: "ep1_in_add",
            },
          }
        }
      } else {
        all {
          not(s.ep1OutAdded),
          s' = {
            ...s,
            ep1OutAdded: true,
            ep1OutSize: 64,
            daintMskOut: true,
            lastOp: "ep1_out_add",
          },
        }
      }
    }
  }

  action ep0SetupIrq = {
    nondet isSetAddr = oneOf(Bool)
    all {
      s.ctrlState == "SETUP",
      (not(s.dmaEn) or s.ep0SetupArmed),
      s' = {
        ...s,
        ctrlState: "DATA",
        ep0SetupArmed: s.dmaEn,
        address: if (isSetAddr) 1 else s.address,
        lastOp: "ep0_setup",
      },
    }
  }

  action ep0StatusStart = {
    nondet isIn = oneOf(Bool)
    all {
      s.ctrlState == "DATA",
      not(s.ep0InArmed),
      not(s.ep0OutArmed),
      s' = {
        ...s,
        ctrlState: "STATUS",
        ep0InArmed: isIn,
        ep0OutArmed: not(isIn) and not(s.dmaEn),
        lastOp: if (isIn) "ep0_status_in_arm" else "ep0_status_out_arm",
      },
    }
  }

  action ep0StatusDone = {
    all {
      s.ctrlState == "STATUS",
      s' = {
        ...s,
        ctrlState: "SETUP",
        ep0InArmed: false,
        ep0OutArmed: false,
        ep0SetupArmed: if (s.dmaEn and MODE == "dma_no_setup_rearm") false else s.dmaEn,
        lastOp: "ep0_status_done",
      },
    }
  }

  action ep0Stall = {
    all {
      s.ctrlState != "SETUP",
      s' = {
        ...s,
        ctrlState: "SETUP",
        ep0InArmed: false,
        ep0OutArmed: false,
        ep0SetupArmed: s.dmaEn,
        lastOp: "ep0_stall",
      },
    }
  }

  action ep1InStart = {
    nondet rem = oneOf(Set(0, 1, 2))
    nondet zlp = oneOf(Bool)
    nondet unaligned = oneOf(Bool)
    all {
      s.ep1InAdded,
      not(s.ep1InArmed),
      s' = {
        ...s,
        ep1InArmed: true,
        ep1InRemain: rem,
        ep1InZlp: zlp,
        fifoEmptyMsk: not(s.dmaEn) and rem > 0,
        pioOverrun: s.pioOverrun or (MODE == "pio_unaligned_overrun" and not(s.dmaEn) and unaligned and rem > 0),
        lastOp: "ep1_in_start",
      },
    }
  }

  action ep1InXfrc = {
    all {
      s.daintMskIn,
      if (not(s.ep1InArmed)) {
        if (MODE == "spurious_xfrc_notify") {
          s' = { ...s, spuriousNotify: true, lastOp: "ep1_in_spurious_xfrc" }
        } else {
          s' = { ...s, lastOp: "ep1_in_ignored_xfrc" }
        }
      } else if (s.ep1InRemain > 0) {
        s' = {
          ...s,
          ep1InRemain: s.ep1InRemain - 1,
          fifoEmptyMsk: not(s.dmaEn) and (s.ep1InRemain - 1 > 0),
          lastOp: "ep1_in_next_pkt",
        }
      } else if (s.ep1InZlp) {
        s' = {
          ...s,
          ep1InZlp: false,
          fifoEmptyMsk: false,
          lastOp: "ep1_in_zlp",
        }
      } else {
        s' = {
          ...s,
          ep1InArmed: false,
          fifoEmptyMsk: false,
          lastOp: "ep1_in_done",
        }
      }
    }
  }

  action ep1OutStart = {
    nondet rem = oneOf(Set(1, 2))
    nondet unaligned = oneOf(Bool)
    all {
      s.ep1OutAdded,
      not(s.ep1OutArmed),
      s' = {
        ...s,
        ep1OutArmed: true,
        ep1OutRemain: rem,
        ep1OutDoneFlag: false,
        pioOverrun: s.pioOverrun or (MODE == "pio_unaligned_overrun" and not(s.dmaEn) and unaligned),
        lastOp: "ep1_out_start",
      },
    }
  }

  action ep1OutRxAndXfrc = {
    all {
      s.daintMskOut,
      s.ep1OutArmed,
      if (s.dmaEn) {
        s' = {
          ...s,
          ep1OutArmed: false,
          ep1OutRemain: 0,
          ep1OutDoneFlag: true,
          lastOp: "ep1_out_dma_done",
        }
      } else if (s.ep1OutRemain > 1) {
        s' = {
          ...s,
          ep1OutRemain: s.ep1OutRemain - 1,
          lastOp: "ep1_out_pio_pkt",
        }
      } else {
        s' = {
          ...s,
          ep1OutArmed: MODE == "pio_out_stays_armed",
          ep1OutRemain: 0,
          ep1OutDoneFlag: true,
          pioOutLeftArmed: MODE == "pio_out_stays_armed",
          lastOp: "ep1_out_pio_done",
        }
      }
    }
  }

  action usbReset = {
    all {
      if (MODE == "reset_keeps_daintmsk") {
        val dirty = s.daintMskIn or s.daintMskOut or s.fifoEmptyMsk
        s' = {
          ...baseState(s.dmaEn),
          daintMskIn: s.daintMskIn,
          daintMskOut: s.daintMskOut,
          fifoEmptyMsk: s.fifoEmptyMsk,
          resetDirty: s.resetDirty or dirty,
          lastOp: "usb_reset_dirty",
        }
      } else {
        s' = {
          ...baseState(s.dmaEn),
          spuriousNotify: s.spuriousNotify,
          pioOverrun: s.pioOverrun,
          pioOutLeftArmed: s.pioOutLeftArmed,
          resetDirty: s.resetDirty,
          pwrdwnCorrupt: s.pwrdwnCorrupt,
          divByZero: s.divByZero,
          lastOp: "usb_reset_clean",
        }
      }
    }
  }

  // Negative-domain action: transfer attempt when ep_size == 0 (unconfigured/zero-maxpacket endpoint)
  // Must reject with error without dividing by zero (pkt_cnt = (size + ep_size - 1) / ep_size)
  // and preserve endpoint state.
  action epTransferZeroMaxPacket = {
    nondet isIn = oneOf(Bool)
    val epSize = if (isIn) s.ep1InSize else s.ep1OutSize
    all {
      epSize == 0,
      if (MODE == "zero_ep_size_div") {
        s' = {
          ...s,
          divByZero: true,
          lastTransferErr: false,
          lastOp: if (isIn) "ep1_in_zero_size_div" else "ep1_out_zero_size_div",
        }
      } else {
        s' = {
          ...s,
          divByZero: s.divByZero,
          lastTransferErr: true,
          lastOp: if (isIn) "ep1_in_zero_size_reject" else "ep1_out_zero_size_reject",
        }
      }
    }
  }

  action phyInit = {
    nondet ulpi = oneOf(Bool)
    all {
      if (MODE == "pwrdwn_mask") {
        s' = {
          ...s,
          pwrdwnCorrupt: true,
          lastOp: if (ulpi) "phy_ulpi_bad_pwrdwn" else "phy_utmi_bad_pwrdwn",
        }
      } else {
        s' = {
          ...s,
          lastOp: if (ulpi) "phy_ulpi_init" else "phy_utmi_init",
        }
      }
    }
  }

  action step = any {
    phyInit,
    epAdd,
    ep0SetupIrq,
    ep0StatusStart,
    ep0StatusDone,
    ep0Stall,
    ep1InStart,
    ep1InXfrc,
    ep1OutStart,
    ep1OutRxAndXfrc,
    epTransferZeroMaxPacket,
    usbReset,
  }

  val invTypeOK =
    Set("SETUP", "DATA", "STATUS").contains(s.ctrlState)
    and s.ep1InSize >= 0
    and s.ep1OutSize >= 0
    and s.ep1InRemain >= 0 and s.ep1InRemain <= 2
    and s.ep1OutRemain >= 0 and s.ep1OutRemain <= 2

  val invFifoNoUnderflow =
    s.bufferWordPos >= 0

  val invNoSpuriousNotify =
    not(s.spuriousNotify)

  val invResetClean =
    not(s.resetDirty)

  val invPhyPwrdwnMask =
    not(s.pwrdwnCorrupt)

  val invPioOutDisarmedOnDone =
    not(s.pioOutLeftArmed)

  val invNoBufferOverrun =
    not(s.pioOverrun)

  val invDmaEp0SetupArmed =
    (s.dmaEn and s.ctrlState == "SETUP") implies s.ep0SetupArmed

  val invNoDivByZero =
    not(s.divByZero)

  val invAll =
    invTypeOK
    and invFifoNoUnderflow
    and invNoSpuriousNotify
    and invResetClean
    and invPhyPwrdwnMask
    and invPioOutDisarmedOnDone
    and invNoBufferOverrun
    and invDmaEp0SetupArmed
    and invNoDivByZero

  temporal propLiveness =
    (ep0StatusDone.weakFair(vars)
      and ep1InXfrc.weakFair(vars)
      and ep1OutRxAndXfrc.weakFair(vars))
    implies always(
      ((s.ctrlState == "STATUS") implies eventually(s.ctrlState == "SETUP"))
      and (s.ep1InArmed implies eventually(not(s.ep1InArmed)))
      and (s.ep1OutArmed implies eventually(not(s.ep1OutArmed)))
    )
}

module vsf_dwcotg {
  import vsf_dwcotg_core(MODE = "contract").*
}

module vsf_dwcotg_mut_reset_keeps_daintmsk {
  import vsf_dwcotg_core(MODE = "reset_keeps_daintmsk").*
}

module vsf_dwcotg_mut_fifo_underflow {
  import vsf_dwcotg_core(MODE = "fifo_underflow").*
}

module vsf_dwcotg_mut_pio_out_stays_armed {
  import vsf_dwcotg_core(MODE = "pio_out_stays_armed").*
}

module vsf_dwcotg_mut_spurious_xfrc_notify {
  import vsf_dwcotg_core(MODE = "spurious_xfrc_notify").*
}

module vsf_dwcotg_mut_pio_unaligned_overrun {
  import vsf_dwcotg_core(MODE = "pio_unaligned_overrun").*
}

module vsf_dwcotg_mut_dma_no_setup_rearm {
  import vsf_dwcotg_core(MODE = "dma_no_setup_rearm").*
}

module vsf_dwcotg_mut_zero_ep_size_div {
  import vsf_dwcotg_core(MODE = "zero_ep_size_div").*
}

module vsf_dwcotg_mut_pwrdwn_mask {
  import vsf_dwcotg_core(MODE = "pwrdwn_mask").*
}
