#ifndef WM_H
#define WM_H

#include "wm_core.h"
#if OS_WINDOWS
# include "win32/wm/win32_wm.h"
#else
# error  Window manager layer not implemented for this operating system.
#endif

#endif // WM_H
