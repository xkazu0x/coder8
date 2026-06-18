#include "base/base.h"
#include "wm/wm.h"

#include "base/base.c"
#include "wm/wm.c"

#include <timeapi.h> // NOTE: timeBeginPeriod()
#pragma comment(lib, "winmm.lib")

typedef struct R_Window R_Window;
struct R_Window {
  u64 data[1];
};

typedef struct R_W32_Window R_W32_Window;
struct R_W32_Window {
  R_W32_Window *next;
  Arena *arena;
  u32 *pixels;
  BITMAPINFO bitmap_info;
  Vector2_S32 last_resolution;
};

typedef struct R_W32_State R_W32_State;
struct R_W32_State {
  Arena *arena;
  u32 window_count;
  R_W32_Window *first_free_window;
};

global R_W32_State *r_w32_state = 0;

internal R_Window
r_w32_handle_from_window(R_W32_Window *window) {
  R_Window result = {0};
  result.data[0] = (u64)window;
  return(result);
}

internal R_W32_Window *
r_w32_window_from_handle(R_Window handle) {
  R_W32_Window *result = (R_W32_Window *)handle.data[0];
  return(result);
}

internal void
r_init(void) {
  Arena *arena = arena_alloc();
  r_w32_state = push_array(arena, R_W32_State, 1);
  r_w32_state->arena = arena;
}

internal R_Window
r_window_equip(WM_Window handle) {
  R_W32_Window *window = r_w32_state->first_free_window;
  if (window) {
    sll_stack_pop(r_w32_state->first_free_window);
  } else {
    window = push_array(r_w32_state->arena, R_W32_Window, 1);
  }
  memory_zero_struct(window);
  window->arena = arena_alloc(.flags = ARENA_FLAG_NO_CHAIN);
  R_Window result = r_w32_handle_from_window(window);
  return(result);
}

internal void
r_window_unequip(WM_Window handle, R_Window equip) {
  R_W32_Window *window = r_w32_window_from_handle(equip);
  arena_release(window->arena);
  sll_stack_push(r_w32_state->first_free_window, window);
}

internal void
r_window_begin(WM_Window handle, R_Window equip) {
  R_W32_Window *window = r_w32_window_from_handle(equip);

  Range2 client_rect = wm_window_get_client_rect(handle);
  Vector2_S32 resolution = {(s32)(client_rect.x1 - client_rect.x0), (s32)(client_rect.y1 - client_rect.y0)};

  if (window->last_resolution.x != resolution.x ||
      window->last_resolution.y != resolution.y) {
    window->last_resolution = resolution;
    arena_clear(window->arena);
    window->pixels = push_array(window->arena, u32, window->last_resolution.x*window->last_resolution.y);
    window->bitmap_info.bmiHeader.biSize = sizeof(window->bitmap_info.bmiHeader);
    window->bitmap_info.bmiHeader.biWidth = window->last_resolution.x;
    window->bitmap_info.bmiHeader.biHeight = -window->last_resolution.y;
    window->bitmap_info.bmiHeader.biPlanes = 1;
    window->bitmap_info.bmiHeader.biBitCount = 32;
    window->bitmap_info.bmiHeader.biCompression = BI_RGB;
  }
}

internal void
r_window_end(WM_Window handle, R_Window equip) {
  R_W32_Window *window = r_w32_window_from_handle(equip);
  SetDIBitsToDevice(w32_wm_window_from_handle(handle)->hdc,
                    0,
                    0,
                    window->last_resolution.x,
                    window->last_resolution.y,
                    0,
                    0,
                    0,
                    window->last_resolution.y,
                    window->pixels,
                    &window->bitmap_info,
                    DIB_RGB_COLORS);
}

typedef struct R_Tex2D R_Tex2D;
struct R_Tex2D {
  u32 w;
  u32 h;
  u32 p;
  u32 *data;
};

