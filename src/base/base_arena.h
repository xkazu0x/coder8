#ifndef BASE_ARENA_H
#define BASE_ARENA_H

////////////////////
// NOTE: Arena Types

#define ARENA_HEADER_SIZE (sizeof(Arena))
#define ARENA_ALIGN (sizeof(void *))

typedef u64 Arena_Flags;
enum {
  ARENA_FLAG_NO_CHAIN = (1<<0),
};

typedef struct Arena_Params Arena_Params;
struct Arena_Params {
  Arena_Flags flags;
  u64 reserve_size;
  u64 commit_size;
  void *optional_backing_buffer;
};

typedef struct Arena Arena;
struct Arena {
  Arena *prev; // NOTE: previous arena in chain
  Arena *curr; // NOTE: current arena in chain
  Arena_Flags flags;
  u64 cmt_size;
  u64 res_size;
  u64 base_pos;
  u64 pos;
  u64 cmt;
  u64 res;
};

typedef struct Temp Temp;
struct Temp {
  Arena *arena;
  u64 pos;
};

////////////////////////
// NOTE: Arena Functions

global const u64 arena_default_reserve_size = MB(64);
global const u64 arena_default_commit_size = KB(64);
global const Arena_Flags arena_default_flags = 0;

// NOTE: arena creation/destruction
#define arena_alloc(...) _arena_alloc(&(Arena_Params){.reserve_size = arena_default_reserve_size, .commit_size = arena_default_commit_size, .flags = arena_default_flags, __VA_ARGS__})
internal Arena *_arena_alloc(Arena_Params *params);
internal void   arena_release(Arena *arena);

// NOTE: arena push/pop/pos core functions
internal void *arena_push(Arena *arena, u64 size, b32 zero);
internal u64   arena_pos(Arena *arena);
internal void  arena_pop_to(Arena *arena, u64 pos);

// NOTE: arena clear/pop helpers
internal void arena_clear(Arena *arena);
internal void arena_pop(Arena *arena, u64 amt);

// NOTE: temporary arena scopes
internal Temp temp_begin(Arena *arena);
internal void temp_end(Temp temp);

// NOTE: push helper macros
#define push_array_no_zero(arena, T, n) (T *)arena_push((arena), sizeof(T)*(n), (0))
#define push_array(arena, T, n) (T *)arena_push((arena), sizeof(T)*(n), (1))

#endif // BASE_ARENA_H
