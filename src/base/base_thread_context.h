#ifndef BASE_THREAD_CONTEXT_H
#define BASE_THREAD_CONTEXT_H

///////////////////////////
// NOTE: Per-Thread Context

typedef struct Thread_Context Thread_Context;
struct Thread_Context {
  Arena *arenas[2]; // NOTE: scratch arenas
};

/////////////////////////////////
// NOTE: Thread Context Functions

// NOTE: thread context allocation & selection
internal Thread_Context *tctx_alloc(void);
internal void            tctx_release(Thread_Context *tctx);
internal void            tctx_select(Thread_Context *tctx);
internal Thread_Context *tctx_current(void);

// NOTE: scratch arenas
internal Arena *tctx_get_scratch(Arena **conflicts, u32 num_conflicts);
#define scratch_begin(conflicts, num_conflicts) temp_begin(tctx_get_scratch((conflicts), (num_conflicts)))
#define scratch_end(scratch) temp_end(scratch)

#endif // BASE_THREAD_CONTEXT_H
