#include "base/base.h"
#include "wm/wm.h"

#include "base/base.c"
#include "wm/wm.c"

#include <timeapi.h> // NOTE: timeBeginPeriod()
#pragma comment(lib, "winmm.lib")

// TODO: Notes
// [x] filter by text, string search
// [x] sort by best match
// [ ] autocomplete word

//////////////
// NOTE: Types

typedef struct Byte_Parser Byte_Parser;
struct Byte_Parser {
  String8 stream;
  u8 *ptr, *opl;
};

typedef struct Fixed_Font Fixed_Font;
struct Fixed_Font {
  String8 chars;
  u32 atlas_pitch;
  u32 glyph_w;
  u32 glyph_h;
  u32 **glyph_data_from_char_idx_table;
};

typedef struct R_Texture2D R_Texture2D;
struct R_Texture2D {
  s32 w;
  s32 h;
  s32 pitch;
  u32 *data;
};

#define TEXT_INPUT_BUFFER_SIZE 32
typedef struct Text_Input Text_Input;
struct Text_Input {
  u64 cursor;
  u64 buffer_size;
  u8 buffer[TEXT_INPUT_BUFFER_SIZE];
};

typedef struct Time_Info Time_Info;
struct Time_Info {
  u64 last_raw_us_per_frame;
  u64 last_us_per_frame;
};

//////////////////////////////
// NOTE: Byte Parser Functions

internal Byte_Parser
byte_parser_make(String8 stream) {
  Byte_Parser result = {0};
  result.stream = stream;
  result.ptr = stream.str;
  result.opl = result.ptr + stream.len;
  return(result);
}

internal void
byte_parser_reset(Byte_Parser *p) {
  p->ptr = p->stream.str;
  p->opl = p->ptr + p->stream.len;
}

internal u8
byte_get8(Byte_Parser *p) {
  u8 result = 0;
  if (p->ptr < p->opl) {
    result = *p->ptr++;
  }
  return(result);
}

internal u16
byte_get16le(Byte_Parser *p) {
  u8 lo = byte_get8(p);
  u8 hi = byte_get8(p);
  u16 result = (hi << 8) | lo;
  return(result);
}

internal u32
byte_get32le(Byte_Parser *p) {
  u16 lo = byte_get16le(p);
  u16 hi = byte_get16le(p);
  u32 result = (hi << 16) | lo;
  return(result);
}

////////////////////
// NOTE: Bmp Loading

typedef struct Bmp_Info Bmp_Info;
struct Bmp_Info {
  u32 w, h, bpp;
  u32 off, hsz;
  u32 r_mask, g_mask, b_mask, a_mask;
};

internal b32
bmp_test(Byte_Parser *p) {
  if (byte_get8(p) != 'B') invalid_path;
  if (byte_get8(p) != 'M') invalid_path;
  byte_get32le(p); // discard filesize
  byte_get16le(p); // discard reserved
  byte_get16le(p); // discard reserved
  byte_get32le(p); // discard data offset
  u32 sz = byte_get32le(p);
  b32 result = (sz == 12 || sz == 40 || sz == 56 || sz == 108 || sz == 124);
  byte_parser_reset(p);
  return(result);
}

