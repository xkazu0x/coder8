#ifndef BASE_FILE_C
#define BASE_FILE_C

///////////////////////
// NOTE: Handle Helpers

internal File
file_zero(void) {
  File result = {0};
  return(result);
}

internal b32
file_match(File a, File b) {
  b32 result = memory_match_struct(&a, &b);
  return(result);
}

/////////////////////
// NOTE: File Helpers

internal String8
string_from_file_min_max(Arena *arena, File file, u64 min, u64 max) {
  u64 pre_pos = arena_pos(arena);
  String8 result = {0};
  result.len = max - min;
  result.str = push_array_no_zero(arena, u8, result.len);
  u64 actual_read_size = file_read(file, min, max, result.str);
  if (actual_read_size < result.len) {
    arena_pop_to(arena, pre_pos + actual_read_size);
    result.len = actual_read_size;
  }
  return(result);
}

internal String8
data_from_file_path(Arena *arena, String8 path) {
  File file = file_open(path, FILE_FLAG_READ | FILE_FLAG_SHARE_READ);
  File_Properties props = properties_from_file(file);
  String8 result = string_from_file_min_max(arena, file, 0, props.size);
  file_close(file);
  return(result);
}

#endif // BASE_FILE_C
