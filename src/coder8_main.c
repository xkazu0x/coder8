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
    [x] open multiple files.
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
// NOTE: File Edit Types

typedef enum Cursor_Mode {
  CURSOR_MODE_NORMAL,
  CURSOR_MODE_INSERT,
} Cursor_Mode;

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

typedef struct File_Edit File_Edit;
struct File_Edit {
  File_Edit *next;
  File_Edit *prev;

  Arena *arena;

  u64 path_size;
  u8 path_data[256];

  u64 name_size;
  u8 name_data[256];

  b32 is_modified;
  Line_List lines;
  Line_Node *first_free_line;
  Line_Node *curr_line;

  s32 offset_x;
  s32 offset_y;

  s32 range_x0;
  s32 range_y0;
  s32 range_x1;
  s32 range_y1;

  s32 pinned_x;
  s32 cursor_x;
  s32 cursor_y;

  Cursor_Mode curr_cursor_mode;
  Cursor_Mode prev_cursor_mode;
};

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
  u8 label_data[32];

  u64 input_size;
  u8 input_data[256];

  s32 offset_x;
  s32 offset_y;
  s32 range0;
  s32 range1;
  s32 cursor;

  b32 input_is_modified;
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

//////////////////////
// NOTE: Program Types

typedef enum Program_Mode {
  PROGRAM_MODE_EDITOR,
  PROGRAM_MODE_CONSOLE,
} Program_Mode;

typedef struct Time_Info Time_Info;
struct Time_Info {
  u64 last_raw_us_per_frame;
  u64 last_us_per_frame;
};

typedef struct Program_State Program_State;
struct Program_State {
  ///////////////
  // NOTE: Arenas

  Arena *static_arena;
  Arena *frame_arena;

  /////////////////////
  // NOTE: Loaded Data

  Font font;

  ///////////////////
  // NOTE: Main State

  WM_Window window;
  R_Texture framebuffer;

  s32 char_per_w;
  s32 char_per_h;

  Time_Info time_info;
  b32 should_display_time_info;

  Program_Mode prev_program_mode;
  Program_Mode curr_program_mode;

  //////////////////
  // NOTE: File Edit

  Arena *file_arena;
  File_Edit *first_file;
  File_Edit *last_file;
  File_Edit *first_free_file;
  File_Edit *curr_file;

  ////////////////
  // NOTE: Console

  Console console;

  //////////////////
  // NOTE: File Find

  Arena *find_arena;
  File_Find_Array find_files;
  u64 total_find_file_count;

