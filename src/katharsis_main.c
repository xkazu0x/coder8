#include "base/base.h"
#include "wm/wm.h"
#include "image.h"
#include "font.h"
#include "render.h"

#include "base/base.c"
#include "wm/wm.c"
#include "image.c"
#include "font.c"
#include "render.c"

#include <timeapi.h> // NOTE: timeBeginPeriod()
#pragma comment(lib, "winmm.lib")

///////////////
// NOTE: Colors

#define COLOR_BLACK       0xff000000
#define COLOR_WHITE       0xffc1c1c1
#define COLOR_GRAY_LIGHT  0xff888888
#define COLOR_GRAY        0xff333333
#define COLOR_GRAY_DARK   0xff121212
#define COLOR_GREEN_LIGHT 0xffa5aaa7
#define COLOR_GREEN_DARK  0xff626b67
#define COLOR_MASK_OUT    0xffff00ff

//////////////////
// NOTE: Time Info

typedef struct Time_Info Time_Info;
struct Time_Info {
  u64 last_raw_us_per_frame;
  u64 last_us_per_frame;
};

//////////////////
// NOTE: UI Button

typedef struct UI_Button UI_Button;
struct UI_Button {
  String8 label;
  s32 x0, y0;
  s32 x1, y1;
  u32 fg0_color;
  u32 bg0_color;
  u32 fg1_color;
  u32 bg1_color;
  b32 is_active;
};

///////////////////
// NOTE: Text Input

#define TEXT_INPUT_BUFFER_SIZE 32
typedef struct Text_Input Text_Input;
struct Text_Input {
  u64 cursor;
  u64 buffer_size;
  u8 buffer[TEXT_INPUT_BUFFER_SIZE];
};

internal b32
text_input_attach(Text_Input *input, String8 s) {
  u64 free_space = TEXT_INPUT_BUFFER_SIZE - input->buffer_size;
  b32 result = (free_space > 0);
  if (result != 0) {
    u64 write_size = min(free_space, s.len);
    u8 *dst = input->buffer + input->buffer_size;
    u8 *src = s.str;
    memory_copy(dst, src, write_size);
    input->buffer_size += write_size;
    input->cursor = input->buffer_size;
  }
  return(result);
}

internal void
text_input_chop(Text_Input *input, u64 amt) {
  u64 chop_size = min(input->buffer_size, amt);
  input->buffer_size -= chop_size;
  input->cursor -= chop_size;
}

internal String8
text_input_get_result(Text_Input input) {
  String8 result = str8_make(input.buffer, input.buffer_size);
  return(result);
}

////////////////////
// NOTE: File Search

typedef struct File_Search File_Search;
struct File_Search {
  String8 name;
  u64 relevance;
  b32 is_directory;
  b32 is_executable;
};

typedef struct File_Search_Node File_Search_Node;
struct File_Search_Node {
  File_Search_Node *next;
  File_Search v;
};

typedef struct File_Search_List File_Search_List;
struct File_Search_List {
  File_Search_Node *first;
  File_Search_Node *last;
  u64 count;
};

typedef struct File_Search_Array File_Search_Array;
struct File_Search_Array {
  File_Search *data;
  u64 count;
};

typedef struct File_Search_State File_Search_State;
struct File_Search_State {
  Arena *arena;
  u64 arena_pop_to_pos;
  u64 total_file_count;
  File_Search_Array files;
};

global File_Search_State *fs_state = 0;

internal File_Search_Node *
fs_list_push_node(File_Search_List *list, File_Search_Node *n) {
  sll_queue_push(list->first, list->last, n);
  list->count += 1;
  return(n);
}

internal File_Search_Node *
fs_list_push(Arena *arena, File_Search_List *list, File_Search f) {
  File_Search_Node *n = push_array(arena, File_Search_Node, 1);
  fs_list_push_node(list, n);
  n->v = f;
  return(n);
}

internal void
fs_list_sort_by_relevance(File_Search_List *list) {
  for_each_node(File_Search_Node, a, list->first) {
    for_each_node(File_Search_Node, b, list->first) {
      if (a->v.relevance < b->v.relevance) {
        File_Search t = a->v;
        a->v = b->v;
        b->v = t;
      }
    }
  }
}

