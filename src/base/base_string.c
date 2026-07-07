#ifndef BASE_STRING_C
#define BASE_STRING_C

//////////////////////////
// NOTE: Character Helpers

internal b32
char_is_space(u8 c) {
  b32 result = (c == ' ' || c == '\r' || c == '\n' || c == '\t' || c == '\v' || c == '\f');
  return(result);
}

internal b32
char_is_upper(u8 c) {
  b32 result = ('A' <= c && c <= 'Z');
  return(result);
}

internal b32
char_is_lower(u8 c) {
  b32 result = ('a' <= c && c <= 'z');
  return(result);
}

internal b32
char_is_alpha(u8 c) {
  b32 result = (char_is_upper(c) || char_is_lower(c));
  return(result);
}

internal b32
char_is_slash(u8 c) {
  b32 result = (c == '/' || c == '\\');
  return(result);
}

internal b32
char_is_digit(u8 c) {
  b32 result = ('0' <= c && c <= '9');
  return(result);
}

internal u8
lower_from_char(u8 c) {
  if (char_is_upper(c)) {
    c += ('a' - 'A');
  }
  return(c);
}

internal u8
upper_from_char(u8 c) {
  if (char_is_lower(c)) {
    c -= ('a' - 'A');
  }
  return(c);
}

internal u8
correct_slash_from_char(u8 c) {
  if (char_is_slash(c)) {
    c = '/';
  }
  return(c);
}

/////////////////////////////
// NOTE: C-String Measurement

internal u64
cstr8_len(u8 *cstr) {
  u64 len = 0;
  if (cstr) {
    u8 *ptr = cstr;
    for (;*ptr != 0; ptr += 1);
    len = (ptr - cstr);
  }
  return(len);
}

internal u64
cstr16_len(u16 *cstr) {
  u64 len = 0;
  if (cstr) {
    u16 *ptr = cstr;
    for (;*ptr != 0; ptr += 1);
    len = (ptr - cstr);
  }
  return(len);
}

internal u64
cstr32_len(u32 *cstr) {
  u64 len = 0;
  if (cstr) {
    u32 *ptr = cstr;
    for (;*ptr != 0; ptr += 1);
    len = (ptr - cstr);
  }
  return(len);
}

////////////////////////////
// NOTE: String Constructors

internal String8
str8_make(u8 *str, u64 len) {
  String8 result = {str, len};
  return(result);
}

internal String16
str16_make(u16 *str, u64 len) {
  String16 result = {str, len};
  return(result);
}

internal String32
str32_make(u32 *str, u64 len) {
  String32 result = {str, len};
  return(result);
}

internal String8
str8_range(u8 *first, u8 *one_past_last) {
  String8 result = {first, (one_past_last - first)};
  return(result);
}

internal String16
str16_range(u16 *first, u16 *one_past_last) {
  String16 result = {first, (one_past_last - first)};
  return(result);
}

internal String32
str32_range(u32 *first, u32 *one_past_last) {
  String32 result = {first, (one_past_last - first)};
  return(result);
}

internal String8
str8_cstr(u8 *cstr) {
  String8 result = {(u8 *)cstr, cstr8_len((u8 *)cstr)};
  return(result);
}

internal String16
str16_cstr(u16 *cstr) {
  String16 result = {(u16 *)cstr, cstr16_len((u16 *)cstr)};
  return(result);
}

internal String32
str32_cstr(u32 *cstr) {
  String32 result = {(u32 *)cstr, cstr32_len((u32* )cstr)};
  return(result);
}

////////////////////////
// NOTE: String Matching

internal b32
str8_match(String8 a, String8 b) {
  b32 result = 0;
  if (a.size == b.size) {
    result = 1;
    u64 size = min(a.size, b.size);
    for (u64 i = 0; i < size; i += 1) {
      u8 at = a.data[i];
      u8 bt = b.data[i];
      if (at != bt) {
        result = 0;
        break;
      }
    }
  }
  return(result);
}

