#ifndef WIN32_WM_C
#define WIN32_WM_C

//////////////////////
// NOTE: Basic Helpers

internal Range2
w32_wm_range2_from_rect(RECT rect) {
  Range2 result = {0};
  result.x0 = (f32)rect.left;
  result.x1 = (f32)rect.right;
  result.y0 = (f32)rect.top;
  result.y1 = (f32)rect.bottom;
  return(result);
}

////////////////
// NOTE: Windows

internal WM_Window
w32_wm_handle_from_window(W32_WM_Window *window) {
  WM_Window result = {0};
  result.data[0] = (u64)window;
  return(result);
}

internal W32_WM_Window *
w32_wm_window_from_handle(WM_Window handle) {
  W32_WM_Window *result = (W32_WM_Window *)handle.data[0];
  return(result);
}

internal W32_WM_Window *
w32_wm_window_from_hwnd(HWND hwnd) {
  W32_WM_Window *result = 0;
  for (W32_WM_Window *w = w32_wm_state->first_window; w; w = w->next) {
    if (w->hwnd == hwnd) {
      result = w;
      break;
    }
  }
  return(result);
}

internal HWND
w32_wm_hwnd_from_window(W32_WM_Window *window) {
  return(window->hwnd);
}

internal W32_WM_Window *
w32_wm_window_alloc(void) {
  W32_WM_Window *result = w32_wm_state->free_window;
  if (result != 0) {
    sll_stack_pop(w32_wm_state->free_window);
  } else {
    result = push_array_no_zero(w32_wm_state->arena, W32_WM_Window, 1);
  }
  memory_zero_struct(result);
  dll_push_back(w32_wm_state->first_window, w32_wm_state->last_window, result);
  return(result);
}

internal void
w32_wm_window_release(W32_WM_Window *window) {
  ReleaseDC(window->hwnd, window->hdc);
  DestroyWindow(window->hwnd);
  dll_remove(w32_wm_state->first_window, w32_wm_state->last_window, window);
  sll_stack_push(w32_wm_state->free_window, window);
}

internal WM_Event *
w32_wm_push_event(WM_Event_Type type, W32_WM_Window *window) {
  WM_Event *event = wm_event_list_push(w32_wm_event_arena, &w32_wm_event_list, type);
  event->window = w32_wm_handle_from_window(window);
  event->modifiers = wm_get_modifiers();
  return(event);
}