  u64 find_curr_idx;
  s32 find_offset_x;
  s32 find_offset_y;
  s32 find_range_x0;
  s32 find_range_y0;
  s32 find_range_x1;
  s32 find_range_y1;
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

////////////////////////////
// NOTE: File Edit Functions

internal File_Edit *
file_edit_alloc(void) {
  File_Edit *file = state->first_free_file;
  if (file != 0) {
    sll_stack_pop(state->first_free_file);
  } else {
    file = push_array_no_zero(state->file_arena, File_Edit, 1);
  }
  memory_zero_struct(file);
  dll_push_back(state->first_file, state->last_file, file);
  file->arena = arena_alloc();
  file->offset_y = 0;
  file->offset_y = 1;
  file->range_x1 = state->char_per_w - file->offset_x;
  file->range_y1 = state->char_per_h - file->offset_y;
  return(file);
}

internal void
file_edit_release(File_Edit *file) {
  for_each_node(Line_Node, n, file->lines.first) {
    memory_release(n->v.data, n->v.res_size);
  }
  arena_release(file->arena);
  dll_remove(state->first_file, state->last_file, file);
  sll_stack_push(state->first_free_file, file);
}

internal Line_Node *
file_edit_line_alloc(File_Edit *file) {
  Line_Node *n = file->first_free_line;
  if (n != 0) {
    sll_stack_pop(file->first_free_line);
  } else {
    n = push_array(file->arena, Line_Node, 1);
    n->v.res_size = GB(1);
    n->v.cmt_size = get_system_info()->page_size;
    n->v.data = memory_reserve(n->v.res_size);
  }
  u8 *cmt_ptr = n->v.data + n->v.cmt;
  memory_commit(cmt_ptr, n->v.cmt_size);
  n->v.cmt = n->v.cmt_size;
  return(n);
}

internal Line_Node *
file_edit_line_add(File_Edit *file) {
  Line_Node *n = file_edit_line_alloc(file);
  dll_push_back(file->lines.first, file->lines.last, n);
  file->lines.count += 1;
  return(n);
}

internal Line_Node *
file_edit_line_insert(File_Edit *file, Line_Node *p) {
  Line_Node *n = file_edit_line_alloc(file);
  dll_insert(file->lines.first, file->lines.last, p, n);
  file->lines.count += 1;
  file->is_modified = 1;
  return(n);
}

internal void
file_edit_line_remove(File_Edit *file, Line_Node *n) {
  memory_decommit(n->v.data, n->v.cmt);
  n->v.cmt = 0;
  n->v.size = 0;
  dll_remove(file->lines.first, file->lines.last, n);
  sll_stack_push(file->first_free_line, n);
  file->lines.count -= 1;
}

internal Line_Array
line_array_from_list(Arena *arena, Line_List *list) {
  Line_Array result = {0};
  result.count = list->count;
  result.data = push_array(arena, Line, result.count);
  u64 i = 0;
  for (Line_Node *n = list->first; n != 0; n = n->next, i += 1) {
    result.data[i] = n->v;
  }
  return(result);
}

internal void
line_fill(Line_Node *n, String8 string) {
  Line *line = &n->v;
  u64 copy_size = string.size;
  if (copy_size > line->cmt) {
    u64 cmt_aligned = copy_size + line->cmt_size - 1;
    cmt_aligned -= cmt_aligned%line->cmt_size;
    u64 cmt_clamped = clamp_top(cmt_aligned, line->res_size);
    u64 cmt_size = cmt_clamped + line->cmt;
    u8 *cmt_ptr = (u8 *)line->data + line->cmt;
    memory_commit(cmt_ptr, cmt_size);
  }
  u8 *src = string.data;
  u8 *dst = line->data;
  memory_copy(dst, src, copy_size);
  line->size = copy_size;
}

internal void
file_edit_line_insert_char(File_Edit *file, u8 c) {
  Line_Node *n = file->curr_line;
  assert_always(n->v.cmt < n->v.res_size);
  if (n->v.size + 1 > n->v.cmt) {
    u8 *cmt_ptr = n->v.data + n->v.cmt;
    memory_commit(cmt_ptr, n->v.cmt_size);
    n->v.cmt += n->v.cmt_size;
  }
  u64 amt = n->v.size - file->cursor_x;
  u8 *src = n->v.data + file->cursor_x;
  u8 *dst = src + 1;
  memory_copy(dst, src, amt);
  n->v.data[file->cursor_x] = c;
  n->v.size += 1;
  file->is_modified = 1;
}

internal b32
file_edit_line_delete_char(File_Edit *file) {
  Line_Node *n = file->curr_line;
  b32 result = (file->cursor_x < n->v.size);
  if (result) {
    u64 copy_size = n->v.size - file->cursor_x + 1;
    if (copy_size > 0) {
      u8 *dst = n->v.data + file->cursor_x;
      u8 *src = dst + 1;
      memory_copy(dst, src, copy_size);
    }
    n->v.size -= 1;
    file->is_modified = 1;
  }
  return(result);
}

internal b32
file_edit_line_cursor_move_left(File_Edit *file) {
  b32 result = (file->cursor_x > 0);
  if (result) {
    file->cursor_x -= 1;
    file->pinned_x = file->cursor_x;
    if (file->cursor_x < file->range_x0) {
      file->range_x0 -= 1;
      file->range_x1 -= 1;
    }
  }
  return(result);
}

internal b32 
file_edit_line_cursor_move_right(File_Edit *file) {
  b32 result = (file->cursor_x < file->curr_line->v.size);
  if (result) {
    file->cursor_x += 1;
    file->pinned_x = file->cursor_x;
    if (file->cursor_x == file->range_x1) {
      file->range_x0 += 1;
      file->range_x1 += 1;
    }
  }
  return(result);
}

internal b32
file_edit_line_cursor_move_up(File_Edit *file) {
  Line_Node *prev = file->curr_line->prev;
  b32 result = (prev != 0);
  if (result) {
    file->curr_line = prev;
    file->cursor_y -= 1;
    if (file->cursor_y < file->range_y0) {
      file->range_y0 -= 1;
      file->range_y1 -= 1;
    }
  }
  return(result);
}

internal b32
file_edit_line_cursor_move_down(File_Edit *file) {
  Line_Node *next = file->curr_line->next;
  b32 result = (next != 0);
  if (result) {
    file->curr_line = next;
    file->cursor_y += 1;
    if (file->cursor_y == file->range_y1) {
      file->range_y0 += 1;
      file->range_y1 += 1;
    }
  }
  return(result);
}

internal void
file_edit_line_cursor_jump(File_Edit *file, u64 pos) {
  pos = clamp_top(pos, file->curr_line->v.size);
  file->cursor_x = (s32)pos;
  if (file->cursor_x < file->range_x0) {
    s32 sz = file->range_x0 - file->cursor_x;
    file->range_x0 -= sz;
    file->range_x1 -= sz;
  }
  else if (file->cursor_x + 1 > file->range_x1) {
    s32 sz = file->cursor_x - file->range_x1 + 1;
    file->range_x0 += sz;
    file->range_x1 += sz;
  }
}

internal void
file_edit_line_cursor_jump_pinned(File_Edit *file) {
  u64 pos = (file->pinned_x > file->curr_line->v.size) ? file->curr_line->v.size : file->pinned_x;
  file_edit_line_cursor_jump(file, pos);
}

internal void
file_edit_line_cursor_jump_and_pin(File_Edit *file, u64 pos) {
  file_edit_line_cursor_jump(file, pos);
  file->pinned_x = file->cursor_x;
}

internal void
file_edit_rename(File_Edit *file, String8 file_path) {
  String8 path = str8_chop_past_last_slash(file_path);
  String8 name = str8_skip_last_slash(file_path);
  file->path_size = capped_write(file->path_data, array_count(file->path_data), 0, path.data, path.size);
  file->name_size = capped_write(file->name_data, array_count(file->name_data), 0, name.data, name.size);
}

internal String8
path_from_file_edit(File_Edit *file) {
  String8 result = str8_make(file->path_data, file->path_size);
  return(result);
}

internal String8
name_from_file_edit(File_Edit *file) {
  String8 result = str8_make(file->name_data, file->name_size);
  return(result);
}

internal String8
full_path_from_file_edit(Arena *arena, File_Edit *file) {
  Temp scratch = scratch_begin(&arena, 1);
  String8 path = path_from_file_edit(file);
  String8 name = name_from_file_edit(file);
  String8_List path_list = str8_split_path(scratch.arena, path);
  String8_List name_list = str8_split_path(scratch.arena, name);
  str8_list_concat_in_place(&path_list, &name_list);
  String_Join join = {.sep = s("/")};
  String8 result = str8_list_join(arena, &path_list, &join);
  scratch_end(scratch);
  return(result);
}

internal File_Edit *
create_file_edit(String8 file_path) {
  File_Edit *file = file_edit_alloc();
  file_edit_rename(file, file_path);
  file->curr_line = file_edit_line_add(file);
  return(file);
}

internal void
rename_file_edit(File_Edit *file, String8 file_path) {
  Temp scratch = scratch_begin(0, 0);
  String8 old_file_path = full_path_from_file_edit(scratch.arena, file);
  file_path_move(file_path, old_file_path);
  file_edit_rename(file, file_path);
  scratch_end(scratch);
}

internal b32
save_file_edit(File_Edit *file) {
  b32 result = 0;

  Temp scratch = scratch_begin(0, 0);
  String8 path = full_path_from_file_edit(scratch.arena, file);

  String8_List list = {0};
  for_each_node(Line_Node, n, file->lines.first) {
    String8 data = str8_make(n->v.data, n->v.size);
    str8_list_push(scratch.arena, &list, data);
    str8_list_push(scratch.arena, &list, s("\r\n"));
  }

  File f = file_open(path, FILE_FLAG_WRITE);
  if (!file_match(f, file_zero())) {
    u64 file_off = 0;
    for_each_node(String8_Node, n, list.first) {
      u64 write_size = n->string.size;
      u8 *write_data = n->string.data;
      u64 file_write_size = file_write(f, file_off, file_off+write_size, write_data);
      file_off += file_write_size;
    }
    file_close(f);
    file->is_modified = 0;
    result = 1;
  }

  scratch_end(scratch);
  return(result);
}

internal File_Edit *
open_file_edit(String8 file_path) {
  Temp scratch = scratch_begin(0, 0);

  File_Edit *file = file_edit_alloc();
  file_edit_rename(file, file_path);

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
      Line_Node *line = file_edit_line_add(file);
      if (last != 0) {
        String8 s = str8_range(first, last);
        line_fill(line, s);
      }
    }
  }

  file->curr_line = file->lines.first;
  scratch_end(scratch);
  return(file);
}