internal u64
str8_find_first(String8 s, u8 c) {
  u64 result = 0;
  u8 *ptr = s.data;
  u8 *opl = ptr + s.size;
  for (; ptr < opl; ptr += 1) {
    if (*ptr == c) {
      result = ptr - s.data;
      break;
    }
  }
  return(result);
}

///////////////////////
// NOTE: String Slicing

internal String8
str8_substr(String8 s, u64 min, u64 max) {
  min = clamp_top(min, s.size);
  max = clamp_top(max, s.size);
  s.data += min;
  s.size = max - min;
  return(s);
}

internal String8
str8_skip(String8 s, u64 amt) {
  amt = clamp_top(amt, s.size);
  s.data += amt;
  s.size -= amt;
  return(s);
}

internal String8
str8_chop(String8 s, u64 amt) {
  amt = clamp_top(amt, s.size);
  s.size -= amt;
  return(s);
}

internal String8
str8_prefix(String8 s, u64 size) {
  size = clamp_top(size, s.size);
  s.size = size;
  return(s);
}

internal String8
str8_postfix(String8 s, u64 size) {
  size = clamp_top(size, s.size);
  s.data += s.size - size;
  s.size = size;
  return(s);
}

//////////////////////////
// NOTE: String Formatting

internal String8
str8_cat(Arena *arena, String8 a, String8 b) {
  String8 result = {0};
  result.size = a.size + b.size,
  result.data = push_array_no_zero(arena, u8, result.size + 1);
  memory_copy(result.data, a.data, a.size);
  memory_copy(result.data + a.size, b.data, b.size);
  result.data[result.size] = 0;
  return(result);
}

internal String8
str8_copy(Arena *arena, String8 s) {
  String8 result = {0};
  result.size = s.size;
  result.data = push_array_no_zero(arena, u8, result.size + 1);
  memory_copy(result.data, s.data, s.size);
  result.data[result.size] = 0;
  return(result);
}

internal String8
str8fv(Arena *arena, char *fmt, va_list args) {
  va_list args_copy;
  va_copy(args_copy, args);
  u32 bytes = vsnprintf(0, 0, fmt, args) + 1;
  String8 result = {0};
  result.data = push_array_no_zero(arena, u8, bytes);
  result.size = vsnprintf((char *)result.data, bytes, fmt, args_copy);
  result.data[result.size] = 0;
  va_end(args_copy);
  return(result);
}

internal String8
str8f(Arena *arena, char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  String8 result = str8fv(arena, fmt, args);
  va_end(args);
  return(result);
}

////////////////////
// NOTE: String List

internal String8_Node *
str8_list_push_node(String8_List *list, String8_Node *node) {
  sll_queue_push(list->first, list->last, node);
  list->count += 1;
  list->total_size += node->string.size;
  return(node);
}

internal String8_Node *
str8_list_push_node_and_set_string(String8_List *list, String8_Node *node, String8 s) {
  node->string = s;
  str8_list_push_node(list, node);
  return(node);
}

internal String8_Node *
str8_list_push(Arena *arena, String8_List *list, String8 s) {
  String8_Node *node = push_array_no_zero(arena, String8_Node, 1);
  str8_list_push_node_and_set_string(list, node, s);
  return(node);
}

internal String8_Node *
str8_list_push_copy(Arena *arena, String8_List *list, String8 s) {
  String8 copy = str8_copy(arena, s);
  String8_Node *result = str8_list_push(arena, list, copy);
  return(result);
}

internal String8_Node *
str8_list_pushf(Arena *arena, String8_List *list, char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  String8 string = str8fv(arena, fmt, args);
  String8_Node *result = str8_list_push(arena, list, string);
  va_end(args);
  return(result);
}

internal String8_List
str8_list_copy(Arena *arena, String8_List *list) {
  String8_List result = {0};
  for (String8_Node *node = list->first; node != 0; node = node->next) {
    str8_list_push_copy(arena, &result, node->string);
  }
  return(result);
}