internal LRESULT CALLBACK
w32_wm_window_proc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  LRESULT result = 0;
  if (w32_wm_event_arena) {
    W32_WM_Window *window = w32_wm_window_from_hwnd(hwnd);
    b32 release = 0;
    switch (uMsg) {
      default: {
        result = DefWindowProcW(hwnd, uMsg, wParam, lParam);
      } break;

      case WM_SIZE:
      case WM_PAINT: {
        PAINTSTRUCT ps = {0};
        BeginPaint(hwnd, &ps);
        frame();
        EndPaint(hwnd, &ps);
      } break;

      case WM_CLOSE: {
        w32_wm_push_event(WM_EVENT_TYPE_WINDOW_CLOSE, window);
      } break;

      case WM_LBUTTONUP:
      case WM_MBUTTONUP:
      case WM_RBUTTONUP: {
        release = 1;
      } // NOTE: fallthrough
      case WM_LBUTTONDOWN:
      case WM_MBUTTONDOWN:
      case WM_RBUTTONDOWN: {
        WM_Event *event = w32_wm_push_event(release ? WM_EVENT_TYPE_RELEASE : WM_EVENT_TYPE_PRESS, window);
        switch (uMsg) {
          case WM_LBUTTONUP: case WM_LBUTTONDOWN: {event->key = WM_KEY_LEFT_MOUSE_BUTTON;}   break;
          case WM_MBUTTONUP: case WM_MBUTTONDOWN: {event->key = WM_KEY_MIDDLE_MOUSE_BUTTON;} break;
          case WM_RBUTTONUP: case WM_RBUTTONDOWN: {event->key = WM_KEY_RIGHT_MOUSE_BUTTON;}  break;
        }
        event->pos.x = (f32)(s16)LOWORD(lParam);
        event->pos.y = (f32)(s16)HIWORD(lParam);
        if (release) {
          ReleaseCapture();
        } else {
          SetCapture(hwnd);
        }
      } break;

      case WM_MOUSEMOVE: {
        WM_Event *event = w32_wm_push_event(WM_EVENT_TYPE_MOUSE_MOVE, window);
        event->pos.x = (f32)(s16)LOWORD(lParam);
        event->pos.y = (f32)(s16)HIWORD(lParam);
      } break;

      case WM_MOUSEWHEEL: {
        s16 wheel_delta = HIWORD(wParam);
        WM_Event *event = w32_wm_push_event(WM_EVENT_TYPE_MOUSE_WHEEL, window);
        POINT p;
        p.x = (s32)(s16)LOWORD(lParam);
        p.y = (s32)(s16)HIWORD(lParam);
        ScreenToClient(window->hwnd, &p);
        event->pos.x = (f32)p.x;
        event->pos.y = (f32)p.y;
        event->delta = vector2_make(0.0f, -(f32)wheel_delta);
      } break;

      case WM_MOUSEHWHEEL: {
        s16 wheel_delta = HIWORD(wParam);
        WM_Event *event = w32_wm_push_event(WM_EVENT_TYPE_MOUSE_WHEEL, window);
        POINT p;
        p.x = (s32)(s16)LOWORD(lParam);
        p.y = (s32)(s16)HIWORD(lParam);
        ScreenToClient(window->hwnd, &p);
        event->pos.x = (f32)p.x;
        event->pos.y = (f32)p.y;
        event->delta = vector2_make((f32)wheel_delta, 0.0f);
      } break;

      case WM_SYSKEYUP:
      case WM_SYSKEYDOWN: {
        if (wParam != VK_MENU && (wParam < VK_F1 || VK_F24 < wParam || wParam == VK_F4)) {
          result = DefWindowProcW(hwnd, uMsg, wParam, lParam);
        }
      } // NOTE: fallthrough
      case WM_KEYUP:
      case WM_KEYDOWN: {
        b32 was_down = (lParam&bit31);
        b32 is_down = !(lParam&bit32);

        b32 is_repeat = 0;
        if (!is_down) {
          release = 1;
        } else if(was_down) {
          is_repeat = 1;
        }

        b32 is_right_sided = 0;
        if ((lParam&bit25) &&
            (wParam == VK_SHIFT   || wParam == VK_RSHIFT ||
             wParam == VK_CONTROL || wParam == VK_RCONTROL ||
             wParam == VK_MENU    || wParam == VK_RMENU)) {
          is_right_sided = 1;
        }

        WM_Event *event = w32_wm_push_event(release ? WM_EVENT_TYPE_RELEASE : WM_EVENT_TYPE_PRESS, window);
        event->key = w32_wm_state->key_from_vkey_table[wParam&bitmask8];
        event->is_repeat = is_repeat;
        event->is_right_sided = is_right_sided;
        event->repeat_count = lParam&bitmask16;
        if (event->key == WM_KEY_SHIFT && event->modifiers & WM_MODIFIERS_SHIFT) event->modifiers &= ~WM_MODIFIERS_SHIFT;
        if (event->key == WM_KEY_CTRL  && event->modifiers & WM_MODIFIERS_CTRL)  event->modifiers &= ~WM_MODIFIERS_CTRL;
        if (event->key == WM_KEY_ALT   && event->modifiers & WM_MODIFIERS_ALT)   event->modifiers &= ~WM_MODIFIERS_ALT;
      } break;

      case WM_CHAR: {
        u32 character = (u32)wParam;
        if (character >= 32 && character != 127) {
          WM_Event *event = w32_wm_push_event(WM_EVENT_TYPE_TEXT_INPUT, window);
          event->character = character;
        }
      } break;
    }
  } else {
    result = DefWindowProcW(hwnd, uMsg, wParam, lParam);
  }
  return(result);
}

/////////////////////////////////////////
// NOTE: @per_os_impl Main Initialization

