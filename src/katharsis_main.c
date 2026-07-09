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

/*
  TODO: CLEAN CODE. MINIMIZE CODE DUPLICATION
  Editor: {
    [x] rename file.
    [x] save file to memory.
    [x] load file from memory.
    [ ] open multiple files.
    [ ] find opened file.
    [ ] find all files at root directory (including child directory).
    [ ] file explore (move between directories, create, delete and rename files).
    [ ] add delete functionality and cursor movement with arrow keys.
    [ ] fix cursor boundaries. normal mode should stop at the last letter, insert mode should stop past last letter.
  }
*/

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

////////////////////////
// NOTE: File Find Types

typedef struct File_Find File_Find;
struct File_Find {
  String8 name;
  u64 quality;
  b32 is_hidden;
  b32 is_directory;
  b32 is_executable;
};

typedef struct File_Find_Node File_Find_Node;
struct File_Find_Node {
  File_Find_Node *next;
  File_Find v;
};

typedef struct File_Find_List File_Find_List;
struct File_Find_List {
  File_Find_Node *first;
  File_Find_Node *last;
  u64 count;
};

typedef struct File_Find_Array File_Find_Array;
struct File_Find_Array {
  File_Find *data;
  u64 count;
};

///////////////////
// NOTE: Line Types

typedef struct Line Line;
struct Line {
  u64 res_size;
  u64 cmt_size;
  u64 cmt;
  u64 size;
  u8 *data;
};

typedef struct Line_Node Line_Node;
struct Line_Node {
  Line_Node *next;
  Line_Node *prev;
  Line v;
};

typedef struct Line_List Line_List;
struct Line_List {
  Line_Node *first;
  Line_Node *last;
  u64 count;
};

typedef struct Line_Array Line_Array;
struct Line_Array {
  Line *data;
  u64 count;
};

//////////////////////
// NOTE: Program Types

typedef enum Program_Mode {
  PROGRAM_MODE_EDITOR,
  PROGRAM_MODE_CONSOLE,
} Program_Mode;

typedef enum Editor_Cursor_Mode {
  EDITOR_CURSOR_MODE_NORMAL,
  EDITOR_CURSOR_MODE_INSERT,
} Editor_Cursor_Mode;

//////////////////////
// NOTE: Console Types

typedef enum Console_Command {
  CONSOLE_COMMAND_CREATE_FILE,
  CONSOLE_COMMAND_RENAME_FILE,
  CONSOLE_COMMAND_OPEN_FILE,
} Console_Command;

typedef struct Console Console;
struct Console {
  Console_Command command;

  u64 label_size;
  u8 label_data[16];

  u64 input_size;
  u8 input_data[256];

  s32 offset_x;
  s32 offset_y;
  s32 range0;
  s32 range1;
  s32 cursor;
};

///////////////////////////////

typedef struct Time_Info Time_Info;
struct Time_Info {
  u64 last_raw_us_per_frame;
  u64 last_us_per_frame;
};

typedef struct Program_State Program_State;
struct Program_State {
  /////////////////////
  // NOTE: Arenas

  Arena *static_arena;
  Arena *frame_arena;

  /////////////////////
  // NOTE: Loaded Data

  Font font;

  /////////////////////
  // NOTE: Misc.

  WM_Window window;
  R_Texture framebuffer;

  s32 char_per_w;
  s32 char_per_h;

  Time_Info time_info;
  b32 should_display_time_info;

  Program_Mode prev_program_mode;
  Program_Mode curr_program_mode;

  Console console;

  //////////////////
  // NOTE: File Find

  Arena *find_arena;
  File_Find_Array find_files;
  u64 total_find_file_count;
  u64 selected_find_file_idx;

  s32 find_offset_x;
  s32 find_offset_y;

  s32 find_range_x0;
  s32 find_range_y0;
  s32 find_range_x1;
  s32 find_range_y1;

  /////////////////////
  // NOTE: File State

  u64 file_path_size;
  u8 file_path_data[256];

  u64 file_name_size;
  u8 file_name_data[256];

  b32 file_modified;
  Arena *line_arena;
  Line_List lines;
  Line_Node *first_free_line;
  Line_Node *curr_line;

