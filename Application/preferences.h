bool autoQuiet = false, compact = false, animateCards = true, light = false, onlyPins = true;
int paletteIndex = 0, themeIndex = 0; // theme 1 = Master Prompter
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
bool fullscreen() {
  if (!autoQuiet)
    return false;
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
  autoQuiet = get(L"fullscreen") == L"1";
  compact = get(L"compact") == L"1";
  animateCards = get(L"motion") != L"0";
  light = get(L"light") == L"1";
  paletteIndex = clamp(_wtoi(get(L"accent").c_str()), 0, 3);
  themeIndex = clamp(_wtoi(get(L"theme").c_str()), 0, 1);
}