internal void
bmp_parse(Byte_Parser *p, Bmp_Info *info) {
  u32 hsz;
  if (byte_get8(p) != 'B') invalid_path;
  if (byte_get8(p) != 'M') invalid_path;
  byte_get32le(p); // discard filesize
  byte_get16le(p); // discard reserved
  byte_get16le(p); // discard reserved
  info->off = byte_get32le(p);
  info->hsz = hsz = byte_get32le(p);
  info->r_mask = info->g_mask = info->b_mask = info->a_mask = 0;
  if (hsz != 12 && hsz != 40 && hsz != 56 && hsz != 108 && hsz != 124) invalid_path;
  if (hsz == 12) {
    info->w = byte_get16le(p);
    info->h = byte_get16le(p);
  } else {
    info->w = byte_get32le(p);
    info->h = byte_get32le(p);
  }
  if (byte_get16le(p) != 1) invalid_path;
  info->bpp = byte_get16le(p);
  if (hsz != 12) {
    u32 compress = byte_get32le(p);
    if (compress == 1 || compress == 2) invalid_path;
    if (compress == 3 && info->bpp != 16 && info->bpp != 32) invalid_path;
    if (compress >= 4) invalid_path;
    byte_get32le(p); // discard size of image
    byte_get32le(p); // discard hres
    byte_get32le(p); // discard vres
    byte_get32le(p); // discard colors used
    byte_get32le(p); // discard colors important
    if (hsz == 40) {
      if (info->bpp == 16) {
        info->r_mask = bitmask5 << 11;
        info->g_mask = bitmask6 << 5;
        info->b_mask = bitmask5 << 0;
      } else if (info->bpp == 32) {
        info->r_mask = bitmask8 << 16;
        info->g_mask = bitmask8 << 8;
        info->b_mask = bitmask8 << 0;
        info->a_mask = bitmask8 << 24;
      }
    }
    if (hsz == 56 || hsz == 108 || hsz == 124) {
      if (compress == 0) {
        if (info->bpp == 16) {
          info->r_mask = bitmask5 << 11;
          info->g_mask = bitmask6 << 5;
          info->b_mask = bitmask5 << 0;
        } else if (info->bpp == 32) {
          info->r_mask = bitmask8 << 16;
          info->g_mask = bitmask8 << 8;
          info->b_mask = bitmask8 << 0;
          info->a_mask = bitmask8 << 24;
        }
      } else if (compress == 3) {
        info->r_mask = byte_get32le(p);
        info->g_mask = byte_get32le(p);
        info->b_mask = byte_get32le(p);
        info->a_mask = byte_get32le(p);
      }
    }
    if (hsz == 108 || hsz == 124) {
      byte_get32le(p); // discard color space
      for (u32 i = 0; i < 12; i += 1) {
        byte_get32le(p); // discard color space parameters
      }
      if (hsz == 124) {
        byte_get32le(p); // discard rendering intent
        byte_get32le(p); // discard offset of profile data
        byte_get32le(p); // discard size of profile data
        byte_get32le(p); // discard reserved
      }
    }
  }
}

internal void *
bmp_load(Arena *arena, String8 path, u32 *w, u32 *h) {
  void *result = 0;
  Temp scratch = scratch_begin(&arena, 1);
  String8 data = data_from_file_path(scratch.arena, path);
  if (data.len != 0) {
    Bmp_Info info = {0};
    Byte_Parser p = byte_parser_make(data);
    if (!bmp_test(&p)) invalid_path;
    bmp_parse(&p, &info);
    if (info.bpp != 32) invalid_path;
    *w = info.w;
    *h = info.h;
    result = push_array(arena, u8, info.w*info.h*(info.bpp/8));
    u32 row_sz = info.w*info.bpp/8;
    u8 *dst = (u8 *)result + (info.h - 1)*row_sz;
    u8 *src = data.str + info.off;
    for (u32 i = 0; i < info.h; i += 1) {
      memory_copy(dst, src, row_sz);
      dst -= row_sz;
      src += row_sz;
    }
  }
  scratch_end(scratch);
  return(result);
}

/////////////////////////////
// NOTE: Fixed Font Functions

internal Fixed_Font
font_from_bmp_load(Arena *arena, String8 path, u32 glyph_w, u32 glyph_h, String8 chars) {
  u32 image_w, image_h;
  void *image_data = bmp_load(arena, path, &image_w, &image_h);
  Fixed_Font font = {0};
  font.chars = str8_copy(arena, chars);
  font.atlas_pitch = image_w;
  font.glyph_w = glyph_w;
  font.glyph_h = glyph_h;
  font.glyph_data_from_char_idx_table = push_array(arena, u32 *, font.chars.len);
  u32 glyph_count_x = image_w/glyph_w;
  for (u32 i = 0; i < chars.len; i += 1) {
    u32 glyph_x = (i%glyph_count_x);
    u32 glyph_y = (i/glyph_count_x);
    font.glyph_data_from_char_idx_table[i] = (u32 *)image_data + glyph_y*glyph_h*image_w + glyph_x*glyph_w;
  }
  return(font);
}

internal R_Texture2D
font_get_glyph(Fixed_Font font, u8 c) {
  R_Texture2D result = {0};
  result.w = font.glyph_w;
  result.h = font.glyph_h;
  result.pitch = font.atlas_pitch;
  result.data = font.glyph_data_from_char_idx_table[str8_find_first(font.chars, c)];
  return(result);
}

//////////////////////
// NOTE: Color Helpers

