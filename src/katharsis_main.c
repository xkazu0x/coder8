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

// TODO:
// [ ] save file to memory.
// [ ] load file from memory.
// [ ] fix cursor boundaries. normal mode should stop at the last letter, insert mode should stop past last letter.
// [ ] add delete functionality and cursor movement with arrow keys.
// [ ] CLEAN CODE. MINIMIZE CODE DUPLICATION.

///////////////
// NOTE: Colors

#define COLOR_BLACK       0xff000000
#define COLOR_WHITE       0xffc1c1c1
#define COLOR_GRAY        0xff333333
#define COLOR_GRAY_DARK   0xff121212
#define COLOR_GRAY_LIGHT  0xff888888
#define COLOR_GREEN_DARK  0xff626b67
#define COLOR_GREEN_LIGHT 0xffa5aaa7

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

#define TEXT_INPUT_SIZE_MAX 256
typedef struct Text_Input Text_Input;
struct Text_Input {
  u8 data[TEXT_INPUT_SIZE_MAX];
  u64 size;
  u64 cursor;
};

internal b32
text_input_attach(Text_Input *input, String8 s) {
  u64 free_space = TEXT_INPUT_SIZE_MAX - input->size;
  b32 result = (free_space > 0);
  if (result != 0) {
    u64 write_size = min(free_space, s.len);
    u8 *dst = input->data + input->size;
    u8 *src = s.str;
    memory_copy(dst, src, write_size);
    input->size += write_size;
    input->cursor = input->size;
  }
  return(result);
}

internal String8
text_input_get_result(Text_Input input) {
  String8 result = str8_make(input.data, input.size);
  return(result);
}

internal void
text_input_reset_search(Text_Input *input) {
  String8 text = text_input_get_result(*input);
  String8 search = str8_skip_last_slash(text);
  input->size -= search.len;
  input->cursor -= search.len;
}

//////////////
// NOTE: Types

typedef struct File_Search File_Search;
struct File_Search {
  String8 name;
  u64 relevance;
  b32 is_hidden;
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

typedef struct File_View File_View;
struct File_View {
  String8 name;
  String8 data;
  u64 range_x0;
  u64 range_y0;
  u64 range_x1;
  u64 range_y1;
  u64 cursor_x;
  u64 cursor_y;
  u64 pinned_cursor_x;
  String8_Array lines;
};

typedef enum Program_Mode {
  PROGRAM_MODE_EDITOR,
  PROGRAM_MODE_INPUT,

  PROGRAM_MODE_FILE_SEARCH,
  PROGRAM_MODE_FILE_VIEW,
} Program_Mode;

typedef struct Line Line;
struct Line {
  Line *next;
  Line *prev;
  u64 res_size;
  u64 cmt_size;
  u64 cmt;
  u64 size;
  u8 *data;
};

typedef struct Line_List Line_List;
struct Line_List {
  Line *first;
  Line *last;
  u64 count;
};

typedef enum Cursor_Mode {
  CURSOR_MODE_NORMAL,
  CURSOR_MODE_INSERT,
} Cursor_Mode;

typedef enum Input_Command {
  INPUT_COMMAND_RENAME,
  INPUT_COMMAND_SAVE_NAMELESS,
} Input_Command;

typedef struct Program_State Program_State;
struct Program_State {
  Arena *static_arena;
  Arena *frame_arena;

  Font font;

  WM_Window window;
  R_Texture framebuffer;

  Time_Info time_info;
  b32 draw_time_info;

  Program_Mode prev_mode;
  Program_Mode curr_mode;

  Text_Input input;

  Arena *view_arena;
  File_View file_view;
  b32 file_opened;

  Arena *search_arena;
  File_Search_Array search_files;
  u64 total_search_file_count;
  s32 search_file_range0;
  s32 search_file_range1;
  u64 search_file_active_idx;

  s32 char_per_w;
  s32 char_per_h;

  /////////////////////
  // NOTE: Input

  Input_Command input_cmd;

  u64 input_label_size;
  u8 input_label_data[16];

  u64 input_size;
  u8 input_data[256];

  s32 input_offset_x;
  s32 input_offset_y;
  s32 input_range0;
  s32 input_range1;
  s32 input_cursor;

  /////////////////////
  // NOTE: File State

  u8 file_name[256];
  u64 file_name_size;
  b32 file_modified;

  Arena *line_arena;
  Line *first_free_line;
  Line *curr_line;
  Line_List lines;

  Cursor_Mode prev_cursor_mode;
  Cursor_Mode curr_cursor_mode;

  s32 cursor_x;
  s32 cursor_y;
  s32 pinned_x;

  s32 offset_x;
  s32 offset_y;

