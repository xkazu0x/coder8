#ifndef BASE_CORE_C
#define BASE_CORE_C

///////////////////
// NOTE: Safe Casts

internal u16
safe_cast_u16(u32 x) {
  assert_always(x <= u16_max);
  u16 result = (u16)x;
  return(result);
}

internal u32
safe_cast_u32(u64 x) {
  assert_always(x <= u32_max);
  u32 result = (u32)x;
  return(result);
}

/////////////////////
// NOTE: Bit Patterns

#if COMPILER_MSVC || (COMPILER_LLVM && OS_WINDOWS)

internal u64
ctz32(u32 mask) {
  unsigned long idx;
  _BitScanForward(&idx, mask);
  return(idx);
}

internal u64
ctz64(u64 mask) {
  unsigned long idx;
  _BitScanForward64(&idx, mask);
  return(idx);
}

#elif COMPILER_LLVM || COMPILER_GCC

internal u32
ctz32(u32 mask) {
  return(__builtin_ctz(mask));
}

internal u64
ctz64(u64 mask) {
  return(__builtin_ctzll(mask));
}

#else
# error Bit intrinsic functions not defined for this compiler.
#endif

#endif // BASE_CORE_C
