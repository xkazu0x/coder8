#include "base/base.h"
#include "wm/wm.h"

#include "base/base.c"
#include "wm/wm.c"

#include <timeapi.h> // NOTE: timeBeginPeriod()
#pragma comment(lib, "winmm.lib")

typedef struct R_Tex2D R_Tex2D;
struct R_Tex2D {
  s32 w;
  s32 h;
  s32 pitch;
  u32 *data;
};

internal R_Tex2D
r_tex2d_make(u32 w, u32 h, u32 *data) {
  R_Tex2D result = {0};
  result.w = w;
  result.h = h;
  result.pitch = w;
  result.data = data;
  return(result);
}

internal u32
color32_pack(u8 r, u8 g, u8 b, u8 a) {
  u32 result = ((a << 24) | (r << 16) | (g << 8) | (b << 0));
  return(result);
}

internal void
color32_unpack(u32 color, u8 *r, u8 *g, u8 *b, u8 *a) {
  *a = ((color >> 24) & 0xff);
  *r = ((color >> 16) & 0xff);
  *g = ((color >>  8) & 0xff);
  *b = ((color >>  0) & 0xff);
}

internal u32
color32_from_linear(Vector4 linear) {
  u8 r = (u8)(255.0f*linear.r);
  u8 g = (u8)(255.0f*linear.g);
  u8 b = (u8)(255.0f*linear.b);
  u8 a = (u8)(255.0f*linear.a);
  u32 result = color32_pack(r, g, b, a);
  return(result);
}

internal u32
color32_linear_blend(u32 c0, u32 c1) {
  u8 r0, g0, b0, a0;
  u8 r1, g1, b1, a1;
  color32_unpack(c0, &r0, &g0, &b0, &a0);
  color32_unpack(c1, &r1, &g1, &b1, &a1);
  f32 t = a1/255.0f;
  u8 r = (u8)(r0 + t*(r1 - r0));
  u8 b = (u8)(b0 + t*(b1 - b0));
  u8 g = (u8)(g0 + t*(g1 - g0));
  u8 a = a0;
  u32 result = color32_pack(r, g, b, a);
  return(result);
}