//////////////////////////
// NOTE: Console Functions

internal void
console_setup(Console *console, Console_Command command) {
  console->command = command;

  String8 label = {0};
  switch (command) {
    case CONSOLE_COMMAND_CREATE_FILE: {label = s("create file:");} break;
    case CONSOLE_COMMAND_RENAME_FILE: {label = s("rename file:");} break;
    case CONSOLE_COMMAND_OPEN_FILE:   {label = s("open file:");} break;
  }

  console->label_size = capped_write(console->label_data, array_count(console->label_data), 0, label.data, label.size);
  console->input_size = 0;

  console->offset_x = (s32)console->label_size;
  console->offset_y = 1;
  console->range0 = 0;
  console->range1 = state->char_per_w - console->offset_x;
  console->cursor = 0;
}

internal b32
console_input_insert_char(Console *console, u8 c) {
  b32 result = (console->input_size < array_count(console->input_data));
  if (result) {
    u64 amt = console->input_size - console->cursor;
    u8 *src = console->input_data + console->cursor;
    u8 *dst = src + 1;
    memory_copy(dst, src, amt);
    console->input_data[console->cursor] = c;
    console->input_size += 1;
    console->input_is_modified = 1;
  }
  return(result);
}

internal b32
console_input_delete_char(Console *console) {
  b32 result = (console->cursor < console->input_size);
  if (result) {
    u64 copy_size = console->input_size - console->cursor + 1;
    if (copy_size > 0) {
      u8 *dst = console->input_data + console->cursor;
      u8 *src = dst + 1;
      memory_copy(dst, src, copy_size);
    }
    console->input_size -= 1;
    console->input_is_modified = 1;
  }
  return(result);
}

internal void
console_input_chop(Console *console, u64 chop_size) {
  chop_size = clamp_top(chop_size, console->input_size);
  u64 copy_size = console->input_size - console->cursor;
  if (copy_size > 0) {
    u8 *src = console->input_data + console->cursor;
    u8 *dst = src - chop_size;
    memory_copy(dst, src, copy_size);
  }
  console->input_size -= chop_size;
  console->input_is_modified = 1;
}

internal void
console_input_insert(Console *console, String8 string) {
  u64 free_space = array_count(console->input_data) - console->input_size;
  u64 fill_size = clamp_top(string.size, free_space);
  if (fill_size > 0) {
    u64 copy_size = console->input_size - console->cursor;
    if (copy_size > 0) {
      u8 *src = console->input_data + console->cursor;
      u8 *dst = src + fill_size;
      memory_copy(dst, src, copy_size);
    }
    u8 *src = string.data;
    u8 *dst = console->input_data + console->cursor;
    memory_copy(dst, src, fill_size);
    console->input_size += fill_size;
    console->input_is_modified = 1;
  }
}

