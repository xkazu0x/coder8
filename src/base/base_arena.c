#ifndef BASE_ARENA_C
#define BASE_ARENA_C

////////////////////////
// NOTE: Arena Functions

internal Arena *
_arena_alloc(Arena_Params *params) {
  u64 res_size = align_up_pow2(params->res_size, get_system_info()->page_size);
  u64 cmt_size = align_up_pow2(params->cmt_size, get_system_info()->page_size);
  void *base = params->opt_back_buffer;
  if (!base) {
    base = memory_reserve(res_size);
    memory_commit(base, cmt_size);
  }
  Arena *arena = (Arena *)base;
  arena->prev = 0;
  arena->curr = arena;
  arena->flags = params->flags;
  arena->res_size = params->res_size;
  arena->cmt_size = params->cmt_size;
  arena->base_pos = 0;
  arena->pos = ARENA_HEADER_SIZE;
  arena->cmt = cmt_size;
  arena->res = res_size;
  return(arena);
}

internal void
arena_release(Arena *arena) {
  for (Arena *curr = arena->curr, *prev = 0; curr != 0; curr = prev) {
    prev = curr->prev;
    memory_release(curr, curr->res);
  }
}

internal void *
arena_push(Arena *arena, u64 size, b32 zero) {
  Arena *curr = arena->curr;
  u64 pos_pre = align_up_pow2(curr->pos, ARENA_ALIGN);
  u64 pos_pst = pos_pre + size;

  // NOTE: compute the size to zero
  u64 size_to_zero = 0;
  if (zero) {
    size_to_zero = min(curr->cmt, pos_pst) - pos_pre;
  }

  // NOTE: chain, if needed
  if (curr->res < pos_pst && !(arena->flags & ARENA_FLAG_NO_CHAIN)) {
    u64 res_size = curr->res_size;
    u64 cmt_size = curr->cmt_size;
    if (size + ARENA_HEADER_SIZE > res_size) {
      res_size = align_up_pow2(size + ARENA_HEADER_SIZE, ARENA_ALIGN);
      cmt_size = align_up_pow2(size + ARENA_HEADER_SIZE, ARENA_ALIGN);
    }
    Arena *new_block = arena_alloc(.res_size = res_size, .cmt_size = cmt_size, .flags = curr->flags);
    new_block->base_pos = curr->base_pos + curr->res;
    sll_stack_push_n(arena->curr, new_block, prev);
    curr = new_block;
    pos_pre = align_up_pow2(curr->pos, ARENA_ALIGN);
    pos_pst = pos_pre + size;
  }

  // NOTE: commit new pages, if needed
  if (curr->cmt < pos_pst) {
    u64 cmt_pst_aligned = pos_pst + curr->cmt_size - 1;
    cmt_pst_aligned -= cmt_pst_aligned%curr->cmt_size;
    u64 cmt_pst_clamped = clamp_top(cmt_pst_aligned, curr->res);
    u64 cmt_size = cmt_pst_clamped - curr->cmt;
    u8 *cmt_ptr = (u8 *)curr + curr->cmt;
    memory_commit(cmt_ptr, cmt_size);
    curr->cmt = cmt_pst_clamped;
  }

  // NOTE: push onto current block
  void *result = 0;
  if (curr->cmt >= pos_pst) {
    result = (u8 *)curr + pos_pre;
    curr->pos = pos_pst;
    if (size_to_zero != 0) {
      memory_zero(result, size_to_zero);
    }
  }

  return(result);
}

internal u64
arena_pos(Arena *arena) {
  Arena *curr = arena->curr;
  u64 result = curr->base_pos + curr->pos;
  return(result);
}

internal void
arena_pop_to(Arena *arena, u64 pos) {
  u64 big_pos = clamp_bot(ARENA_HEADER_SIZE, pos);
  Arena *curr = arena->curr;
  for (Arena *prev = 0; curr->base_pos >= big_pos; curr = prev) {
    prev = curr->prev;
    memory_release(curr, curr->res);
  }
  arena->curr = curr;
  u64 new_pos = big_pos - curr->base_pos;
  assert_always(new_pos <= curr->pos);
  curr->pos = new_pos;
}

internal void
arena_clear(Arena *arena) {
  arena_pop_to(arena, 0);
}

internal void
arena_pop(Arena *arena, u64 amt) {
  u64 old_pos = arena_pos(arena);
  u64 new_pos = old_pos;
  if (amt < old_pos) {
    new_pos = old_pos - amt;
  }
  arena_pop_to(arena, new_pos);
}

internal Temp
temp_begin(Arena *arena) {
  u64 pos = arena_pos(arena);
  Temp result = {arena, pos};
  return(result);
}

internal void
temp_end(Temp temp) {
  arena_pop_to(temp.arena, temp.pos);
}

#endif //  BASE_ARENA_C