  s32 range_x0;
  s32 range_y0;
  s32 range_x1;
  s32 range_y1;
};

////////////////
// NOTE: Globals

global Program_State *state = 0;

//////////////////
// NOTE: Functions

internal Line *
line_alloc(void) {
  Line *line = state->first_free_line;
  if (state->first_free_line) {
    sll_stack_pop(state->first_free_line);
  } else {
    line = push_array(state->line_arena, Line, 1);
    line->res_size = GB(1);
    line->cmt_size = get_system_info()->page_size;
    line->data = memory_reserve(line->res_size);
  }
  u8 *cmt_ptr = line->data + line->cmt;
  memory_commit(cmt_ptr, line->cmt_size);
  line->cmt = line->cmt_size;
  return(line);
}

internal Line *
add_line(Line *position) {
  Line *line = line_alloc();
  dll_insert(state->lines.first, state->lines.last, position, line);
  state->lines.count += 1;
  return(line);
}

internal void
remove_line(Line *line) {
  memory_decommit(line->data, line->cmt);
  line->cmt = 0;
  line->size = 0;
  dll_remove(state->lines.first, state->lines.last, line);
  sll_stack_push(state->first_free_line, line);
  state->lines.count -= 1;
}

internal void
line_insert_char(Line *line, u8 c) {
  if (line->cmt < line->res_size) {
    if (line->size > line->cmt) {
      u8 *cmt_ptr = line->data + line->cmt;
      memory_commit(cmt_ptr, line->cmt_size);
      line->cmt += line->cmt_size;
    }
    u64 amt = line->size - state->cursor_x;
    u8 *src = line->data + state->cursor_x;
    u8 *dst = src + 1;
    memory_copy(dst, src, amt);
    line->data[state->cursor_x] = c;
    line->size += 1;
    state->cursor_x += 1;
    state->pinned_x = state->cursor_x;
    if (state->cursor_x == state->range_x1) {
      state->range_x0 += 1;
      state->range_x1 += 1;
    }
  }
}

// NOTE: file view
internal void
file_view_open(String8 path, u64 range_x, u64 range_y) {
  arena_clear(state->view_arena);
  memory_zero_struct(&state->file_view);

  File_View *v = &state->file_view;
  v->name = str8_copy(state->view_arena, str8_skip_last_slash(path));
  v->data = data_from_file_path(state->view_arena, path);
  v->range_x0 = 0;
  v->range_y0 = 0;
  v->range_x1 = range_x;
  v->range_y1 = range_y;
  v->cursor_x = 0;
  v->cursor_y = 0;

  // NOTE: construct lines
  {
    Temp scratch = scratch_begin(0, 0);
    String8_List list = {0};
    u8 *ptr = v->data.str;
    u8 *opl = ptr + v->data.len;
    for (; ptr < opl;) {
      u8 *first = ptr;
      for (; ptr < opl; ptr += 1) {
        if (*ptr == '\n') {
          break;
        }
      }
      String8 s = str8_range(first, ptr);
      if (s.len > 0) {
        str8_list_push(scratch.arena, &list, s);
      }
      ptr += 1;
    }
    v->lines = str8_array_from_list(state->view_arena, &list);
    scratch_end(scratch);
  }

  state->file_opened = 1;
}

// NOTE: file search
internal File_Search_Node *
file_search_list_push_node(File_Search_List *list, File_Search_Node *n) {
  sll_queue_push(list->first, list->last, n);
  list->count += 1;
  return(n);
}

internal File_Search_Node *
file_search_list_push(Arena *arena, File_Search_List *list, File_Search data) {
  File_Search_Node *n = push_array(arena, File_Search_Node, 1);
  file_search_list_push_node(list, n);
  n->v = data;
  return(n);
}

internal void
file_search_list_sort_by_relevance(File_Search_List *list) {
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
file_search_path(String8 search, String8 path) {
  // NOTE: string search and separate directories and files into
  // different lists so we can draw directories first on top of files
  Temp scratch = scratch_begin(0, 0);

  // NOTE: reset arena and lists
  arena_clear(state->search_arena);
  memory_zero_struct(&state->search_files);
  state->total_search_file_count = 0;

  // NOTE: construct file search lists
  File_Search_List files = {0};
  File_Search_List directories = {0};

  // NOTE: iter directory and push items to lists
  File_Info info = {0};
  File_Iter iter = file_iter_begin(scratch.arena, path);
  while (file_iter_next(scratch.arena, iter, &info)) {
    File_Search f = {0};
    f.name = info.name;
    f.is_hidden = (info.props.flags & FILE_PROPERTY_FLAG_IS_HIDDEN);
    f.is_directory = (info.props.flags & FILE_PROPERTY_FLAG_IS_DIRECTORY);

    File_Search_List *list_to_push = 0;
    if (f.name.str[0] == '.') {
      f.is_hidden = 1;
    }
    if (f.is_directory) {
      list_to_push = &directories;
      f.name = str8_cat(scratch.arena, f.name, s("/"));
    }
    else {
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
      file_search_list_push(scratch.arena, list_to_push, f);
    }

    state->total_search_file_count += 1;
  }
  file_iter_end(iter);

  file_search_list_sort_by_relevance(&directories);
  file_search_list_sort_by_relevance(&files);

  // NOTE: construct array
  {
    state->search_files.count = files.count + directories.count;
    state->search_files.data = push_array(state->search_arena, File_Search, state->search_files.count);
    u64 idx = 0;
    for_each_node(File_Search_Node, n, directories.first) {
      state->search_files.data[idx] = n->v;
      state->search_files.data[idx].name = str8_copy(state->search_arena, n->v.name);
      idx += 1;
    }
    for_each_node(File_Search_Node, n, files.first) {
      state->search_files.data[idx] = n->v;
      state->search_files.data[idx].name = str8_copy(state->search_arena, n->v.name);
      idx += 1;
    }
  }

  scratch_end(scratch);
}

internal void
search_path_for_files_and_reset_state(void) {
  String8 text = text_input_get_result(state->input);
  String8 path = str8_chop_past_last_slash(text);
  String8 search = str8_skip_last_slash(text);
  file_search_path(search, path);

  s32 char_per_w = state->framebuffer.w/state->font.glyph_w;
  s32 char_per_h = state->framebuffer.h/state->font.glyph_h;

  s32 cursor_y = (s32)(state->input.cursor/char_per_w);
  s32 info_y = cursor_y + 1;
  s32 button_y = info_y + 1;
  s32 button_per_h = char_per_h - button_y;

  state->search_file_range0 = 0;
  state->search_file_range1 = min(button_per_h, (s32)state->search_files.count);
  state->search_file_active_idx = 0;
}

// NOTE: handle events
internal void
handle_window_events(WM_Event *event, b32 *should_quit) {
  switch (event->type) {
    case WM_EVENT_TYPE_WINDOW_CLOSE: {
      *should_quit = 1;
    } break;
    case WM_EVENT_TYPE_PRESS: {
      if (!event->is_repeat && event->key == WM_KEY_F11) {
        b32 is_fullscreen = wm_window_is_fullscreen(state->window);
        wm_window_set_fullscreen(state->window, !is_fullscreen);
      }
    } break;
  }
}

internal void
handle_general_events(WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (!event->is_repeat && event->key == WM_KEY_F5) {
        state->draw_time_info = !state->draw_time_info;
      }
    } break;
  }
}