// NOTE: defined colors
#define MASK_OUT_COLOR    0xffff00ff
#define BLACK_COLOR       0xff000000
#define WHITE_COLOR       0xffc1c1c1
#define GRAY_LIGHT_COLOR  0xff808080
#define GRAY_DARK_COLOR   0xff101010
#define GREEN_LIGHT_COLOR 0xffa5aaa7
#define GREEN_DARK_COLOR  0xff626b67
#define RED_COLOR         0xffaa2020

internal u32
argb_pack(u8 r, u8 g, u8 b, u8 a) {
  u32 result = ((a<<24)|(r<<16)|(g<<8)|(b<<0));
  return(result);
}

internal void
argb_unpack(u32 color, u8 *r, u8 *g, u8 *b, u8 *a) {
  *a = ((color>>24)&0xff);
  *r = ((color>>16)&0xff);
  *g = ((color>>8)&0xff);
  *b = ((color>>0)&0xff);
}

internal u32
argb_from_normal(Vector4 n) {
  u8 r = (u8)(255.0f*n.r);
  u8 g = (u8)(255.0f*n.g);
  u8 b = (u8)(255.0f*n.b);
  u8 a = (u8)(255.0f*n.a);
  u32 result = argb_pack(r, g, b, a);
  return(result);
}

internal Vector4
normal_from_argb(u32 color) {
  u8 r, g, b, a;
  argb_unpack(color, &r, &g, &b, &a);
  Vector4 result = {r/255.0f, g/255.0f, b/255.0f, a/255.0f};
  return(result);
}

internal u32
linear_color_blend(u32 c0, u32 c1) {
  u8 r0, g0, b0, a0;
  u8 r1, g1, b1, a1;
  argb_unpack(c0, &r0, &g0, &b0, &a0);
  argb_unpack(c1, &r1, &g1, &b1, &a1);
  f32 t = a1/255.0f;
  u8 r = (u8)(r0 + t*(r1 - r0));
  u8 b = (u8)(b0 + t*(b1 - b0));
  u8 g = (u8)(g0 + t*(g1 - g0));
  u8 a = a0;
  u32 result = argb_pack(r, g, b, a);
  return(result);
}

/////////////////////////
// NOTE: Render Functions

internal R_Texture2D
r_tex2d_alloc(Arena *arena, u32 w, u32 h) {
  R_Texture2D result = {0};
  result.w = w;
  result.h = h;
  result.pitch = w;
  result.data = push_array(arena, u32, w*h);
  return(result);
}

internal void
r_clear(R_Texture2D target, u32 color) {
  u32 *row = target.data;
  for (s32 y = 0; y < target.h; y += 1) {
    u32 *pixel = row;
    for (s32 x = 0; x < target.w; x += 1) {
      *pixel++ = color;
    }
    row += target.pitch;
  }
}

internal void
r_rect(R_Texture2D target, s32 x0, s32 y0, s32 x1, s32 y1, u32 color) {
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > target.w) max_x = target.w;
  if (max_y > target.h) max_y = target.h;
  u32 *row = target.data + min_y*target.pitch + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    u32 *pixel = row;
    for (s32 x = min_x; x < max_x; x += 1) {
      *pixel++ = color;
    }
    row += target.pitch;
  }
}

internal void
r_texture(R_Texture2D target, s32 x0, s32 y0, s32 x1, s32 y1, R_Texture2D texture) {
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  s32 dx = max_x - min_x;
  s32 dy = max_y - min_y;
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > target.w) max_x = target.w;
  if (max_y > target.h) max_y = target.h;
  u32 *src_row = texture.data;
  u32 *dst_row = target.data + min_y*target.pitch + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    u32 *src_pixel = src_row + ((s32)(((f32)(y - min_y)/(f32)dy)*texture.h)*texture.pitch);
    u32 *dst_pixel = dst_row;
    for (s32 x = min_x; x < max_x; x += 1) {
      u32 src_color = *(src_pixel + ((s32)(((f32)(x - min_x)/(f32)dx)*texture.w)));
      u32 dst_color = *dst_pixel;
      *dst_pixel++ = linear_color_blend(dst_color, src_color);
    }
    dst_row += target.pitch;
  }
}

