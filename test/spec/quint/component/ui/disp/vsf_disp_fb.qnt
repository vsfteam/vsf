// @quint-json {"repo": "vsf", "suite": "component", "skip": ["vsf_disp_fb_mut_fire_forget_race", "vsf_disp_fb_mut_present_fail_no_rollback", "vsf_disp_fb_mut_refresh_oob_area", "vsf_disp_fb_mut_stage0_gap_race"], "entries": [{"id": "vsf_disp_fb_inv", "main": "vsf_disp_fb", "expect": "pass", "invariants": ["invAll"], "source": "vsf_disp_fb"}, {"id": "vsf_disp_fb_mut_clip_right_drop", "main": "vsf_disp_fb_mut_clip_right_drop", "expect": "violation", "invariants": ["invAll"], "source": "vsf_disp_fb"}]}
module vsf_disp_fb_core {
  const MODE: str

  pure val FB_IDS = Set(0, 1)
  pure val ROW_IDS = Set(0, 1)

  type DispFbState = {
    inited: bool,
    frontIdx: int,
    presentPending: bool,
    presentFromRefresh: bool,
    copyPending: bool,
    refreshStage: str,
    fbconReady: bool,
    fbconPaused: bool,
    fbconBusy: bool,
    dirtyRows: Set[int],
    fbDirty: int -> Set[int],
    cursorX: int,
    cursorY: int,
    raceErr: bool,
    rollbackErr: bool,
    oobAreaErr: bool,
    clipAsymErr: bool,
    lastOp: str,
  }

  var st: DispFbState
  val vars = st

  pure def backIdx(f: int): int = if (f == 0) 1 else 0