internal void
r_clear(R_Tex2D target, u32 color) {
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
r_rect(R_Tex2D target, s32 x0, s32 y0, s32 x1, s32 y1, u32 color) {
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
r_texture(R_Tex2D target, s32 x0, s32 y0, s32 x1, s32 y1, R_Tex2D texture) {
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
    u32 *src_pixel = src_row + ((texture.h - 1)*texture.pitch) - ((s32)(((f32)(y - min_y)/(f32)dy)*texture.h)*texture.w);
    u32 *dst_pixel = dst_row;
    for (s32 x = min_x; x < max_x; x += 1) {
      u32 src_color = *(src_pixel + ((s32)(((f32)(x - min_x)/(f32)dx)*texture.w)));
      u32 dst_color = *dst_pixel;
      *dst_pixel++ = color32_linear_blend(dst_color, src_color);
    }
    dst_row += target.pitch;
  }
}

internal void
r_texture_mask(R_Tex2D target, s32 x0, s32 y0, s32 x1, s32 y1, R_Tex2D texture, u32 mask) {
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
    u32 *src_pixel = src_row + ((texture.h - 1)*texture.pitch) - ((s32)(((f32)(y - min_y)/(f32)dy)*texture.h)*texture.w);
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
r_window_blit(WM_Window handle, R_Tex2D texture) {
  BITMAPINFO bitmap_info = {0};
  bitmap_info.bmiHeader.biSize = sizeof(bitmap_info.bmiHeader);
  bitmap_info.bmiHeader.biWidth = texture.w;
  bitmap_info.bmiHeader.biHeight = -((s32)texture.h);
  bitmap_info.bmiHeader.biPlanes = 1;
  bitmap_info.bmiHeader.biBitCount = 32;
  bitmap_info.bmiHeader.biCompression = BI_RGB;
  Vector2_S32 display = wm_window_get_size(handle);
  StretchDIBits(w32_wm_window_from_handle(handle)->hdc,
                0, 0, display.x, display.y,
                0, 0, texture.w, texture.h,
                texture.data, &bitmap_info,
                DIB_RGB_COLORS, SRCCOPY);
}

typedef struct Byte_Parser Byte_Parser;
struct Byte_Parser {
  String8 stream;
  u8 *ptr, *opl;
};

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
    // if (hsz == 56 || hsz == 108 || hsz == 124) {
    if (hsz >= 56) {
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
    // if (hsz == 108 || hsz == 124) {
    if (hsz >= 108) {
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
    u64 sz = info.w*info.h*(info.bpp/8);
    result = push_array(arena, u8, sz);
    memory_copy(result, data.str + info.off, sz);
  }
  scratch_end(scratch);
  return(result);
}

internal b32
handle_window_events(WM_Event_List events, WM_Window window) {
  b32 should_quit = 0;
  for (WM_Event *event = events.first; event != 0; event = event->next) {
    switch (event->type) {
      case WM_EVENT_WINDOW_CLOSE: {
        should_quit = 1;
      } break;
      case WM_EVENT_PRESS: {
        if (!event->is_repeat && event->key == WM_KEY_Q) {
          should_quit = 1;
        }
        if (!event->is_repeat && event->key == WM_KEY_F11) {
          b32 is_fullscreen = wm_window_is_fullscreen(window);
          wm_window_set_fullscreen(window, !is_fullscreen);
        }
      }
    }
  }
  return(should_quit);
}

internal void
entry_point(int argc, char **argv) {
  timeBeginPeriod(1);

  wm_init();

  Arena *arena = arena_alloc();

  String8 binary_path = get_process_info()->binary_path;
  String8 data_path = path_absolute_dst_from_relative_dst_src(arena, s("../data"), binary_path);
  if (!set_current_path(data_path)) {
    printf("failed to set current path to: %.*s\n", str8_varg(data_path));
  }

  u32 font_image_w, font_image_h;
  void *font_image_data = bmp_load(arena, s("images/pico8_font.bmp"), &font_image_w, &font_image_h);
  R_Tex2D font_texture = r_tex2d_make(font_image_w, font_image_h, font_image_data);

  u32 texture_w = 2, texture_h = 2;
  u32 texture_data[] = {0xffff00ff, 0xff000000, 0x80000000, 0x80ff00ff};
  R_Tex2D texture = r_tex2d_make(texture_w, texture_h, texture_data);

  u32 render_w = 128;
  u32 render_h = 128;
  u32 *render_data = push_array(arena, u32, render_w*render_h);
  R_Tex2D render_target = r_tex2d_make(render_w, render_h, render_data);

  u32 window_scale = 5;
  u32 window_w = render_w*window_scale;
  u32 window_h = render_h*window_scale;
  String8 window_name = s("katharsis");
  WM_Window window = wm_window_open(window_name, window_w, window_h);

  f32 name_update_time = 0.2f;
  f32 name_update_countdown = name_update_time;

  f32 target_hz = wm_get_system_info()->default_refresh_rate;
  u64 target_us_per_frame = (u64)(million(1.0f)/target_hz);
  u64 time_start = get_time_us();
  f32 dt = 1.0f/target_hz;

  for (b32 should_quit = 0; !should_quit;) {
    Temp scratch = scratch_begin(0, 0);

    WM_Event_List events = wm_get_events(scratch.arena, 0);
    should_quit = handle_window_events(events, window);

    r_clear(render_target, color32_from_linear(vector4_make(0.2f, 0.3f, 0.3f, 1.0f)));
    r_texture(render_target,        2,        2, 2 + 32,        2+16, texture);
    r_texture(render_target,        2, 2+16 + 2, 2 + 32, 2+16 + 2+48, texture);
    r_texture(render_target, 2+32 + 2,        2,    126, 2+16 + 2+48, texture);
    r_texture_mask(render_target, 0, 0, font_image_w, font_image_h, font_texture, 0xffff00ff);
    r_window_blit(window, render_target);

    u64 raw_time_end = get_time_us();
    u64 raw_us_per_frame = raw_time_end - time_start;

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
    u64 us_per_frame = time_end - time_start;
    time_start = time_end;

    { // NOTE: update window name
      name_update_countdown -= dt;
      if (name_update_countdown <= 0.0f) {
        Temp s = scratch_begin(&scratch.arena, 1);
        String8 name = str8f(s.arena, "%.*s %.2fms %.2ffps | %.2fms %.2ffps",
                             str8_varg(window_name),
                             us_to_ms(us_per_frame), 1.0f/us_to_sec(us_per_frame),
                             us_to_ms(raw_us_per_frame), 1.0f/us_to_sec(raw_us_per_frame));
        wm_window_set_name(window, name);
        name_update_countdown = name_update_time;
        scratch_end(s);
      }
    }

    scratch_end(scratch);
  }

  wm_window_close(window);

  timeBeginPeriod(0);
}
