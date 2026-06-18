#ifndef BASE_CORE_H
#define BASE_CORE_H

/////////////////////////
// NOTE: Foreign Includes

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <float.h>
#include <math.h>
#include <string.h>
#if COMPILER_MSVC || (COMPILER_LLVM && OS_WINDOWS)
#include <intrin.h>
#endif
#include <stdlib.h>
#undef min
#undef max

//////////////////////////
// NOTE: Codebase Keywords

#define internal static
#define global   static
#define local    static

#if COMPILER_MSVC
# define thread_static __declspec(thread)
#elif COMPILER_LLVM || COMPILER_GCC
# define thread_static __thread
#else
# error thread_static not defined for this compiler.
#endif

#if OS_WINDOWS
# define shared_function __declspec(dllexport)
#else
# define shared_function
#endif

//////////////
// NOTE: Units

#define KB(n) (((u64)(n))<<10)
#define MB(n) (((u64)(n))<<20)
#define GB(n) (((u64)(n))<<30)
#define TB(n) (((u64)(n))<<40)

#define thousand(n) ((n)*1000)
#define million(n)  ((n)*1000000)
#define billion(n)  ((n)*1000000000)

#define us_to_ms(n)  ((n)/thousand(1.0f))
#define us_to_sec(n) ((n)/million(1.0f))
#define ms_to_us(n)  ((n)*thousand(1.0f))
#define ms_to_sec(n) ((n)/thousand(1.0f))
#define sec_to_us(n) ((n)*million(1.0f))
#define sec_to_ms(n) ((n)*thousand(1.0f))

////////////////////////////
// NOTE: Clamps, Mins, Maxes

#define min(a, b) ((a)<(b)?(a):(b))
#define max(a, b) ((a)>(b)?(a):(b))
#define clamp_top(a, x) min(a, x);
#define clamp_bot(x, b) max(x, b);
#define clamp(a, x, b) (((x)<(a))?(a):((x)>(b))?(b):(x))

///////////////////////
// NOTE: Member Offsets

#define member_of(T, m)                 (((T *)0)->m)
#define offset_of(T, m)                 offsetof(T, m)
#define member_from_offset(T, ptr, off) (T)((((u8 *)ptr) + (off)))
#define member_from_ptr(T, ptr, m)      (void *)((((u8 *)ptr) + offset_of(T, m)))
#define cast_from_member(T, m, ptr)     (T *)((((u8 *)ptr) - offset_of(T, m)))

///////////////////////////////////
// NOTE: Foor-Loop Construct Macros

#define for_each_index(it, count)   for (uxx it = 0; it < (count); it += 1)
#define for_each_element(it, array) for (uxx it = 0; it < array_count(array); it += 1)
#define for_each_node(T, it, first) for (T *it = first; it != 0; it = it->next)

////////////////////////////////
// NOTE: Memory Operation Macros

#define memory_copy(dst, src, size) memmove((dst), (src), (size))
#define memory_set(dst, byte, size) memset((dst), (byte), (size))
#define memory_compare(a, b, size)  memcmp((a), (b), (size))

#define memory_copy_struct(dst, src)       memory_copy((dst), (src), sizeof(*(dst)))
#define memory_copy_array(dst, src)        memory_copy((dst), (src), sizeof(dst))
#define memory_copy_typed(dst, src, count) memory_copy((dst), (src), sizeof(*(dst))*(count))

#define memory_zero(dst, size)        memset((dst), 0, (size))
#define memory_zero_struct(dst)       memory_zero((dst), sizeof(*(dst)))
#define memory_zero_array(dst)        memory_zero((dst), sizeof(dst))
#define memory_zero_typed(dst, count) memory_zero((dst), sizeof(*(dst))*(count))

#define memory_match(a, b, size)  (memory_compare((a), (b), (size)) == 0)
#define memory_match_struct(a, b) memory_match((a), (b), sizeof(*(a)))
#define memory_match_array(a, b)  memory_match((a), (b), sizeof(a))

////////////////
// NOTE: Asserts

#if COMPILER_MSVC
# define trap() __debugbreak()
#elif COMPILER_LLVM || COMPILER_GCC
# define trap() __builtin_trap()
#else
# error Unknown trap intrinsic for this compiler.
#endif

#define assert_always(x) do{if(!(x)){trap();}}while(0)
#if BUILD_DEBUG
# define assert(x) assert_always(x)
#else
# define assert(x) (void)(x)
#endif
#define invalid_path    assert(!"invalid path!")
#define not_implemented assert(!"not implemented!")
#define static_assert(c, id) global u8 glue(id, __LINE__)[(c)?1:-1]