internal void
str8_list_concat_in_place(String8_List *list, String8_List *to_push) {
  if (to_push->count != 0) {
    if (list->last) {
      list->count += to_push->count;
      list->total_size += to_push->total_size;
      list->last->next = to_push->first;
      list->last = to_push->last;
    } else {
      *list = *to_push;
    }
    memory_zero_struct(to_push);
  }
}

/////////////////////
// NOTE: String Array

internal String8_Array
str8_array_zero(void) {
  String8_Array result = {0};
  return(result);
}

internal String8_Array
str8_array_from_list(Arena *arena, String8_List *list) {
  String8_Array result = {0};
  result.count = list->count;
  result.total_size = list->total_size;
  result.data = push_array(arena, String8, result.count);
  u64 idx = 0;
  for (String8_Node *n = list->first; n != 0; n = n->next, idx += 1) {
    result.data[idx] = n->string;
  }
  return(result);
}

///////////////////////////////////
// NOTE: String Splitting & Joining

internal String8_List
str8_split(Arena *arena, String8 s, u8 *split_chars, u64 num_split_chars, String_Split_Flags flags) {
  String8_List list = {0};
  b32 keep_empties = (flags & STRING_SPLIT_FLAG_KEEP_EMPTIES);
  u8 *ptr = s.data;
  u8 *opl = ptr + s.size;
  for (;ptr < opl;) {
    u8 *first = ptr;
    for (;ptr < opl; ptr += 1) {
      u8 c = *ptr;
      b32 is_split = 0;
      for (u64 i = 0; i < num_split_chars; i += 1) {
        if (split_chars[i] == c) {
          is_split = 1;
          break;
        }
      }
      if (is_split) {
        break;
      }
    }
    String8 string = str8_range(first, ptr);
    if (keep_empties || string.size > 0) {
      str8_list_push(arena, &list, string);
    }
    ptr += 1;
  }
  return(list);
}

internal String8_List
str8_split_by_string_of_chars(Arena *arena, String8 s, String8 split_chars, String_Split_Flags flags) {
  String8_List result = str8_split(arena, s, split_chars.data, split_chars.size, flags);
  return(result);
}

internal String8
str8_list_join(Arena *arena, String8_List *list, String_Join *optional_params) {
  String_Join join = {0};
  if (optional_params != 0) {
    memory_copy_struct(&join, optional_params);
  }

  u64 sep_count = 0;
  if (list->count > 0) {
    sep_count = list->count - 1;
  }

  String8 result = {0};
  result.size = list->total_size + join.pre.size + sep_count*join.sep.size + join.post.size;
  u8 *ptr = result.data = push_array_no_zero(arena, u8, result.size + 1);

  memory_copy(ptr, join.pre.data, join.pre.size);
  ptr += join.pre.size;
  for (String8_Node *node = list->first; node != 0; node = node->next) {
    memory_copy(ptr, node->string.data, node->string.size);
    ptr += node->string.size;
    if (node->next != 0) {
      memory_copy(ptr, join.sep.data, join.sep.size);
      ptr += join.sep.size;
    }
  }
  memory_copy(ptr, join.post.data, join.post.size);
  ptr += join.post.size;
  *ptr = 0;

  return(result);
}

////////////////////////////
// NOTE: String Path Helpers

internal String8
str8_chop_last_slash(String8 s) {
  if (s.size > 0) {
    u8 *ptr = s.data + s.size - 1;
    for (; ptr >= s.data; ptr -= 1) {
      if (*ptr == '/' || *ptr == '\\') {
        break;
      }
    }
    if (ptr >= s.data) {
      s.size = ptr - s.data;
    } else {
      s.size = 0;
    }
  }
  return(s);
}

internal String8
str8_skip_last_slash(String8 s) {
  if (s.size > 0) {
    u8 *ptr = s.data + s.size - 1;
    for (; ptr >= s.data; ptr -= 1) {
      if (*ptr == '/' || *ptr == '\\') {
        break;
      }
    }
    if (ptr >= s.data) {
      ptr += 1;
      s.size = s.data + s.size - ptr;
      s.data = ptr;
    }
  }
  return(s);
}

