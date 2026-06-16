#ifndef BASE_PROCESS_H
#define BASE_PROCESS_H

typedef struct Process_Info Process_Info;
struct Process_Info {
  u32 pid;
  String8 binary_path;
  String8 initial_path;
};

//////////////////////////////
// NOTE: @per_os_impl Aborting

internal void abort_self(s32 exit_code);

//////////////////////////////////
// NOTE: @per_os_impl Process Info

internal Process_Info *get_process_info(void);
internal String8       get_current_path(Arena *arena);
internal b32           set_current_path(String8 path);

#endif // BASE_PROCESS_H
