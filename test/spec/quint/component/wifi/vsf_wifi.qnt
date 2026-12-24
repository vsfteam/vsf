// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_wifi_mut_scan_stuck_no_setch", "vsf_wifi_mut_eapol_short_oob", "vsf_wifi_mut_disconnect_keep_ptk", "vsf_wifi_mut_netdrv_mask_race"], "entries": [{"id": "vsf_wifi_inv", "main": "vsf_wifi", "expect": "pass", "invariants": ["invAll"], "source": "vsf_wifi"}, {"id": "vsf_wifi_mut_eapol_kdl_oob", "main": "vsf_wifi_mut_eapol_kdl_oob", "expect": "violation", "invariants": ["invAll"], "source": "vsf_wifi"}]}
module vsf_wifi_core {
  const MODE: str

  type WifiState = {
    devReady: bool,
    scanning: bool,
    scanStuck: bool,
    rawRadio: bool,
    mlmeState: str,
    wpaMode: bool,
    wpaStep: str,
    ptkValid: bool,
    gtkInstalled: bool,
    keyPending: str,
    wasLinked: bool,
    autoReconnectArmed: bool,
    reconnectRetries: int,
    netdrvSeqUp: bool,
    netdrvPendingUp: bool,
    netdrvPendingDown: bool,
    netdrvUp: bool,
    scanStuckErr: bool,
    eapolShortOobErr: bool,
    eapolKdlOobErr: bool,
    keyLeakErr: bool,
    netdrvOrderErr: bool,
    lastOp: str,
  }

  var st: WifiState
  val vars = st