internal String8
str8_chop_last_dot(String8 s) {
  String8 result = s;
  u64 idx = s.size;
  for (;idx > 0;) {
    idx -= 1;
    if (s.data[idx] == '.') {
      result = str8_prefix(s, idx);
      break;
    }
  }
  return(result);
}

internal String8
str8_skip_last_dot(String8 s) {
  String8 result = s;
  u64 idx = s.size;
  for (;idx > 0;) {
    idx -= 1;
    if (s.data[idx] == '.') {
      result = str8_skip(s, idx + 1);
      break;
    }
  }
  return(result);
}

internal String8
str8_chop_past_last_slash(String8 s) {
  if (s.size > 0) {
    u8 *ptr = s.data + s.size - 1;
    for (; ptr >= s.data; ptr -= 1) {
      if (*ptr == '/' || *ptr == '\\') {
        break;
      }
    }
    if (ptr >= s.data) {
      s.size = (ptr + 1) - s.data;
    } else {
      s.size = 0;
    }
  }
  return(s);
}

internal Path_Style
path_style_from_str8(String8 s) {
  Path_Style result = PATH_STYLE_RELATIVE;
  if (s.size >= 1 && s.data[0] == '/') {
    result = PATH_STYLE_ABSOLUTE_UNIX;
  } else if (s.size >= 2 && char_is_alpha(s.data[0]) && s.data[1] == ':') {
    if (s.size == 2 || char_is_slash(s.data[2])) {
      result = PATH_STYLE_ABSOLUTE_WINDOWS;
    }
  }
  return(result);
}

internal String8_List
str8_split_path(Arena *arena, String8 path) {
  String8_List result = str8_split(arena, path, (u8 *)"/\\", 2, 0);
  return(result);
}

internal void
str8_path_list_resolve_dots_in_place(String8_List *list, Path_Style style) {
  Temp scratch = scratch_begin(0, 0);
  typedef struct String8_Meta_Node String8_Meta_Node;
  struct String8_Meta_Node {
    String8_Meta_Node *next;
    String8_Node *node;
  };
  String8_Meta_Node *stack = 0;
  String8_Meta_Node *first_free_meta_node = 0;
  String8_Node *first = list->first;
  memory_zero_struct(list);
  for (String8_Node *node = first, *next = 0; node != 0; node = next) {
    next = node->next;
    if (node == first && style == PATH_STYLE_ABSOLUTE_WINDOWS) {
      str8_list_push_node(list, node);
      continue;
    }
    if (node->string.size == 1 && node->string.data[0] == '.') {
      continue;
    }
    if (node->string.size == 2 && node->string.data[0] == '.' && node->string.data[1] == '.') {
      if (stack) {
        list->count -= 1;
        list->total_size -= stack->node->string.size;
        sll_stack_pop(stack);
        if (!stack) {
          list->last = list->first;
        } else {
          list->last = stack->node;
        }
        continue;
      } else {
        str8_list_push_node(list, node);
        continue;
      }
    }
    str8_list_push_node(list, node);
    String8_Meta_Node *stack_node = first_free_meta_node;
    if (stack_node) {
      sll_stack_pop(first_free_meta_node);
    } else {
      stack_node = push_array_no_zero(scratch.arena, String8_Meta_Node, 1);
    }
    sll_stack_push(stack, stack_node);
    stack_node->node = node;
  }
  scratch_end(scratch);
}

internal String8
str8_path_list_join_by_style(Arena *arena, String8_List *list, Path_Style style) {
  String_Join join = {0};
  switch (style) {
    case PATH_STYLE_ABSOLUTE_WINDOWS: {
      join.sep = str8_lit("\\");
    } break;
    case PATH_STYLE_ABSOLUTE_UNIX: {
      join.pre = str8_lit("/");
      join.sep = str8_lit("/");
    } break;
    default: {
    } break;
  }
  String8 result = str8_list_join(arena, list, &join);
  return(result);
}