internal void
r_texture_mask(R_Texture2D target, s32 x0, s32 y0, s32 x1, s32 y1, R_Texture2D texture, u32 mask) {
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  s32 dx = max_x - min_x;
  s32 dy = max_y - min_y;
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > target.w) max_x = target.w;
  if (max_y > target.h) max_y = target.h;
  u32 *src_row = texture.data;
  u32 *dst_row = target.data + min_y*target.pitch + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    u32 *src_pixel = src_row + ((s32)(((f32)(y - min_y)/(f32)dy)*texture.h)*texture.pitch);
    u32 *dst_pixel = dst_row;
    for (s32 x = min_x; x < max_x; x += 1) {
      u32 src_color = *(src_pixel + ((s32)(((f32)(x - min_x)/(f32)dx)*texture.w)));
      if (src_color != mask) {
        *dst_pixel = src_color;
      }
      dst_pixel += 1;
    }
    dst_row += target.pitch;
  }
}

internal void
r_texture_color_mask(R_Texture2D target, s32 x0, s32 y0, s32 x1, s32 y1, R_Texture2D texture, Vector4 color, u32 mask) {
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  s32 dx = max_x - min_x;
  s32 dy = max_y - min_y;
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > target.w) max_x = target.w;
  if (max_y > target.h) max_y = target.h;
  u32 *src_row = texture.data;
  u32 *dst_row = target.data + min_y*target.pitch + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    u32 *src_pixel = src_row + ((s32)(((f32)(y - min_y)/(f32)dy)*texture.h)*texture.pitch);
    u32 *dst_pixel = dst_row;
    for (s32 x = min_x; x < max_x; x += 1) {
      u32 src_color = *(src_pixel + ((s32)(((f32)(x - min_x)/(f32)dx)*texture.w)));
      if (src_color != mask) {
        u32 dst_color = *dst_pixel;
        u8 r0, g0, b0, a0;
        u8 r1, g1, b1, a1;
        argb_unpack(dst_color, &r0, &g0, &b0, &a0);
        argb_unpack(src_color, &r1, &g1, &b1, &a1);
        r1 = (u8)(r1*color.r);
        g1 = (u8)(g1*color.g);
        b1 = (u8)(b1*color.b);
        a1 = (u8)(a1*color.a);
        f32 t = a1/255.0f;
        u8 r = (u8)(r0 + t*(r1 - r0));
        u8 b = (u8)(b0 + t*(b1 - b0));
        u8 g = (u8)(g0 + t*(g1 - g0));
        u8 a = a0;
        src_color = argb_pack(r, g, b, a);
        *dst_pixel = src_color;
      }
      dst_pixel += 1;
    }
    dst_row += target.pitch;
  }
}

internal void
r_char(R_Texture2D target, s32 x, s32 y, u8 c, Fixed_Font font) {
  R_Texture2D glyph = font_get_glyph(font, c);
  r_texture(target, x, y, x+glyph.w, y+glyph.h, glyph);
}

internal void
r_char_mask(R_Texture2D target, s32 x, s32 y, u8 c, Fixed_Font font, u32 mask) {
  R_Texture2D glyph = font_get_glyph(font, c);
  r_texture_mask(target, x, y, x+glyph.w, y+glyph.h, glyph, mask);
}

internal void
r_char_color_mask(R_Texture2D target, s32 x, s32 y, u8 c, Fixed_Font font, Vector4 color, u32 mask) {
  R_Texture2D glyph = font_get_glyph(font, c);
  r_texture_color_mask(target, x, y, x+glyph.w, y+glyph.h, glyph, color, mask);
}

internal void
r_text(R_Texture2D target, s32 x, s32 y, String8 text, Fixed_Font font) {
  u32 glyph_x = x;
  u32 glyph_y = y;
  for (u64 i = 0; i < text.len; i += 1) {
    u8 c = text.str[i];
    switch (c) {
      case '\n': {
        glyph_x = x;
        glyph_y += font.glyph_h;
        continue;
      } break;
      case '\t': {
        glyph_x += font.glyph_w*2;
        continue;
      } break;
    }
    r_char(target, glyph_x, glyph_y, c, font);
    glyph_x += font.glyph_w;
  }
}

internal void
r_text_mask(R_Texture2D target, s32 x, s32 y, String8 text, Fixed_Font font, u32 mask) {
  u32 glyph_x = x;
  u32 glyph_y = y;
  for (u64 i = 0; i < text.len; i += 1) {
    u8 c = text.str[i];
    switch (c) {
      case '\n': {
        glyph_x = x;
        glyph_y += font.glyph_h;
        continue;
      } break;
      case '\t': {
        glyph_x += font.glyph_w*2;
        continue;
      } break;
    }
    r_char_mask(target, glyph_x, glyph_y, c, font, mask);
    glyph_x += font.glyph_w;
  }
}