internal void
fs_init(void) {
  Arena *arena = arena_alloc();
  fs_state = push_array(arena, File_Search_State, 1);
  fs_state->arena = arena;
  fs_state->arena_pop_to_pos = arena_pos(fs_state->arena);
}

internal void
fs_search_path(String8 search, String8 path) {
  // NOTE: string search and separate directories and files into
  // different lists so we can draw directories first on top of files
  Temp scratch = scratch_begin(0, 0);

  // NOTE: reset arena and lists
  arena_pop_to(fs_state->arena, fs_state->arena_pop_to_pos);
  memory_zero_struct(&fs_state->files);
  fs_state->total_file_count = 0;

  // NOTE: construct file search lists
  File_Search_List files = {0};
  File_Search_List directories = {0};

  // NOTE: iter directory and push items to lists
  File_Info info = {0};
  File_Iter iter = file_iter_begin(scratch.arena, path);
  while (file_iter_next(scratch.arena, iter, &info)) {
    File_Search f = {0};
    f.name = info.name;
    f.is_directory = (info.props.flags & FILE_PROPERTY_FLAG_IS_DIRECTORY);

    File_Search_List *list_to_push = 0;
    if (f.is_directory) {
      list_to_push = &directories;
      f.name = str8_cat(scratch.arena, f.name, s("/"));
    } else {
      list_to_push = &files;
      if (str8_ends_with(f.name, s("exe")) || str8_ends_with(f.name, s("bat"))) {
        f.name = str8_cat(scratch.arena, f.name, s("*"));
        f.is_executable = 1;
      }
    }

    b32 is_match = 1;
    u8 *a_ptr = search.str;
    u8 *a_opl = a_ptr + search.len;
    u8 *b_ptr = f.name.str;
    u8 *b_opl = b_ptr + f.name.len;
    for (; a_ptr < a_opl; a_ptr += 1) {
      if (b_ptr < b_opl) {
        for (;;) {
          if (*a_ptr == *b_ptr++) {
            f.relevance = b_ptr - f.name.str;
            break;
          }
          if (b_ptr == b_opl) {
            is_match = 0;
            break;
          }
        }
      } else {
        is_match = 0;
      }
    }

    if (is_match) {
      fs_list_push(scratch.arena, list_to_push, f);
    }

    fs_state->total_file_count += 1;
  }
  file_iter_end(iter);

  fs_list_sort_by_relevance(&directories);
  fs_list_sort_by_relevance(&files);

  // NOTE: construct array
  {
    fs_state->files.count = files.count + directories.count;
    fs_state->files.data = push_array(fs_state->arena, File_Search, fs_state->files.count);
    u64 idx = 0;
    for_each_node(File_Search_Node, n, directories.first) {
      fs_state->files.data[idx] = n->v;
      fs_state->files.data[idx].name = str8_copy(fs_state->arena, n->v.name);
      idx += 1;
    }
    for_each_node(File_Search_Node, n, files.first) {
      fs_state->files.data[idx] = n->v;
      fs_state->files.data[idx].name = str8_copy(fs_state->arena, n->v.name);
      idx += 1;
    }
  }

  scratch_end(scratch);
}

internal File_Search_Array
fs_get_files(void) {
  return(fs_state->files);
}


////////////////
// NOTE: Globals

#define MAX_NUM_CHAR 32

typedef struct Program_State Program_State;
struct Program_State {
  Arena     *arena;
  Font       font;
  WM_Window  window;
  R_Texture  framebuffer;
  Time_Info  time_info;
  Text_Input input;

  u64 button_idx;
  u64 button_min;
  u64 button_max;
};

global Program_State *state = 0;

//////////////////////////
// NOTE: Program Functions

internal void
do_file_search_and_reset_button_state(void) {
  state->button_idx = 0;
  state->button_min = 0;
  state->button_max = 19;
  String8 text = text_input_get_result(state->input);
  String8 path = str8_chop_past_last_slash(text);
  String8 search = str8_skip_last_slash(text);
  fs_search_path(search, path);
}