internal void
console_input_replace(Console *console, String8 string) {
  console->input_size = capped_write(console->input_data, array_count(console->input_data), console->input_size, string.data, string.size);
  console->input_is_modified = 1;
}

internal b32
console_input_cursor_move_left(Console *console) {
  b32 result = (console->cursor > 0);
  if (result) {
    console->cursor -= 1;
    if (console->cursor < console->range0) {
      console->range0 -= 1;
      console->range1 -= 1;
    }
  }
  return(result);
}

internal b32
console_input_cursor_move_right(Console *console) {
  b32 result = (console->cursor < console->input_size);
  if (result) {
    console->cursor += 1;
    if (console->cursor == console->range1) {
      console->range0 += 1;
      console->range1 += 1;
    }
  }
  return(result);
}

internal void
console_input_cursor_jump(Console *console, u64 pos) {
  pos = clamp_top(pos, console->input_size);
  console->cursor = (s32)pos;
  if (console->cursor < console->range0) {
    s32 sz = console->range0 - console->cursor;
    console->range0 -= sz;
    console->range1 -= sz;
  }
  else if (console->cursor + 1 > console->range1) {
    s32 sz = console->cursor - console->range1 + 1;
    console->range0 += sz;
    console->range1 += sz;
  }
}

internal String8
label_from_console(Console *console) {
  String8 result = str8_make(console->label_data, console->label_size);
  return(result);
}