internal void
handle_file_search_events(WM_Event *event) {
  b32 do_search = 0;

  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      // NOTE: change program mode
      if (event->key == WM_KEY_ESC && state->file_opened) {
        text_input_reset_search(&state->input);
        state->curr_mode = PROGRAM_MODE_FILE_VIEW;
        do_search = 1;
      }
      if (event->key == WM_KEY_RETURN && !event->is_repeat) {
        if (state->search_files.count > 0) {
          File_Search file = state->search_files.data[state->search_file_active_idx];
          if (file.is_directory) {
            text_input_reset_search(&state->input);
            if (text_input_attach(&state->input, file.name)) {
              do_search = 1;
            }
          } else {
            Temp scratch = scratch_begin(0, 0);
            s32 char_per_w = state->framebuffer.w/state->font.glyph_w;
            s32 char_per_h = state->framebuffer.h/state->font.glyph_h;
            String8 text = text_input_get_result(state->input);
            String8 path = str8_chop_past_last_slash(text);
            String8 file_path = str8_cat(scratch.arena, path, file.name);
            file_view_open(file_path, char_per_w - 1, char_per_h - 1);
            text_input_reset_search(&state->input);
            state->curr_mode = PROGRAM_MODE_FILE_VIEW;
            do_search = 1;
            scratch_end(scratch);
          }
        }
      }

      // NOTE: cursor movement
      if (event->key == WM_KEY_LEFT) {
        if (event->modifiers & WM_MODIFIERS_CTRL) {
          String8 text = text_input_get_result(state->input);
          String8 path = str8_chop_past_last_slash(text);
          state->input.cursor = path.len;
        } else {
          String8 text = text_input_get_result(state->input);
          String8 path = str8_chop_past_last_slash(text);
          if (state->input.cursor > path.len) {
            state->input.cursor -= 1;
          }
        }
      }
      if (event->key == WM_KEY_RIGHT) {
        if (event->modifiers & WM_MODIFIERS_CTRL) {
          state->input.cursor = state->input.size;
        } else {
          if (state->input.cursor < state->input.size) {
            state->input.cursor += 1;
          }
        }
      }

      // NOTE: select file
      if (event->key == WM_KEY_N && event->modifiers & WM_MODIFIERS_CTRL) {
        if (state->search_file_active_idx < state->search_files.count - 1) {
          state->search_file_active_idx += 1;
          if (state->search_file_active_idx == state->search_file_range1) {
            state->search_file_range0 += 1;
            state->search_file_range1 += 1;
          }
        }
      }
      if (event->key == WM_KEY_P && event->modifiers & WM_MODIFIERS_CTRL) {
        if (state->search_file_active_idx > 0) {
          state->search_file_active_idx -= 1;
          if (state->search_file_active_idx < state->search_file_range0) {
            state->search_file_range0 -= 1;
            state->search_file_range1 -= 1;
          }
        }
      }

      // NOTE: modify text input buffer
      if (event->key == WM_KEY_BACKSPACE) {
        if (event->modifiers & WM_MODIFIERS_CTRL) {
          if (state->input.cursor > 0 && state->input.size > 0) {
            u8 *ptr = state->input.data + state->input.cursor - 1;
            if (*ptr == '/') ptr -= 1;
            for (; ptr >= state->input.data; ptr -= 1) {
              if (*ptr == '/') {
                break;
              }
            }
            u64 chop_size = (state->input.data + state->input.cursor) - (ptr + 1);
            u64 copy_size = state->input.size - state->input.cursor;
            u8 *src = state->input.data + state->input.cursor;
            u8 *dst = src - chop_size;
            memory_copy(dst, src, copy_size);
            state->input.size -= chop_size;
            state->input.cursor -= chop_size;
            do_search = 1;
          }
        } else {
          if (state->input.cursor > 0 && state->input.size > 0) {
            u64 amt = state->input.size - state->input.cursor;
            u8 *src = state->input.data + state->input.cursor;
            u8 *dst = src - 1;
            memory_copy(dst, src, amt);
            state->input.size -= 1;
            state->input.cursor -= 1;
            do_search = 1;
          }
        }
      }
      if (event->key == WM_KEY_TAB && !event->is_repeat) {
        if (state->search_files.count > 0) {
          File_Search file = state->search_files.data[state->search_file_active_idx];
          text_input_reset_search(&state->input);
          if (text_input_attach(&state->input, file.name)) {
            do_search = 1;
          }
        }
      }
    } break;

    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (state->input.size < TEXT_INPUT_SIZE_MAX) {
        u64 amt = state->input.size - state->input.cursor;
        u8 *src = state->input.data + state->input.cursor;
        u8 *dst = src + 1;
        memory_copy(dst, src, amt);
        state->input.data[state->input.cursor] = correct_slash_from_char((u8)event->character);
        state->input.size += 1;
        state->input.cursor += 1;
        do_search = 1;
      }
    } break;
  }

  if (do_search) {
    search_path_for_files_and_reset_state();
  }
}

internal void
handle_file_view_events(WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      // NOTE: change program mode
      if (event->key == WM_KEY_ESC) {
        state->curr_mode = PROGRAM_MODE_FILE_SEARCH;
      }

      // NOTE: horizontal cursor movement
      if (event->key == WM_KEY_H) {
        if (state->file_view.cursor_x > 0) {
          state->file_view.cursor_x -= 1;
          state->file_view.pinned_cursor_x = state->file_view.cursor_x;
          if (state->file_view.cursor_x < state->file_view.range_x0) {
            state->file_view.range_x0 -= 1;
            state->file_view.range_x1 -= 1;
          }
        }
      }
      if (event->key == WM_KEY_L) {
        if (state->file_view.cursor_x < state->file_view.lines.data[state->file_view.cursor_y].len - 1) {
          state->file_view.cursor_x += 1;
          state->file_view.pinned_cursor_x = state->file_view.cursor_x;
          if (state->file_view.cursor_x == state->file_view.range_x1) {
            state->file_view.range_x0 += 1;
            state->file_view.range_x1 += 1;
          }
        }
      }

      // NOTE: horizontal cursor movement
      if (event->key == WM_KEY_J) {
        if (state->file_view.cursor_y < state->file_view.lines.count - 1) {
          state->file_view.cursor_y += 1;
          if (state->file_view.cursor_y == state->file_view.range_y1) {
            state->file_view.range_y0 += 1;
            state->file_view.range_y1 += 1;
          }

          // NOTE: adjust x axis if needed
          u64 curr_line_size = state->file_view.lines.data[state->file_view.cursor_y].len - 1;
          if (state->file_view.pinned_cursor_x > curr_line_size) {
            state->file_view.cursor_x = curr_line_size;
            if (state->file_view.cursor_x < state->file_view.range_x0) {
              s32 amt = (s32)state->file_view.range_x0 - (s32)state->file_view.cursor_x;
              state->file_view.range_x0 -= amt;
              state->file_view.range_x1 -= amt;
            }
          } else {
            state->file_view.cursor_x = state->file_view.pinned_cursor_x;
          }
        }
      }
      if (event->key == WM_KEY_K) {
        if (state->file_view.cursor_y > 0) {
          state->file_view.cursor_y -= 1;
          if (state->file_view.cursor_y < state->file_view.range_y0) {
            state->file_view.range_y0 -= 1;
            state->file_view.range_y1 -= 1;
          }

          // NOTE: adjust x axis if needed
          u64 curr_line_size = state->file_view.lines.data[state->file_view.cursor_y].len - 1;
          if (state->file_view.pinned_cursor_x > curr_line_size) {
            state->file_view.cursor_x = curr_line_size;
            if (state->file_view.cursor_x < state->file_view.range_x0) {
              s32 amt = (s32)state->file_view.range_x0 - (s32)state->file_view.cursor_x;
              state->file_view.range_x0 -= amt;
              state->file_view.range_x1 -= amt;
            }
          } else {
            state->file_view.cursor_x = state->file_view.pinned_cursor_x;
          }
        }
      }
    } break;
  }
}

