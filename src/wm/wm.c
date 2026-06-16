#ifndef WM_C
#define WM_C

#include "wm_core.c"
#if OS_WINDOWS
# include "win32/wm/win32_wm.c"
#else
# error  Window manager layer not implemented for this operating system.
#endif

#endif // WM_C