internal void
pg_init(void) {
  Arena *arena = arena_alloc();
  state = push_array(arena, Program_State, 1);
  state->arena = arena;

  {
    Temp scratch = scratch_begin(0, 0);
    String8 data_path = path_absolute_dst_from_relative_dst_src(scratch.arena, s("../data"), get_process_info()->binary_path);
    assert(set_current_path(data_path));
    scratch_end(scratch);
  }

  state->font = font_load_from_image_file_path(arena, s("images/pico8_font.bmp"), 4, 6, s(" !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~ "));

  u32 render_w = 128;
  u32 render_h = 128;

  u32 window_scale = 5;

  u32 window_w = render_w*window_scale;
  u32 window_h = render_h*window_scale;

  String8 window_name = s("katharsis");

  state->window = wm_window_open(window_name, window_w, window_h);
  state->framebuffer = r_texture_alloc(arena, render_w, render_h);

  {
    Temp scratch = scratch_begin(0, 0);
    String8_List path_list = str8_split_path(scratch.arena, get_process_info()->initial_path);
    String_Join join_param = {.sep = s("/"), .post = s("/")};
    String8 initial_path = str8_list_join(scratch.arena, &path_list, &join_param);
    text_input_attach(&state->input, initial_path);
    scratch_end(scratch);
  }

  do_file_search_and_reset_button_state();
}

internal void
handle_window_events(WM_Event *event, b32 *should_quit) {
  switch (event->type) {
    case WM_EVENT_TYPE_WINDOW_CLOSE: {
      *should_quit = 1;
    } break;
    case WM_EVENT_TYPE_PRESS: {
      if (!event->is_repeat) {
        if (event->key == WM_KEY_F11) {
          b32 is_fullscreen = wm_window_is_fullscreen(state->window);
          wm_window_set_fullscreen(state->window, !is_fullscreen);
        }
      }
    } break;
  }
}

internal void
handle_input_events(WM_Event *event, b32 *should_quit) {
  b32 do_search = 0;
  Text_Input *input = &state->input;

  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (event->modifiers & WM_MODIFIERS_CTRL) {
        if (event->key == WM_KEY_LEFT) {
          String8 text = text_input_get_result(*input);
          String8 path = str8_chop_past_last_slash(text);
          input->cursor = path.len;
        }

        if (event->key == WM_KEY_RIGHT) {
          input->cursor = input->buffer_size;
        }

        if (event->key == WM_KEY_BACKSPACE) {
          if (input->cursor > 0 && input->buffer_size > 0) {
            u8 *ptr = input->buffer + input->cursor - 1;
            if (*ptr == '/') ptr -= 1;
            for (; ptr >= input->buffer; ptr -= 1) {
              if (*ptr == '/') {
                break;
              }
            }
            u64 chop_size = (input->buffer + input->cursor) - (ptr + 1);
            u64 copy_size = input->buffer_size - input->cursor;
            u8 *src = input->buffer + input->cursor;
            u8 *dst = src - chop_size;
            memory_copy(dst, src, copy_size);
            input->buffer_size -= chop_size;
            input->cursor -= chop_size;
            do_search = 1;
          }
        }

        if (event->key == WM_KEY_N) {
          if (state->button_idx < fs_state->files.count - 1) {
            state->button_idx += 1;
            if (state->button_idx == state->button_max) {
              state->button_min += 1;
              state->button_max += 1;
            }
          }
        }

        if (event->key == WM_KEY_P) {
          if (state->button_idx > 0) {
            state->button_idx -= 1;
            if (state->button_idx < state->button_min) {
              state->button_min -= 1;
              state->button_max -= 1;
            }
          }
        }
      }

      else {
        if (event->key == WM_KEY_LEFT) {
          String8 text = text_input_get_result(*input);
          String8 path = str8_chop_past_last_slash(text);
          if (input->cursor > path.len) {
            input->cursor -= 1;
          }
        }

        if (event->key == WM_KEY_RIGHT) {
          if (input->cursor < input->buffer_size) {
            input->cursor += 1;
          }
        }

        if (event->key == WM_KEY_BACKSPACE) {
          if (input->cursor > 0 && input->buffer_size > 0) {
            u64 amt = input->buffer_size - input->cursor;
            u8 *src = input->buffer + input->cursor;
            u8 *dst = src - 1;
            memory_copy(dst, src, amt);
            input->buffer_size -= 1;
            input->cursor -= 1;
            do_search = 1;
          }
        }

        if (!event->is_repeat && event->key == WM_KEY_TAB) {
          if (fs_state->files.count > 0) {
            String8 text = text_input_get_result(*input);
            String8 search = str8_skip_last_slash(text);
            String8 file_name = fs_state->files.data[state->button_idx].name;
            text_input_chop(input, search.len);
            if (text_input_attach(input, file_name)) {
              do_search = 1;
            }
          }
        }
      }
    } break;

    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (input->buffer_size < TEXT_INPUT_BUFFER_SIZE) {
        u64 amt = input->buffer_size - input->cursor;
        u8 *src = input->buffer + input->cursor;
        u8 *dst = src + 1;
        memory_copy(dst, src, amt);
        input->buffer[input->cursor] = correct_slash_from_char((u8)event->character);
        input->buffer_size += 1;
        input->cursor += 1;
        do_search = 1;
      }
    } break;
  }

  if (do_search) {
    do_file_search_and_reset_button_state();
  }
}