////////////////////////////////////
// NOTE: Linked List Building Macros

// NOTE: doubly-linked lists
#define dll_insert_np(f,l,p,n,next,prev)\
((f)==0) ?\
((f)=(l)=(n),(n)->next=(n)->prev=0) :\
((p)==0) ?\
((n)->next=(f),(f)->prev=(n),(f)=(n),(n)->prev=0) :\
((p)==(l)) ?\
((l)->next=(n),(n)->prev=(l),(l)=(n),(n)->next=0) :\
((((p)!=0 && (p)->next==0) ? (0) : ((p)->next->prev=(n))), ((n)->next=(p)->next),((p)->next=(n)),((n)->prev=(p)))
#define dll_remove_np(f, l, n, next, prev)\
(((n)==(f) ? (f)=(n)->next : (0)),\
  ((n)==(l) ? (l)=(l)->prev : (0)),\
  ((n)->prev==0 ? (0) : ((n)->prev->next=(n)->next)),\
  ((n)->next==0 ? (0) : ((n)->next->prev=(n)->prev)))
#define dll_insert(f,l,p,n)     dll_insert_np(f,l,p,n,next,prev)
#define dll_push_back(f, l, n)  dll_insert_np(f,l,l,n,next,prev)
#define dll_push_front(f, l, n) dll_insert_np(l,f,f,n,next,prev)
#define dll_remove(f, l, n)     dll_remove_np(f,l,n,next,prev)

// NOTE: singly-linked, doubly-headed lists (queues)
#define sll_queue_push_n(f, l, n, next)\
((f)==0 ?\
((f)=(l)=(n),(n)->next=0) :\
((l)->next=(n),(l)=(n),(n)->next=0))
#define sll_queue_push_front_n(f, l, n, next)\
((f)==(l) ?\
  ((f)=(l)=(n),(n)->next=0) :\
  ((n)->next=(f), (f)=(n)))
#define sll_queue_pop_n(f, l, next)\
((f)==(l) ?\
  ((f)=(l)=0) :\
  ((f)=(f)->next))
#define sll_queue_push(f, l, n)       sll_queue_push_n(f, l, n, next)
#define sll_queue_push_front(f, l, n) sll_queue_push_front_n(f, l, n, next)
#define sll_queue_pop(f, l)           sll_queue_pop_n(f, l, next)

// NOTE: singly-linked, singly-headed lists (stacks)
#define sll_stack_push_n(f, n, next) ((n)->next=(f),(f)=(n))
#define sll_stack_pop_n(f, next) ((f)=(f)->next)
#define sll_stack_push(f, n) sll_stack_push_n(f, n, next);
#define sll_stack_pop(f)     sll_stack_pop_n(f, next);

////////////////////////////
// NOTE: Misc. Helper Macros

#define _stringfy(s) #s
#define stringfy(s) _stringfy(s)

#define _glue(a, b) a##b
#define glue(a, b) _glue(a, b)

#define array_count(a) (sizeof(a)/sizeof(*(a)))

#define swap_t(T, a, b) do{T __t = (a); (a) = (b); (b) = __t;}while(0)
#define square(x) ((x)*(x))

#if ARCH_64BIT
#define int_from_ptr(ptr) ((u64)(ptr))
#elif ARCH_32BIT
#define int_from_ptr(ptr) ((u32)(ptr))
#else
#error Missing pointer-to-integer cast for this architecture.
#endif
#define ptr_from_int(i) (void *)(i)

#define compose_64bit(hi, lo) ((((u64)hi) << 32) | ((u64)lo))
#define compose_32bit(hi, lo) ((((u32)hi) << 16) | ((u32)lo))
#define align_up_pow2(x, b)  (((x) + (b) - 1)&(~((b) - 1)))
#define align_down_pow(x, b) ((x)&(~((b) - 1)))

///////////////////
// NOTE: Base Types

typedef uint8_t   u8;
typedef uint16_t  u16;
typedef uint32_t  u32;
typedef uint64_t  u64;
typedef int8_t    s8;
typedef int16_t   s16;
typedef int32_t   s32;
typedef int64_t   s64;
typedef s8        b8;
typedef s16       b16;
typedef s32       b32;
typedef s64       b64;
typedef float     f32;
typedef double    f64;
typedef void void_proc(void);

////////////////////////
// NOTE: Basic Constants

