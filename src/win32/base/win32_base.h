#ifndef WIN32_BASE_H
#define WIN32_BASE_H

///////////////////////////
// NOTE: Includes/Libraries

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NO_MIN_MAX
#define NO_MIN_MAX
#endif
#include <windows.h>
#pragma comment(lib, "user32")

///////////////////
// NOTE: File Types

typedef struct W32_File_Iter W32_File_Iter;
struct W32_File_Iter {
  HANDLE handle;
  WIN32_FIND_DATAW find_data;
  String8_Array drive_strings;
  u64 drive_strings_iter_idx;
  b32 is_volume_iter;
  b32 should_stop;
};

/////////////////////
// NOTE: Global State

typedef struct W32_State W32_State;
struct W32_State {
  Arena *arena;

  // NOTE: info
  System_Info system_info;
  Process_Info process_info;
  u64 microsecond_resolution;
};

////////////////
// NOTE: Globals

global W32_State w32_state = {0};

#endif // WIN32_BASE_H
