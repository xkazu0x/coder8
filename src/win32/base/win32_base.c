#ifndef WIN32_BASE_C
#define WIN32_BASE_C

//////////////////////////
// NOTE: @per_os_impl Time

internal u64
get_time_us(void) {
  u64 result = 0;
  LARGE_INTEGER large_integer;
  if (QueryPerformanceCounter(&large_integer)) {
    result = (large_integer.QuadPart*million(1))/w32_state.microsecond_resolution;
  }
  return(result);
}

internal void
sleep_ms(u32 ms) {
  Sleep(ms);
}

/////////////////////////////////
// NOTE: @per_os_impl System Info

internal System_Info *
get_system_info(void) {
  return(&w32_state.system_info);
}

//////////////////////////////
// NOTE: @per_os_impl Aborting

internal void
abort_self(s32 exit_code) {
  ExitProcess(exit_code);
}

//////////////////////////////////
// NOTE: @per_os_impl Process Info

internal Process_Info *
get_process_info(void) {
  return(&w32_state.process_info);
}

internal String8
get_current_path(Arena *arena) {
  Temp scratch = scratch_begin(&arena, 1);
  DWORD len = GetCurrentDirectoryW(0, 0);
  u16 *str = push_array_no_zero(scratch.arena, u16, len + 1);
  len = GetCurrentDirectoryW(len + 1, (WCHAR *)str);
  String8 result = str8_from_16(arena, str16(str, len));
  scratch_end(scratch);
  return(result);
}

internal b32
set_current_path(String8 path) {
  b32 result = 0;
  if (path.len <= MAX_PATH) {
    Temp scratch = scratch_begin(0, 0);
    if (!char_is_slash(path.str[path.len - 1])) {
      u64 len = path.len + 1;
      u8 *str = push_array_no_zero(scratch.arena, u8, len + 1);
      memory_copy(str, path.str, path.len);
      str[len - 1] = '/';
      str[len] = 0;
      path = str8(str, len);
    }
    String16 path16 = str16_from_8(scratch.arena, path);
    result = SetCurrentDirectoryW(path16.str);
    scratch_end(scratch);
  }
  return(result);
}

///////////////////////////////////////
// NOTE: @per_os_impl Memory Allocation

internal void *
memory_reserve(u64 size) {
  void *result = VirtualAlloc(0, size, MEM_RESERVE, PAGE_READWRITE);
  return(result);
}

internal b32
memory_commit(void *ptr, u64 size) {
  b32 result = (VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE) != 0);
  return(result);
}

internal void
memory_decommit(void *ptr, u64 size) {
  VirtualFree(ptr, size, MEM_DECOMMIT);
}

internal void
memory_release(void *ptr, u64 size) {
  // NOTE: size not used - not necessary on Windows
  VirtualFree(ptr, 0, MEM_RELEASE);
}

////////////////////
// NOTE: Entry Point

internal void
w32_entry_point_caller(int argc, WCHAR **wargv) {
  SYSTEM_INFO sysinfo = {0};
  GetSystemInfo(&sysinfo);

  // NOTE: set up non-dynamically-alloc'd state
  {
    w32_state.microsecond_resolution = 1;
    LARGE_INTEGER large_integer;
    if (QueryPerformanceFrequency(&large_integer)) {
      w32_state.microsecond_resolution = large_integer.QuadPart;
    }
  }
  {
    System_Info *info = &w32_state.system_info;
    info->logical_processor_count = sysinfo.dwNumberOfProcessors;
    info->page_size = sysinfo.dwPageSize;
    info->allocation_granularity = sysinfo.dwAllocationGranularity;
  }
  {
    Process_Info *info = &w32_state.process_info;
    info->pid = GetCurrentProcessId();
  }

  // NOTE: extract arguments
  Arena *arg_arena = arena_alloc(.reserve_size = MB(1), .commit_size = KB(32));
  char **argv = push_array(arg_arena, char *, argc);
  for (int i = 0; i < argc; i += 1) {
    argv[i] = (char *)str8_from_16(arg_arena, str16_cstr((u16 *)wargv[i])).str;
  }

  // NOTE: set up thread context
  Thread_Context *tctx = tctx_alloc();
  tctx_select(tctx);

  // NOTE: set up dynamically-alloc'd state
  Arena *arena = arena_alloc();
  {
    w32_state.arena = arena;
    {
      System_Info *info = &w32_state.system_info;
      u16 str[MAX_COMPUTERNAME_LENGTH + 1] = {0};
      DWORD len = MAX_COMPUTERNAME_LENGTH + 1;
      if (GetComputerNameW(str, &len)) {
        info->machine_name = str8_from_16(arena, str16(str, len));
      }
    }
    {
      Process_Info *info = &w32_state.process_info;
      {
        Temp scratch = scratch_begin(0, 0);
        DWORD len = KB(32);
        u16 *str = push_array_no_zero(scratch.arena, u16, len);
        len = GetModuleFileNameW(0, (WCHAR *)str, len);
        String8 name = str8_from_16(scratch.arena, str16(str, len));
        String8 name_chopped = str8_chop_last_slash(name);
        info->binary_path = str8_copy(arena, name_chopped);
        scratch_end(scratch);
      }
      info->initial_path = get_current_path(arena);
    }
  }

  // NOTE: call entry point
  entry_point(argc, argv);
}

#if BUILD_CONSOLE_INTERFACE
int wmain(int argc, WCHAR **wargv) {
  w32_entry_point_caller(argc, wargv);
  return(0);
}
#else
int wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nShowCmd) {
  w32_entry_point_caller(__argc, __wargv);
  return(0);
}
#endif

#endif // WIN32_BASE_C