internal void
wm_init(void) {
  // NOTE: set up base state
  Arena *arena = arena_alloc();
  w32_wm_state = push_array(arena, W32_WM_State, 1);
  w32_wm_state->arena = arena;
  w32_wm_state->hInstance = GetModuleHandle(0);

  // NOTE: register graphical_window class
  WNDCLASSEXW wndclass = {sizeof(wndclass)};
  wndclass.lpfnWndProc = w32_wm_window_proc;
  wndclass.hInstance = w32_wm_state->hInstance;
  wndclass.lpszClassName = L"graphical_window";
  wndclass.hCursor = LoadCursor(0, IDC_ARROW);
  wndclass.hIcon = LoadIcon(0, IDI_APPLICATION); // LoadIconW(w32_wm_state->hInstance, MAKEINTRESOURCE(1))
  wndclass.hbrBackground = CreateSolidBrush(RGB(0, 0, 0));
  wndclass.style = CS_VREDRAW | CS_HREDRAW;
  ATOM wndatom = RegisterClassExW(&wndclass);
  (void)wndatom;

  // NOTE: grab graphics system info
  DEVMODEW devmodew = {0};
  if (EnumDisplaySettingsW(0, ENUM_CURRENT_SETTINGS, &devmodew)) {
    w32_wm_state->system_info.default_refresh_rate = (f32)devmodew.dmDisplayFrequency;
  }

  // NOTE: fill VKEY -> WM_Key table
  w32_wm_state->key_from_vkey_table[(unsigned int)'A'] = WM_KEY_A;
  w32_wm_state->key_from_vkey_table[(unsigned int)'B'] = WM_KEY_B;
  w32_wm_state->key_from_vkey_table[(unsigned int)'C'] = WM_KEY_C;
  w32_wm_state->key_from_vkey_table[(unsigned int)'D'] = WM_KEY_D;
  w32_wm_state->key_from_vkey_table[(unsigned int)'E'] = WM_KEY_E;
  w32_wm_state->key_from_vkey_table[(unsigned int)'F'] = WM_KEY_F;
  w32_wm_state->key_from_vkey_table[(unsigned int)'G'] = WM_KEY_G;
  w32_wm_state->key_from_vkey_table[(unsigned int)'H'] = WM_KEY_H;
  w32_wm_state->key_from_vkey_table[(unsigned int)'I'] = WM_KEY_I;
  w32_wm_state->key_from_vkey_table[(unsigned int)'J'] = WM_KEY_J;
  w32_wm_state->key_from_vkey_table[(unsigned int)'K'] = WM_KEY_K;
  w32_wm_state->key_from_vkey_table[(unsigned int)'L'] = WM_KEY_L;
  w32_wm_state->key_from_vkey_table[(unsigned int)'M'] = WM_KEY_M;
  w32_wm_state->key_from_vkey_table[(unsigned int)'N'] = WM_KEY_N;
  w32_wm_state->key_from_vkey_table[(unsigned int)'O'] = WM_KEY_O;
  w32_wm_state->key_from_vkey_table[(unsigned int)'P'] = WM_KEY_P;
  w32_wm_state->key_from_vkey_table[(unsigned int)'Q'] = WM_KEY_Q;
  w32_wm_state->key_from_vkey_table[(unsigned int)'R'] = WM_KEY_R;
  w32_wm_state->key_from_vkey_table[(unsigned int)'S'] = WM_KEY_S;
  w32_wm_state->key_from_vkey_table[(unsigned int)'T'] = WM_KEY_T;
  w32_wm_state->key_from_vkey_table[(unsigned int)'U'] = WM_KEY_U;
  w32_wm_state->key_from_vkey_table[(unsigned int)'V'] = WM_KEY_V;
  w32_wm_state->key_from_vkey_table[(unsigned int)'W'] = WM_KEY_W;
  w32_wm_state->key_from_vkey_table[(unsigned int)'X'] = WM_KEY_X;
  w32_wm_state->key_from_vkey_table[(unsigned int)'Y'] = WM_KEY_Y;
  w32_wm_state->key_from_vkey_table[(unsigned int)'Z'] = WM_KEY_Z;

  for(u32 i = '0', j = WM_KEY_0; i <= '9'; i += 1, j += 1) {
    w32_wm_state->key_from_vkey_table[i] = (WM_Key)j;
  }
  for(u32 i = VK_NUMPAD0, j = WM_KEY_0; i <= VK_NUMPAD9; i += 1, j += 1) {
    w32_wm_state->key_from_vkey_table[i] = (WM_Key)j;
  }
  for(u32 i = VK_F1, j = WM_KEY_F1; i <= VK_F24; i += 1, j += 1) {
    w32_wm_state->key_from_vkey_table[i] = (WM_Key)j;
  }

  w32_wm_state->key_from_vkey_table[VK_SPACE]     = WM_KEY_SPACE;
  w32_wm_state->key_from_vkey_table[VK_OEM_3]     = WM_KEY_TICK;
  w32_wm_state->key_from_vkey_table[VK_OEM_MINUS] = WM_KEY_MINUS;
  w32_wm_state->key_from_vkey_table[VK_OEM_PLUS]  = WM_KEY_EQUAL;
  w32_wm_state->key_from_vkey_table[VK_OEM_4]     = WM_KEY_LEFTBRACKET;
  w32_wm_state->key_from_vkey_table[VK_OEM_6]     = WM_KEY_RIGHTBRACKET;
  w32_wm_state->key_from_vkey_table[VK_OEM_1]     = WM_KEY_SEMICOLON;
  w32_wm_state->key_from_vkey_table[VK_OEM_7]     = WM_KEY_QUOTE;
  w32_wm_state->key_from_vkey_table[VK_OEM_COMMA] = WM_KEY_COMMA;
  w32_wm_state->key_from_vkey_table[VK_OEM_PERIOD]= WM_KEY_PERIOD;
  w32_wm_state->key_from_vkey_table[VK_OEM_2]     = WM_KEY_SLASH;
  w32_wm_state->key_from_vkey_table[VK_OEM_5]     = WM_KEY_BACKSLASH;

  w32_wm_state->key_from_vkey_table[VK_TAB]       = WM_KEY_TAB;
  w32_wm_state->key_from_vkey_table[VK_PAUSE]     = WM_KEY_PAUSE;
  w32_wm_state->key_from_vkey_table[VK_ESCAPE]    = WM_KEY_ESC;

  w32_wm_state->key_from_vkey_table[VK_UP]        = WM_KEY_UP;
  w32_wm_state->key_from_vkey_table[VK_LEFT]      = WM_KEY_LEFT;
  w32_wm_state->key_from_vkey_table[VK_DOWN]      = WM_KEY_DOWN;
  w32_wm_state->key_from_vkey_table[VK_RIGHT]     = WM_KEY_RIGHT;

  w32_wm_state->key_from_vkey_table[VK_BACK]      = WM_KEY_BACKSPACE;
  w32_wm_state->key_from_vkey_table[VK_RETURN]    = WM_KEY_RETURN;

  w32_wm_state->key_from_vkey_table[VK_DELETE]    = WM_KEY_DELETE;
  w32_wm_state->key_from_vkey_table[VK_INSERT]    = WM_KEY_INSERT;
  w32_wm_state->key_from_vkey_table[VK_PRIOR]     = WM_KEY_PAGEUP;
  w32_wm_state->key_from_vkey_table[VK_NEXT]      = WM_KEY_PAGEDOWN;
  w32_wm_state->key_from_vkey_table[VK_HOME]      = WM_KEY_HOME;
  w32_wm_state->key_from_vkey_table[VK_END]       = WM_KEY_END;

  w32_wm_state->key_from_vkey_table[VK_CAPITAL]   = WM_KEY_CAPSLOCK;
  w32_wm_state->key_from_vkey_table[VK_NUMLOCK]   = WM_KEY_NUMLOCK;
  w32_wm_state->key_from_vkey_table[VK_SCROLL]    = WM_KEY_SCROLLLOCK;
  w32_wm_state->key_from_vkey_table[VK_APPS]      = WM_KEY_MENU;

  w32_wm_state->key_from_vkey_table[VK_SHIFT]     = WM_KEY_SHIFT;
  w32_wm_state->key_from_vkey_table[VK_LSHIFT]    = WM_KEY_SHIFT;
  w32_wm_state->key_from_vkey_table[VK_RSHIFT]    = WM_KEY_SHIFT;
  w32_wm_state->key_from_vkey_table[VK_CONTROL]   = WM_KEY_CTRL;
  w32_wm_state->key_from_vkey_table[VK_LCONTROL]  = WM_KEY_CTRL;
  w32_wm_state->key_from_vkey_table[VK_RCONTROL]  = WM_KEY_CTRL;
  w32_wm_state->key_from_vkey_table[VK_MENU]      = WM_KEY_ALT;
  w32_wm_state->key_from_vkey_table[VK_LMENU]     = WM_KEY_ALT;
  w32_wm_state->key_from_vkey_table[VK_RMENU]     = WM_KEY_ALT;

  w32_wm_state->key_from_vkey_table[VK_DIVIDE]   = WM_KEY_NUMSLASH;
  w32_wm_state->key_from_vkey_table[VK_MULTIPLY] = WM_KEY_NUMSTAR;
  w32_wm_state->key_from_vkey_table[VK_SUBTRACT] = WM_KEY_NUMMINUS;
  w32_wm_state->key_from_vkey_table[VK_ADD]      = WM_KEY_NUMPLUS;
  w32_wm_state->key_from_vkey_table[VK_DECIMAL]  = WM_KEY_NUMPERIOD;

  for (u32 i = 0; i < 10; i += 1) {
    w32_wm_state->key_from_vkey_table[VK_NUMPAD0 + i] = (WM_Key)((u32)WM_KEY_NUM0 + i);
  }

  for (u32 i = 0xDF, j = 0; i < 0xFF; i += 1, j += 1) {
    w32_wm_state->key_from_vkey_table[i] = (WM_Key)((u32)WM_KEY_EX0 + j);
  }
}

