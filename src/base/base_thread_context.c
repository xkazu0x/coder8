#ifndef BASE_THREAD_CONTEXT_C
#define BASE_THREAD_CONTEXT_C

///////////////////////////////
// NOTE: Thread Context Globals

thread_static Thread_Context *tctx_thread_local = 0;

/////////////////////////////////
// NOTE: Thread Context Functions

// NOTE: thread context allocation & selection
internal Thread_Context *
tctx_alloc(void) {
  Arena *arena_0 = arena_alloc();
  Arena *arena_1 = arena_alloc();
  Thread_Context *tctx = push_array(arena_0, Thread_Context, 1);
  tctx->arenas[0] = arena_0;
  tctx->arenas[1] = arena_1;
  return(tctx);
}

internal void 
tctx_release(Thread_Context *tctx) {
  arena_release(tctx->arenas[1]);
  arena_release(tctx->arenas[0]);
}

internal void
tctx_select(Thread_Context *tctx) {
  tctx_thread_local = tctx;
}

internal Thread_Context *
tctx_current(void) {
  return(tctx_thread_local);
}

// NOTE: scratch arenas
internal Arena *
tctx_get_scratch(Arena **conflicts, u32 num_conflicts) {
  Thread_Context *tctx = tctx_current();
  Arena *result = 0;
  Arena **arena_ptr = tctx->arenas;
  for (u64 i = 0; i < array_count(tctx->arenas); i += 1, arena_ptr += 1) {
    Arena **conflict_ptr = conflicts;
    b32 has_conflict = 0;
    for (u64 j = 0; j < num_conflicts; j += 1, conflict_ptr += 1) {
      if (*arena_ptr == *conflict_ptr) {
        has_conflict = 1;
        break;
      }
    }
    if (!has_conflict) {
      result = *arena_ptr;
      break;
    }
  }
  return(result);
}

#endif // BASE_THREAD_CONTEXT_C