global f32 pi32 = 3.141592653589793f;
global f64 pi64 = 3.141592653589793;

global f32 tau32 = 6.283185307179586f;
global f64 tau64 = 6.283185307179586;

global u8  u8_max  = 0xff;
global u16 u16_max = 0xffff;
global u32 u32_max = 0xffffffff;
global u64 u64_max = 0xffffffffffffffffull;

global s8  s8_max  = (s8) 0x7f;
global s16 s16_max = (s16)0x7fff;
global s32 s32_max = (s32)0x7fffffff;
global s64 s64_max = (s64)0x7fffffffffffffffll;

global s8  s8_min  = (s8) 0x80;
global s16 s16_min = (s16)0x8000;
global s32 s32_min = (s32)0x80000000;
global s64 s64_min = (s64)0x8000000000000000ll;

global f32 f32_max = FLT_MAX;
global f32 f32_min = -FLT_MAX;

global const u32 bitmask1  = 0x00000001;
global const u32 bitmask2  = 0x00000003;
global const u32 bitmask3  = 0x00000007;
global const u32 bitmask4  = 0x0000000f;
global const u32 bitmask5  = 0x0000001f;
global const u32 bitmask6  = 0x0000003f;
global const u32 bitmask7  = 0x0000007f;
global const u32 bitmask8  = 0x000000ff;
global const u32 bitmask9  = 0x000001ff;
global const u32 bitmask10 = 0x000003ff;
global const u32 bitmask11 = 0x000007ff;
global const u32 bitmask12 = 0x00000fff;
global const u32 bitmask13 = 0x00001fff;
global const u32 bitmask14 = 0x00003fff;
global const u32 bitmask15 = 0x00007fff;
global const u32 bitmask16 = 0x0000ffff;
global const u32 bitmask17 = 0x0001ffff;
global const u32 bitmask18 = 0x0003ffff;
global const u32 bitmask19 = 0x0007ffff;
global const u32 bitmask20 = 0x000fffff;
global const u32 bitmask21 = 0x001fffff;
global const u32 bitmask22 = 0x003fffff;
global const u32 bitmask23 = 0x007fffff;
global const u32 bitmask24 = 0x00ffffff;
global const u32 bitmask25 = 0x01ffffff;
global const u32 bitmask26 = 0x03ffffff;
global const u32 bitmask27 = 0x07ffffff;
global const u32 bitmask28 = 0x0fffffff;
global const u32 bitmask29 = 0x1fffffff;
global const u32 bitmask30 = 0x3fffffff;
global const u32 bitmask31 = 0x7fffffff;
global const u32 bitmask32 = 0xffffffff;

global const u32 bit1  = (1<<0);
global const u32 bit2  = (1<<1);
global const u32 bit3  = (1<<2);
global const u32 bit4  = (1<<3);
global const u32 bit5  = (1<<4);
global const u32 bit6  = (1<<5);
global const u32 bit7  = (1<<6);
global const u32 bit8  = (1<<7);
global const u32 bit9  = (1<<8);
global const u32 bit10 = (1<<9);
global const u32 bit11 = (1<<10);
global const u32 bit12 = (1<<11);
global const u32 bit13 = (1<<12);
global const u32 bit14 = (1<<13);
global const u32 bit15 = (1<<14);
global const u32 bit16 = (1<<15);
global const u32 bit17 = (1<<16);
global const u32 bit18 = (1<<17);
global const u32 bit19 = (1<<18);
global const u32 bit20 = (1<<19);
global const u32 bit21 = (1<<20);
global const u32 bit22 = (1<<21);
global const u32 bit23 = (1<<22);
global const u32 bit24 = (1<<23);
global const u32 bit25 = (1<<24);
global const u32 bit26 = (1<<25);
global const u32 bit27 = (1<<26);
global const u32 bit28 = (1<<27);
global const u32 bit29 = (1<<28);
global const u32 bit30 = (1<<29);
global const u32 bit31 = (1<<30);
global const u32 bit32 = (u32)(1<<31);

///////////////////
// NOTE: Safe Casts

internal u16 safe_cast_u16(u32 x);
internal u32 safe_cast_u32(u64 x);

/////////////////////
// NOTE: Bit Patterns

internal u64 ctz32(u32 mask);
internal u64 ctz64(u64 mask);

//////////////////////////
// NOTE: @per_os_impl Time

internal u64  get_time_us(void);
internal void sleep_ms(u32 ms);

#endif // BASE_CORE_H