  action init = {
    st' = {
      devReady: false,
      scanning: false,
      scanStuck: false,
      rawRadio: false,
      mlmeState: "idle",
      wpaMode: false,
      wpaStep: "none",
      ptkValid: false,
      gtkInstalled: false,
      keyPending: "none",
      wasLinked: false,
      autoReconnectArmed: false,
      reconnectRetries: 0,
      netdrvSeqUp: false,
      netdrvPendingUp: false,
      netdrvPendingDown: false,
      netdrvUp: false,
      scanStuckErr: false,
      eapolShortOobErr: false,
      eapolKdlOobErr: false,
      keyLeakErr: false,
      netdrvOrderErr: false,
      lastOp: "none",
    }
  }

  action devReadySet = all {
    not(st.devReady),
    st' = { ...st, devReady: true, lastOp: "ready" },
  }

  action scanStart = all {
    st.devReady,
    not(st.scanning),
    not(st.rawRadio),
    st.mlmeState == "idle",
    st' = { ...st, scanning: true, lastOp: "scan_start" },
  }

  action scanNoSetChannel = all {
    st.devReady,
    not(st.scanning),
    not(st.rawRadio),
    st.mlmeState == "idle",
    if (MODE == "scan_stuck_no_setch") {
      st' = { ...st, scanning: true, scanStuck: true, scanStuckErr: true, lastOp: "scan_no_setch" }
    } else {
      st' = { ...st, scanning: false, lastOp: "scan_no_setch" }
    },
  }

  action scanFinish = all {
    st.scanning,
    not(st.scanStuck),
    st' = { ...st, scanning: false, lastOp: "scan_finish" },
  }

  action connectStart = {
    nondet useWpa = oneOf(Set(false, true))
    all {
      st.devReady,
      not(st.scanning),
      not(st.rawRadio),
      st.mlmeState == "idle",
      st' = {
        ...st,
        mlmeState: "auth",
        wpaMode: useWpa,
        wpaStep: "none",
        ptkValid: false,
        gtkInstalled: false,
        keyPending: "none",
        autoReconnectArmed: false,
        lastOp: "connect_start",
      },
    }
  }

  action authRespOk = all {
    st.mlmeState == "auth",
    st' = { ...st, mlmeState: "assoc", lastOp: "auth_ok" },
  }

  action authRespReject = all {
    st.mlmeState == "auth",
    st' = { ...st, mlmeState: "idle", wpaStep: "none", lastOp: "auth_reject" },
  }

  action assocRespOk = all {
    st.mlmeState == "assoc",
    if (st.wpaMode) {
      st' = { ...st, mlmeState: "4way", wpaStep: "none", lastOp: "assoc_ok_wpa" }
    } else {
      st' = {
        ...st,
        mlmeState: "run",
        wasLinked: true,
        reconnectRetries: 0,
        netdrvSeqUp: true,
        netdrvPendingUp: true,
        lastOp: "assoc_ok_open",
      }
    },
  }

  action assocRespReject = all {
    st.mlmeState == "assoc",
    st' = { ...st, mlmeState: "idle", wpaStep: "none", lastOp: "assoc_reject" },
  }

  action eapolRxShort = all {
    st.devReady,
    st.mlmeState.in(Set("4way", "run")),
    if (MODE == "eapol_short_oob") {
      st' = { ...st, eapolShortOobErr: true, lastOp: "eapol_short" }
    } else {
      st' = { ...st, lastOp: "eapol_short" }
    },
  }

  action eapolM1Rx = all {
    st.mlmeState == "4way",
    st.wpaMode,
    st' = { ...st, wpaStep: "m1_done", lastOp: "eapol_m1" },
  }

  action eapolM3RxValid = all {
    st.mlmeState == "4way",
    st.wpaMode,
    st.wpaStep == "m1_done",
    st' = {
      ...st,
      mlmeState: "key_install",
      wpaStep: "m3_done",
      ptkValid: true,
      keyPending: "ptk",
      lastOp: "eapol_m3_ok",
    },
  }

  action eapolM3RxBadKdl = all {
    st.mlmeState == "4way",
    st.wpaMode,
    st.wpaStep == "m1_done",
    if (MODE == "eapol_kdl_oob") {
      st' = { ...st, eapolKdlOobErr: true, lastOp: "eapol_m3_bad_kdl" }
    } else {
      st' = {
        ...st,
        mlmeState: "idle",
        wpaStep: "none",
        ptkValid: false,
        keyPending: "none",
        lastOp: "eapol_m3_bad_kdl",
      }
    },
  }

  action eapolTimeout = all {
    st.mlmeState == "4way",
    st' = {
      ...st,
      mlmeState: "idle",
      wpaStep: "none",
      ptkValid: false,
      keyPending: "none",
      lastOp: "eapol_timeout",
    },
  }

  action keyInstallPtkDone = all {
    st.mlmeState == "key_install",
    st.keyPending == "ptk",
    st' = { ...st, keyPending: "gtk", lastOp: "key_ptk_done" },
  }

  action keyInstallGtkDone = all {
    st.mlmeState == "key_install",
    st.keyPending == "gtk",
    st' = {
      ...st,
      mlmeState: "run",
      keyPending: "none",
      gtkInstalled: true,
      wasLinked: true,
      reconnectRetries: 0,
      netdrvSeqUp: true,
      netdrvPendingUp: true,
      lastOp: "key_gtk_done",
    },
  }

  action keyInstallFallbackSw = all {
    st.mlmeState == "key_install",
    st.keyPending.in(Set("ptk", "gtk")),
    st' = {
      ...st,
      mlmeState: "run",
      keyPending: "none",
      gtkInstalled: true,
      wasLinked: true,
      reconnectRetries: 0,
      netdrvSeqUp: true,
      netdrvPendingUp: true,
      lastOp: "key_fallback_sw",
    },
  }

  action groupRekeyM1 = all {
    st.mlmeState == "run",
    st.wpaMode,
    st.ptkValid,
    st' = { ...st, gtkInstalled: true, lastOp: "group_rekey" },
  }

  action disconnectUser = all {
    st.devReady,
    not(st.scanning),
    st.mlmeState != "idle",
    if (MODE == "disconnect_keep_ptk" and st.ptkValid) {
      st' = {
        ...st,
        mlmeState: "idle",
        wpaStep: "none",
        keyPending: "none",
        wasLinked: false,
        autoReconnectArmed: false,
        netdrvSeqUp: false,
        netdrvPendingDown: true,
        keyLeakErr: true,
        lastOp: "disconnect_user",
      }
    } else {
      st' = {
        ...st,
        mlmeState: "idle",
        wpaStep: "none",
        ptkValid: false,
        gtkInstalled: false,
        keyPending: "none",
        wasLinked: false,
        autoReconnectArmed: false,
        netdrvSeqUp: false,
        netdrvPendingDown: true,
        lastOp: "disconnect_user",
      }
    },
  }

  action peerDeauth = all {
    st.mlmeState.in(Set("auth", "assoc", "4way", "key_install", "run")),
    val canRetry = st.wasLinked and st.reconnectRetries < 2
    st' = {
      ...st,
      mlmeState: "idle",
      wpaStep: "none",
      ptkValid: false,
      gtkInstalled: false,
      keyPending: "none",
      wasLinked: false,
      autoReconnectArmed: canRetry,
      reconnectRetries: if (canRetry) st.reconnectRetries + 1 else st.reconnectRetries,
      netdrvSeqUp: false,
      netdrvPendingDown: true,
      lastOp: "peer_deauth",
    },
  }

  action autoReconnectFire = all {
    st.devReady,
    not(st.scanning),
    not(st.rawRadio),
    st.mlmeState == "idle",
    st.autoReconnectArmed,
    st' = {
      ...st,
      mlmeState: "auth",
      wpaStep: "none",
      ptkValid: false,
      gtkInstalled: false,
      keyPending: "none",
      autoReconnectArmed: false,
      lastOp: "auto_reconnect",
    },
  }

  action netdrvDrain = all {
    st.netdrvPendingUp or st.netdrvPendingDown,
    if (MODE == "netdrv_mask_race" and st.netdrvPendingUp and st.netdrvPendingDown and st.netdrvSeqUp) {
      st' = {
        ...st,
        netdrvPendingUp: false,
        netdrvPendingDown: false,
        netdrvUp: false,
        netdrvOrderErr: true,
        lastOp: "netdrv_drain",
      }
    } else {
      st' = {
        ...st,
        netdrvPendingUp: false,
        netdrvPendingDown: false,
        netdrvUp: st.netdrvSeqUp,
        lastOp: "netdrv_drain",
      }
    },
  }

  action rawRadioEnter = all {
    st.devReady,
    not(st.scanning),
    not(st.rawRadio),
    st.mlmeState == "idle",
    st' = { ...st, rawRadio: true, lastOp: "raw_enter" },
  }

  action rawRadioExit = all {
    st.rawRadio,
    st' = { ...st, rawRadio: false, lastOp: "raw_exit" },
  }

  action step = any {
    devReadySet,
    scanStart,
    scanNoSetChannel,
    scanFinish,
    connectStart,
    authRespOk,
    authRespReject,
    assocRespOk,
    assocRespReject,
    eapolRxShort,
    eapolM1Rx,
    eapolM3RxValid,
    eapolM3RxBadKdl,
    eapolTimeout,
    keyInstallPtkDone,
    keyInstallGtkDone,
    keyInstallFallbackSw,
    groupRekeyM1,
    disconnectUser,
    peerDeauth,
    autoReconnectFire,
    netdrvDrain,
    rawRadioEnter,
    rawRadioExit,
  }

  val invTypeOk = all {
    st.mlmeState.in(Set("idle", "auth", "assoc", "4way", "key_install", "run")),
    st.wpaStep.in(Set("none", "m1_done", "m3_done")),
    st.keyPending.in(Set("none", "ptk", "gtk")),
    st.reconnectRetries >= 0 and st.reconnectRetries <= 2,
  }

  val invMutex = all {
    not(st.scanning and st.mlmeState != "idle"),
    not(st.rawRadio and st.scanning),
    not(st.rawRadio and st.mlmeState != "idle"),
  }

  val invWpaKeySafety = all {
    (st.mlmeState == "idle") implies (not(st.ptkValid) and st.keyPending == "none"),
    (st.mlmeState == "run" and st.wpaMode) implies st.ptkValid,
    (st.mlmeState == "key_install") implies (st.ptkValid and st.keyPending.in(Set("ptk", "gtk"))),
  }

  val invNoErrors = all {
    not(st.scanStuckErr),
    not(st.eapolShortOobErr),
    not(st.eapolKdlOobErr),
    not(st.keyLeakErr),
    not(st.netdrvOrderErr),
  }

  val invAll = all {
    invTypeOk,
    invMutex,
    invWpaKeySafety,
    invNoErrors,
  }

  temporal propScanTerminates =
    scanFinish.weakFair(vars) implies
      always(st.scanning implies eventually(not(st.scanning)))

  temporal propKeyInstallTerminates =
    (keyInstallPtkDone.weakFair(vars) and keyInstallGtkDone.weakFair(vars)) implies
      always((st.mlmeState == "key_install") implies eventually(st.mlmeState == "run" or st.mlmeState == "idle"))

  temporal propFourWayTerminates =
    (eapolM1Rx.weakFair(vars) and eapolM3RxValid.weakFair(vars) and eapolTimeout.weakFair(vars)) implies
      always((st.mlmeState == "4way") implies eventually(st.mlmeState != "4way"))
}

module vsf_wifi {
  import vsf_wifi_core(MODE = "contract").*
}

module vsf_wifi_mut_scan_stuck_no_setch {
  import vsf_wifi_core(MODE = "scan_stuck_no_setch").*
}

module vsf_wifi_mut_eapol_short_oob {
  import vsf_wifi_core(MODE = "eapol_short_oob").*
}

module vsf_wifi_mut_eapol_kdl_oob {
  import vsf_wifi_core(MODE = "eapol_kdl_oob").*
}

module vsf_wifi_mut_disconnect_keep_ptk {
  import vsf_wifi_core(MODE = "disconnect_keep_ptk").*
}

module vsf_wifi_mut_netdrv_mask_race {
  import vsf_wifi_core(MODE = "netdrv_mask_race").*
}