  action init = {
    st' = {
      inited: false,
      frontIdx: 0,
      presentPending: false,
      presentFromRefresh: false,
      copyPending: false,
      refreshStage: "idle",
      fbconReady: false,
      fbconPaused: false,
      fbconBusy: false,
      dirtyRows: Set(),
      fbDirty: Map(0 -> Set(), 1 -> Set()),
      cursorX: 0,
      cursorY: 0,
      raceErr: false,
      rollbackErr: false,
      oobAreaErr: false,
      clipAsymErr: false,
      lastOp: "none",
    }
  }

  action dispInit = all {
    not(st.inited),
    st' = {
      ...st,
      inited: true,
      frontIdx: 0,
      fbconReady: true,
      dirtyRows: ROW_IDS,
      fbDirty: Map(0 -> ROW_IDS, 1 -> ROW_IDS),
      lastOp: "init",
    },
  }

  action setFrontDirect = {
    nondet nextIdx = oneOf(FB_IDS)
    all {
      st.inited,
      not(st.copyPending),
      if (MODE == "fire_forget_race") {
        st' = {
          ...st,
          frontIdx: nextIdx,
          presentPending: true,
          presentFromRefresh: false,
          raceErr: st.raceErr or st.presentPending,
          lastOp: "set_front_direct",
        }
      } else {
        all {
          not(st.presentPending),
          st' = {
            ...st,
            frontIdx: nextIdx,
            presentPending: true,
            presentFromRefresh: false,
            lastOp: "set_front_direct",
          },
        }
      },
    }
  }

  action setFrontSubmitFail = {
    val nextIdx = backIdx(st.frontIdx)
    all {
      st.inited,
      not(st.copyPending),
      not(st.presentPending),
      if (MODE == "present_fail_no_rollback") {
        st' = {
          ...st,
          frontIdx: nextIdx,
          rollbackErr: true,
          lastOp: "set_front_fail",
        }
      } else {
        st' = {
          ...st,
          lastOp: "set_front_fail",
        }
      },
    }
  }

  action presentDone = all {
    st.presentPending,
    st' = {
      ...st,
      presentPending: false,
      presentFromRefresh: false,
      refreshStage: if (st.presentFromRefresh) "idle" else st.refreshStage,
      lastOp: "present_done",
    },
  }

  action refreshStartPartial = all {
    st.inited,
    st.refreshStage == "idle",
    not(st.copyPending),
    not(st.presentPending),
    st' = {
      ...st,
      copyPending: true,
      refreshStage: "stage0_sync",
      lastOp: "refresh_partial",
    },
  }

  action refreshStartFull = all {
    st.inited,
    st.refreshStage == "idle",
    not(st.copyPending),
    not(st.presentPending),
    st' = {
      ...st,
      copyPending: true,
      refreshStage: "stage1_blit",
      lastOp: "refresh_full",
    },
  }

  action refreshStartOob = all {
    st.inited,
    st.refreshStage == "idle",
    not(st.copyPending),
    not(st.presentPending),
    if (MODE == "refresh_oob_area") {
      st' = {
        ...st,
        oobAreaErr: true,
        lastOp: "refresh_oob",
      }
    } else {
      st' = {
        ...st,
        lastOp: "refresh_oob_reject",
      }
    },
  }

  action refreshStage0Done = all {
    st.refreshStage == "stage0_sync",
    st.copyPending,
    if (MODE == "stage0_gap_race") {
      st' = {
        ...st,
        copyPending: true,
        refreshStage: "stage1_blit",
        raceErr: true,
        lastOp: "stage0_done_race",
      }
    } else {
      st' = {
        ...st,
        copyPending: true,
        refreshStage: "stage1_blit",
        lastOp: "stage0_done",
      }
    },
  }

  action refreshStage1Done = all {
    st.refreshStage == "stage1_blit",
    st.copyPending,
    not(st.presentPending),
    st' = {
      ...st,
      copyPending: false,
      frontIdx: backIdx(st.frontIdx),
      presentPending: true,
      presentFromRefresh: true,
      refreshStage: "presenting",
      lastOp: "stage1_done",
    },
  }

  action gpuCopyClipRightEdge = all {
    st.inited,
    if (MODE == "clip_right_drop") {
      st' = {
        ...st,
        clipAsymErr: true,
        lastOp: "gpu_clip_right_drop",
      }
    } else {
      st' = {
        ...st,
        lastOp: "gpu_clip_right_ok",
      }
    },
  }

  action fbconPutChar = {
    val nextX = if (st.cursorX + 1 >= 2) 0 else st.cursorX + 1
    val wrap = st.cursorX + 1 >= 2
    val nextY = if (wrap) (if (st.cursorY + 1 >= 2) 1 else st.cursorY + 1) else st.cursorY
    val scrolled = wrap and (st.cursorY + 1 >= 2)
    val nextDirty = if (scrolled) ROW_IDS else st.dirtyRows.union(Set(st.cursorY))
    all {
      st.fbconReady,
      st' = {
        ...st,
        cursorX: nextX,
        cursorY: nextY,
        dirtyRows: nextDirty,
        lastOp: "fbcon_put",
      },
    }
  }

  action fbconClearScreen = all {
    st.fbconReady,
    st' = {
      ...st,
      cursorX: 0,
      cursorY: 0,
      dirtyRows: ROW_IDS,
      lastOp: "fbcon_clear",
    },
  }

  action fbconPause = all {
    st.fbconReady,
    not(st.fbconPaused),
    st' = { ...st, fbconPaused: true, lastOp: "fbcon_pause" },
  }

  action fbconResume = all {
    st.fbconReady,
    st.fbconPaused,
    st' = {
      ...st,
      fbconPaused: false,
      dirtyRows: ROW_IDS,
      fbDirty: Map(0 -> ROW_IDS, 1 -> ROW_IDS),
      lastOp: "fbcon_resume",
    },
  }

  action fbconFlushCommit = {
    val targetIdx = backIdx(st.frontIdx)
    val otherIdx = st.frontIdx
    val batch = st.dirtyRows
    all {
      st.fbconReady,
      not(st.fbconPaused),
      not(st.copyPending),
      not(st.presentPending),
      st.refreshStage == "idle",
      batch != Set(),
      st' = {
        ...st,
        frontIdx: targetIdx,
        dirtyRows: Set(),
        fbDirty: st.fbDirty.set(targetIdx, Set()).set(otherIdx, st.fbDirty.get(otherIdx).union(batch)),
        lastOp: "fbcon_flush",
      },
    }
  }

  action step = any {
    dispInit,
    setFrontDirect,
    setFrontSubmitFail,
    presentDone,
    refreshStartPartial,
    refreshStartFull,
    refreshStartOob,
    refreshStage0Done,
    refreshStage1Done,
    gpuCopyClipRightEdge,
    fbconPutChar,
    fbconClearScreen,
    fbconPause,
    fbconResume,
    fbconFlushCommit,
  }

  val invTypeOk = all {
    st.frontIdx.in(FB_IDS),
    st.refreshStage.in(Set("idle", "stage0_sync", "stage1_blit", "presenting")),
    st.dirtyRows.subseteq(ROW_IDS),
    FB_IDS.forall(i => st.fbDirty.get(i).subseteq(ROW_IDS)),
    st.cursorX >= 0 and st.cursorX < 2,
    st.cursorY >= 0 and st.cursorY < 2,
  }

  val invRefreshExcl = all {
    (st.refreshStage == "stage0_sync" or st.refreshStage == "stage1_blit") implies
      (st.copyPending and not(st.presentPending)),
    (st.refreshStage == "presenting") implies
      (st.presentPending and st.presentFromRefresh and not(st.copyPending)),
    (st.refreshStage == "idle") implies not(st.copyPending),
  }

  val invNoErrors = all {
    not(st.raceErr),
    not(st.rollbackErr),
    not(st.oobAreaErr),
    not(st.clipAsymErr),
  }

  val invAll = all {
    invTypeOk,
    invRefreshExcl,
    invNoErrors,
  }

  temporal propPresentTerminates =
    presentDone.weakFair(vars) implies
      always(st.presentPending implies eventually(not(st.presentPending)))

  temporal propRefreshTerminates =
    (refreshStage0Done.weakFair(vars) and refreshStage1Done.weakFair(vars) and presentDone.weakFair(vars)) implies
      always((st.refreshStage != "idle") implies eventually(st.refreshStage == "idle"))

  temporal propFbconDrain =
    (fbconFlushCommit.strongFair(vars) and
     refreshStage0Done.weakFair(vars) and refreshStage1Done.weakFair(vars) and presentDone.weakFair(vars)) implies
      always((st.fbconReady and not(st.fbconPaused) and st.dirtyRows != Set()) implies
        eventually(st.dirtyRows == Set() or st.fbconPaused))
}

module vsf_disp_fb {
  import vsf_disp_fb_core(MODE = "contract").*
}

module vsf_disp_fb_mut_fire_forget_race {
  import vsf_disp_fb_core(MODE = "fire_forget_race").*
}

module vsf_disp_fb_mut_present_fail_no_rollback {
  import vsf_disp_fb_core(MODE = "present_fail_no_rollback").*
}

module vsf_disp_fb_mut_refresh_oob_area {
  import vsf_disp_fb_core(MODE = "refresh_oob_area").*
}

module vsf_disp_fb_mut_stage0_gap_race {
  import vsf_disp_fb_core(MODE = "stage0_gap_race").*
}

module vsf_disp_fb_mut_clip_right_drop {
  import vsf_disp_fb_core(MODE = "clip_right_drop").*
}
