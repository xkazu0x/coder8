#ifndef WIN32_BASE_C
#define WIN32_BASE_C

/////////////////////
// NOTE: File Helpers

internal File_Iter
w32_handle_from_file_iter(W32_File_Iter *iter) {
  File_Iter result = {0};
  result.data[0] = (u64)iter;
  return(result);
}

internal W32_File_Iter *
w32_file_iter_from_handle(File_Iter handle) {
  W32_File_Iter *result = (W32_File_Iter *)handle.data[0];
  return(result);
}

internal File_Property_Flags
w32_file_property_flags_from_dwFileAttributes(DWORD dwFileAttributes) {
  File_Property_Flags result = 0;
  if (dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) {
    result |= FILE_PROPERTY_FLAG_IS_HIDDEN;
  }
  if (dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
    result |= FILE_PROPERTY_FLAG_IS_DIRECTORY;
  }
  return(result);
}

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
  String8 result = str8_from_16(arena, str16_make(str, len));
  scratch_end(scratch);
  return(result);
}

internal b32
set_current_path(String8 path) {
  b32 result = 1;
  if (path.size < (MAX_PATH - 1)) {
    Temp scratch = scratch_begin(0, 0);
    String16 path16 = str16_from_8(scratch.arena, path);
    result = SetCurrentDirectoryW(path16.data);
    scratch_end(scratch);
  }
  return(result);
}

//////////////////////////
// NOTE: @per_os_impl File

// NOTE: files
internal File
file_open(String8 path, File_Flags flags) {
  File result = {0};
  Temp scratch = scratch_begin(0, 0);
  String16 path16 = str16_from_8(scratch.arena, path);
  DWORD access_flags = 0;
  DWORD share_mode = 0;
  DWORD creation_disposition = OPEN_EXISTING;
  SECURITY_ATTRIBUTES security_attributes = {sizeof(security_attributes), 0, 0};
  if (flags & FILE_FLAG_READ)        {access_flags |= GENERIC_READ;}
  if (flags & FILE_FLAG_WRITE)       {access_flags |= GENERIC_WRITE;}
  if (flags & FILE_FLAG_EXECUTE)     {access_flags |= GENERIC_EXECUTE;}
  if (flags & FILE_FLAG_SHARE_READ)  {share_mode |= FILE_SHARE_READ;}
  if (flags & FILE_FLAG_SHARE_WRITE) {share_mode |= FILE_SHARE_WRITE|FILE_SHARE_DELETE;}
  if (flags & FILE_FLAG_WRITE)       {creation_disposition = CREATE_ALWAYS;}
  if (flags & FILE_FLAG_APPEND)      {creation_disposition = OPEN_ALWAYS; access_flags |= FILE_APPEND_DATA;}
  if (flags & FILE_FLAG_INHERIT)     {security_attributes.bInheritHandle = 1;}
  HANDLE handle = CreateFileW((WCHAR *)path16.data, access_flags, share_mode, &security_attributes, creation_disposition, FILE_ATTRIBUTE_NORMAL, 0);
  if (handle != INVALID_HANDLE_VALUE) {
    result.data[0] = (u64)handle;
  } else {
    DWORD err = GetLastError();
    (void)err;
  }
  scratch_end(scratch);
  return(result);
}

internal u64
file_write(File file, u64 min, u64 max, void *data) {
  if (file_match(file, file_zero())) {return(0);};
  HANDLE handle = (HANDLE)file.data[0];
  u64 src_off = 0;
  u64 dst_off = min;
  u64 total_write_size = max - min;
  for (;;) {
    void *bytes_src = (u8 *)data + src_off;
    u64 bytes_left = total_write_size - src_off;
    DWORD write_size = (DWORD)min(MB(1), bytes_left);
    DWORD bytes_written = 0;
    OVERLAPPED overlapped = {0};
    overlapped.Offset = (dst_off&0x00000000ffffffffull);
    overlapped.OffsetHigh = (dst_off&0xffffffff00000000ull) >> 32;
    BOOL success = WriteFile(handle, bytes_src, write_size, &bytes_written, &overlapped);
    if (success == 0) {
      break;
    }
    src_off += bytes_written;
    dst_off += bytes_written;
    if (bytes_left == 0) {
      break;
    }
  }
  return(src_off);
}

internal void
file_close(File file) {
  if (!file_match(file, file_zero())) {
    HANDLE handle = (HANDLE)file.data[0];
    BOOL result = CloseHandle(handle);
    (void)result;
  }
}

internal u64
file_read(File file, u64 min, u64 max, void *out_data) {
  u64 total_read_size = 0;
  if (!file_match(file, file_zero())) {
    HANDLE handle = (HANDLE)file.data[0];
    u8 *ptr = out_data;
    u64 off = min;
    while (off != max) {
      u64 amt64 = max - off;
      u32 amt32 = (u32)min(MB(32), amt64);
      DWORD read_size = 0;
      OVERLAPPED overlapped = {.Offset = (u32)off, .OffsetHigh = (u32)(off >> 32)};
      if (!ReadFile(handle, ptr, amt32, &read_size, &overlapped)) {
        break;
      }
      ptr += read_size;
      off += read_size;
    }
    total_read_size = off - min;
  }
  return(total_read_size);
}