// NOTE: modes frame
internal void
file_search_frame(void) {
  R_Texture framebuffer = state->framebuffer;
  Font font = state->font;

  ///////////////
  // NOTE: Update

  s32 char_per_w = framebuffer.w/font.glyph_w;
  s32 char_per_h = framebuffer.h/font.glyph_h;

  s32 cursor_x = (s32)(state->input.cursor%char_per_w);
  s32 cursor_y = (s32)(state->input.cursor/char_per_w);

  s32 input_x = 0;
  s32 input_y = 0;

  s32 info_x = 0;
  s32 info_y = cursor_y + 1;

  s32 button_x = 0;
  s32 button_y = info_y + 1;

  s32 button_per_h = char_per_h - button_y;
  File_Search_Array files = state->search_files;

  // NOTE: construct lines from text input
  String8_List lines = {0};
  {
    u8 *ptr = state->input.data;
    u8 *opl = ptr + state->input.size;
    for (; ptr < opl;) {
      u64 size_left = opl - ptr;
      u64 len = min(char_per_w, size_left);
      String8 line = str8_make(ptr, len);
      str8_list_push(state->frame_arena, &lines, line);
      ptr += len;
    }
  }

  // NOTE: construct buttons
  u64 button_count = min(button_per_h, files.count);
  UI_Button *buttons = push_array(state->frame_arena, UI_Button, button_count);
  {
    s32 x0 = button_x*font.glyph_w;
    s32 y0 = button_y*font.glyph_h;
    s32 x1 = framebuffer.w;
    s32 y1 = y0 + font.glyph_h;
    for_each_index(button_idx, button_count) {
      u64 item_idx = state->search_file_range0 + button_idx;
      File_Search *f = files.data + item_idx;
      UI_Button *b = buttons + button_idx;
      b->label = str8_prefix(f->name, char_per_w - button_x);
      b->x0 = x0;
      b->y0 = y0;
      b->x1 = x1;
      b->y1 = y1;
      b->fg0_color = COLOR_WHITE;
      if (f->is_executable) b->fg0_color = COLOR_GREEN_LIGHT;
      if (f->is_directory) b->fg0_color = COLOR_GRAY_LIGHT;
      if (f->is_hidden) b->fg0_color = COLOR_GRAY;
      b->bg0_color = COLOR_BLACK;
      b->fg1_color = COLOR_GREEN_DARK;
      b->bg1_color = COLOR_GRAY_DARK;
      b->is_active = (item_idx == state->search_file_active_idx);
      y0 += font.glyph_h;
      y1 = y0 + font.glyph_h;
    }
  }

  ///////////////
  // NOTE: Render

  r_clear(framebuffer, COLOR_BLACK);

  // NOTE: draw cursor
  {
    s32 x0 = cursor_x*font.glyph_w;
    s32 y0 = cursor_y*font.glyph_h;
    s32 x1 = x0 + font.glyph_w;
    s32 y1 = y0 + font.glyph_h;
    r_rect(framebuffer, x0, y0, x1, y1, COLOR_GREEN_LIGHT);
  }

  // NOTE: draw input
  {
    s32 x = input_x*font.glyph_w;
    s32 y = input_y*font.glyph_h;
    Vector4 color = normal_from_argb(COLOR_GRAY_LIGHT);
    for_each_node(String8_Node, n, lines.first) {
      r_text(framebuffer, font, n->string, x, y, color);
      y += font.glyph_h;
    }
  }

  // NOTE: draw info
  {
    s32 x = info_x*font.glyph_w;
    s32 y = info_y*font.glyph_h;
    Vector4 color = normal_from_argb(COLOR_GRAY);
    String8 text = str8f(state->frame_arena, "items: %llu/%llu %d", files.count, state->total_search_file_count, state->search_file_active_idx);
    r_text(framebuffer, font, text, x, y, color);
  }

  // NOTE: draw buttons
  {
    String8 text = text_input_get_result(state->input);
    String8 search = str8_skip_last_slash(text);
    for_each_index(button_idx, button_count) {
      UI_Button *b = buttons + button_idx;
      s32 x = b->x0;
      s32 y = b->y0;
      r_rect(framebuffer, b->x0, b->y0, b->x1, b->y1, (b->is_active) ? b->bg1_color : b->bg0_color);
      r_text(framebuffer, font, b->label, x, y, normal_from_argb(b->fg0_color));
      Vector4 color = normal_from_argb(b->fg1_color);
      u8 *a_ptr = search.str;
      u8 *a_opl = a_ptr + search.len;
      u8 *b_ptr = b->label.str;
      u8 *b_opl = b_ptr + b->label.len;
      for (; a_ptr < a_opl; a_ptr += 1) {
        u8 c = *a_ptr;
        for (; b_ptr < b_opl;) {
          b32 is_match = 0;
          if (c == *b_ptr++) {
            r_char(framebuffer, font, c, x, y, color);
            is_match = 1;
          }
          x += font.glyph_w;
          if (is_match) {
            break;
          }
        }
      }
    }
  }
}

