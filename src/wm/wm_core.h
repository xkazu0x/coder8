#ifndef WM_CORE_H
#define WM_CORE_H

/////////////////////////////
// NOTE: Graphics System Info

typedef struct WM_System_Info WM_System_Info;
struct WM_System_Info {
  f32 default_refresh_rate;
};

////////////////
// NOTE: Windows

typedef struct WM_Window WM_Window;
struct WM_Window {
  u64 data[1];
};

/////////////
// NOTE: Keys

typedef enum WM_Key {
  WM_KEY_NULL,

  WM_KEY_ESC,
  WM_KEY_F1,
  WM_KEY_F2,
  WM_KEY_F3,
  WM_KEY_F4,
  WM_KEY_F5,
  WM_KEY_F6,
  WM_KEY_F7,
  WM_KEY_F8,
  WM_KEY_F9,
  WM_KEY_F10,
  WM_KEY_F11,
  WM_KEY_F12,
  WM_KEY_F13,
  WM_KEY_F14,
  WM_KEY_F15,
  WM_KEY_F16,
  WM_KEY_F17,
  WM_KEY_F18,
  WM_KEY_F19,
  WM_KEY_F20,
  WM_KEY_F21,
  WM_KEY_F22,
  WM_KEY_F23,
  WM_KEY_F24,

  WM_KEY_TICK,
  WM_KEY_0,
  WM_KEY_1,
  WM_KEY_2,
  WM_KEY_3,
  WM_KEY_4,
  WM_KEY_5,
  WM_KEY_6,
  WM_KEY_7,
  WM_KEY_8,
  WM_KEY_9,
  WM_KEY_MINUS,
  WM_KEY_EQUAL,
  WM_KEY_BACKSPACE,

  WM_KEY_TAB,
  WM_KEY_Q,
  WM_KEY_W,
  WM_KEY_E,
  WM_KEY_R,
  WM_KEY_T,
  WM_KEY_Y,
  WM_KEY_U,
  WM_KEY_I,
  WM_KEY_O,
  WM_KEY_P,
  WM_KEY_LEFTBRACKET,
  WM_KEY_RIGHTBRACKET,
  WM_KEY_BACKSLASH,

  WM_KEY_CAPSLOCK,
  WM_KEY_A,
  WM_KEY_S,
  WM_KEY_D,
  WM_KEY_F,
  WM_KEY_G,
  WM_KEY_H,
  WM_KEY_J,
  WM_KEY_K,
  WM_KEY_L,
  WM_KEY_SEMICOLON,
  WM_KEY_QUOTE,
  WM_KEY_RETURN,

  WM_KEY_SHIFT,
  WM_KEY_Z,
  WM_KEY_X,
  WM_KEY_C,
  WM_KEY_V,
  WM_KEY_B,
  WM_KEY_N,
  WM_KEY_M,
  WM_KEY_COMMA,
  WM_KEY_PERIOD,
  WM_KEY_SLASH,

  WM_KEY_CTRL,
  WM_KEY_ALT,
  WM_KEY_SPACE,
  WM_KEY_MENU,

  WM_KEY_SCROLLLOCK,
  WM_KEY_PAUSE,
  WM_KEY_INSERT,
  WM_KEY_HOME,
  WM_KEY_PAGEUP,
  WM_KEY_DELETE,
  WM_KEY_END,
  WM_KEY_PAGEDOWN,

  WM_KEY_UP,
  WM_KEY_LEFT,
  WM_KEY_DOWN,
  WM_KEY_RIGHT,

  WM_KEY_EX0,
  WM_KEY_EX1,
  WM_KEY_EX2,
  WM_KEY_EX3,
  WM_KEY_EX4,
  WM_KEY_EX5,
  WM_KEY_EX6,
  WM_KEY_EX7,
  WM_KEY_EX8,
  WM_KEY_EX9,
  WM_KEY_EX10,
  WM_KEY_EX11,
  WM_KEY_EX12,
  WM_KEY_EX13,
  WM_KEY_EX14,
  WM_KEY_EX15,
  WM_KEY_EX16,
  WM_KEY_EX17,
  WM_KEY_EX18,
  WM_KEY_EX19,
  WM_KEY_EX20,
  WM_KEY_EX21,
  WM_KEY_EX22,
  WM_KEY_EX23,
  WM_KEY_EX24,
  WM_KEY_EX25,
  WM_KEY_EX26,
  WM_KEY_EX27,
  WM_KEY_EX28,
  WM_KEY_EX29,

  WM_KEY_NUMLOCK,
  WM_KEY_NUMSLASH,
  WM_KEY_NUMSTAR,
  WM_KEY_NUMMINUS,
  WM_KEY_NUMPLUS,
  WM_KEY_NUMPERIOD,
  WM_KEY_NUM0,
  WM_KEY_NUM1,
  WM_KEY_NUM2,
  WM_KEY_NUM3,
  WM_KEY_NUM4,
  WM_KEY_NUM5,
  WM_KEY_NUM6,
  WM_KEY_NUM7,
  WM_KEY_NUM8,
  WM_KEY_NUM9,

  WM_KEY_LEFT_MOUSE_BUTTON,
  WM_KEY_MIDDLE_MOUSE_BUTTON,
  WM_KEY_RIGHT_MOUSE_BUTTON,

  WM_KEY_COUNT,
} WM_Key;