//////////////////////////////
// NOTE: Relative <-> Absolute

internal String8
path_absolute_dst_from_relative_dst_src(Arena *arena, String8 dst, String8 src) {
  String8 result = dst;
  Path_Style dst_style = path_style_from_str8(dst);
  if (dst.size != 0 && dst_style == PATH_STYLE_RELATIVE) {
    Temp scratch = scratch_begin(&arena, 1);
    String8 path = str8f(scratch.arena, "%.*s/%.*s", str8_varg(src), str8_varg(dst));
    String8_List list = str8_split_path(scratch.arena, path);
    Path_Style style = path_style_from_str8(src);
    str8_path_list_resolve_dots_in_place(&list, style);
    result = str8_path_list_join_by_style(arena, &list, style);
    scratch_end(scratch);
  }
  return(result);
}

/////////////////////////////////////////
// NOTE: UTF-8 & UTF-16 Decoding/Encoding

global const u8 utf8_class[32] = {
  1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,2,2,2,2,3,3,4,5,
};

internal Unicode_Decode
utf8_decode(u8 *str, u64 max) {
  Unicode_Decode result = {1, u32_max};
  u8 byte = str[0];
  u8 byte_class = utf8_class[byte >> 3];
  switch (byte_class) {
    case 1: {
      result.codepoint = byte;
    } break;
    case 2: {
      if (1 < max) {
        u8 count_byte = str[1];
        if (utf8_class[count_byte >> 3] == 0) {
          result.codepoint = ((byte & bitmask5) << 6);
          result.codepoint |= (count_byte & bitmask6);
          result.increment = 2;
        }
      }
    } break;
    case 3: {
      if (2 < max) {
        u8 count_byte[2] = {str[1], str[2]};
        if (utf8_class[count_byte[0] >> 3] == 0 &&
            utf8_class[count_byte[1] >> 3] == 0) {
          result.codepoint = ((byte & bitmask4) << 12);
          result.codepoint |= ((count_byte[0] & bitmask6) << 6);
          result.codepoint |=  (count_byte[1] & bitmask6);
          result.increment = 3;
        }
      }
    } break;
    case 4: {
      if (3 < max) {
        u8 count_byte[3] = {str[1], str[2], str[3]};
        if (utf8_class[count_byte[0] >> 3] == 0 &&
            utf8_class[count_byte[1] >> 3] == 0 &&
            utf8_class[count_byte[2] >> 3] == 0) {
          result.codepoint = ((byte & bitmask3) << 18);
          result.codepoint |= ((count_byte[0] & bitmask6) << 12);
          result.codepoint |= ((count_byte[1] & bitmask6) << 6);
          result.codepoint |=  (count_byte[2] & bitmask6);
          result.increment = 4;
        }
      }
    } break;
  }
  return(result);
}

internal Unicode_Decode
utf16_decode(u16 *str, u64 max) {
  Unicode_Decode result = {1, u32_max};
  result.codepoint = str[0];
  result.increment = 1;
  if (max > 1 &&
      0xD800 <= str[0] && str[0] < 0xDC00 &&
      0xDC00 <= str[1] && str[1] < 0xE000) {
    result.codepoint = ((str[0] - 0xD800) << 10) | ((str[1] - 0xDC00) + 0x10000);
    result.increment = 2;
  }
  return(result);
}