internal void
r_text_color_mask(R_Texture2D target, s32 x, s32 y, String8 text, Fixed_Font font, Vector4 color, u32 mask) {
  u32 glyph_x = x;
  u32 glyph_y = y;
  for (u64 i = 0; i < text.len; i += 1) {
    u8 c = text.str[i];
    switch (c) {
      case '\n': {
        glyph_x = x;
        glyph_y += font.glyph_h;
        continue;
      } break;
      case '\t': {
        glyph_x += font.glyph_w*2;
        continue;
      } break;
    }
    r_char_color_mask(target, glyph_x, glyph_y, c, font, color, mask);
    glyph_x += font.glyph_w;
  }
}

internal void
r_window_blit(WM_Window handle, R_Texture2D texture) {
  BITMAPINFO bitmap_info = {0};
  bitmap_info.bmiHeader.biSize = sizeof(bitmap_info.bmiHeader);
  bitmap_info.bmiHeader.biWidth = texture.w;
  bitmap_info.bmiHeader.biHeight = -((s32)texture.h);
  bitmap_info.bmiHeader.biPlanes = 1;
  bitmap_info.bmiHeader.biBitCount = 32;
  bitmap_info.bmiHeader.biCompression = BI_RGB;

  Vector2_S32 window_size = wm_window_get_size(handle);

  s32 display_w = (s32)(texture.w*((f32)window_size.y/(f32)texture.h));
  s32 display_h = (s32)(texture.h*((f32)window_size.x/(f32)texture.w));

  if (window_size.x >= display_w) {
    display_h = window_size.y;
  } else {
    display_w = window_size.x;
  }

  s32 x = (window_size.x - display_w)/2;
  s32 y = (window_size.y - display_h)/2;

  StretchDIBits(w32_wm_window_from_handle(handle)->hdc,
                x, y, display_w, display_h,
                0, 0, texture.w, texture.h,
                texture.data, &bitmap_info,
                DIB_RGB_COLORS, SRCCOPY);
}

/////////////////////////////
// NOTE: Text Input Functions

internal u8 *
str8_find_last_slash(String8 string) {
  u8 *result = 0;
  if (string.len > 0) {
    u8 *ptr = string.str + string.len - 1;
    for (; ptr >= string.str; ptr -= 1) {
      if (*ptr == '/' || *ptr == '\\') {
        break;
      }
    }
    if (ptr >= string.str) {
      result = ptr;
    }
  }
  return(result);
}

internal String8
text_input_get_text(Text_Input *input) {
  String8 result = str8_make(input->buffer, input->buffer_size);
  return(result);
}

internal String8
text_input_get_path(Text_Input *input) {
  String8 result = {0};
  String8 path = text_input_get_text(input);
  u8 *last_slash = str8_find_last_slash(path);
  if (last_slash != 0) {
    result = str8_range(path.str, (last_slash + 1));
  }
  return(result);
}

internal String8
text_input_get_search(Text_Input *input) {
  String8 search = text_input_get_text(input);
  u8 *last_slash = str8_find_last_slash(search);
  if (last_slash != 0) {
    search = str8_range((last_slash + 1), (search.str + search.len));
  }
  return(search);
}

// NOTE: Search Result
typedef struct Search_Result Search_Result;
struct Search_Result {
  String8 string;
  u64 relevance;
  b32 is_directory;
  b32 is_executable;
};
typedef struct Search_Result_Node Search_Result_Node;
struct Search_Result_Node {
  Search_Result_Node *next;
  Search_Result v;
};
typedef struct Search_Result_List Search_Result_List;
struct Search_Result_List {
  Search_Result_Node *first;
  Search_Result_Node *last;
};

global Arena              *search_arena = 0;
global Search_Result_List  search_directories = {0};
global Search_Result_List  search_files = {0};