internal String8
input_from_console(Console *console) {
  String8 result = str8_make(console->input_data, console->input_size);
  return(result);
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

internal b32
string_search_match(String8 string, String8 search, u64 *out_quality) {
  b32 is_match = 1;
  u8 *a_ptr = search.data;
  u8 *a_opl = a_ptr + search.size;
  u8 *b_ptr = string.data;
  u8 *b_opl = b_ptr + string.size;
  for (; a_ptr < a_opl; a_ptr += 1) {
    if (b_ptr < b_opl) {
      for (;;) {
        if (*a_ptr == *b_ptr++) {
          *out_quality = b_ptr - string.data;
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
  return(is_match);
}

internal void
find_files(void) {
  Temp scratch = scratch_begin(0, 0);

  arena_clear(state->find_arena);
  memory_zero_struct(&state->find_files);
  state->total_find_file_count = 0;

  state->find_curr_idx = 0;
  state->find_offset_x = 0;
  state->find_offset_y = 2;
  state->find_range_x0 = 0;
  state->find_range_y0 = 0;
  state->find_range_x1 = state->char_per_w - state->find_offset_x;
  state->find_range_y1 = state->char_per_h - state->find_offset_y;

  String8 input = input_from_console(&state->console);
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
    if (f.name.data[0] == '.') f.is_hidden = 1;

    File_Find_List *list = 0;
    if (f.is_directory) {
      f.name = str8_cat(scratch.arena, f.name, s("/"));
      list = &directories;
    } else {
      if (str8_ends_with(f.name, s("exe")) || str8_ends_with(f.name, s("bat"))) {
        f.name = str8_cat(scratch.arena, f.name, s("*"));
        f.is_executable = 1;
      }
      list = &files;
    }

    if (string_search_match(f.name, input_find, &f.quality)) {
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
    for (File_Find_Node *n = directories.first; n != 0; n = n->next, i += 1) {
      state->find_files.data[i] = n->v;
      state->find_files.data[i].name = str8_copy(state->find_arena, n->v.name);
    }
    for (File_Find_Node *n = files.first; n != 0; n = n->next, i += 1) {
      state->find_files.data[i] = n->v;
      state->find_files.data[i].name = str8_copy(state->find_arena, n->v.name);
    }
  }

  scratch_end(scratch);
}

internal String8
absolute_file_path_from_relative_console_input(Arena *arena) {
  Temp scratch = scratch_begin(&arena, 1);
  String8 path_rel = input_from_console(&state->console);
  String8 path_abs = str8_make(state->curr_file->path_data, state->curr_file->path_size);
  String8 path = path_absolute_dst_from_relative_dst_src(scratch.arena, path_rel, path_abs);
  String8_List list = str8_split_path(scratch.arena, path);
  String_Join join = {.sep = s("/")};
  String8 result = str8_list_join(arena, &list, &join);
  scratch_end(scratch);
  return(result);
}

////////////////////////////////
// NOTE: Handle Events Functions

internal void
handle_window_event(WM_Event *event, b32 *should_quit) {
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
handle_generic_event(WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (!event->is_repeat && event->key == WM_KEY_F5) {
        state->should_display_time_info = !state->should_display_time_info;
      }
    } break;
  }
}

internal void
file_edit_handle_generic_event(File_Edit *file, WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (event->key == WM_KEY_INSERT) {
        file->curr_cursor_mode = CURSOR_MODE_INSERT;
      }

      if (event->key == WM_KEY_HOME) {
        file_edit_line_cursor_jump(file, 0);
      }

      if (event->key == WM_KEY_END) {
        file_edit_line_cursor_jump(file, file->curr_line->v.size);
      }

      if (event->key == WM_KEY_LEFT) {
        file_edit_line_cursor_move_left(file);
      }

      if (event->key == WM_KEY_RIGHT) {
        file_edit_line_cursor_move_right(file);
      }

      if (event->key == WM_KEY_UP) {
        if (file_edit_line_cursor_move_up(file)) {
          file_edit_line_cursor_jump_pinned(file);
        }
      }

      if (event->key == WM_KEY_DOWN) {
        if (file_edit_line_cursor_move_down(file)) {
          file_edit_line_cursor_jump_pinned(file);
        }
      }

      if (event->key == WM_KEY_DELETE) {
        if (!file_edit_line_delete_char(file)) {
          file_edit_line_cursor_move_left(file);
          file_edit_line_delete_char(file);
        }
      }
    } break;
  }
}

internal void
file_edit_handle_normal_mode_event(File_Edit *file, WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      /////////////////
      // NOTE: Commands

      if (event->key == WM_KEY_C && event->modifiers & WM_MODIFIERS_SHIFT) {
        console_setup(&state->console, CONSOLE_COMMAND_CREATE_FILE);
        state->curr_program_mode = PROGRAM_MODE_CONSOLE;
      }

      if (event->key == WM_KEY_R && event->modifiers & WM_MODIFIERS_SHIFT) {
        console_setup(&state->console, CONSOLE_COMMAND_RENAME_FILE);
        state->curr_program_mode = PROGRAM_MODE_CONSOLE;
      }

      if (event->key == WM_KEY_S && event->modifiers & WM_MODIFIERS_SHIFT) {
        if (file->name_size == 0) {
          console_setup(&state->console, CONSOLE_COMMAND_RENAME_FILE);
          state->curr_program_mode = PROGRAM_MODE_CONSOLE;
        } else {
          save_file_edit(file);
        }
      }

      if (event->key == WM_KEY_F && event->modifiers & WM_MODIFIERS_SHIFT) {
        Console *console = &state->console;
        console_setup(console, CONSOLE_COMMAND_OPEN_FILE);

        String8 path = path_from_file_edit(file);
        console_input_replace(console, path);
        console_input_cursor_jump(console, console->input_size);
        find_files();

        state->curr_program_mode = PROGRAM_MODE_CONSOLE;
      }

      ////////////////////
      // NOTE: Cursor Mode

      if (event->key == WM_KEY_I) {
        if (event->modifiers & WM_MODIFIERS_SHIFT) {
          file_edit_line_cursor_jump_and_pin(file, 0);
        }
        file->curr_cursor_mode = CURSOR_MODE_INSERT;
      }

      if (event->key == WM_KEY_A) {
        if (event->modifiers & WM_MODIFIERS_SHIFT) {
          file_edit_line_cursor_jump_and_pin(file, file->curr_line->v.size);
        } else {
          file_edit_line_cursor_move_right(file);
        }
        file->curr_cursor_mode = CURSOR_MODE_INSERT;
      }

      if (event->key == WM_KEY_O) {
        if (event->modifiers & WM_MODIFIERS_SHIFT) {
          file->curr_line = file_edit_line_insert(file, file->curr_line->prev);
        } else {
          file_edit_line_insert(file, file->curr_line);
          file_edit_line_cursor_move_down(file);
        }
        file_edit_line_cursor_jump_and_pin(file, 0);
        file->curr_cursor_mode = CURSOR_MODE_INSERT;
      }

      ////////////////////////
      // NOTE: Cursor Movement

      if (event->key == WM_KEY_H) {
        file_edit_line_cursor_move_left(file);
      }

      if (event->key == WM_KEY_L) {
        file_edit_line_cursor_move_right(file);
      }

      if (event->key == WM_KEY_K) {
        if (file_edit_line_cursor_move_up(file)) {
          file_edit_line_cursor_jump_pinned(file);
        }
      }

      if (event->key == WM_KEY_J) {
        if (file_edit_line_cursor_move_down(file)) {
          file_edit_line_cursor_jump_pinned(file);
        }
      }

      if (event->key == WM_KEY_SPACE) {
        if (!file_edit_line_cursor_move_right(file)) {
          if (file_edit_line_cursor_move_down(file)) {
            file_edit_line_cursor_jump_and_pin(file, 0);
          }
        }
      }

      if (event->key == WM_KEY_BACKSPACE) {
        if (!file_edit_line_cursor_move_left(file)) {
          if (file_edit_line_cursor_move_up(file)) {
            file_edit_line_cursor_jump_and_pin(file, file->curr_line->v.size);
          }
        }
      }

      if (event->key == WM_KEY_RETURN) {
        if (file_edit_line_cursor_move_down(file)) {
          file_edit_line_cursor_jump_and_pin(file, 0);
        }
      }

      //////////////////////
      // NOTE: Delete Foward

      if (event->key == WM_KEY_X) {
        if (!file_edit_line_delete_char(file)) {
          file_edit_line_cursor_move_left(file);
          file_edit_line_delete_char(file);
        }
      }
    } break;
  }
}