internal File_Properties
file_properties(File file) {
  File_Properties result = {0};
  if (!file_match(file, file_zero())) {
    HANDLE handle = (HANDLE)file.data[0];
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileInformationByHandle(handle, &info)) {
      result.size = compose_64bit(info.nFileSizeHigh, info.nFileSizeLow);
      result.flags = w32_file_property_flags_from_dwFileAttributes(info.dwFileAttributes);
    }
  }
  return(result);
}

internal b32
file_path_move(String8 dst, String8 src) {
  Temp scratch = scratch_begin(0, 0);
  String16 dst16 = str16_from_8(scratch.arena, dst);
  String16 src16 = str16_from_8(scratch.arena, src);
  b32 result = MoveFileW((WCHAR *)src16.data, (WCHAR *)dst16.data);
  scratch_end(scratch);
  return(result);
}

// NOTE: directory iteration
internal File_Iter
file_iter_begin(Arena *arena, String8 path) {
  Temp scratch = scratch_begin(&arena, 1);
  String8 path_with_wildcard = str8_cat(scratch.arena, path, str8_lit("\\*"));
  String16 path16 = str16_from_8(scratch.arena, path_with_wildcard);
  W32_File_Iter *iter = push_array(arena, W32_File_Iter, 1);
  if (path.size == 0) {
    iter->is_volume_iter = 1;
    WCHAR data[512];
    DWORD size = GetLogicalDriveStringsW(sizeof(data), data);
    String8_List drive_strings = {0};
    for (u64 off = 0; off < (u64)size;) {
      String16 next_drive_string_16 = str16_cstr((u16 *)data+off);
      off += next_drive_string_16.size + 1;
      String8 next_drive_string = str8_from_16(arena, next_drive_string_16);
      next_drive_string = str8_chop_last_slash(next_drive_string);
      str8_list_push(scratch.arena, &drive_strings, next_drive_string);
    }
    iter->drive_strings = str8_array_from_list(arena, &drive_strings);
    iter->drive_strings_iter_idx = 0;
  } else {
    iter->handle = FindFirstFileExW((WCHAR *)path16.data, FindExInfoBasic, &iter->find_data, FindExSearchNameMatch, 0, FIND_FIRST_EX_LARGE_FETCH);
  }
  scratch_end(scratch);
  File_Iter result = w32_handle_from_file_iter(iter);
  return(result);
}

internal b32
file_iter_next(Arena *arena, File_Iter handle, File_Info *info_out) {
  b32 result = 0;
  W32_File_Iter *iter = w32_file_iter_from_handle(handle);
  switch (iter->is_volume_iter) {
    default:
    case 0: {
      if (!iter->should_stop && iter->handle != INVALID_HANDLE_VALUE) {
        do {
          b32 is_usable = 1;

          WCHAR *file_name = iter->find_data.cFileName;
          if (file_name[0] == '.') {
            if (file_name[1] == 0) {
              is_usable = 0;
            }
            else if (file_name[1] == '.' && file_name[2] == 0) {
              is_usable = 0;
            }
          }

          if (is_usable) {
            u32 size_lo = iter->find_data.nFileSizeLow;
            u32 size_hi = iter->find_data.nFileSizeHigh;
            DWORD attributes = iter->find_data.dwFileAttributes;
            info_out->name = str8_from_16(arena, str16_cstr((u16 *)file_name));
            info_out->props.size = compose_64bit(size_hi, size_lo);
            info_out->props.flags = w32_file_property_flags_from_dwFileAttributes(attributes);
            result = 1;
            if (!FindNextFileW(iter->handle, &iter->find_data)) {
              iter->should_stop = 1;
            }
            break;
          }
        } while(FindNextFileW(iter->handle, &iter->find_data));
      }
    } break;
    case 1: {
      result = iter->drive_strings_iter_idx < iter->drive_strings.count;
      if (result != 0) {
        memory_zero_struct(info_out);
        info_out->name = iter->drive_strings.data[iter->drive_strings_iter_idx];
        info_out->props.flags |= FILE_PROPERTY_FLAG_IS_DIRECTORY;
        iter->drive_strings_iter_idx += 1;
      }
    } break;
  }
  if (!result) {
    iter->should_stop = 1;
  }
  return(result);
}

internal void
file_iter_end(File_Iter handle) {
  W32_File_Iter *iter = w32_file_iter_from_handle(handle);
  HANDLE handle_zero;
  memory_zero_struct(&handle_zero);
  if (!memory_match_struct(&handle_zero, &iter->handle)) {
    FindClose(iter->handle);
  }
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
    argv[i] = (char *)str8_from_16(arg_arena, str16_cstr((u16 *)wargv[i])).data;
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
        info->machine_name = str8_from_16(arena, str16_make(str, len));
      }
    }
    {
      Process_Info *info = &w32_state.process_info;
      {
        Temp scratch = scratch_begin(0, 0);
        DWORD len = KB(32);
        u16 *str = push_array_no_zero(scratch.arena, u16, len);
        len = GetModuleFileNameW(0, (WCHAR *)str, len);
        String8 name = str8_from_16(scratch.arena, str16_make(str, len));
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
