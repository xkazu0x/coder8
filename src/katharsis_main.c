#include "base/base.h"
#include "wm/wm.h"

#include "base/base.c"
#include "wm/wm.c"

#include <timeapi.h> // NOTE: timeBeginPeriod()
#pragma comment(lib, "winmm.lib")

internal void
entry_point(int argc, char **argv) {
  timeBeginPeriod(1);

  wm_init();
  u32 window_w = 800;
  u32 window_h = 600;
  WM_Window window = wm_window_open(s("katharsis"), window_w, window_h);

  Arena *render_arena = arena_alloc();
  Vector2_S32 render_size = {window_w, window_h};
  u32 *render_data = push_array(render_arena, u32, render_size.x*render_size.y);

  BITMAPINFO bitmap_info = {sizeof(bitmap_info.bmiHeader)};
  bitmap_info.bmiHeader.biWidth = render_size.x;
  bitmap_info.bmiHeader.biHeight = render_size.y;
  bitmap_info.bmiHeader.biPlanes = 1;
  bitmap_info.bmiHeader.biBitCount = 32;
  bitmap_info.bmiHeader.biCompression = BI_RGB;

  f32 name_update_time = 0.2f;
  f32 name_update_countdown = name_update_time;

  f32 offset_x = 0.0f;
  f32 offset_speed = 100.0f;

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
          if (event->key == WM_KEY_Q) {
            should_quit = 1;
          }
        }
      }
    }

    {
      Range2 window_rect = wm_window_get_client_rect(window);
      Vector2_S32 window_size = {(s32)(window_rect.x1 - window_rect.x0), (s32)(window_rect.y1 - window_rect.y0)};

      if (render_size.x != window_size.x ||
          render_size.y != window_size.y) {
        render_size = window_size;
        arena_clear(render_arena);
        render_data = push_array(render_arena, u32, render_size.x*render_size.y);
        bitmap_info.bmiHeader.biWidth = render_size.x;
        bitmap_info.bmiHeader.biHeight = render_size.y;
      }
    }

    offset_x += offset_speed*dt;

    u32 *row = render_data;
    for (s32 y = 0; y < render_size.y; y += 1) {
      u32 *pixel = row;
      for (s32 x = 0; x < render_size.x; x += 1) {
        *pixel++ = ((y%256) << 8) | (((x + (s32)offset_x)%256) << 0);
      }
      row += render_size.x;
    }

    u64 raw_time_end = get_time_us();
    u64 raw_us_per_frame = raw_time_end - time_start;

    {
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

    {
      W32_WM_Window *w32_window = w32_wm_window_from_handle(window);
      StretchDIBits(w32_window->hdc,
                    0, 0, render_size.x, render_size.y,
                    0, 0, render_size.x, render_size.y,
                    render_data, &bitmap_info,
                    DIB_RGB_COLORS, SRCCOPY);
    }

    {
      name_update_countdown -= dt;
      if (name_update_countdown <= 0.0f) {
        Temp s = scratch_begin(0, 0);
        String8 name = str8f(s.arena, "katharsis %.2fms %.2ffps | %.2fms %.2ffps",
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
