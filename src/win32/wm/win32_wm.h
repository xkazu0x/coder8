#ifndef WIN32_WM_H
#define WIN32_WM_H

///////////////////////////
// NOTE: Includes/Libraries

#pragma comment(lib, "gdi32")

////////////////
// NOTE: Windows

typedef struct W32_WM_Window W32_WM_Window;
struct W32_WM_Window {
  W32_WM_Window *next;
  W32_WM_Window *prev;
  HWND hwnd;
  HDC hdc;
  WINDOWPLACEMENT last_window_placement;
};

/////////////////////
// NOTE: Global State

typedef struct W32_WM_State W32_WM_State;
struct W32_WM_State {
  Arena *arena;
  HINSTANCE hInstance;
  WM_System_Info system_info;
  W32_WM_Window *first_window;
  W32_WM_Window *last_window;
  W32_WM_Window *free_window;
  WM_Key key_from_vkey_table[256];
};

////////////////
// NOTE: Globals

global W32_WM_State *w32_wm_state = 0;
global Arena        *w32_wm_event_arena = 0;
global WM_Event_List w32_wm_event_list = {0};

////////////////
// NOTE: Windows

internal WM_Window        w32_wm_handle_from_window(W32_WM_Window *window);
internal W32_WM_Window   *w32_wm_window_from_handle(WM_Window handle);
internal W32_WM_Window   *w32_wm_window_from_hwnd(HWND hwnd);
internal HWND             w32_wm_hwnd_from_window(W32_WM_Window *window);
internal W32_WM_Window   *w32_wm_window_alloc(void);
internal void             w32_wm_window_release(W32_WM_Window *window);
internal LRESULT CALLBACK w32_wm_window_proc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

#endif // WIN32_WM_H