internal void
file_view_frame(void) {
  R_Texture framebuffer = state->framebuffer;
  Font font = state->font;

  s32 offset_x = 0;
  s32 offset_y = 0;

  // NOTE: clear
  r_clear(framebuffer, COLOR_BLACK);

  // NOTE: draw header
  {
    s32 x0 = offset_x;
    s32 y0 = offset_y;
    s32 x1 = framebuffer.w;
    s32 y1 = font.glyph_h;
    r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);

    s32 x = x0;
    s32 y = y0;
    Vector4 color = normal_from_argb(COLOR_GRAY);
    r_text(framebuffer, font, state->file_view.name, x, y, color);

    String8 file_info = str8f(state->frame_arena, "%llu/%llu", state->file_view.cursor_y + 1, state->file_view.lines.count);
    x = (s32)(framebuffer.w - file_info.len*font.glyph_w);
    r_text(framebuffer, font, file_info, x, y, color);

    offset_y += 1;
  }

  // NOTE: draw cursor
  {
    s32 x0 = (s32)(offset_x + state->file_view.cursor_x - state->file_view.range_x0)*font.glyph_w;
    s32 y0 = (s32)(offset_y + state->file_view.cursor_y - state->file_view.range_y0)*font.glyph_h;
    s32 x1 = x0 + font.glyph_w;
    s32 y1 = y0 + font.glyph_h;
    r_rect(framebuffer, offset_x*font.glyph_w, y0, framebuffer.w, y1, COLOR_GRAY_DARK);
    r_rect(framebuffer, x0, y0, x1, y1, COLOR_GREEN_LIGHT);
  }


  // NOTE: draw lines
  {
    s32 x = offset_x*font.glyph_w;
    s32 y = offset_y*font.glyph_h;
    Vector4 color = normal_from_argb(COLOR_WHITE);
    u64 item_count = min((state->file_view.range_y1 - state->file_view.range_y0), state->file_view.lines.count);
    for (u64 idx = 0; idx < item_count; idx += 1) {
      u64 line_idx = state->file_view.range_y0 + idx;
      String8 s = str8_substr(state->file_view.lines.data[line_idx], state->file_view.range_x0, state->file_view.range_x1);
      r_text(framebuffer, font, s, x, y, color);
      y += font.glyph_h;
    }
  }
}

internal void
time_info_draw(void) {
  Time_Info info = state->time_info;
  R_Texture framebuffer = state->framebuffer;
  Font font = state->font;
  Vector4 color = normal_from_argb(COLOR_GREEN_LIGHT);
  String8 text0 = str8f(state->frame_arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_us_per_frame), us_to_ms(info.last_us_per_frame));
  String8 text1 = str8f(state->frame_arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_raw_us_per_frame), us_to_ms(info.last_raw_us_per_frame));
  s32 x = framebuffer.w - (s32)text0.len*font.glyph_w;
  s32 y = framebuffer.h - 2*font.glyph_h;
  r_text(framebuffer, font, text0, x, y, color);
  x = framebuffer.w - (s32)text1.len*font.glyph_w;
  y = framebuffer.h - font.glyph_h;
  r_text(framebuffer, font, text1, x, y, color);
}

/////////////////////
// NOTE: Entry Points

internal void
input_setup(String8 label, Input_Command cmd) {
  Temp scratch = scratch_begin(0, 0);
  {
    label = str8_copy(scratch.arena, label);
    u64 len = label.len;
    u8 *src = label.str;
    u8 *dst = state->input_label_data;
    memory_copy(dst, src, len);
    state->input_label_size = len;
  }
  {
    state->input_cmd = cmd;
    state->input_size = 0;
    state->input_offset_x = (s32)state->input_label_size;
    state->input_offset_y = 1;
    state->input_range0 = 0;
    state->input_range1 = state->char_per_w - state->input_offset_x;
    state->input_cursor = 0;
  }
  scratch_end(scratch);
}