  Editor_Cursor_Mode prev_cursor_mode;
  Editor_Cursor_Mode curr_cursor_mode;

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

/////////////////////////
// NOTE: Helper Functions

internal u64
capped_write(u8 *dst_data, u64 dst_size, u64 dst_pos, void *src_data, u64 src_size) {
  u64 free_space = dst_size - dst_pos;
  u64 copy_size = min(free_space, src_size);
  memory_copy(dst_data+dst_pos, src_data, copy_size);
  return(copy_size);
}

internal Line_Node *
alloc_line_node(void) {
  Line_Node *n = state->first_free_line;
  if (state->first_free_line) {
    sll_stack_pop(state->first_free_line);
  } else {
    n = push_array(state->line_arena, Line_Node, 1);
    n->v.res_size = GB(1);
    n->v.cmt_size = get_system_info()->page_size;
    n->v.data = memory_reserve(n->v.res_size);
  }
  u8 *cmt_ptr = n->v.data + n->v.cmt;
  memory_commit(cmt_ptr, n->v.cmt_size);
  n->v.cmt = n->v.cmt_size;
  return(n);
}

internal void
release_line_node(Line_Node *n) {
  memory_release(n->v.data, n->v.res_size);
  memory_zero_struct(n);
}

internal Line_Node *
add_line(Line_Node *p) {
  Line_Node *n = alloc_line_node();
  dll_insert(state->lines.first, state->lines.last, p, n);
  state->lines.count += 1;
  return(n);
}

internal void
remove_line(Line_Node *n) {
  memory_decommit(n->v.data, n->v.cmt);
  n->v.size = 0;
  n->v.cmt = 0;
  dll_remove(state->lines.first, state->lines.last, n);
  sll_stack_push(state->first_free_line, n);
  state->lines.count -= 1;
}

internal Line_Array
line_array_from_list(Line_List *list) {
  Line_Array result = {0};
  result.count = list->count;
  result.data = push_array(state->frame_arena, Line, result.count);
  u64 i = 0;
  for (Line_Node *n = list->first; n != 0; n = n->next, i += 1) {
    result.data[i] = n->v;
  }
  return(result);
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

internal void
line_fill_text(Line *line, String8 text) {
  u64 copy_size = text.size;
  if (copy_size > line->cmt) {
    u64 cmt_aligned = copy_size + line->cmt_size - 1;
    cmt_aligned -= cmt_aligned%line->cmt_size;
    u64 cmt_clamped = clamp_top(cmt_aligned, line->res_size);
    u64 cmt_size = cmt_clamped + line->cmt;
    u8 *cmt_ptr = (u8 *)line->data + line->cmt;
    memory_commit(cmt_ptr, cmt_size);
  }
  u8 *src = text.data;
  u8 *dst = line->data;
  memory_copy(dst, src, copy_size);
  line->size = copy_size;
}

//////////////////////////
// NOTE: Console Functions

internal void
console_setup(Console_Command command) {
  Console *c = &state->console;
  c->command = command;

  String8 label = {0};
  switch (command) {
    case CONSOLE_COMMAND_CREATE_FILE: {label = s("create file:");} break;
    case CONSOLE_COMMAND_RENAME_FILE: {label = s("rename file:");} break;
    case CONSOLE_COMMAND_OPEN_FILE:   {label = s("open file:");} break;
  }

  c->label_size = capped_write(c->label_data, array_count(c->label_data), 0, label.data, label.size);
  c->input_size = 0;

  c->offset_x = (s32)c->label_size;
  c->offset_y = 1;
  c->range0 = 0;
  c->range1 = state->char_per_w - c->offset_x;
  c->cursor = 0;
}

internal void
console_cursor_move_left(u64 amt) {
  s32 move_size = (s32)clamp_top(amt, state->console.cursor);
  state->console.cursor -= move_size;
  if (state->console.cursor < state->console.range0) {
    s32 delta = state->console.range0 - state->console.cursor;
    state->console.range0 -= delta;
    state->console.range1 -= delta;
  }
}

internal void
console_cursor_move_right(u64 amt) {
  s32 move_size = (s32)clamp_top(amt, (state->console.input_size - state->console.cursor));
  state->console.cursor += move_size;
  if (state->console.cursor + 1 > state->console.range1) {
    s32 delta = state->console.cursor - state->console.range1 + 1;
    state->console.range0 += delta;
    state->console.range1 += delta;
  }
}

internal void
console_cursor_move_home(void) {
  console_cursor_move_left(state->console.cursor);
}

internal void
console_cursor_move_end(void) {
  console_cursor_move_right(state->console.input_size);
}

internal void
console_input_chop(u64 amt) {
  u64 chop_size = clamp_top(amt, state->console.input_size);
  state->console.input_size -= chop_size;
}

internal void
console_input_attach(String8 string) {
  state->console.input_size += capped_write(state->console.input_data, array_count(state->console.input_data), state->console.input_size, string.data, string.size);
}

internal void
console_input_replace(String8 string) {
  state->console.input_size = capped_write(state->console.input_data, array_count(state->console.input_data), state->console.input_size, string.data, string.size);
}

internal b32
console_input_char(u8 c) {
  b32 result = 0;
  if (state->console.input_size < array_count(state->console.input_data)) {
    u64 amt = state->console.input_size - state->console.cursor;
    u8 *src = state->console.input_data + state->console.cursor;
    u8 *dst = src + 1;
    memory_copy(dst, src, amt);
    state->console.input_data[state->console.cursor] = c;
    state->console.input_size += 1;
    result = 1;
  }
  return(result);
}

internal String8
label_from_console(void) {
  String8 result = str8_make(state->console.label_data, state->console.label_size);
  return(result);
}

internal String8
input_from_console(void) {
  String8 result = str8_make(state->console.input_data, state->console.input_size);
  return(result);
}

///////////////////////////////

internal String8
file_path_from_console_input(Arena *arena) {
  Temp scratch = scratch_begin(&arena, 1);
  String8 path_rel = input_from_console();
  String8 path_abs = str8_make(state->file_path_data, state->file_path_size);
  String8 path = path_absolute_dst_from_relative_dst_src(scratch.arena, path_rel, path_abs);
  String8_List list = str8_split_path(scratch.arena, path);
  String_Join join = {.sep = s("/")};
  String8 result = str8_list_join(arena, &list, &join);
  scratch_end(scratch);
  return(result);
}

internal String8
get_file_path(Arena *arena) {
  Temp scratch = scratch_begin(&arena, 1);
  String8_List list = {0};
  String8 path = str8_make(state->file_path_data, state->file_path_size);
  String8 name = str8_make(state->file_name_data, state->file_name_size);
  str8_list_push(scratch.arena, &list, path);
  str8_list_push(scratch.arena, &list, name);
  String_Join join = {.sep = s("/")};
  String8 result = str8_list_join(arena, &list, &join);
  scratch_end(scratch);
  return(result);
}

internal void
reset_file(void) {
  for_each_node(Line_Node, n, state->lines.first) {
    release_line_node(n);
  }

  state->file_path_size = 0;
  state->file_name_size = 0;
  state->file_modified = 0;

  arena_clear(state->line_arena);
  memory_zero_struct(&state->lines);

  state->first_free_line = 0;
  state->curr_line = 0;
  state->prev_cursor_mode = EDITOR_CURSOR_MODE_NORMAL;
  state->curr_cursor_mode = state->prev_cursor_mode;
  state->cursor_x = 0;
  state->cursor_y = 0;
  state->pinned_x = 0;
  state->offset_x = 0;
  state->offset_y = 1;
  state->range_x0 = 0;
  state->range_y0 = 0;
  state->range_x1 = state->char_per_w - state->offset_x;
  state->range_y1 = state->char_per_h - state->offset_y;
}

internal void
rename_file(String8 file_path) {
  String8 path = str8_chop_past_last_slash(file_path);
  String8 name = str8_skip_last_slash(file_path);
  state->file_path_size = capped_write(state->file_path_data, array_count(state->file_path_data), 0, path.data, path.size);
  state->file_name_size = capped_write(state->file_name_data, array_count(state->file_name_data), 0, name.data, name.size);
}

internal void
create_file_path(String8 file_path) {
  reset_file();
  rename_file(file_path);
  state->curr_line = add_line(state->curr_line);
}

internal void
rename_file_path(String8 new_file_path) {
  Temp scratch = scratch_begin(0, 0);
  String8 old_file_path = get_file_path(scratch.arena);
  file_path_move(new_file_path, old_file_path);
  rename_file(new_file_path);
  scratch_end(scratch);
}

internal void
save_file_path(String8 file_path) {
  Temp scratch = scratch_begin(0, 0);

  String8_List list = {0};
  for_each_node(Line_Node, n, state->lines.first) {
    String8 data = str8_make(n->v.data, n->v.size);
    str8_list_push(scratch.arena, &list, data);
    str8_list_push(scratch.arena, &list, s("\r\n"));
  }

  File file = file_open(file_path, FILE_FLAG_WRITE);
  if (!file_match(file, file_zero())) {
    u64 file_off = 0;
    for_each_node(String8_Node, n, list.first) {
      u64 write_size = n->string.size;
      u8 *write_data = n->string.data;
      u64 file_write_size = file_write(file, file_off, file_off+write_size, write_data);
      file_off += file_write_size;
    }
    file_close(file);
    state->file_modified = 0;
  }

  scratch_end(scratch);
}

internal void
open_file_path(String8 file_path) {
  Temp scratch = scratch_begin(0, 0);

  reset_file();
  rename_file(file_path);

  String8 file_data = data_from_file_path(scratch.arena, file_path);
  if (file_data.size > 0) {
    u8 *ptr = file_data.data;
    u8 *opl = ptr + file_data.size;
    for (; ptr < opl;) {

      u8 *first = ptr;
      u8 *last = 0;

      u8 c = *ptr;
      switch (c) {
        case '\r': {
          ptr += 1;
          if (*ptr == '\n') {
            ptr += 1;
          }
        } break;
        case '\n': {
          ptr += 1;
        } break;
        default: {
          if (c != '\r' && c != '\n') {
            for (; *ptr != '\r' && *ptr != '\n'; ptr += 1);
            last = ptr;
            if (*ptr == '\r') {
              ptr += 1;
            }
            if (*ptr == '\n') {
              ptr += 1;
            }
          }
        } break;
      }

      Line_Node *n = alloc_line_node();
      dll_push_back(state->lines.first, state->lines.last, n);
      state->lines.count += 1;

      if (last != 0) {
        String8 s = str8_range(first, last);
        line_fill_text(&n->v, s);
      }
    }
  }

  state->curr_line = state->lines.first;
  scratch_end(scratch);
}

////////////////////////////
// NOTE: File Find Functions

internal File_Find_Node *
file_find_list_push_node(File_Find_List *list, File_Find_Node *n) {
  sll_queue_push(list->first, list->last, n);
  list->count += 1;
  return(n);
}

internal File_Find_Node *
file_find_list_push(Arena *arena, File_Find_List *list, File_Find v) {
  File_Find_Node *n = push_array(arena, File_Find_Node, 1);
  file_find_list_push_node(list, n);
  n->v = v;
  return(n);
}

internal void
file_find_list_sort_by_quality(File_Find_List *list) {
  for_each_node(File_Find_Node, a, list->first) {
    for_each_node(File_Find_Node, b, list->first) {
      if (a->v.quality < b->v.quality) {
        File_Find t = a->v;
        a->v = b->v;
        b->v = t;
      }
    }
  }
}

internal void
find_files(void) {
  Temp scratch = scratch_begin(0, 0);

  arena_clear(state->find_arena);
  memory_zero_struct(&state->find_files);
  state->total_find_file_count = 0;
  state->selected_find_file_idx = 0;

  state->find_offset_x = 0;
  state->find_offset_y = 2;
  state->find_range_x0 = 0;
  state->find_range_y0 = 0;
  state->find_range_x1 = state->char_per_w - state->find_offset_x;
  state->find_range_y1 = state->char_per_h - state->find_offset_y;

  String8 input = str8_make(state->console.input_data, state->console.input_size);
  String8 input_path = str8_chop_past_last_slash(input);
  String8 input_find = str8_skip_last_slash(input);

  File_Find_List directories = {0};
  File_Find_List files = {0};

  File_Info info = {0};
  File_Iter iter = file_iter_begin(scratch.arena, input_path);
  while (file_iter_next(scratch.arena, iter, &info)) {
    File_Find f = {0};
    f.name = info.name;
    f.is_hidden = (info.props.flags & FILE_PROPERTY_FLAG_IS_HIDDEN);
    f.is_directory = (info.props.flags & FILE_PROPERTY_FLAG_IS_DIRECTORY);

    File_Find_List *list = 0;
    if (f.name.data[0] == '.') {
      f.is_hidden = 1;
    }
    if (f.is_directory) {
      list = &directories;
      f.name = str8_cat(scratch.arena, f.name, s("/"));
    }
    else {
      list = &files;
      if (str8_ends_with(f.name, s("exe")) || str8_ends_with(f.name, s("bat"))) {
        f.name = str8_cat(scratch.arena, f.name, s("*"));
        f.is_executable = 1;
      }
    }

    b32 is_match = 1;
    u8 *a_ptr = input_find.data;
    u8 *a_opl = a_ptr + input_find.size;
    u8 *b_ptr = f.name.data;
    u8 *b_opl = b_ptr + f.name.size;
    for (; a_ptr < a_opl; a_ptr += 1) {
      if (b_ptr < b_opl) {
        for (;;) {
          if (*a_ptr == *b_ptr++) {
            f.quality = b_ptr - f.name.data;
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
      file_find_list_push(scratch.arena, list, f);
    }

    state->total_find_file_count += 1;
  }
  file_iter_end(iter);

  file_find_list_sort_by_quality(&directories);
  file_find_list_sort_by_quality(&files);

  { // NOTE: construct array from lists
    state->find_files.count = directories.count + files.count;
    state->find_files.data = push_array(state->find_arena, File_Find, state->find_files.count);
    u64 i = 0;
    for_each_node(File_Find_Node, n, directories.first) {
      state->find_files.data[i] = n->v;
      state->find_files.data[i].name = str8_copy(state->find_arena, n->v.name);
      i += 1;
    }
    for_each_node(File_Find_Node, n, files.first) {
      state->find_files.data[i] = n->v;
      state->find_files.data[i].name = str8_copy(state->find_arena, n->v.name);
      i += 1;
    }
  }

  scratch_end(scratch);
}

////////////////////////////////
// NOTE: Handle Events Functions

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
        state->should_display_time_info = !state->should_display_time_info;
      }
    } break;
  }
}

internal void
handle_editor_cursor_normal_mode_press_event(WM_Event *event) {
  if (!event->is_repeat) {

    /////////////////
    // NOTE: Commands

    if (event->key == WM_KEY_C && event->modifiers & WM_MODIFIERS_SHIFT) {
      console_setup(CONSOLE_COMMAND_CREATE_FILE);
      state->curr_program_mode = PROGRAM_MODE_CONSOLE;
    }

    if (event->key == WM_KEY_R && event->modifiers & WM_MODIFIERS_SHIFT) {
      console_setup(CONSOLE_COMMAND_RENAME_FILE);
      state->curr_program_mode = PROGRAM_MODE_CONSOLE;
    }

    if (event->key == WM_KEY_S && event->modifiers & WM_MODIFIERS_SHIFT) {
      if (state->file_name_size > 0) {
        Temp scratch = scratch_begin(0, 0);
        String8 file_path = get_file_path(scratch.arena);
        save_file_path(file_path);
        scratch_end(scratch);
      } else {
        console_setup(CONSOLE_COMMAND_RENAME_FILE);
        state->curr_program_mode = PROGRAM_MODE_CONSOLE;
      }
    }

    if (event->key == WM_KEY_F && event->modifiers & WM_MODIFIERS_SHIFT) {
      console_setup(CONSOLE_COMMAND_OPEN_FILE);
      String8 string = str8_make(state->file_path_data, state->file_path_size);
      console_input_replace(string);
      console_cursor_move_end();
      find_files();
      state->curr_program_mode = PROGRAM_MODE_CONSOLE;
    }

    ////////////////////
    // NOTE: Cursor Mode

    if (event->key == WM_KEY_I) {
      state->curr_cursor_mode = EDITOR_CURSOR_MODE_INSERT;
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
      state->curr_cursor_mode = EDITOR_CURSOR_MODE_INSERT;
      if (event->modifiers & WM_MODIFIERS_SHIFT) {
        state->cursor_x = (s32)state->curr_line->v.size;
        state->pinned_x = state->cursor_x;
        if (state->cursor_x + 1 > state->range_x1) {
          s32 amt = state->cursor_x - state->range_x1 + 1;
          state->range_x0 += amt;
          state->range_x1 += amt;
        }
      } else {
        if (state->cursor_x < state->curr_line->v.size) {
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
      state->curr_cursor_mode = EDITOR_CURSOR_MODE_INSERT;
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

  ////////////////////////
  // NOTE: Cursor Movement

  if (event->key == WM_KEY_SPACE) {
    Line_Node *n = state->curr_line;
    if (state->cursor_x < n->v.size) {
      state->cursor_x += 1;
      if (state->cursor_x == state->range_x1) {
        state->range_x0 += 1;
        state->range_x1 += 1;
      }
    } else {
      Line_Node *next_line = n->next;
      if (next_line != 0) {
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
      Line_Node *prev_line = state->curr_line->prev;
      if (prev_line != 0) {
        state->curr_line = prev_line;
        state->cursor_x = (s32)state->curr_line->v.size;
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

  if (event->key == WM_KEY_RETURN &&
    state->curr_program_mode == PROGRAM_MODE_EDITOR &&
    state->prev_program_mode == PROGRAM_MODE_EDITOR) {
    Line_Node *next_line = state->curr_line->next;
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
    Line_Node *n = state->curr_line;
    if (state->cursor_x < n->v.size) {
      state->cursor_x += 1;
      state->pinned_x = state->cursor_x;
      if (state->cursor_x == state->range_x1) {
        state->range_x0 += 1;
        state->range_x1 += 1;
      }
    }
  }

  if (event->key == WM_KEY_K) {
    Line_Node *n_prev = state->curr_line->prev;
    if (n_prev != 0) {
      state->curr_line = n_prev;
      state->cursor_y -= 1;
      if (state->cursor_y < state->range_y0) {
        state->range_y0 -= 1;
        state->range_y1 -= 1;
      }

      if (state->pinned_x > n_prev->v.size) {
        state->cursor_x = (s32)n_prev->v.size;
      } else {
        state->cursor_x = state->pinned_x;
      }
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
    }
  }
  if (event->key == WM_KEY_J) {
    Line_Node *n_next = state->curr_line->next;
    if (n_next != 0) {
      state->curr_line = n_next;
      state->cursor_y += 1;
      if (state->cursor_y == state->range_y1) {
        state->range_y0 += 1;
        state->range_y1 += 1;
      }

      if (state->pinned_x > n_next->v.size) {
        state->cursor_x = (s32)n_next->v.size;
      } else {
        state->cursor_x = state->pinned_x;
      }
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
    }
  }

  //////////////////////
  // NOTE: Delete Foward

  if (event->key == WM_KEY_X) {
    // TODO: decommit
    Line_Node *n = state->curr_line;
    if (n->v.size > 0) {
      if (state->cursor_x < n->v.size) {
        u64 amt = n->v.size - state->cursor_x + 1;
        u8 *src = n->v.data + state->cursor_x + 1;
        u8 *dst = src - 1;
        memory_copy(dst, src, amt);
      } else {
        if (state->cursor_x > 0) {
          state->cursor_x -= 1;
        }
      }
      n->v.size -= 1;
      state->file_modified = 1;
    }
  }
}

internal void
handle_editor_cursor_insert_mode_press_event(WM_Event *event) {

  ////////////////////
  // NOTE: Cursor Mode

  if (!event->is_repeat && event->key == WM_KEY_ESC) {
    state->curr_cursor_mode = EDITOR_CURSOR_MODE_NORMAL;
    if (state->cursor_x > 0) {
      state->cursor_x -= 1;
    }
  }

  ////////////////////
  // NOTE: Modify File

  if (event->key == WM_KEY_BACKSPACE) {
    Line_Node *n = state->curr_line;
    if (n->v.size > 0) {
      if (state->cursor_x > 0) {
        // TODO: decommit
        u64 amt = n->v.size - state->cursor_x;
        u8 *src = n->v.data + state->cursor_x;
        u8 *dst = src - 1;
        memory_copy(dst, src, amt);
        n->v.size -= 1;
        state->cursor_x -= 1;
        state->pinned_x = state->cursor_x;
        if (state->cursor_x < state->range_x0) {
          state->range_x0 -= 1;
          state->range_x1 -= 1;
        }
        state->file_modified = 1;
      }
    } else {
      if (n != state->lines.first) {
        Line_Node *n_prev = n->prev;
        remove_line(n);
        state->curr_line = n_prev;
        state->cursor_x = (s32)state->curr_line->v.size;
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
      line_insert_char(&state->curr_line->v, ' ');
    }
    state->file_modified = 1;
  }
}

internal void
handle_editor_generic_press_event(WM_Event *event) {
  if (event->key == WM_KEY_INSERT) {
    state->curr_cursor_mode = EDITOR_CURSOR_MODE_INSERT;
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
    state->cursor_x = (s32)state->curr_line->v.size;
    state->pinned_x = state->cursor_x;
    if (state->cursor_x + 1 > state->range_x1) {
      s32 amt = state->cursor_x - state->range_x1 + 1;
      state->range_x0 += amt;
      state->range_x1 += amt;
    }
  }
}

internal void
handle_editor_events(WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      switch (state->curr_cursor_mode) {
        case EDITOR_CURSOR_MODE_NORMAL: handle_editor_cursor_normal_mode_press_event(event); break;
        case EDITOR_CURSOR_MODE_INSERT: handle_editor_cursor_insert_mode_press_event(event); break;
      }
      handle_editor_generic_press_event(event);
    } break;

    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (state->curr_cursor_mode == EDITOR_CURSOR_MODE_INSERT && state->prev_cursor_mode == EDITOR_CURSOR_MODE_INSERT) {
        u8 c = correct_slash_from_char((u8)event->character);
        line_insert_char(&state->curr_line->v, c);
        state->file_modified = 1;
      }
    } break;
  }
}

internal void
handle_console_events(WM_Event *event) {
  b32 is_modified = 0;

  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (!event->is_repeat && event->key == WM_KEY_ESC) {
        state->curr_program_mode = PROGRAM_MODE_EDITOR;
      }

      if (!event->is_repeat && event->key == WM_KEY_RETURN) {
        /////////////////////////
        // NOTE: Console Commands

        switch (state->console.command) {
          case CONSOLE_COMMAND_CREATE_FILE: {
            if (state->console.input_size > 0) {
              Temp scratch = scratch_begin(0, 0);
              String8 file_path = file_path_from_console_input(scratch.arena);
              create_file_path(file_path);
              scratch_end(scratch);
            }
            state->curr_program_mode = PROGRAM_MODE_EDITOR;
          } break;

          case CONSOLE_COMMAND_RENAME_FILE: {
            if (state->console.input_size > 0) {
              Temp scratch = scratch_begin(0, 0);
              String8 file_path = file_path_from_console_input(scratch.arena);
              rename_file_path(file_path);
              scratch_end(scratch);
            }
            state->curr_program_mode = PROGRAM_MODE_EDITOR;
          } break;

          case CONSOLE_COMMAND_OPEN_FILE: {
            File_Find find_file = state->find_files.data[state->selected_find_file_idx];
            String8 input = input_from_console();
            String8 input_find = str8_skip_last_slash(input);
            console_input_chop(input_find.size);
            console_input_attach(find_file.name);
            console_cursor_move_end();
            is_modified = 1;
            if (!find_file.is_directory) {
              if (find_file.is_executable) find_file.name.size -= 1;
              Temp scratch = scratch_begin(0, 0);
              String8 file_path = file_path_from_console_input(scratch.arena);
              open_file_path(file_path);
              scratch_end(scratch);
              state->curr_program_mode = PROGRAM_MODE_EDITOR;
            }
          } break;
        }
      }

      /////////////////////
      // NOTE: Modify Input

      if (event->key == WM_KEY_BACKSPACE) {
        if (state->console.cursor > 0) {
          if (event->modifiers & WM_MODIFIERS_CTRL) {
            u8 *ptr = state->console.input_data + state->console.cursor - 1;
            if (*ptr == '/') ptr -= 1;
            for (; ptr >= state->console.input_data; ptr -= 1) {
              if (*ptr == '/') {
                break;
              }
            }
            u64 chop_size = state->console.input_data + state->console.cursor - (ptr + 1);
            u64 copy_size = state->console.input_size - state->console.cursor;
            u8 *src = state->console.input_data + state->console.cursor;
            u8 *dst = src - chop_size;
            memory_copy(dst, src, copy_size);
            state->console.input_size -= chop_size;
            console_cursor_move_left(chop_size);
          } else {
            u64 amt = state->console.input_size - state->console.cursor;
            u8 *src = state->console.input_data + state->console.cursor;
            u8 *dst = src - 1;
            memory_copy(dst, src, amt);
            state->console.input_size -= 1;
            console_cursor_move_left(1);
          }
          is_modified = 1;
        }
      }

      if (event->key == WM_KEY_DELETE) {
        if (state->console.input_size > 0) {
          if (state->console.cursor < state->console.input_size) {
            u64 amt = state->console.input_size - state->console.cursor + 1;
            u8 *src = state->console.input_data + state->console.cursor + 1;
            u8 *dst = src - 1;
            memory_copy(dst, src, amt);
          } else {
            console_cursor_move_left(1);
          }
          state->console.input_size -= 1;
          is_modified = 1;
        }
      }

      if (event->key == WM_KEY_TAB && !event->is_repeat) {
        if (state->find_files.count > 0) {
          File_Find find_file = state->find_files.data[state->selected_find_file_idx];
          String8 input = input_from_console();
          String8 input_find = str8_skip_last_slash(input);
          console_input_chop(input_find.size);
          console_input_attach(find_file.name);
          console_cursor_move_end();
          is_modified = 1;
        }
      }

      ////////////////////
      // NOTE: Move Cursor

      if (event->key == WM_KEY_HOME)  console_cursor_move_home();
      if (event->key == WM_KEY_END)   console_cursor_move_end();
      if (event->key == WM_KEY_LEFT)  console_cursor_move_left(1);
      if (event->key == WM_KEY_RIGHT) console_cursor_move_right(1);

      /////////////////////////
      // NOTE: Select File Find

      if (event->key == WM_KEY_N && event->modifiers & WM_MODIFIERS_CTRL) {
        if (state->selected_find_file_idx + 1 < state->find_files.count) {
          state->selected_find_file_idx += 1;
          if (state->selected_find_file_idx == state->find_range_y1) {
            state->find_range_y0 += 1;
            state->find_range_y1 += 1;
          }
        }
      }
      if (event->key == WM_KEY_P && event->modifiers & WM_MODIFIERS_CTRL) {
        if (state->selected_find_file_idx > 0) {
          state->selected_find_file_idx -= 1;
          if (state->selected_find_file_idx < state->find_range_y0) {
            state->find_range_y0 -= 1;
            state->find_range_y1 -= 1;
          }
        }
      }
    } break;

    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (state->curr_program_mode == PROGRAM_MODE_CONSOLE && state->prev_program_mode == PROGRAM_MODE_CONSOLE) {
        u8 c = correct_slash_from_char((u8)event->character);
        if (console_input_char(c)) {
          console_cursor_move_right(1);
          is_modified = 1;
        }
      }
    } break;
  }

  if (is_modified) {
    find_files();
  }
}

///////////////////
// NOTE: Draw Modes

internal void
draw_editor(void) {
  Font font = state->font;
  R_Texture framebuffer = state->framebuffer;

  //////////////////////
  // NOTE: File Contents

  {
    s32 x = state->offset_x;
    s32 y = state->offset_y;

    Vector4 fg_color = {0};
    if (state->curr_program_mode == PROGRAM_MODE_EDITOR) {
      fg_color = normal_from_argb(COLOR_WHITE);
    } else {
      fg_color = normal_from_argb(COLOR_GRAY_DARK);
    }

    if (state->curr_program_mode == PROGRAM_MODE_EDITOR) {
      { // NOTE: line highlight
        s32 x0 = x*font.glyph_w;
        s32 y0 = (y + state->cursor_y - state->range_y0)*font.glyph_h;
        s32 x1 = framebuffer.w;
        s32 y1 = y0 + font.glyph_h;
        r_rect(framebuffer, x0, y0, x1, y1, COLOR_GRAY_DARK);
      }
      { // NOTE: cursor
        s32 x0 = (x + state->cursor_x - state->range_x0)*font.glyph_w;
        s32 y0 = (y + state->cursor_y - state->range_y0)*font.glyph_h;
        s32 x1 = x0 + font.glyph_w;
        s32 y1 = y0 + font.glyph_h;
        u32 color = (state->curr_cursor_mode == EDITOR_CURSOR_MODE_NORMAL) ? COLOR_GREEN_DARK : COLOR_GREEN_LIGHT;
        r_rect(framebuffer, x0, y0, x1, y1, color);
      }
    }

    Line_Array lines = line_array_from_list(&state->lines);
    u64 min = state->range_y0;
    u64 max = min + min((state->range_y1 - state->range_y0), lines.count);
    for (u64 i = min; i < max; i += 1) {
      Line *line = lines.data + i;
      String8 data = str8_make(line->data, line->size);
      String8 text = str8_substr(data, state->range_x0, state->range_x1);
      r_text(framebuffer, font, text, x*font.glyph_w, y*font.glyph_h, fg_color);
      y += 1;
    }
  }

  ///////////////
  // NOTE: Header

  {
    s32 x = 0;
    s32 y = 0;

    // NOTE: background
    s32 x0 = x;
    s32 y0 = y;
    s32 x1 = framebuffer.w;
    s32 y1 = font.glyph_h;
    r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);

    // NOTE: file name
    Vector4 color = normal_from_argb(COLOR_GRAY);
    String8 name = {0};
    if (state->file_name_size > 0) {
      name = str8_make(state->file_name_data, state->file_name_size);
    } else {
      name = s("[nameless]");
    }
    r_text(framebuffer, font, name, x, y, color);

    // NOTE: modified symbol
    if (state->file_modified) {
      x += (s32)name.size*font.glyph_w;
      r_char(framebuffer, font, '*', x, y, color);
    }

    // NOTE: file info
    String8 info = str8f(state->frame_arena, "%d:%d", state->cursor_x, state->cursor_y);
    x = framebuffer.w - (s32)info.size*font.glyph_w;
    r_text(framebuffer, font, info, x, y, color);
  }
}

internal void
draw_console(void) {
  if (state->curr_program_mode == PROGRAM_MODE_CONSOLE) {
    s32 x = 0;
    s32 y = state->console.offset_y;

    Font font = state->font;
    R_Texture framebuffer = state->framebuffer;

    { // NOTE: background
      s32 x0 = x*font.glyph_w;
      s32 y0 = y*font.glyph_h;
      s32 x1 = framebuffer.w;
      s32 y1 = y0 + font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);
    }

    { // NOTE: label
      String8 label = label_from_console();
      r_text(framebuffer, font, label, x, y*font.glyph_h, normal_from_argb(COLOR_GRAY));
      x += (s32)label.size;
    }

    { // NOTE: cursor
      s32 x0 = (x + state->console.cursor - state->console.range0)*font.glyph_w;
      s32 y0 = y*font.glyph_h;
      s32 x1 = x0 + font.glyph_w;
      s32 y1 = y0 + font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_GREEN_LIGHT);
    }

    // NOTE: input
    String8 input = input_from_console();
    String8 input_truncated = str8_substr(input, state->console.range0, state->console.range1);
    r_text(framebuffer, font, input_truncated, x*font.glyph_w, y*font.glyph_h, normal_from_argb(COLOR_GRAY_LIGHT));
  }
}

internal void
draw_file_find(void) {
  if (state->curr_program_mode == PROGRAM_MODE_CONSOLE && state->console.command == CONSOLE_COMMAND_OPEN_FILE) {
    Font font = state->font;
    R_Texture framebuffer = state->framebuffer;

    // NOTE: buttons from find files
    File_Find_Array find_files = state->find_files;
    u64 button_count = min((state->find_range_y1 - state->find_range_y0), find_files.count);
    UI_Button *buttons = push_array(state->frame_arena, UI_Button, button_count);
    {
      s32 x0 = state->find_offset_x*font.glyph_w;
      s32 y0 = state->find_offset_y*font.glyph_h;
      s32 x1 = framebuffer.w;
      s32 y1 = y0 + font.glyph_h;
      for (u64 i = 0; i < button_count; i += 1) {
        u64 find_file_idx = state->find_range_y0 + i;
        File_Find *f = find_files.data + find_file_idx;
        UI_Button *b = buttons + i;
        b->label = str8_prefix(f->name, state->find_range_x1);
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
        b->is_active = (find_file_idx == state->selected_find_file_idx);
        y0 += font.glyph_h;
        y1 = y0 + font.glyph_h;
      }
    }

    // NOTE: draw buttons
    String8 input = input_from_console();
    String8 input_find = str8_skip_last_slash(input);

    for (u64 i = 0; i < button_count; i += 1) {
      UI_Button *b = buttons + i;
      s32 x = b->x0;
      s32 y = b->y0;
      r_rect(framebuffer, b->x0, b->y0, b->x1, b->y1, (b->is_active) ? b->bg1_color : b->bg0_color);
      r_text(framebuffer, font, b->label, x, y, normal_from_argb(b->fg0_color));

      // NOTE: char match highlight
      Vector4 color = normal_from_argb(b->fg1_color);
      u8 *a_ptr = input_find.data;
      u8 *a_opl = a_ptr + input_find.size;
      u8 *b_ptr = b->label.data;
      u8 *b_opl = b_ptr + b->label.size;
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
draw_time_info(void) {
  if (state->should_display_time_info) {
    Font font = state->font;
    R_Texture framebuffer = state->framebuffer;

    Time_Info info = state->time_info;
    Vector4 color = normal_from_argb(COLOR_GREEN_LIGHT);

    s32 x = 0;
    s32 y = 0;

    String8 text0 = str8f(state->frame_arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_us_per_frame), us_to_ms(info.last_us_per_frame));
    x = framebuffer.w - (s32)text0.size*font.glyph_w;
    y = framebuffer.h - 2*font.glyph_h;
    r_text(framebuffer, font, text0, x, y, color);

    String8 text1 = str8f(state->frame_arena, "%.2f %5.2f", 1.0f/us_to_sec(info.last_raw_us_per_frame), us_to_ms(info.last_raw_us_per_frame));
    x = framebuffer.w - (s32)text1.size*font.glyph_w;
    y = framebuffer.h - font.glyph_h;
    r_text(framebuffer, font, text1, x, y, color);
  }
}

/////////////////////
// NOTE: Entry Points

internal b32
frame(void) {
  b32 should_quit = 0;

  //////////////////////
  // NOTE: Handle Events

  WM_Event_List events = wm_get_events(state->frame_arena, 0);
  for_each_node(WM_Event, event, events.first) {
    handle_window_events(event, &should_quit);
    handle_general_events(event);
    if (state->curr_program_mode == PROGRAM_MODE_EDITOR) handle_editor_events(event);
    if (state->curr_program_mode == PROGRAM_MODE_CONSOLE) handle_console_events(event);
  }

  ///////////////
  // NOTE: Render

  R_Texture framebuffer = state->framebuffer;
  r_clear(framebuffer, COLOR_BLACK);

  draw_editor();
  draw_console();
  draw_file_find();
  draw_time_info();

  ////////////////
  // NOTE: Present

  r_window_blit(state->window, framebuffer);

  ////////////////////
  // NOTE: Reset State

  arena_clear(state->frame_arena);
  state->prev_program_mode = state->curr_program_mode;
  state->prev_cursor_mode = state->curr_cursor_mode;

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

  { // NOTE: Arenas
    Arena *arena = arena_alloc();
    state = push_array(arena, Program_State, 1);
    state->static_arena = arena;
    state->frame_arena = arena_alloc();
  }

  { // NOTE: Loaded Data
    Temp scratch = scratch_begin(0, 0);
    String8 path = path_absolute_dst_from_relative_dst_src(scratch.arena, s("../data"), get_process_info()->binary_path);
    assert(set_current_path(path));
    state->font = font_load_from_image_file_path(state->static_arena, s("images/pico8_font.bmp"), 4, 6, s(" !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~ "));
    scratch_end(scratch);
  }

  { // NOTE: Misc.
    u32 render_w = 128;
    u32 render_h = 128;

    u32 window_scale = 5;

    u32 window_w = render_w*window_scale;
    u32 window_h = render_h*window_scale;

    String8 window_name = s("katharsis");

    state->window = wm_window_open(window_name, window_w, window_h);
    state->framebuffer = r_texture_alloc(state->static_arena, render_w, render_h);

    state->char_per_w = state->framebuffer.w/state->font.glyph_w;
    state->char_per_h = state->framebuffer.h/state->font.glyph_h;

    state->should_display_time_info = 1;

    state->curr_program_mode = PROGRAM_MODE_EDITOR;
    state->prev_program_mode = state->curr_program_mode;
  }

  { // NOTE: File Find
    state->find_arena = arena_alloc();
    state->find_offset_x = 0;
    state->find_offset_y = 2;
    state->find_range_x0 = 0;
    state->find_range_y0 = 0;
    state->find_range_x1 = state->char_per_w - state->find_offset_x;
    state->find_range_y1 = state->char_per_h - state->find_offset_y;
  }

  { // NOTE: File State
    Temp scratch = scratch_begin(0, 0);
    String8_List list = str8_split_path(scratch.arena, get_process_info()->initial_path);
    String_Join join = {.sep = s("/"), .post = s("/")};
    String8 path = str8_list_join(scratch.arena, &list, &join);
    state->file_path_size = capped_write(state->file_path_data, array_count(state->file_path_data), 0, path.data, path.size);
    scratch_end(scratch);

    state->line_arena = arena_alloc();
    memory_zero_struct(&state->lines);
    state->first_free_line = 0;
    state->curr_line = add_line(state->curr_line);
    state->prev_cursor_mode = EDITOR_CURSOR_MODE_NORMAL;
    state->curr_cursor_mode = state->prev_cursor_mode;
    state->cursor_x = 0;
    state->cursor_y = 0;
    state->pinned_x = 0;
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