//////////////////
// NOTE: Modifiers

typedef u32 WM_Modifiers;
enum {
  WM_MODIFIERS_SHIFT = (1<<0),
  WM_MODIFIERS_CTRL  = (1<<1),
  WM_MODIFIERS_ALT   = (1<<2),
};

///////////////
// NOTE: Events

typedef enum WM_Event_Type {
  WM_EVENT_TYPE_NULL,
  WM_EVENT_TYPE_PRESS,
  WM_EVENT_TYPE_RELEASE,
  WM_EVENT_TYPE_MOUSE_MOVE,
  WM_EVENT_TYPE_MOUSE_WHEEL,
  WM_EVENT_TYPE_TEXT_INPUT,
  WM_EVENT_TYPE_WINDOW_CLOSE,
} WM_Event_Type;

typedef struct WM_Event WM_Event;
struct WM_Event {
  WM_Event *next;
  WM_Event *prev;
  u64 timestamp_us;
  WM_Window window;
  WM_Event_Type type;
  WM_Modifiers modifiers;
  WM_Key key;
  b32 is_repeat;
  b32 is_right_sided;
  u32 character;
  u32 repeat_count;
  Vector2 pos;
  Vector2 delta;
};

typedef struct WM_Event_List WM_Event_List;
struct WM_Event_List {
  WM_Event *first;
  WM_Event *last;
  u64 count;
};

///////////////////////
// NOTE: Handle Helpers

internal WM_Window   wm_window_zero(void);
internal b32         wm_window_match(WM_Window a, WM_Window b);
internal Vector2_S32 wm_window_get_size(WM_Window handle);

//////////////////////
// NOTE: Event Helpers

internal WM_Event *wm_event_list_push(Arena *arena, WM_Event_List *list, WM_Event_Type type);
internal void      wm_eat_event(WM_Event_List *list, WM_Event *event);

/////////////////////////////////////////
// NOTE: @per_os_impl Main Initialization

internal void wm_init(void);

//////////////////////////////////////////
// NOTE: @per_os_impl Graphics System Info

internal WM_System_Info *wm_get_system_info(void);

/////////////////////////////
// NOTE: @per_os_impl Windows

internal WM_Window wm_window_open(String8 name, u32 w, u32 h);
internal void      wm_window_close(WM_Window handle);
internal void      wm_window_set_name(WM_Window handle, String8 name);
internal b32       wm_window_is_fullscreen(WM_Window handle);
internal void      wm_window_set_fullscreen(WM_Window handle, b32 fullscreen);
internal b32       wm_window_is_maximized(WM_Window handle);
internal void      wm_window_set_maximized(WM_Window handle, b32 maximized);
internal Range2    wm_window_get_rect(WM_Window handle);
internal Range2    wm_window_get_client_rect(WM_Window handle);

////////////////////////////
// NOTE: @per_os_impl Events

internal WM_Event_List wm_get_events(Arena *arena, b32 wait);
internal WM_Modifiers  wm_get_modifiers(void);

#endif // WM_CORE_H
