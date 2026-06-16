#ifndef BASE_WIN32_H
#define BASE_WIN32_H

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

#endif // BASE_WIN32_H
