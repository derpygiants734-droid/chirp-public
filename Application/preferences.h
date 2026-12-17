bool compact = false, animateCards = true, light = false, onlyPins = true;
// Themes ("style"): 0 Master Prompter, 1 Root, 2 Cipher, 3 Daemon, 4 Kernel.
// Tints ("tint"): 0 None, 1 Lagoon, 2 Midnight, 3 Forest, 4 Ember, 5 Orchid, 6 Glacier.
int paletteIndex = 0, themeIndex = 0, tintIndex = 0;
int gain(S id) {
  return clamp(_wtoi(get(wide("gain" + id), L"100").c_str()), 0, 100);
}
map<S, bool> pinnedItems;
bool pinned(const S &id) {
  auto it = pinnedItems.find(id);
  if (it != pinnedItems.end())
    return it->second;
  return pinnedItems[id] = get(wide("pin" + id)) == L"1";
}
void pinItem(S id) {
  bool on = !pinned(id);
  pinnedItems[id] = on;
  put(wide("pin" + id), on ? L"1" : L"0");
}
// Fullscreen games and presentations hide Chirp popups. Sounds still play.
bool fullscreen() {
  QUERY_USER_NOTIFICATION_STATE state;
  if (SUCCEEDED(SHQueryUserNotificationState(&state)) &&
      (state == QUNS_RUNNING_D3D_FULL_SCREEN || state == QUNS_BUSY || state == QUNS_PRESENTATION_MODE))
    return true;
  HWND fg = GetForegroundWindow();
  if (!fg || fg == GetShellWindow() || fg == GetDesktopWindow() || IsIconic(fg))
    return false;
  DWORD pid = 0;
  GetWindowThreadProcessId(fg, &pid);
  if (pid == GetCurrentProcessId())
    return false;
  wchar_t cls[80] = {};
  GetClassNameW(fg, cls, 80);
  if (W(cls) == L"WorkerW" || W(cls) == L"Progman" || W(cls) == L"Shell_TrayWnd")
    return false;
  RECT r;
  MONITORINFO mi{sizeof mi};
  if (!GetClientRect(fg, &r) || !GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi))
    return false;
  MapWindowPoints(fg, nullptr, (POINT *)&r, 2);
  auto a = mi.rcMonitor;
  return r.left <= a.left && r.top <= a.top && r.right >= a.right && r.bottom >= a.bottom;
}
void loadPreferences() {
  compact = get(L"compact") == L"1";
  animateCards = get(L"motion") != L"0";
  light = get(L"light") == L"1";
  paletteIndex = clamp(_wtoi(get(L"accent").c_str()), 0, 3);
  // 0.2.2: every theme is a terminal. Upgrades start on Master Prompter, and an old color theme
  // ("look" 0-5 in 0.2.1; 0.2.0 saved only "theme" 1 for Master Prompter) becomes the matching tint.
  if (get(L"style").empty()) {
    W look = get(L"look");
    int old = look.empty() ? 6 : clamp(_wtoi(look.c_str()), 0, 6);
    put(L"style", L"0");
    put(L"tint", to_wstring(old == 6 ? 0 : old + 1));
  }
  themeIndex = clamp(_wtoi(get(L"style").c_str()), 0, 4);
  tintIndex = clamp(_wtoi(get(L"tint").c_str()), 0, 6);
}