internal void
text_input_search_for_files_and_directories(Text_Input *input) {
  // NOTE: string search and separate directories and files into
  // different lists so we can draw directories first on top of files
  Temp scratch = scratch_begin(0, 0);

  // NOTE: reset arena and lists
  arena_clear(search_arena);
  memory_zero_struct(&search_directories);
  memory_zero_struct(&search_files);

  // NOTE: get text input texts
  String8 path   = text_input_get_path(input);
  String8 search = text_input_get_search(input);

  // NOTE: iter directory and push items to lists
  File_Info info = {0};
  File_Iter iter = file_iter_begin(scratch.arena, path);
  while (file_iter_next(scratch.arena, iter, &info)) {
    String8 file_name = info.name;
    b32 is_directory = (info.props.flags & FILE_PROPERTY_FLAG_IS_DIRECTORY);
    b32 is_executable = 0;
    if (is_directory) {
      file_name = str8_cat(scratch.arena, file_name, s("/"));
    } else {
      if (str8_ends_with(file_name, s("exe")) || str8_ends_with(file_name, s("bat"))) {
        file_name = str8_cat(scratch.arena, file_name, s("*"));
        is_executable = 1;
      }
    }

    u8 *a_ptr = search.str;
    u8 *a_opl = a_ptr + search.len;
    u8 *b_ptr = file_name.str;
    u8 *b_opl = b_ptr + file_name.len;
    u64 relevance = 0;
    b32 is_valid = 1;
    for (; a_ptr < a_opl; a_ptr += 1) {
      if (b_ptr < b_opl) {
        for (;;) {
          if (*a_ptr == *b_ptr++) {
            relevance = b_ptr - file_name.str;
            break;
          }
          if (b_ptr == b_opl) {
            is_valid = 0;
            break;
          }
        }
      } else {
        is_valid = 0;
      }
    }

    if (is_valid) {
      Search_Result_Node *n = push_array(search_arena, Search_Result_Node, 1);
      n->v.string = file_name;
      n->v.relevance = relevance;
      n->v.is_directory = is_directory;
      n->v.is_executable = is_executable;
      if (is_directory) {
        sll_queue_push(search_directories.first, search_directories.last, n);
      } else {
        sll_queue_push(search_files.first, search_files.last, n);
      }
    }
  }
  file_iter_end(iter);

  // NOTE: sort lists by search relevance
  for_each_node(Search_Result_Node, a, search_directories.first) {
    for_each_node(Search_Result_Node, b, search_directories.first) {
      if (a->v.relevance < b->v.relevance) {
        Search_Result t = a->v;
        a->v = b->v;
        b->v = t;
      }
    }
  }
  for_each_node(Search_Result_Node, a, search_files.first) {
    for_each_node(Search_Result_Node, b, search_files.first) {
      if (a->v.relevance < b->v.relevance) {
        Search_Result t = a->v;
        a->v = b->v;
        b->v = t;
      }
    }
  }

  scratch_end(scratch);
}

internal void
text_input_insert_text(Text_Input *input, String8 text) {
  if (input->buffer_size + text.len < TEXT_INPUT_BUFFER_SIZE) {
    memory_copy(input->buffer, text.str, text.len);
    input->buffer_size += text.len;
    input->cursor += text.len;
    text_input_search_for_files_and_directories(input);
  }
}

internal void
handle_text_input_events(WM_Event *event, Text_Input *input, b32 *should_quit) {
  b32 do_search = 0;
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (event->key == WM_KEY_ESC) {
        if (input->buffer_size > 0) {
          String8 input_text = text_input_get_text(input);
          u8 *last_slash = str8_find_last_slash(input_text);
          if (last_slash) {
            u8 *opl_slash = last_slash + 1;
            u8 *ptr_input = input->buffer;
            u8 *opl_input = ptr_input + input->buffer_size;
            if (opl_input == opl_slash) {
              input_text = str8_range(ptr_input, last_slash);
              last_slash = str8_find_last_slash(input_text);
              opl_slash = last_slash + 1;
              if (last_slash) {
                input->buffer_size = opl_slash - ptr_input;
                input->cursor = input->buffer_size;
              } else {
                input->buffer_size = 0;
                input->cursor = 0;
              }
            } else {
              input->buffer_size = opl_slash - ptr_input;
              input->cursor = input->buffer_size;
            }
          } else {
            input->buffer_size = 0;
            input->cursor = 0;
          }
          do_search = 1;
        } else {
          *should_quit = 1;
        }
      }
      if (event->key == WM_KEY_BACKSPACE) {
        if (input->cursor > 0 && input->buffer_size > 0) {
          u8 *src = input->buffer + input->cursor;
          u8 *dst = src - 1;
          u64 amt = input->buffer_size - input->cursor;
          memory_copy(dst, src, amt);
          input->buffer_size -= 1;
          input->cursor -= 1;
          do_search = 1;
        }
      }
      if (event->key == WM_KEY_LEFT) {
        if (input->cursor > 0) {
          input->cursor -= 1;
        }
      }
      if (event->key == WM_KEY_RIGHT) {
        if (input->cursor < input->buffer_size) {
          input->cursor += 1;
        }
      }
    } break;
    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (input->buffer_size < TEXT_INPUT_BUFFER_SIZE) {
        u8 *src = input->buffer + input->cursor;
        u8 *dst = src + 1;
        u64 amt = input->buffer_size - input->cursor;
        memory_copy(dst, src, amt);
        u8 c = correct_slash_from_char((u8)event->character);
        input->buffer[input->cursor] = c;
        input->buffer_size += 1;
        input->cursor += 1;
        do_search = 1;
      }
    } break;
  }
  if (do_search) {
    text_input_search_for_files_and_directories(input);
  }
}