internal b32
frame(void) {
  b32 should_quit = 0;
  arena_clear(state->frame_arena);

  //////////////////////
  // NOTE: Handle Events

  Temp scratch0 = scratch_begin(0, 0);
  WM_Event_List events = wm_get_events(scratch0.arena, 0);
  for_each_node(WM_Event, event, events.first) {
    handle_window_events(event, &should_quit);
    handle_general_events(event);

    switch (state->curr_mode) {
      case PROGRAM_MODE_FILE_SEARCH: {handle_file_search_events(event);} break;
      case PROGRAM_MODE_FILE_VIEW: {handle_file_view_events(event);} break;
    }

    if (state->curr_mode == PROGRAM_MODE_INPUT) {
      switch (event->type) {
        case WM_EVENT_TYPE_PRESS: {
          if (!event->is_repeat && event->key == WM_KEY_ESC) {
            state->curr_mode = PROGRAM_MODE_EDITOR;
          }

          if (event->key == WM_KEY_RETURN) {
            switch (state->input_cmd) {
              case INPUT_COMMAND_RENAME: {
                if (state->input_size > 0) {
                  u64 amt = state->input_size;
                  u8 *src = state->input_data;
                  u8 *dst = state->file_name;
                  memory_copy(dst, src, amt);
                  state->file_name_size = amt;
                }
                state->curr_mode = PROGRAM_MODE_EDITOR;
              } break;
              case INPUT_COMMAND_SAVE_NAMELESS: {
                if (state->input_size > 0) {
                  u64 amt = state->input_size;
                  u8 *src = state->input_data;
                  u8 *dst = state->file_name;
                  memory_copy(dst, src, amt);
                  state->file_name_size = amt;
                  // TODO: save file to memory
                }
                state->curr_mode = PROGRAM_MODE_EDITOR;
              } break;
            }
          }

          if (event->key == WM_KEY_BACKSPACE) {
            if (state->input_cursor > 0) {
              // TODO: decommit
              u64 amt = state->input_size - state->input_cursor;
              u8 *src = state->input_data + state->input_cursor;
              u8 *dst = src - 1;
              memory_copy(dst, src, amt);
              state->input_size -= 1;
              state->input_cursor -= 1;
              if (state->input_cursor < state->input_range0) {
                state->input_range0 -= 1;
                state->input_range1 -= 1;
              }
            }
          }

          if (event->key == WM_KEY_DELETE) {
            if (state->input_cursor < state->input_size) {
              u64 amt = state->input_size - (state->input_cursor + 1);
              u8 *src = state->input_data + (state->input_cursor + 1);
              u8 *dst = src - 1;
              memory_copy(dst, src, amt);
              state->input_size -= 1;
            }
          }

          if (event->key == WM_KEY_HOME) {
            state->input_cursor = 0;
            state->input_range0 = 0;
            state->input_range1 = state->char_per_w - state->input_offset_x;
          }

          if (event->key == WM_KEY_END) {
            state->input_cursor = (s32)state->input_size;
            if (state->input_cursor + 1 > state->input_range1) {
              s32 amt = state->input_cursor - state->input_range1 + 1;
              state->input_range0 += amt;
              state->input_range1 += amt;
            }
          }

          if (event->key == WM_KEY_LEFT) {
            if (state->input_cursor > 0) {
              state->input_cursor -= 1;
              if (state->input_cursor < state->input_range0) {
                state->input_range0 -= 1;
                state->input_range1 -= 1;
              }
            }
          }
          if (event->key == WM_KEY_RIGHT) {
            if (state->input_cursor < state->input_size) {
              state->input_cursor += 1;
              if (state->input_cursor == state->input_range1) {
                state->input_range0 += 1;
                state->input_range1 += 1;
              }
            }
          }
        } break;

        case WM_EVENT_TYPE_TEXT_INPUT: {
          if (state->curr_mode == PROGRAM_MODE_INPUT &&
              state->prev_mode == PROGRAM_MODE_INPUT) {
            if (state->input_size < array_count(state->input_data)) {
              u64 amt = state->input_size - state->input_cursor;
              u8 *src = state->input_data + state->input_cursor;
              u8 *dst = src + 1;
              memory_copy(dst, src, amt);
              u8 c = correct_slash_from_char((u8)event->character);
              state->input_data[state->input_cursor] = c;
              state->input_size += 1;
              state->input_cursor += 1;
              if (state->input_cursor == state->input_range1) {
                state->input_range0 += 1;
                state->input_range1 += 1;
              }
            }
          }
        } break;
      }
    }

    if (state->curr_mode == PROGRAM_MODE_EDITOR) {
      switch (event->type) {
        case WM_EVENT_TYPE_PRESS: {
          if (state->curr_cursor_mode == CURSOR_MODE_NORMAL) {
            if (!event->is_repeat) {
              if (event->key == WM_KEY_R && event->modifiers & WM_MODIFIERS_SHIFT) {
                input_setup(s("rename file:"), INPUT_COMMAND_RENAME);
                state->curr_mode = PROGRAM_MODE_INPUT;
              }

              if (event->key == WM_KEY_S && event->modifiers & WM_MODIFIERS_SHIFT) {
                if (state->file_name_size > 0) {
                  // TODO: save file to memory
                  state->file_modified = 0;
                } else {
                  input_setup(s("enter filename:"), INPUT_COMMAND_SAVE_NAMELESS);
                  state->curr_mode = PROGRAM_MODE_INPUT;
                }
              }

              if (event->key == WM_KEY_I) {
                state->curr_cursor_mode = CURSOR_MODE_INSERT;
                if (event->modifiers & WM_MODIFIERS_SHIFT) {
                  state->cursor_x = 0;
                  state->pinned_x = state->cursor_x;
                  if (state->cursor_x < state->range_x0) {
                    s32 amt = state->range_x0 - state->cursor_x;
                    state->range_x0 -= amt;
                    state->range_x1 -= amt;
                  }
                }
              }

              if (event->key == WM_KEY_A) {
                state->curr_cursor_mode = CURSOR_MODE_INSERT;
                if (event->modifiers & WM_MODIFIERS_SHIFT) {
                  state->cursor_x = (s32)state->curr_line->size;
                  state->pinned_x = state->cursor_x;
                  if (state->cursor_x + 1 > state->range_x1) {
                    s32 amt = state->cursor_x - state->range_x1 + 1;
                    state->range_x0 += amt;
                    state->range_x1 += amt;
                  }
                } else {
                  if (state->cursor_x < state->curr_line->size) {
                    state->cursor_x += 1;
                    state->pinned_x = state->cursor_x;
                    if (state->cursor_x == state->range_x1) {
                      state->range_x0 += 1;
                      state->range_x1 += 1;
                    }
                  }
                }
              }

              if (event->key == WM_KEY_O) {
                state->curr_cursor_mode = CURSOR_MODE_INSERT;
                if (event->modifiers & WM_MODIFIERS_SHIFT) {
                  state->curr_line = add_line(state->curr_line->prev);
                } else {
                  state->curr_line = add_line(state->curr_line);
                  state->cursor_y += 1;
                  if (state->cursor_y == state->range_y1) {
                    state->range_y0 += 1;
                    state->range_y1 += 1;
                  }
                }
                state->cursor_x = 0;
                state->pinned_x = state->cursor_x;
                state->range_x0 = 0;
                state->range_x1 = state->char_per_w - state->offset_x;
              }
            }

            if (event->key == WM_KEY_SPACE) {
              Line *line = state->curr_line;
              if (state->cursor_x < line->size) {
                state->cursor_x += 1;
                if (state->cursor_x == state->range_x1) {
                  state->range_x0 += 1;
                  state->range_x1 += 1;
                }
              } else {
                Line *next_line = line->next;
                if (next_line) {
                  state->curr_line = next_line;
                  state->cursor_x = 0;
                  state->range_x0 = 0;
                  state->range_x1 = state->char_per_w - state->offset_x;
                  state->cursor_y += 1;
                  if (state->cursor_y == state->range_y1) {
                    state->range_y0 += 1;
                    state->range_y1 += 1;
                  }
                }
              }
            }

            if (event->key == WM_KEY_BACKSPACE) {
              if (state->cursor_x > 0) {
                state->cursor_x -= 1;
                state->pinned_x = state->cursor_x;
                if (state->cursor_x < state->range_x0) {
                  state->range_x0 -= 1;
                  state->range_x1 -= 1;
                }
              } else {
                Line *prev_line = state->curr_line->prev;
                if (prev_line != 0) {
                  state->curr_line = prev_line;
                  state->cursor_x = (s32)state->curr_line->size;
                  state->pinned_x = state->cursor_x;
                  if (state->cursor_x + 1 > state->range_x1) {
                    s32 amt = state->cursor_x - state->range_x1;
                    state->range_x0 += amt;
                    state->range_x1 += amt;
                  }
                  state->cursor_y -= 1;
                  if (state->cursor_y < state->range_y0) {
                    state->range_y0 -= 1;
                    state->range_y1 -= 1;
                  }
                }
              }
            }

            if (event->key == WM_KEY_RETURN) {
              Line *next_line = state->curr_line->next;
              if (next_line != 0) {
                state->curr_line = next_line;
                state->cursor_x = 0;
                state->pinned_x = state->cursor_x;
                if (state->cursor_x < state->range_x0) {
                  s32 amt = state->range_x0 - state->cursor_x;
                  state->range_x0 -= amt;
                  state->range_x1 -= amt;
                }
                state->cursor_y += 1;
                if (state->cursor_y == state->range_y1) {
                  state->range_y0 += 1;
                  state->range_y1 += 1;
                }
              }
            }

            if (event->key == WM_KEY_H) {
              if (state->cursor_x > 0) {
                state->cursor_x -= 1;
                state->pinned_x = state->cursor_x;
                if (state->cursor_x < state->range_x0) {
                  state->range_x0 -= 1;
                  state->range_x1 -= 1;
                }
              }
            }
            if (event->key == WM_KEY_L) {
              Line *line = state->curr_line;
              if (state->cursor_x < line->size) {
                state->cursor_x += 1;
                state->pinned_x = state->cursor_x;
                if (state->cursor_x == state->range_x1) {
                  state->range_x0 += 1;
                  state->range_x1 += 1;
                }
              }
            }

            if (event->key == WM_KEY_K) {
              Line *prev_line = state->curr_line->prev;
              if (prev_line != 0) {
                state->curr_line = prev_line;
                state->cursor_y -= 1;
                if (state->cursor_y < state->range_y0) {
                  state->range_y0 -= 1;
                  state->range_y1 -= 1;
                }

                Line *line = state->curr_line;
                if (state->pinned_x > line->size) {
                  state->cursor_x = (s32)line->size;
                  if (state->cursor_x < state->range_x0) {
                    s32 amt = state->range_x0 - state->cursor_x;
                    state->range_x0 -= amt;
                    state->range_x1 -= amt;
                  }
                  else if (state->cursor_x + 1 > state->range_x1) {
                    s32 amt = state->cursor_x - state->range_x1 + 1;
                    state->range_x0 += amt;
                    state->range_x1 += amt;
                  }
                } else {
                  state->cursor_x = state->pinned_x;
                }
              }
            }
            if (event->key == WM_KEY_J) {
              Line *next_line = state->curr_line->next;
              if (next_line != 0) {
                state->curr_line = next_line;
                state->cursor_y += 1;
                if (state->cursor_y == state->range_y1) {
                  state->range_y0 += 1;
                  state->range_y1 += 1;
                }

                Line *line = state->curr_line;
                if (state->pinned_x> line->size) {
                  state->cursor_x = (s32)line->size;
                  if (state->cursor_x < state->range_x0) {
                    s32 amt = state->range_x0 - state->cursor_x;
                    state->range_x0 -= amt;
                    state->range_x1 -= amt;
                  }
                  else if (state->cursor_x + 1 > state->range_x1) {
                    s32 amt = state->cursor_x - state->range_x1 + 1;
                    state->range_x0 += amt;
                    state->range_x1 += amt;
                  }
                } else {
                  state->cursor_x = state->pinned_x;
                }
              }
            }

            if (event->key == WM_KEY_X) {
              // TODO: decommit
              Line *line = state->curr_line;
              if (line->size > 0) {
                if (state->cursor_x < line->size) {
                  u64 amt = line->size - state->cursor_x + 1;
                  u8 *src = line->data + state->cursor_x + 1;
                  u8 *dst = src - 1;
                  memory_copy(dst, src, amt);
                } else {
                  if (state->cursor_x > 0) {
                    state->cursor_x -= 1;
                  }
                }
                line->size -= 1;
                state->file_modified = 1;
              }
            }
          }

          else if (state->curr_cursor_mode == CURSOR_MODE_INSERT) {
            if (!event->is_repeat && event->key == WM_KEY_ESC) {
              state->curr_cursor_mode = CURSOR_MODE_NORMAL;
              if (state->cursor_x > 0) {
                state->cursor_x -= 1;
              }
            }

            if (event->key == WM_KEY_BACKSPACE) {
              Line *line = state->curr_line;
              if (line->size > 0) {
                if (state->cursor_x > 0) {
                  // TODO: decommit
                  u64 amt = line->size - state->cursor_x;
                  u8 *src = line->data + state->cursor_x;
                  u8 *dst = src - 1;
                  memory_copy(dst, src, amt);
                  line->size -= 1;
                  state->cursor_x -= 1;
                  state->pinned_x = state->cursor_x;
                  if (state->cursor_x < state->range_x0) {
                    state->range_x0 -= 1;
                    state->range_x1 -= 1;
                  }
                  state->file_modified = 1;
                }
              } else {
                if (line != state->lines.first) {
                  Line *prev_line = line->prev;
                  remove_line(line);
                  state->curr_line = prev_line;
                  state->cursor_x = (s32)state->curr_line->size;
                  state->pinned_x = state->cursor_x;
                  if (state->cursor_x + 1 > state->range_x1) {
                    s32 amt = state->cursor_x - state->range_x1 + 1;
                    state->range_x0 += amt;
                    state->range_x1 += amt;
                  }
                  state->cursor_y -= 1;
                  if (state->cursor_y < state->range_y0) {
                    state->range_y0 -= 1;
                    state->range_y1 -= 1;
                  }
                  state->file_modified = 1;
                }
              }
            }

            if (event->key == WM_KEY_RETURN) {
              state->curr_line = add_line(state->curr_line);
              state->cursor_x = 0;
              state->pinned_x = state->cursor_x;
              state->range_x0 = 0;
              state->range_x1 = state->char_per_w - state->offset_x;
              state->cursor_y += 1;
              if (state->cursor_y == state->range_y1) {
                state->range_y0 += 1;
                state->range_y1 += 1;
              }
              state->file_modified = 1;
            }

            if (event->key == WM_KEY_TAB) {
              u64 space_count = 2 - (state->cursor_x % 2);
              for (u64 i = 0; i < space_count; i += 1) {
                line_insert_char(state->curr_line, ' ');
              }
              state->file_modified = 1;
            }
          }

          if (event->key == WM_KEY_INSERT) {
            state->curr_cursor_mode = CURSOR_MODE_INSERT;
          }

          if (event->key == WM_KEY_HOME) {
            state->cursor_x = 0;
            state->pinned_x = state->cursor_x;
            if (state->cursor_x < state->range_x0) {
              s32 amt = state->range_x0 - state->cursor_x;
              state->range_x0 -= amt;
              state->range_x1 -= amt;
            }
          }

          if (event->key == WM_KEY_END) {
            state->cursor_x = (s32)state->curr_line->size;
            state->pinned_x = state->cursor_x;
            if (state->cursor_x + 1 > state->range_x1) {
              s32 amt = state->cursor_x - state->range_x1 + 1;
              state->range_x0 += amt;
              state->range_x1 += amt;
            }
          }
        } break;

        case WM_EVENT_TYPE_TEXT_INPUT: {
          if (state->curr_cursor_mode == CURSOR_MODE_INSERT &&
              state->prev_cursor_mode == CURSOR_MODE_INSERT) {
            u8 c = correct_slash_from_char((u8)event->character);
            line_insert_char(state->curr_line, c);
            state->file_modified = 1;
          }
        } break;
      }
    }
  }
  scratch_end(scratch0);

  state->prev_mode = state->curr_mode;
  state->prev_cursor_mode = state->curr_cursor_mode;

  ///////////////
  // NOTE: Frames

  switch (state->curr_mode) {
    case PROGRAM_MODE_FILE_SEARCH: {file_search_frame();} break;
    case PROGRAM_MODE_FILE_VIEW: {file_view_frame();} break;
  }

  R_Texture framebuffer = state->framebuffer;
  Font font = state->font;

  r_clear(framebuffer, COLOR_BLACK);

  { // NOTE: lines
    s32 x = state->offset_x*font.glyph_w;
    s32 y = (state->offset_y - state->range_y0)*font.glyph_h;
    Vector4 color = normal_from_argb(COLOR_WHITE);
    for_each_node(Line, line, state->lines.first) {
      if (state->curr_mode == PROGRAM_MODE_EDITOR &&
          line == state->curr_line) {
        { // NOTE: line highlight
          s32 x0 = x;
          s32 y0 = y;
          s32 x1 = framebuffer.w;
          s32 y1 = y0 + font.glyph_h;
          r_rect(framebuffer, x0, y0, x1, y1, COLOR_GRAY_DARK);
        }
        { // NOTE: cursor
          s32 x0 = x + (state->cursor_x - state->range_x0)*font.glyph_w;
          s32 y0 = y;
          s32 x1 = x0 + font.glyph_w;
          s32 y1 = y0 + font.glyph_h;
          u32 cursor_color = (state->curr_cursor_mode == CURSOR_MODE_NORMAL) ? COLOR_GREEN_DARK : COLOR_GREEN_LIGHT;
          r_rect(framebuffer, x0, y0, x1, y1, cursor_color);
        }
      }
      // NOTE: line data
      String8 data = str8_make(line->data, line->size);
      String8 text = str8_substr(data, state->range_x0, state->range_x1);
      r_text(framebuffer, font, text, x, y, color);
      y += font.glyph_h;
    }
  }

  { // NOTE: header
    s32 x = 0;
    s32 y = 0;
    {
      s32 x0 = x;
      s32 y0 = y;
      s32 x1 = framebuffer.w;
      s32 y1 = font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);
    }
    Vector4 color = normal_from_argb(COLOR_GRAY);

    String8 name = {0};
    if (state->file_name_size > 0) {
      name = str8_make(state->file_name, state->file_name_size);
    } else {
      name = s("[nameless]");
    }
    r_text(framebuffer, font, name, x, y, color);

    if (state->file_modified) {
      x += (s32)name.len*font.glyph_w;
      r_char(framebuffer, font, '*', x, y, color);
    }

    String8 cursor_info = str8f(state->frame_arena, "%d:%d", state->cursor_x, state->cursor_y);
    x = framebuffer.w - (s32)cursor_info.len*font.glyph_w;
    r_text(framebuffer, font, cursor_info, x, y, color);
  }

  if (state->curr_mode == PROGRAM_MODE_INPUT) {
    s32 x = 0;
    s32 y = state->input_offset_y;
    { // NOTE: background
      s32 x0 = x*font.glyph_w;
      s32 y0 = y*font.glyph_h;
      s32 x1 = framebuffer.w;
      s32 y1 = y0 + font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);
    }

    { // NOTE: label
      String8 label = str8_make(state->input_label_data, state->input_label_size);
      r_text(framebuffer, font, label, x, y*font.glyph_h, normal_from_argb(COLOR_GRAY));
      x += (s32)label.len;
    }

    { // NOTE: cursor
      s32 x0 = (x + state->input_cursor - state->input_range0)*font.glyph_w;
      s32 y0 = y*font.glyph_h;
      s32 x1 = x0 + font.glyph_w;
      s32 y1 = y0 + font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_GREEN_LIGHT);
    }

    // NOTE: input data
    String8 data = str8_make(state->input_data, state->input_size);
    String8 text = str8_substr(data, state->input_range0, state->input_range1);
    r_text(framebuffer, font, text, x*font.glyph_w, y*font.glyph_h, normal_from_argb(COLOR_GRAY_LIGHT));
  }

  if (state->draw_time_info) time_info_draw();

  ////////////////
  // NOTE: Present

  r_window_blit(state->window, state->framebuffer);

  return(should_quit);
}