internal void
file_edit_handle_insert_mode_event(File_Edit *file, WM_Event *event) {
  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      ////////////////////
      // NOTE: Cursor Mode

      if (event->key == WM_KEY_ESC) {
        file_edit_line_cursor_move_left(file);
        file->curr_cursor_mode = CURSOR_MODE_NORMAL;
      }

      ////////////////////
      // NOTE: Modify File

      if (event->key == WM_KEY_TAB) {
        if (file->prev_cursor_mode == CURSOR_MODE_INSERT) {
          u64 space_count = 2 - (file->cursor_x%2);
          for (u64 i = 0; i < space_count; i += 1) {
            file_edit_line_insert_char(file, ' ');
            file_edit_line_cursor_move_right(file);
          }
        }
      }

      if (event->key == WM_KEY_BACKSPACE) {
        if (file_edit_line_cursor_move_left(file)) {
          file_edit_line_delete_char(file);
        } else {
          // TODO: attach curr line contents at the end of prev line.
          if (file->curr_line->v.size == 0) {
            if (file_edit_line_cursor_move_up(file)) {
              file_edit_line_cursor_jump_and_pin(file, file->curr_line->v.size);
              file_edit_line_remove(file, file->curr_line->next);
            }
          }
        }
      }

      if (event->key == WM_KEY_RETURN) {
        file_edit_line_insert(file, file->curr_line);
        file_edit_line_cursor_move_down(file);
        file_edit_line_cursor_jump_and_pin(file, 0);
      }
    } break;

    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (file->prev_cursor_mode == CURSOR_MODE_INSERT) {
        u8 c = correct_slash_from_char((u8)event->character);
        file_edit_line_insert_char(file, c);
        file_edit_line_cursor_move_right(file);
      }
    } break;
  }
}

internal void
handle_file_edit_event(WM_Event *event) {
  File_Edit *file = state->curr_file;
  file_edit_handle_generic_event(file, event);
  switch (file->curr_cursor_mode) {
    case CURSOR_MODE_NORMAL: {
      file_edit_handle_normal_mode_event(file, event);
    } break;
    case CURSOR_MODE_INSERT: {
      file_edit_handle_insert_mode_event(file, event);
    } break;
  }
}

internal void
handle_console_event(WM_Event *event) {
  Console *console = &state->console;

  switch (event->type) {
    case WM_EVENT_TYPE_PRESS: {
      if (event->key == WM_KEY_ESC) {
        state->curr_program_mode = PROGRAM_MODE_EDITOR;
      }

      /////////////////
      // NOTE: Commands

      if (event->key == WM_KEY_RETURN) {
        switch (console->command) {
          case CONSOLE_COMMAND_CREATE_FILE: {
            if (console->input_size > 0) {
              Temp scratch = scratch_begin(0, 0);
              String8 file_path = absolute_file_path_from_relative_console_input(scratch.arena);
              state->curr_file = create_file_edit(file_path);
              scratch_end(scratch);
            }
            state->curr_program_mode = PROGRAM_MODE_EDITOR;
          } break;

          case CONSOLE_COMMAND_RENAME_FILE: {
            if (console->input_size > 0) {
              Temp scratch = scratch_begin(0, 0);
              String8 file_path = absolute_file_path_from_relative_console_input(scratch.arena);
              rename_file_edit(state->curr_file, file_path);
              scratch_end(scratch);
            }
            state->curr_program_mode = PROGRAM_MODE_EDITOR;
          } break;


          case CONSOLE_COMMAND_OPEN_FILE: {
            File_Find find_file = state->find_files.data[state->find_curr_idx];
            if (find_file.is_directory) {
              String8 input = input_from_console(console);
              String8 input_find = str8_skip_last_slash(input);
              console_input_cursor_jump(console, console->input_size);
              console_input_chop(console, input_find.size);
              console_input_cursor_jump(console, console->input_size);
              console_input_insert(console, find_file.name);
              console_input_cursor_jump(console, console->input_size);
            } else {
              if (find_file.is_executable) find_file.name.size -= 1;
              Temp scratch = scratch_begin(0, 0);

              File_Edit *opened_file = 0;
              for (File_Edit *n = state->first_file; n != 0; n = n->next) {
                if (str8_match(find_file.name, name_from_file_edit(n))) {
                  opened_file = n;
                  break;
                }
              }

              if (opened_file) {
                state->curr_file = opened_file;
              } else {
                String8 input = input_from_console(console);
                String8 input_find = str8_skip_last_slash(input);
                console_input_cursor_jump(console, console->input_size);
                console_input_chop(console, input_find.size);
                input = input_from_console(console);
                Path_Style style = path_style_from_str8(input);
                String8_List list = str8_split_path(scratch.arena, input);
                str8_path_list_resolve_dots_in_place(&list, style);
                str8_list_push(scratch.arena, &list, find_file.name);
                String_Join join = {.sep = s("/")};
                String8 file_path = str8_list_join(scratch.arena, &list, &join);
                state->curr_file = open_file_edit(file_path);
              }
              state->curr_program_mode = PROGRAM_MODE_EDITOR;

              scratch_end(scratch);
            }
          } break;
        }
      }

      /////////////////////
      // NOTE: Modify Input

      if (event->key == WM_KEY_BACKSPACE) {
        if (console->cursor > 0) {
          if (event->modifiers & WM_MODIFIERS_CTRL) {
            u8 *ptr = console->input_data + console->cursor - 1;
            if (ptr != 0) {
              if (*ptr == '/') ptr -= 1;
              for (; ptr >= console->input_data; ptr -= 1) {
                if (*ptr == '/') {
                  break;
                }
              }
            }
            u64 chop_size = console->input_data + console->cursor - (ptr + 1);
            console_input_chop(console, chop_size);
            console_input_cursor_jump(console, console->cursor - chop_size);
          } else {
            if (console_input_cursor_move_left(console)) {
              console_input_delete_char(console);
            }
          }
        }
      }

      if (event->key == WM_KEY_DELETE) {
        if (!console_input_delete_char(console)) {
          console_input_cursor_move_left(console);
          console_input_delete_char(console);
        }
      }

      if (!event->is_repeat && event->key == WM_KEY_TAB) {
        if (state->find_files.count > 0) {
          File_Find find_file = state->find_files.data[state->find_curr_idx];
          String8 input = input_from_console(console);
          String8 input_find = str8_skip_last_slash(input);
          console_input_cursor_jump(console, console->input_size);
          console_input_chop(console, input_find.size);
          console_input_cursor_jump(console, console->input_size);
          console_input_insert(console, find_file.name);
          console_input_cursor_jump(console, console->input_size);
        }
      }

      ////////////////////
      // NOTE: Move Cursor

      if (event->key == WM_KEY_LEFT) {
        console_input_cursor_move_left(console);
      }

      if (event->key == WM_KEY_RIGHT) {
        console_input_cursor_move_right(console);
      }

      if (event->key == WM_KEY_HOME) {
        console_input_cursor_jump(console, 0);
      }

      if (event->key == WM_KEY_END) {
        console_input_cursor_jump(console, console->input_size);
      }

      /////////////////////////
      // NOTE: Select File Find

      // TODO: is searching???
      if (event->key == WM_KEY_N && event->modifiers & WM_MODIFIERS_CTRL) {
        if (state->find_curr_idx + 1 < state->find_files.count) {
          state->find_curr_idx += 1;
          if (state->find_curr_idx == state->find_range_y1) {
            state->find_range_y0 += 1;
            state->find_range_y1 += 1;
          }
        }
      }
      if (event->key == WM_KEY_P && event->modifiers & WM_MODIFIERS_CTRL) {
        if (state->find_curr_idx > 0) {
          state->find_curr_idx -= 1;
          if (state->find_curr_idx < state->find_range_y0) {
            state->find_range_y0 -= 1;
            state->find_range_y1 -= 1;
          }
        }
      }
    } break;

    case WM_EVENT_TYPE_TEXT_INPUT: {
      if (state->curr_program_mode == PROGRAM_MODE_CONSOLE && state->prev_program_mode == PROGRAM_MODE_CONSOLE) {
        u8 c = correct_slash_from_char((u8)event->character);
        if (console_input_insert_char(console, c)) {
          console_input_cursor_move_right(console);
        }
      }
    } break;
  }

  if (console->input_is_modified) {
    find_files();
  }
}

