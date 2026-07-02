#ifndef WM_CORE_C
#define WM_CORE_C

///////////////////////
// NOTE: Handle Helpers

internal WM_Window
wm_window_zero(void) {
  WM_Window result = {0};
  return(result);
}

internal b32
wm_window_match(WM_Window a, WM_Window b) {
  b32 result = memory_match_struct(&a, &b);
  return(result);
}

internal Vector2_S32
wm_window_get_size(WM_Window handle) {
  Range2 client_rect = wm_window_get_client_rect(handle);
  Vector2_S32 result = {(s32)(client_rect.x1 - client_rect.x0), (s32)(client_rect.y1 - client_rect.y0)};
  return(result);
}

//////////////////////
// NOTE: Event Helpers

internal WM_Event *
wm_event_list_push(Arena *arena, WM_Event_List *list, WM_Event_Type type) {
  WM_Event *event = push_array(arena, WM_Event, 1);
  dll_push_back(list->first, list->last, event);
  list->count += 1;
  event->timestamp_us = get_time_us();
  event->type = type;
  return(event);
}

internal void
wm_eat_event(WM_Event_List *list, WM_Event *event) {
  dll_remove(list->first, list->last, event);
  list->count -= 1;
}

#endif // WM_CORE_C