internal u32
utf8_encode(u8 *str, u32 codepoint) {
  u32 increment = 0;
  if (codepoint <= 0x7F) {
    str[0] = (u8)codepoint;
    increment = 1;
  } else if (codepoint <= 0x7FF) {
    str[0] = (u8)((bitmask2 << 6) | ((codepoint >> 6) & bitmask5));
    str[1] = (u8)(bit8 | (codepoint & bitmask6));
    increment = 2;
  } else if (codepoint <= 0xFFFF) {
    str[0] = (u8)((bitmask3 << 5) | ((codepoint >> 12) & bitmask4));
    str[1] = (u8)(bit8 | ((codepoint >> 6) & bitmask6));
    str[2] = (u8)(bit8 |  (codepoint       & bitmask6));
    increment = 3;
  } else if (codepoint <= 0x10FFFF) {
    str[0] = (u8)((bitmask4 << 4) | ((codepoint >> 18) & bitmask3));
    str[1] = (u8)(bit8 | ((codepoint >> 12) & bitmask6));
    str[2] = (u8)(bit8 | ((codepoint >>  6) & bitmask6));
    str[3] = (u8)(bit8 |  (codepoint        & bitmask6));
    increment = 4;
  } else {
    str[0] = '?';
    increment = 1;
  }
  return(increment);
}

internal u32
utf16_encode(u16 *str, u32 codepoint) {
  u32 increment = 1;
  if (codepoint == u32_max) {
    str[0] = (u16)'?';
  } else if (codepoint < 0x10000) {
    str[0] = (u16)codepoint;
  } else {
    u32 u = codepoint - 0x10000;
    str[0] = safe_cast_u16(0xD800 + (u >> 10));
    str[1] = safe_cast_u16(0xDC00 + (u & bitmask10));
    increment = 2;
  }
  return(increment);
}

///////////////////////////////////
// NOTE: Unicode String Conversions

internal String8
str8_from_16(Arena *arena, String16 in) {
  String8 result = {0};
  if (in.size) {
    u64 cap = in.size*3;
    u8 *data = push_array_no_zero(arena, u8, cap + 1);
    u16 *ptr = in.data;
    u16 *opl = ptr + in.size;
    u64 size = 0;
    Unicode_Decode consume;
    for (;ptr < opl; ptr += consume.increment) {
      consume = utf16_decode(ptr, opl - ptr);
      size += utf8_encode(data + size, consume.codepoint);
    }
    data[size] = 0;
    arena_pop(arena, (cap - size));
    result = str8_make(data, size);
  }
  return(result);
}

internal String16
str16_from_8(Arena *arena, String8 in) {
  String16 result = {0};
  if (in.size) {
    u64 cap = in.size*2;
    u16 *data = push_array_no_zero(arena, u16, cap + 1);
    u8 *ptr = in.data;
    u8 *opl = ptr + in.size;
    u64 size = 0;
    Unicode_Decode consume;
    for (;ptr < opl; ptr += consume.increment) {
      consume = utf8_decode(ptr, opl - ptr);
      size += utf16_encode(data + size, consume.codepoint);
    }
    data[size] = 0;
    arena_pop(arena, (cap - size)*2);
    result = str16_make(data, size);
  }
  return(result);
}

internal String8
str8_from_32(Arena *arena, String32 in) {
  String8 result = {0};
  if (in.size) {
    u64 cap = in.size*4;
    u8 *data = push_array_no_zero(arena, u8, cap + 1);
    u32 *ptr = in.data;
    u32 *opl = ptr + in.size;
    u64 size = 0;
    for (;ptr < opl; ptr += 1) {
      size += utf8_encode(data + size, *ptr);
    }
    data[size] = 0;
    arena_pop(arena, (cap - size));
    result = str8_make(data, size);
  }
  return(result);
}

internal String32
str32_from_8(Arena *arena, String8 in) {
  String32 result = {0};
  if (in.size) {
    u64 cap = in.size;
    u32 *data = push_array_no_zero(arena, u32, cap + 1);
    u8 *ptr = in.data;
    u8 *opl = ptr + in.size;
    u64 size = 0;
    Unicode_Decode consume;
    for (;ptr < opl; ptr += consume.increment) {
      consume = utf8_decode(ptr, opl - ptr);
      data[size] = consume.codepoint;
      size += 1;
    }
    data[size] = 0;
    arena_pop(arena, (cap - size)*4);
    result = str32_make(data, size);
  }
  return(result);
}

#endif // BASE_STRING_C