//////////////////////////////////////////
// NOTE: @per_os_impl Graphics System Info

internal WM_System_Info *
wm_get_system_info(void) {
  return(&w32_wm_state->system_info);
}

/////////////////////////////
// NOTE: @per_os_impl Windows

internal WM_Window
wm_window_open(String8 name, u32 w, u32 h) {
  // NOTE: make hwnd
  HWND hwnd = 0; {
    Temp scratch = scratch_begin(0, 0);
    String16 name16 = str16_from_8(scratch.arena, name);

    DWORD ex_style_flags = WS_EX_APPWINDOW; // | WS_EX_NOREDIRECTIONBITMAP;
    DWORD style_flags = WS_OVERLAPPEDWINDOW | WS_SIZEBOX | WS_VISIBLE;

    RECT rect = {0, 0, w, h};
    if (AdjustWindowRectEx(&rect, style_flags, 0, ex_style_flags)) {
      w = rect.right - rect.left;
      h = rect.bottom - rect.top;
    }

    s32 monitor_w = GetSystemMetrics(SM_CXSCREEN);
    s32 monitor_h = GetSystemMetrics(SM_CYSCREEN);

    s32 x = (monitor_w - w)/2;
    s32 y = (monitor_h - h)/2;

    hwnd = CreateWindowExW(ex_style_flags,
                           L"graphical_window",
                           (WCHAR *)name16.data,
                           style_flags,
                           x, y,
                           w, h,
                           0, 0,
                           w32_wm_state->hInstance,
                           0);
    scratch_end(scratch);
  }

  // NOTE: make/fill window
  W32_WM_Window *window = w32_wm_window_alloc();
  window->hwnd = hwnd;
  window->hdc = GetDC(hwnd);

  // NOTE: convert to handle
  WM_Window result = w32_wm_handle_from_window(window);
  return(result);
}