internal void
file_edit_end(void) {
  state->curr_file->prev_cursor_mode = state->curr_file->curr_cursor_mode;
}

internal void
console_end(void) {
  state->console.input_is_modified = 0;
}

///////////////////////
// NOTE: Draw Functions

internal void
draw_file_edit(void) {
  R_Texture framebuffer = state->framebuffer;
  Font font = state->font;
  File_Edit *file = state->curr_file;

  ////////////////////
  // NOTE: File Header

  {
    s32 x = 0;
    s32 y = 0;

    { // NOTE: background
      s32 x0 = x;
      s32 y0 = y;
      s32 x1 = framebuffer.w;
      s32 y1 = font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);
    }

    Vector4 color = normal_from_argb(COLOR_GRAY);

    { // NOTE: filename
      String8 file_name = name_from_file_edit(file);
      r_text(framebuffer, font, file_name, x, y, color);

      // NOTE: modified symbol
      if (file->is_modified) {
        x += (s32)file_name.size*font.glyph_w;
        r_char(framebuffer, font, '*', x, y, color);
      }
    }

    // NOTE: file info
    String8 info = str8f(state->frame_arena, "lines:%llu %d:%d", file->lines.count, file->cursor_x, file->cursor_y);
    x = framebuffer.w - (s32)info.size*font.glyph_w;
    r_text(framebuffer, font, info, x, y, color);
  }

  ////////////////////
  // NOTE: File Buffer

  {
    s32 x = file->offset_x*font.glyph_w;
    s32 y = file->offset_y*font.glyph_h;

    if (state->curr_program_mode == PROGRAM_MODE_EDITOR) {
      { // NOTE: current line highlight
        s32 x0 = x;
        s32 y0 = (file->cursor_y - file->range_y0)*font.glyph_h + y;
        s32 x1 = framebuffer.w;
        s32 y1 = y0 + font.glyph_h;
        r_rect(framebuffer, x0, y0, x1, y1, COLOR_GRAY_DARK);
      }
      { // NOTE: cursor
        s32 x0 = (file->cursor_x - file->range_x0)*font.glyph_w + x;
        s32 y0 = (file->cursor_y - file->range_y0)*font.glyph_h + y;
        s32 x1 = x0 + font.glyph_w;
        s32 y1 = y0 + font.glyph_h;
        u32 color = (file->curr_cursor_mode == CURSOR_MODE_NORMAL) ? COLOR_GREEN_DARK : COLOR_GREEN_LIGHT;
        r_rect(framebuffer, x0, y0, x1, y1, color);
      }
    }

    Vector4 color = (state->curr_program_mode == PROGRAM_MODE_EDITOR) ? normal_from_argb(COLOR_WHITE) : normal_from_argb(COLOR_GRAY_DARK);
    Line_Array lines = line_array_from_list(state->frame_arena, &file->lines);
    u64 min = file->range_y0;
    u64 max = min + min((file->range_y1 - file->range_y0), lines.count);
    for (u64 i = min; i < max; i += 1) {
      Line *line = lines.data + i;
      String8 data = str8_make(line->data, line->size);
      String8 text = str8_substr(data, file->range_x0, file->range_x1);
      r_text(framebuffer, font, text, x, y, color);
      y += font.glyph_h;
    }
  }
}