internal void
entry_point(int argc, char **argv) {
  timeBeginPeriod(1);

  wm_init();
  r_init();
  r_setup(&(R_Setup_Desc){
    .mask_color = 1,
    .color_mask = 0xffff00ff,
    .method = R_METHOD_COPY,
  });

  Arena *arena = arena_alloc();
  state = push_array(arena, Program_State, 1);
  state->static_arena = arena;
  state->frame_arena = arena_alloc();
  state->view_arena = arena_alloc();
  state->search_arena = arena_alloc();

  {
    Temp scratch = scratch_begin(0, 0);
    String8 data_path = path_absolute_dst_from_relative_dst_src(scratch.arena, s("../data"), get_process_info()->binary_path);
    assert(set_current_path(data_path));
    state->font = font_load_from_image_file_path(state->static_arena, s("images/pico8_font.bmp"), 4, 6, s(" !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~ "));
    scratch_end(scratch);
  }

  u32 render_w = 128;
  u32 render_h = 128;

  u32 window_scale = 5;

  u32 window_w = render_w*window_scale;
  u32 window_h = render_h*window_scale;

  String8 window_name = s("katharsis");

  state->window = wm_window_open(window_name, window_w, window_h);
  state->framebuffer = r_texture_alloc(state->static_arena, render_w, render_h);

  state->draw_time_info = 1;

  search_path_for_files_and_reset_state();

  {
    state->char_per_w = state->framebuffer.w/state->font.glyph_w;
    state->char_per_h = state->framebuffer.h/state->font.glyph_h;

    state->line_arena = arena_alloc();
    state->curr_line = add_line(state->curr_line);

    state->offset_x = 0;
    state->offset_y = 1;

    state->range_x0 = 0;
    state->range_y0 = 0;
    state->range_x1 = state->char_per_w - state->offset_x;
    state->range_y1 = state->char_per_h - state->offset_y;
  }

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