internal void
wm_window_close(WM_Window handle) {
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    w32_wm_window_release(window);
  }
}

internal void
wm_window_set_name(WM_Window handle, String8 name) {
  Temp scratch = scratch_begin(0, 0);
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    String16 name16 = str16_from_8(scratch.arena, name);
    SetWindowTextW(window->hwnd, name16.data);
  }
  scratch_end(scratch);
}

internal b32
wm_window_is_fullscreen(WM_Window handle) {
  b32 result = 0;
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    DWORD window_style = GetWindowLong(window->hwnd, GWL_STYLE);
    result = !(window_style & WS_OVERLAPPEDWINDOW);
  }
  return(result);
}

internal void
wm_window_set_fullscreen(WM_Window handle, b32 fullscreen) {
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    DWORD window_style = GetWindowLong(window->hwnd, GWL_STYLE);
    b32 is_fullscreen_already = wm_window_is_fullscreen(handle);
    if (fullscreen) {
      if (!is_fullscreen_already) {
        GetWindowPlacement(window->hwnd, &window->last_window_placement);
      }
      MONITORINFO monitor_info = {sizeof(monitor_info)};
      if(GetMonitorInfo(MonitorFromWindow(window->hwnd, MONITOR_DEFAULTTOPRIMARY), &monitor_info)) {
        SetWindowLong(window->hwnd, GWL_STYLE, window_style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(window->hwnd, HWND_TOP,
                     monitor_info.rcMonitor.left,
                     monitor_info.rcMonitor.top,
                     monitor_info.rcMonitor.right - monitor_info.rcMonitor.left,
                     monitor_info.rcMonitor.bottom - monitor_info.rcMonitor.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
      }
    } else {
      SetWindowLong(window->hwnd, GWL_STYLE, window_style | WS_OVERLAPPEDWINDOW);
      SetWindowPlacement(window->hwnd, &window->last_window_placement);
      SetWindowPos(window->hwnd, 0, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                   SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
  }
}

internal b32
wm_window_is_maximized(WM_Window handle) {
  b32 result = 0;
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    result = !!IsZoomed(window->hwnd);
  }
  return(result);
}

internal void
wm_window_set_maximized(WM_Window handle, b32 maximized) {
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    switch (maximized) {
      default:
      case 0: {ShowWindow(window->hwnd, SW_RESTORE);} break;
      case 1: {ShowWindow(window->hwnd, SW_MAXIMIZE);} break;
    }
  }
}

internal b32
wm_window_is_minimized(WM_Window handle) {
  b32 result = 0;
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    result = !!(IsIconic(window->hwnd));
  }
  return(result);
}