///////////////////////////////////////////////////////////////

internal void
handle_window_events(WM_Event *event, WM_Window window, b32 *should_quit) {
  switch (event->type) {
    case WM_EVENT_TYPE_WINDOW_CLOSE: {
      *should_quit = 1;
    } break;
    case WM_EVENT_TYPE_PRESS: {
      if (!event->is_repeat) {
        if (event->key == WM_KEY_F11) {
          b32 is_fullscreen = wm_window_is_fullscreen(window);
          wm_window_set_fullscreen(window, !is_fullscreen);
        }
      }
    } break;
  }
}

internal void
draw_time_info(R_Texture2D target, Time_Info info, Fixed_Font font) {
  Temp scratch = scratch_begin(0, 0);

  String8 fix = str8f(scratch.arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_us_per_frame), us_to_ms(info.last_us_per_frame));
  String8 raw = str8f(scratch.arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_raw_us_per_frame), us_to_ms(info.last_raw_us_per_frame));

  Vector4 color = normal_from_argb(GREEN_LIGHT_COLOR);

  s32 x = target.w - (s32)fix.len*font.glyph_w;
  s32 y = target.h - 2*font.glyph_h;
  r_text_color_mask(target, x, y, fix, font, color, MASK_OUT_COLOR);

  x = target.w - (s32)raw.len*font.glyph_w;
  y = target.h - font.glyph_h;
  r_text_color_mask(target, x, y, raw, font, color, MASK_OUT_COLOR);

  scratch_end(scratch);
}

////////////////
// NOTE: Globals

#define WINDOW_SCALE 5
global Arena       *arena;
global Fixed_Font   font;
global R_Texture2D  framebuffer;
global WM_Window    window;
global Time_Info    time_info;
global Text_Input   input;

/////////////////////
// NOTE: Entry Points