internal R_Tex2D
r_tex2d_from_data32(u32 w, u32 h, u32 p, u32 *data) {
  R_Tex2D result = {0};
  result.w = w;
  result.h = h;
  result.p = p;
  result.data = data;
  return(result);
}

internal void
r_clear(R_Window handle, u32 color) {
  R_W32_Window *window = r_w32_window_from_handle(handle);
  u32 *row = window->pixels;
  for (s32 y = 0; y < window->last_resolution.y; y += 1) {
    u32 *pixel = row;
    for (s32 x = 0; x < window->last_resolution.x; x += 1) {
      *pixel++ = color;
    }
    row += window->last_resolution.x;
  }
}

internal void
r_rect(R_Window handle, s32 x0, s32 y0, s32 x1, s32 y1, u32 color) {
  R_W32_Window *window = r_w32_window_from_handle(handle);
  if (x0 > x1) swap_t(s32, x0, x1);
  if (y0 > y1) swap_t(s32, y0, y1);
  s32 min_x = x0;
  s32 min_y = y0;
  s32 max_x = x1;
  s32 max_y = y1;
  if (min_x < 0) min_x = 0;
  if (min_y < 0) min_y = 0;
  if (max_x > window->last_resolution.x) max_x = window->last_resolution.x;
  if (max_y > window->last_resolution.y) max_y = window->last_resolution.y;
  u32 *row = window->pixels + min_y*window->last_resolution.x + min_x;
  for (s32 y = min_y; y < max_y; y += 1) {
    u32 *pixel = row;
    for (s32 x = min_x; x < max_x; x += 1) {
      *pixel++ = color;
    }
    row += window->last_resolution.x;
  }
}

internal void
r_texture(R_Window handle, s32 x0, s32 y0, s32 x1, s32 y1, R_Tex2D texture) {
  R_W32_Window *window = r_w32_window_from_handle(handle);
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
  if (max_x > window->last_resolution.x) max_x = window->last_resolution.x;
  if (max_y > window->last_resolution.y) max_y = window->last_resolution.y;
  u32 *src_row = texture.data;
  u32 *dst_row = window->pixels + min_y*window->last_resolution.x + min_x;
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
    dst_row += window->last_resolution.x;
  }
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

internal void
entry_point(int argc, char **argv) {
  timeBeginPeriod(1);

  wm_init();
  r_init();

  // Arena *render_arena = arena_alloc();
  // u32 *render_data = push_array(render_arena, u32, render_w*render_h);
  u32 render_w = 2;
  u32 render_h = 2;
  u32 render_data[] = {
    0xffff00ff, 0xff000000,
    0xff000000, 0xffff00ff,
  };
  R_Tex2D texture = r_tex2d_from_data32(render_w, render_h, render_w, render_data);

  u32 window_scale = 5;
  u32 window_w = 128*window_scale;
  u32 window_h = 128*window_scale;
  String8 window_name = s("katharsis");

  WM_Window window = wm_window_open(window_name, window_w, window_h);
  R_Window equip = r_window_equip(window);

  f32 name_update_time = 0.2f;
  f32 name_update_countdown = name_update_time;

  f32 target_hz = wm_get_system_info()->default_refresh_rate;
  u64 target_us_per_frame = (u64)(million(1.0f)/target_hz);
  u64 time_start = get_time_us();
  f32 dt = 1.0f/target_hz;

  for (b32 should_quit = 0; !should_quit;) {
    Temp scratch = scratch_begin(0, 0);

    WM_Event_List events = wm_get_events(scratch.arena, 0);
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

    r_window_begin(window, equip);
    r_clear(equip, 0xff101010);
    r_texture(equip, 32, 32, 256, 128, texture);
    r_texture(equip, 32, 300, 32 + 200, 300 + 300, texture);
    r_texture(equip, 500, 32, 500 + 200, 32 + 128, texture);
    r_window_end(window, equip);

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

  r_window_unequip(window, equip);
  wm_window_close(window);

  timeBeginPeriod(0);
}
