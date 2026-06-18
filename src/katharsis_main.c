#include "base/base.h"
#include "wm/wm.h"

#include "base/base.c"
#include "wm/wm.c"

#include <timeapi.h> // NOTE: timeBeginPeriod()
#pragma comment(lib, "winmm.lib")

// internal void
// r_window_end(WM_Window handle, R_Window equip) {
//   R_W32_Window *window = r_w32_window_from_handle(equip);
//   SetDIBitsToDevice(w32_wm_window_from_handle(handle)->hdc,
//                     0,
//                     0,
//                     window->last_resolution.x,
//                     window->last_resolution.y,
//                     0,
//                     0,
//                     0,
//                     window->last_resolution.y,
//                     window->pixels,
//                     &window->bitmap_info,
//                     DIB_RGB_COLORS);
// }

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
    // f32 ny = (f32)(y - min_y)/(f32)dy;
    // s32 ty = (s32)(ny*texture.h);
    // u32 *src_pixel = src_row + ty*texture.w;
    u32 *src_pixel = src_row + ((s32)(((f32)(y - min_y)/(f32)dy)*texture.h)*texture.w);
    u32 *dst_pixel = dst_row;
    for (s32 x = min_x; x < max_x; x += 1) {
      // f32 nx = (f32)(x - min_x)/(f32)dx;
      // s32 tx = (s32)(nx*texture.w);
      *dst_pixel++ = *(src_pixel + ((s32)(((f32)(x - min_x)/(f32)dx)*texture.w)));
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

// internal void
// entry_point(int argc, char **argv) {
//   Arena *arena = arena_alloc();
//   String8 data = data_from_file_path(arena, s("../src/katharsis_main.c"));
//   printf("file size: %llu\n", data.len);
//   printf("file contents:\n");
//   printf("----------------------------------------\n");
//   printf("%.*s", str8_varg(data));
//   printf("----------------------------------------\n");
// }

internal b32
handle_window_events(WM_Window window, WM_Event_List events) {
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

  u32 texture_w = 2;
  u32 texture_h = 2;
  u32 texture_data[] = {
    0xffff00ff, 0xff000000,
    0xff000000, 0xffff00ff,
  };
  R_Tex2D texture = r_tex2d_make(texture_w, texture_h, texture_data);

  Arena *arena = arena_alloc();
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
    should_quit = handle_window_events(window, events);

    r_clear(render_target, 0xff101010);
    r_texture(render_target,        2,        2, 2 + 32,        2+16, texture);
    r_texture(render_target,        2, 2+16 + 2, 2 + 32, 2+16 + 2+48, texture);
    r_texture(render_target, 2+32 + 2,        2,    126, 2+16 + 2+48, texture);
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