internal b32
update(void) {
  b32 should_quit = 0;
  Temp scratch = scratch_begin(0, 0);

  WM_Event_List events = wm_get_events(scratch.arena, 0);
  for (WM_Event *event = events.first; event != 0; event = event->next) {
    handle_window_events(event, window, &should_quit);
    handle_text_input_events(event, &input, &should_quit);
  }

  String8 text_input  = text_input_get_text(&input);
  String8 text_path   = text_input_get_path(&input);
  String8 text_search = text_input_get_search(&input);

  r_clear(framebuffer, BLACK_COLOR);

  { // NOTE: draw text input cursor
    s32 x = (s32)(font.glyph_w*input.cursor);
    r_rect(framebuffer, x, 0, x+font.glyph_w, font.glyph_h, WHITE_COLOR);
  }

  { // NOTE: draw input text
    s32 x = 0, y = 0;
    r_text_color_mask(framebuffer, x, y, text_path, font, normal_from_argb(WHITE_COLOR), MASK_OUT_COLOR);

    x += (s32)(font.glyph_w*text_path.len);
    r_text_color_mask(framebuffer, x, y, text_search, font, normal_from_argb(GREEN_DARK_COLOR), MASK_OUT_COLOR);

    x = 0, y += font.glyph_h;
    r_text_color_mask(framebuffer, x, y, text_input, font, normal_from_argb(GRAY_LIGHT_COLOR), MASK_OUT_COLOR);
  }

  { // NOTE: draw result lists
    s32 x = 0, y = font.glyph_h*2;

    // NOTE: directories
    for (Search_Result_Node *n = search_directories.first; n != 0; n = n->next) {
      // NOTE: draw normal text
      String8 file_name = n->v.string;
      r_text_color_mask(framebuffer, x, y, file_name, font, normal_from_argb(GRAY_LIGHT_COLOR), MASK_OUT_COLOR);

      // NOTE: draw highlight
      u8 *a_ptr = text_search.str;
      u8 *a_opl = a_ptr + text_search.len;
      u8 *b_ptr = file_name.str;
      u8 *b_opl = b_ptr + file_name.len;
      for (; a_ptr < a_opl; a_ptr += 1) {
        u8 c = *a_ptr;
        for (; b_ptr < b_opl;) {
          b32 is_match = 0;
          if (c == *b_ptr++) {
            r_char_color_mask(framebuffer, x, y, c, font, normal_from_argb(GREEN_DARK_COLOR), MASK_OUT_COLOR);
            is_match = 1;
          }
          x += font.glyph_w;
          if (is_match) {
            break;
          }
        }
      }

      // NOTE: reset coordinates to draw next line
      x = 0;
      y += font.glyph_h;
    }

    // NOTE: files
    for (Search_Result_Node *n = search_files.first; n != 0; n = n->next) {
      // NOTE: draw normal text
      String8 file_name = n->v.string;
      u32 color = (n->v.is_executable) ? GREEN_LIGHT_COLOR : WHITE_COLOR;
      r_text_color_mask(framebuffer, x, y, file_name, font, normal_from_argb(color), MASK_OUT_COLOR);

      // NOTE: draw highlight
      u8 *a_ptr = text_search.str;
      u8 *a_opl = a_ptr + text_search.len;
      u8 *b_ptr = file_name.str;
      u8 *b_opl = b_ptr + file_name.len;
      for (; a_ptr < a_opl; a_ptr += 1) {
        u8 c = *a_ptr;
        for (; b_ptr < b_opl;) {
          b32 is_match = 0;
          if (c == *b_ptr++) {
            r_char_color_mask(framebuffer, x, y, c, font, normal_from_argb(GREEN_DARK_COLOR), MASK_OUT_COLOR);
            is_match = 1;
          }
          x += font.glyph_w;
          if (is_match) {
            break;
          }
        }
      }

      // NOTE: reset coordinates to draw next line
      x = 0;
      y += font.glyph_h;
    }
  }

  draw_time_info(framebuffer, time_info, font);
  r_window_blit(window, framebuffer);

  scratch_end(scratch);
  return(should_quit);
}

internal void
entry_point(int argc, char **argv) {
  timeBeginPeriod(1);

  wm_init();

  arena = arena_alloc();
  search_arena = arena_alloc();

  String8 data_path = path_absolute_dst_from_relative_dst_src(arena, s("../data"), get_process_info()->binary_path);
  assert(set_current_path(data_path));

  font = font_from_bmp_load(arena, s("images/pico8_font.bmp"), 4, 6, s(" !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~ "));
  framebuffer = r_tex2d_alloc(arena, 128, 128);
  window = wm_window_open(s("katharsis"), framebuffer.w*WINDOW_SCALE, framebuffer.h*WINDOW_SCALE);

  {
    Temp scratch = scratch_begin(0, 0);
    String8_List path_list = str8_split_path(scratch.arena, get_process_info()->initial_path);
    String_Join join_param = {.sep = s("/"), .post = s("/")};
    text_input_insert_text(&input, str8_list_join(scratch.arena, &path_list, &join_param));
    scratch_end(scratch);
  }

  f32 target_hz = wm_get_system_info()->default_refresh_rate;
  // f32 dt = 1.0f/target_hz;

  u64 target_us_per_frame = (u64)(million(1.0f)/target_hz);
  u64 time_start = get_time_us();

  for (;!update();) {
    u64 raw_time_end = get_time_us();
    time_info.last_raw_us_per_frame = raw_time_end - time_start;

    { // NOTE: wait to flip
      u64 us_time_start = time_start;
      u64 us_time_end = get_time_us();
      u64 us_per_frame = us_time_end - us_time_start;
      if (us_per_frame < target_us_per_frame) {
        u32 ms_to_sleep = (u32)us_to_ms(target_us_per_frame - us_per_frame);
        if (ms_to_sleep > 0) sleep_ms(ms_to_sleep);
        while (us_per_frame < target_us_per_frame) {
          us_per_frame = get_time_us() - us_time_start;
        }
      }
    }

    u64 time_end = get_time_us();
    time_info.last_us_per_frame = time_end - time_start;
    time_start = time_end;
  }

  timeBeginPeriod(0);
}