internal void
draw_console(void) {
  if (state->curr_program_mode == PROGRAM_MODE_CONSOLE) {
    R_Texture framebuffer = state->framebuffer;
    Font font = state->font;
    Console *console = &state->console;

    s32 x = 0;
    s32 y = console->offset_y;

    { // NOTE: background
      s32 x0 = x*font.glyph_w;
      s32 y0 = y*font.glyph_h;
      s32 x1 = framebuffer.w;
      s32 y1 = y0 + font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_BLACK);
    }

    { // NOTE: label
      String8 label = label_from_console(console);
      r_text(framebuffer, font, label, x*font.glyph_w, y*font.glyph_h, normal_from_argb(COLOR_GRAY));
      x += (s32)label.size;
    }

    { // NOTE: cursor
      s32 x0 = (x + console->cursor - console->range0)*font.glyph_w;
      s32 y0 = y*font.glyph_h;
      s32 x1 = x0 + font.glyph_w;
      s32 y1 = y0 + font.glyph_h;
      r_rect(framebuffer, x0, y0, x1, y1, COLOR_GREEN_LIGHT);
    }

    // NOTE: input
    String8 input = input_from_console(console);
    input = str8_substr(input, console->range0, console->range1);
    r_text(framebuffer, font, input, x*font.glyph_w, y*font.glyph_h, normal_from_argb(COLOR_GRAY_LIGHT));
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
        b->is_active = (find_file_idx == state->find_curr_idx);
        y0 += font.glyph_h;
        y1 = y0 + font.glyph_h;
      }
    }

    // NOTE: draw buttons
    String8 input = input_from_console(&state->console);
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

  WM_Window window = state->window;
  R_Texture framebuffer = state->framebuffer;

  //////////////////////
  // NOTE: Handle Events

  WM_Event_List events = wm_get_events(state->frame_arena, 0);
  for_each_node(WM_Event, event, events.first) {
    handle_window_event(event, &should_quit);
    handle_generic_event(event);
    switch (state->curr_program_mode) {
      case PROGRAM_MODE_EDITOR: {
        handle_file_edit_event(event);
      } break;
      case PROGRAM_MODE_CONSOLE: {
        handle_console_event(event);
      } break;
    }
  }

  ///////////////
  // NOTE: Render

  r_clear(framebuffer, COLOR_BLACK);

  draw_file_edit();
  draw_console();
  draw_file_find();
  draw_time_info();

  ////////////////
  // NOTE: Present

  r_window_blit(window, framebuffer);

  ////////////////////
  // NOTE: Reset State

  arena_clear(state->frame_arena);
  state->prev_program_mode = state->curr_program_mode;
  file_edit_end();
  console_end();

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

  ///////////////
  // NOTE: Arenas

  {
    Arena *arena = arena_alloc();
    state = push_array(arena, Program_State, 1);
    state->static_arena = arena;
    state->frame_arena = arena_alloc();
  }

  ////////////////////
  // NOTE: Loaded Data

  {
    Temp scratch = scratch_begin(0, 0);
    String8 path = path_absolute_dst_from_relative_dst_src(scratch.arena, s("../data"), get_process_info()->binary_path);
    assert(set_current_path(path));
    state->font = font_load_from_image_file_path(state->static_arena, s("images/pico8_font.bmp"), 4, 6, s(" !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~ "));
    scratch_end(scratch);
  }

  ///////////////////
  // NOTE: Main State

  {
    u32 render_w = 128;
    u32 render_h = 128;

    u32 window_scale = 5;

    u32 window_w = render_w*window_scale;
    u32 window_h = render_h*window_scale;

    state->window = wm_window_open(s("coder8"), window_w, window_h);
    state->framebuffer = r_texture_alloc(state->static_arena, render_w, render_h);

    state->char_per_w = state->framebuffer.w/state->font.glyph_w;
    state->char_per_h = state->framebuffer.h/state->font.glyph_h;

    state->should_display_time_info = 1;

    state->curr_program_mode = PROGRAM_MODE_EDITOR;
    state->prev_program_mode = state->curr_program_mode;
  }

  //////////////////
  // NOTE: File Edit

  {
    Temp scratch = scratch_begin(0, 0);
    String8_List list = str8_split_path(scratch.arena, get_process_info()->initial_path);
    str8_list_push(scratch.arena, &list, s("scratch"));
    String_Join join = {.sep = s("/")};
    String8 file_path = str8_list_join(scratch.arena, &list, &join);
    state->file_arena = arena_alloc();
    state->curr_file = create_file_edit(file_path);
    scratch_end(scratch);
  }

  //////////////////
  // NOTE: File Find

  {
    state->find_arena = arena_alloc();
    state->find_offset_x = 0;
    state->find_offset_y = 2;
    state->find_range_x0 = 0;
    state->find_range_y0 = 0;
    state->find_range_x1 = state->char_per_w - state->find_offset_x;
    state->find_range_y1 = state->char_per_h - state->find_offset_y;
  }

  //////////////////
  // NOTE: Main Loop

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