/////////////////////
// NOTE: Entry Points

internal b32
frame(void) {
  b32 should_quit = 0;
  Temp scratch = scratch_begin(0, 0);

  Font font = state->font;
  Text_Input input = state->input;
  R_Texture framebuffer = state->framebuffer;

  String8 input_text = text_input_get_result(input);
  String8 input_path = str8_chop_past_last_slash(input_text);
  String8 input_search = str8_skip_last_slash(input_text);

  //
  // NOTE: Handle Events
  //

  WM_Event_List events = wm_get_events(scratch.arena, 0);
  for_each_node(WM_Event, event, events.first) {
    handle_window_events(event, &should_quit);
    handle_input_events(event, &should_quit);
  }

  //
  // NOTE: Update
  //

  // NOTE: construct ui buttons
  File_Search_Array files = fs_get_files();
  u64 button_count = min((state->button_max - state->button_min), files.count);
  UI_Button *buttons = push_array(scratch.arena, UI_Button, button_count);
  {
    s32 x0 = 0;
    s32 y0 = font.glyph_h*2;
    s32 x1 = framebuffer.w;
    s32 y1 = y0 + font.glyph_h;
    for_each_index(idx, button_count) {
      u64 button_idx = state->button_min + idx;
      File_Search *f = files.data + button_idx;
      UI_Button   *b = buttons + idx;
      b->label = str8_prefix(f->name, MAX_NUM_CHAR);
      b->x0 = x0;
      b->y0 = y0;
      b->x1 = x1;
      b->y1 = y1;
      b->fg0_color = ((f->is_directory) ? COLOR_GRAY_LIGHT : ((f->is_executable) ? COLOR_GREEN_LIGHT : COLOR_WHITE));
      b->bg0_color = COLOR_BLACK;
      b->fg1_color = COLOR_GREEN_DARK;
      b->bg1_color = COLOR_GRAY_DARK;
      b->is_active = (button_idx == state->button_idx);
      y0 += font.glyph_h;
      y1 = y0 + font.glyph_h;
    }
  }

  //
  // NOTE: Render
  //

  r_clear(framebuffer, COLOR_BLACK);

  // NOTE: draw input cursor
  {
    s32 x0 = (s32)(font.glyph_w*input.cursor);
    s32 y0 = 0;
    s32 x1 = x0 + font.glyph_w;
    s32 y1 = y0 + font.glyph_h;
    r_rect(framebuffer, x0, y0, x1, y1, COLOR_GREEN_LIGHT);
  }

  // NOTE: draw input result
  {
    s32 x = 0;
    s32 y = 0;
    r_text_color_mask(framebuffer, x, y, input_path, font, normal_from_argb(COLOR_GRAY_LIGHT), COLOR_MASK_OUT);
    x += (s32)(font.glyph_w*input_path.len);
    r_text_color_mask(framebuffer, x, y, input_search, font, normal_from_argb(COLOR_GREEN_DARK), COLOR_MASK_OUT);
  }

  // NOTE: draw result count
  {
    s32 x = 0;
    s32 y = font.glyph_h;
    String8 label_text = s("results: ");
    String8 count_text = str8f(scratch.arena, "%llu/%llu", files.count, fs_state->total_file_count);
    String8 index_text = str8f(scratch.arena, " %d", state->button_idx);
    Vector4 color = normal_from_argb(COLOR_GRAY);
    r_text_color_mask(framebuffer, x, y, label_text, font, color, COLOR_MASK_OUT);
    x += (s32)(label_text.len*font.glyph_w);
    r_text_color_mask(framebuffer, x, y, count_text, font, color, COLOR_MASK_OUT);
    x += (s32)(count_text.len*font.glyph_w);
    r_text_color_mask(framebuffer, x, y, index_text, font, color, COLOR_MASK_OUT);
  }

  // NOTE: draw buttons
  for_each_index(idx, button_count) {
    UI_Button *b = buttons + idx;

    // NOTE: draw bg/fg
    r_rect(framebuffer, b->x0, b->y0, b->x1, b->y1, (b->is_active) ? b->bg1_color : b->bg0_color);
    r_text_color_mask(framebuffer, b->x0, b->y0, b->label, font, normal_from_argb(b->fg0_color), COLOR_MASK_OUT);

    // NOTE: draw fg highlight
    s32 x = b->x0;
    s32 y = b->y0;
    Vector4 color = normal_from_argb(b->fg1_color);
    u8 *a_ptr = input_search.str;
    u8 *a_opl = a_ptr + input_search.len;
    u8 *b_ptr = b->label.str;
    u8 *b_opl = b_ptr + min(32, b->label.len);
    for (; a_ptr < a_opl; a_ptr += 1) {
      u8 c = *a_ptr;
      for (; b_ptr < b_opl;) {
        b32 is_match = 0;
        if (c == *b_ptr++) {
          r_char_color_mask(framebuffer, x, y, c, font, color, COLOR_MASK_OUT);
          is_match = 1;
        }
        x += font.glyph_w;
        if (is_match) {
          break;
        }
      }
    }
  }

  // NOTE: draw time info
  {
    Time_Info info = state->time_info;
    Vector4 color = normal_from_argb(COLOR_GREEN_LIGHT);

    String8 fix = str8f(scratch.arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_us_per_frame), us_to_ms(info.last_us_per_frame));
    String8 raw = str8f(scratch.arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_raw_us_per_frame), us_to_ms(info.last_raw_us_per_frame));

    s32 x = framebuffer.w - (s32)fix.len*font.glyph_w;
    s32 y = framebuffer.h - 2*font.glyph_h;
    r_text_color_mask(framebuffer, x, y, fix, font, color, COLOR_MASK_OUT);

    x = framebuffer.w - (s32)raw.len*font.glyph_w;
    y = framebuffer.h - font.glyph_h;
    r_text_color_mask(framebuffer, x, y, raw, font, color, COLOR_MASK_OUT);
  }

  // NOTE: present
  r_window_blit(state->window, framebuffer);

  scratch_end(scratch);
  return(should_quit);
}

internal void
entry_point(int argc, char **argv) {
  timeBeginPeriod(1);

  wm_init();
  fs_init();
  pg_init();

  f32 target_hz = wm_get_system_info()->default_refresh_rate;
  u64 target_us_per_frame = (u64)(million(1.0f)/target_hz);
  u64 time_start = get_time_us();

  for (;!frame();) {
    u64 raw_time_end = get_time_us();
    state->time_info.last_raw_us_per_frame = raw_time_end - time_start;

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
    state->time_info.last_us_per_frame = time_end - time_start;
    time_start = time_end;
  }

  timeBeginPeriod(0);
}