internal void
wm_window_set_minimized(WM_Window handle, b32 minimized) {
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0 && minimized != wm_window_is_minimized(handle)) {
    switch(minimized) {
      default:
      case 0: {ShowWindow(window->hwnd, SW_RESTORE);} break;
      case 1: {ShowWindow(window->hwnd, SW_MINIMIZE);} break;
    }
  }
}

internal Range2
wm_window_get_rect(WM_Window handle) {
  Range2 result = {0};
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    RECT rect = {0};
    GetWindowRect(w32_wm_hwnd_from_window(window), &rect);
    result = w32_wm_range2_from_rect(rect);
  }
  return(result);
}

internal Range2
wm_window_get_client_rect(WM_Window handle) {
  Range2 result = {0};
  W32_WM_Window *window = w32_wm_window_from_handle(handle);
  if (window != 0) {
    RECT rect = {0};
    GetClientRect(w32_wm_hwnd_from_window(window), &rect);
    result = w32_wm_range2_from_rect(rect);
  }
  return(result);
}

////////////////////////////
// NOTE: @per_os_impl Events

internal WM_Event_List
wm_get_events(Arena *arena, b32 wait) {
  w32_wm_event_arena = arena;
  memory_zero_struct(&w32_wm_event_list);
  MSG msg = {0};
  if (!wait || GetMessageW(&msg, 0, 0, 0)) {
    b32 first_wait = wait;
    for (;first_wait || PeekMessageW(&msg, 0, 0, 0, PM_REMOVE); first_wait = 0) {
      DispatchMessageW(&msg);
      TranslateMessage(&msg);
      if (msg.message == WM_QUIT) {
        w32_wm_push_event(WM_EVENT_TYPE_WINDOW_CLOSE, 0);
      }
    }
  }
  return(w32_wm_event_list);
}

internal WM_Modifiers
wm_get_modifiers(void) {
  WM_Modifiers modifiers = 0;
  if (GetKeyState(VK_SHIFT) & 0x8000) {
    modifiers |= WM_MODIFIERS_SHIFT;
  }
  if (GetKeyState(VK_CONTROL) & 0x8000) {
    modifiers |= WM_MODIFIERS_CTRL;
  }
  if (GetKeyState(VK_MENU) & 0x8000) {
    modifiers |= WM_MODIFIERS_ALT;
  }
  return(modifiers);
}

#endif // WIN32_WM_C
