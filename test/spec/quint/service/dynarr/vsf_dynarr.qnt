// @quint-json {"skip": ["dynarr_fixed", "dynarr_buggy"]}
// Quint specification for vsf_dynarr (source/service/dynarr/vsf_dynarr.c)
// Focus: symmetric and asymmetric (item_num_per_buf_bitlen, buf_num_per_table_bitlen)
// geometry and per-buffer byte allocation sizing.
module vsf_dynarr_spec_core {
  const MUT_ID: int

  pure val BITLENS: Set[int] = Set(1, 2, 3)
  pure val ITEM_SIZES: Set[int] = Set(4, 8)
  pure val MAX_BUF_COUNT: int = 8

  var item_bitlen: int
  var buf_bitlen: int
  var item_size: int
  var arr_len: int
  var live_bufs: int
  var live_tables: int
  var allocated_buf_bytes: int
  var oob_write: bool
  var last_op: str

  pure def pow2(b: int): int =
    if (b == 0) 1
    else if (b == 1) 2
    else if (b == 2) 4
    else if (b == 3) 8
    else 16

  pure def calc_buf_num(len: int, it_bitlen: int): int =
    if (len <= 0) 0
    else {
      val per_buf = pow2(it_bitlen)
      (len + per_buf - 1) / per_buf
    }

  pure def calc_table_num(buf_num: int, tb_bitlen: int): int =
    if (buf_num <= 0) 0
    else {
      val per_table = pow2(tb_bitlen)
      (buf_num + per_table - 1) / per_table
    }

  val item_num_per_buf: int = pow2(item_bitlen)
  val buf_num_per_table: int = pow2(buf_bitlen)

  // Models vsf_dynarr_init: aligns item_size to 4 bytes and starts with empty table_list and length = 0.
  // Nondeterministically covers all three regimes:
  //   item_bitlen < buf_bitlen, item_bitlen == buf_bitlen, item_bitlen > buf_bitlen.
  action init = {
    nondet ib = oneOf(BITLENS)
    nondet bb = oneOf(BITLENS)
    nondet isz = oneOf(ITEM_SIZES)
    all {
      item_bitlen' = ib,
      buf_bitlen' = bb,
      item_size' = isz,
      arr_len' = 0,
      live_bufs' = 0,
      live_tables' = 0,
      allocated_buf_bytes' = 0,
      oob_write' = false,
      last_op' = "init",
    }
  }

  // Models vsf_dynarr_set_size(dynarr, size):
  // Fixed (MUT_ID == 0): buffer_size = item_num_per_buf * item_size
  // Buggy (MUT_ID == 1, vsf_dynarr.c:82): buffer_size = buf_num_per_table * item_size
  action actSetSize = {
    val max_len = pow2(item_bitlen) * MAX_BUF_COUNT
    nondet new_size = oneOf(0.to(max_len))
    val new_bufs = calc_buf_num(new_size, item_bitlen)
    val new_tables = calc_table_num(new_bufs, buf_bitlen)
    val req_buf_bytes =
      if (MUT_ID == 1) buf_num_per_table * item_size
      else item_num_per_buf * item_size
    val next_alloc_bytes =
      if (new_bufs == 0) 0
      else if (new_bufs > live_bufs)
        if (live_bufs == 0 or req_buf_bytes < allocated_buf_bytes) req_buf_bytes
        else allocated_buf_bytes
      else allocated_buf_bytes
    all {
      item_bitlen' = item_bitlen,
      buf_bitlen' = buf_bitlen,
      item_size' = item_size,
      arr_len' = new_size,
      live_bufs' = new_bufs,
      live_tables' = new_tables,
      allocated_buf_bytes' = next_alloc_bytes,
      oob_write' = oob_write,
      last_op' =
        if (new_bufs > live_bufs) "grow"
        else if (new_bufs < live_bufs) "shrink"
        else "same_buf",
    }
  }

  // Models vsf_dynarr_get(dynarr, pos) + item write at pos < arr_len:
  // item_idx = pos & ((1 << item_num_per_buf_bitlen) - 1)
  // Writing item_size bytes at item_idx requires (item_idx + 1) * item_size <= allocated_buf_bytes.
  action actAccessItem = all {
    arr_len > 0,
    nondet pos = oneOf(0.to(pow2(item_bitlen) * MAX_BUF_COUNT - 1).filter(p => p < arr_len))
    val item_idx = pos % item_num_per_buf
    val end_offset = (item_idx + 1) * item_size
    val is_oob = end_offset > allocated_buf_bytes
    all {
      item_bitlen' = item_bitlen,
      buf_bitlen' = buf_bitlen,
      item_size' = item_size,
      arr_len' = arr_len,
      live_bufs' = live_bufs,
      live_tables' = live_tables,
      allocated_buf_bytes' = allocated_buf_bytes,
      oob_write' = (oob_write or is_oob),
      last_op' = "access",
    }
  }

  // Models vsf_dynarr_fini(dynarr): frees all buffers/tables and resets length = 0.
  action actFini = all {
    item_bitlen' = item_bitlen,
    buf_bitlen' = buf_bitlen,
    item_size' = item_size,
    arr_len' = 0,
    live_bufs' = 0,
    live_tables' = 0,
    allocated_buf_bytes' = 0,
    oob_write' = oob_write,
    last_op' = "fini",
  }

  action step = any {
    actSetSize,
    actAccessItem,
    actFini,
  }

  // Core sizing invariant: any live data buffer must hold all item_num_per_buf items.
  invariant invBufCapacity =
    live_bufs > 0 implies allocated_buf_bytes >= item_num_per_buf * item_size

  invariant invNoOobWrite =
    not(oob_write)

  invariant invGeometry = all {
    item_bitlen.in(BITLENS),
    buf_bitlen.in(BITLENS),
    item_size.in(ITEM_SIZES),
    arr_len >= 0,
    live_bufs == calc_buf_num(arr_len, item_bitlen),
    live_tables == calc_table_num(live_bufs, buf_bitlen),
    (live_bufs == 0) iff (allocated_buf_bytes == 0),
  }

  invariant invAll =
    invBufCapacity and invNoOobWrite and invGeometry

  // Regime reachability witnesses (expected to be violated by quint when checking negation):
  invariant noWitSym = not(item_bitlen == buf_bitlen and live_bufs > 0)
  invariant noWitItemLtBuf = not(item_bitlen < buf_bitlen and live_bufs > 0)
  invariant noWitItemGtBuf = not(item_bitlen > buf_bitlen and live_bufs > 0)
}

module dynarr_fixed {
  import vsf_dynarr_spec_core(MUT_ID = 0).*
}

module dynarr_buggy {
  import vsf_dynarr_spec_core(MUT_ID = 1).*
}
