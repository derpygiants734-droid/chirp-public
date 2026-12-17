#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <gdiplus.h>
#include <iphlpapi.h>
#include <sodium.h>

#include <bcrypt.h>
#include <shlobj.h>
#include <mmsystem.h>
#include <bits/stdc++.h>
using namespace std;
using W = wstring;
using S = string;
W wide(S s) {
  return W(s.begin(), s.end());
}
S narrow(W s) {
  return S(s.begin(), s.end());
}
HWND app, fields[7];
W dir, ini, toast, senderName, soundTitle, pingText;
bool useNative;
double nowMs() {
  return chrono::duration<double, milli>(chrono::steady_clock::now().time_since_epoch()).count();
}
S previewCode = "pop";
W source;
S selection, previewRoute;
bool trimming = false;
S revision, mycode, status = "Offline  /  Local preview", server, key, username;
struct Item {
  S code, label;
  char state;
  S by; // display name of the member who shared this sound, when the host knows it
};
vector<Item> starter = {{"pop", "Bubble", 'S'},      {"bell", "Chime", 'S'},  {"laser", "Zap", 'S'},
                        {"arcade", "Level up", 'S'}, {"orbit", "Orbit", 'S'}, {"drop", "Drop", 'S'}},
             clips = starter, people;
set<S> muted, excluded;
int page, offset, first, volume = 50;
bool quiet, ready, busy;
W path(S s) {
  return dir + wide(s) + L".wav";
}
W get(W k, W def = L"") {
  wchar_t b[512];
  GetPrivateProfileStringW(L"Board", k.c_str(), def.c_str(), b, 512, ini.c_str());
  return b;
}
void put(W k, W v) {
  WritePrivateProfileStringW(L"Board", k.c_str(), v.c_str(), ini.c_str());
}
W field(int i) {
  wchar_t b[512];
  GetWindowTextW(fields[i], b, 512);
  return b;
}
S hexbytes(unsigned char *b, int n) {
  S s;
  while (n--) {
    char h[3];
    sprintf(h, "%02x", *b++);
    s += h;
  }
  return s;
}
S sha256(S &s) {
  BCRYPT_ALG_HANDLE alg{};
  unsigned char b[32]{};
  BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
  BCryptHash(alg, nullptr, 0, (PUCHAR)s.data(), s.size(), b, 32);
  BCryptCloseAlgorithmProvider(alg, 0);
  return hexbytes(b, 32);
}
S readfile(W p) {
  ifstream f(filesystem::path(p), ios::binary);
  return S(istreambuf_iterator<char>(f), {});
}
S playing;
#include "preferences.h"
void closeCards();
void showMovie(UINT, S, bool = false);
unsigned playSerial = 0;
void stopAudio() {
  PlaySoundW(nullptr, nullptr, 0);
  playing.clear();
}
void stop() {
  closeCards();
  stopAudio();
}
void notifyTray(W, W);
void play(S code, W label = L"", S from = "") {

  if (label.empty())
    previewCode = code;
  stopAudio();
  ++playSerial;
  playing = readfile(path(code));
  if (playing.size() < 44)
    return;
  int level = volume * (from.empty() ? 100 : gain(from)) / 100;
  for (size_t i = 44; i + 1 < playing.size(); i += 2) {
    short v;
    memcpy(&v, &playing[i], 2);
    v = v * level / 100;
    memcpy(&playing[i], &v, 2);
  }
  PlaySoundA(playing.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
  if (!label.empty()) {
    toast = label;
    if (useNative) {
      notifyTray(L"Chirp ping", label);
      return;
    }
    showMovie(clamp(UINT(playing.size() / 88), 5200u, 10000u), from);
  }
}
S safe(W s) {
  S out;
  for (auto c : s)
    if (c < 128 && (isalnum(c) || c == '-' || c == '_'))
      out += char(c);
    else
      out += '_';
  return out;
}
struct Response {
  S data, error;
};
void receivePing(S, W, S, S);
void reaction(W, S);
#include "peer.h"

#include "gifs.h"
struct Update {
  vector<Item> sounds = starter, friends;
  S versionID, error, preview, route;
  bool connected = false;
  long long clock = 0;
};
queue<pair<S, S>> jobs;
void syncboard() {
  if (busy || key.empty())
    return;
  busy = true;
  S route, data;
  if (!jobs.empty()) {
    tie(route, data) = move(jobs.front());
    jobs.pop();
  }
  thread([host = server, token = key, reg = registration(), rev = revision, route, data]() mutable {
    auto a = new Update;
    auto r = request(host, token, "sync/" + rev, reg);

    a->route = route;
    if (!route.empty() && (r.error.empty() || route.rfind("preview/", 0) == 0)) {
      auto result = request(host, token, route, move(data));
      a->error = result.error;
      if (route.find("preview/") == 0)
        a->preview = move(result.data);
      if (route.rfind("upload/", 0) == 0 && result.error.empty())
        r = request(host, token, "sync/", reg);
    }

    if (!r.error.empty())
      a->error = r.error;
    istringstream lines(r.data);
    S line;
    while (getline(lines, line)) {
      istringstream row(line);
      Item i;
      if (!(row >> i.state >> i.code))
        continue;
      getline(row >> ws, i.label);
      if (i.state == 'I') {
        a->connected = true;
      } else if (i.state == 'V')
        a->versionID = i.code;
      else if (i.state == 'C' && i.code.size() <= 12 &&
               i.code.find_first_not_of("0123456789") == S::npos)
        a->clock = atoll(i.code.c_str());
      else if (i.state == 'S') {
        if (i.code.size() != 64 || i.code.find_first_not_of("abcdef0123456789") != S::npos)
          continue;
        if (!filesystem::exists(path(i.code))) {
          auto b = request(host, token, "file/" + i.code);
          if (b.data.size() < 44 || b.data.size() > 882044 || b.data.compare(0, 4, "RIFF") ||
              sha256(b.data) != i.code) {
            a->error = "Download failed";
            continue;
          }
          if (!saveNew(path(i.code), b.data)) {
            a->error = "Cannot cache clip";
            continue;
          }
        }
        a->sounds.push_back(i);
      } else if (i.state == 'B' && !a->sounds.empty() && a->sounds.back().code == i.code &&
                 !i.label.empty() && i.label.size() <= 24 && safe(wide(i.label)) == i.label)
        a->sounds.back().by = i.label;
      else if (i.state == 'D')
        a->friends.push_back(i);
    }
    PostMessageW(app, WM_APP + 1, 0, (LPARAM)a);
  }).detach();
}
void job(S r, S d = "") {
  jobs.emplace(r, d);
  syncboard();
}
void navigate(int);
S trimRoute() {
  double start = 0, duration = 0;
  wchar_t c;
  if (swscanf(field(5).c_str(), L"%lf%c", &start, &c) != 1 ||
      swscanf(field(6).c_str(), L"%lf%c", &duration, &c) != 1 ||
      !(start >= 0 && start <= 86400 && duration > 0 && duration <= 10))
    return "";
  return "preview/audio/" + to_string(start) + "/" + to_string(duration);
}
void upload() {
  if (trimming || !ready) {
    status = "Waiting for Circle connection";
    return;
  }
  wchar_t p[1024] = {};
  OPENFILENAMEW o{sizeof o};
  o.hwndOwner = app;
  o.lpstrFile = p;
  o.nMaxFile = 1024;
  o.lpstrFilter = L"Audio clips\0*.wav;*.mp3;*.ogg\0";
  o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&o)) {
    filesystem::path file(p);
    if (filesystem::file_size(file) > 64000000) {
      status = "64 MB maximum";
      return;
    }
    source = p;
    selection.clear();
    SetWindowTextW(fields[5], L"0");
    SetWindowTextW(fields[6], L"10");
    navigate(3);
  }
}
#include "setup.h"
#include "ui.h"
#include "gallery.h"
#include "cards.h"
NOTIFYICONDATAW icon{sizeof icon};
bool hasTray = false;
UINT taskbar;

void tray() {
  icon.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  hasTray = Shell_NotifyIconW(NIM_ADD, &icon) || Shell_NotifyIconW(NIM_MODIFY, &icon);
}
void notifyTray(W title, W msg) {
  if (!hasTray)
    tray();
  auto n = icon;
  n.uFlags = NIF_INFO;
  n.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
  wcsncpy_s(n.szInfoTitle, title.c_str(), _TRUNCATE);
  wcsncpy_s(n.szInfo, msg.c_str(), _TRUNCATE);
  if (!Shell_NotifyIconW(NIM_MODIFY, &n))
    status = "Check Windows notification settings";
}
void hideTray() {
  if (!hasTray)
    tray();
  if (!hasTray) {
    ShowWindow(app, SW_SHOWMINIMIZED);
    return;
  }
  ShowWindow(app, SW_HIDE);
  showTip(true);
}
void restore() {
  ShowWindow(app, SW_RESTORE);
  ShowWindow(app, SW_SHOW);
  SetForegroundWindow(app);
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (auto c = (Card *)GetWindowLongPtrW(h, GWLP_USERDATA))
    return c->event(h, m, w, l);
  if (mini && h == mini)
    return miniProc(h, m, w, l);
  if (gallery && h == gallery)
    return galleryProc(h, m, w, l);
  if (m == WM_APP + 7) {
    unique_ptr<Download> a((Download *)l);
    if (generation == a->gen && a->slot < (int)movies.size()) {
      movies[a->slot] = make_unique<Movie>(a->hash);
      if (a->hash == selectedGif && !miniMovie)
        updateMini();
      InvalidateRect(gallery, nullptr, FALSE);
    }
    return 0;
  }
  if (m == WM_APP + 4) {
    unique_ptr<GIFResult> result((GIFResult *)l);
    catalogResult(*result);
    return 0;
  }
  if (m == WM_APP + 5) {
    unique_ptr<S> hash((S *)l);
    for (auto c : stacked)
      c->loaded(*hash);
    if (*hash == selectedGif)
      updateMini();
    return 0;
  }
  if (m == taskbar && taskbar && h == app) {
    tray();
    return 0;
  }
  if (m == WM_CTLCOLOREDIT) {
    auto d = (HDC)w;
    SetBkColor(d, panel);
    SetTextColor(d, ink);
    SetDCBrushColor(d, panel);
    return (LRESULT)GetStockObject(DC_BRUSH);
  }
  if (m == WM_MOUSELEAVE && h == app) {
    cursor = {-1, -1};
    InvalidateRect(app, nullptr, FALSE);
    return 0;
  }
  if (m == WM_MOUSEMOVE && h == app) {
    POINT p{LOWORD(l), HIWORD(l)};
    TRACKMOUSEEVENT track{sizeof track, TME_LEAVE, h, 0};
    TrackMouseEvent(&track);
    if (hoverSound(p) != hoverSound(cursor))
      InvalidateRect(h, nullptr, FALSE);
    for (auto &b : hits)
      if (PtInRect(&b.first, p) != PtInRect(&b.first, cursor)) {
        InvalidateRect(app, nullptr, FALSE);
        break;
      }
    cursor = p;
    return 0;
  }
  if (m == WM_SETCURSOR && h == app && LOWORD(l) == HTCLIENT) {
    for (auto &b : hits)
      if (PtInRect(&b.first, cursor)) {
        SetCursor(LoadCursor(nullptr, IDC_HAND));
        return TRUE;
      }
  }
  if (m == WM_PAINT) {
    PAINTSTRUCT ps;
    auto d = BeginPaint(h, &ps);
    RECT r;
    GetClientRect(h, &r);
    dc = CreateCompatibleDC(d);
    auto bitmap = CreateCompatibleBitmap(d, r.right, r.bottom);
    auto old = SelectObject(dc, bitmap);
    SetBkMode(dc, TRANSPARENT);
    draw();
    BitBlt(d, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
  }
  if (m == WM_LBUTTONUP) {
    for (auto b : hits)
      if (PtInRect(&b.first, {LOWORD(l), HIWORD(l)})) {
        b.second();
        InvalidateRect(h, nullptr, FALSE);
        break;
      }
    return 0;
  }
  if (m == WM_HOTKEY) {
    stop();
    return 0;
  }
  if (m == WM_TIMER) {
    if (w == 3) {
      receive();
      return 0;
    }
    if (page != 4) {
      static int ticks = 0;
      for (auto &[c, p] : peers)
        if (p.addr.sin_port && GetTickCount64() - p.discovered < 40000)
          direct(p, "HELLO");
      // Redraw when someone comes online, goes offline or changes status.
      static S shown;
      refresh();
      S now;
      for (auto &p : people)
        now += p.code + p.state + peers[p.code].presence + p.label + "\n";
      if (now != shown) {
        shown = now;
        InvalidateRect(app, nullptr, FALSE);
      }
      if (ticks++ % 2 == 0)
        syncboard();
    }
    return 0;
  }
  if (m == WM_APP + 1) {
    unique_ptr<Update> a((Update *)l);
    busy = false;
    ready = a->connected;
    if (!hostMode && a->clock > 1700000000) {
      long long offset = a->clock - (long long)time(nullptr);
      if (llabs(offset - clockOffset) > 2)
        clockOffset = offset;
    }
    if (!ready) {
      peers.clear();
      refresh();
      status = a->error.empty() ? "Reconnecting..." : a->error;
      if (a->route.rfind("preview/", 0) == 0)
        trimming = false;
    } else {
      if (get(L"created") != L"yes") {
        put(L"created", L"yes");
        navigate(0);
      }
      status = a->error.empty()
                   ? (hostMode ? "Hosting   /   Circle online" : "Connected   /   Circle online")
                   : a->error;
    }
    if (a->route.find("preview/") == 0) {
      trimming = false;
      if (page == 3 && a->preview.size() > 44 && a->preview.substr(0, 4) == "RIFF" &&
          a->preview.size() <= 882044) {
        selection = move(a->preview);
        previewRoute = a->route;
        ofstream f(filesystem::path(path("preview")), ios::binary);
        f << selection;
        f.close();
        play("preview");
        DeleteFileW(path("preview").c_str());
      }
    }
    if (ready) {
      discover(a->friends);
      if (!a->versionID.empty() && a->error.empty()) {
        revision = a->versionID;
        clips = a->sounds;
      }
      if (offset >= (int)clips.size())
        offset = 0;
    }
    InvalidateRect(h, nullptr, FALSE);
    if (!jobs.empty())
      syncboard();
    return 0;
  }
  if (h == app && ((m == WM_SYSCOMMAND && (w & 0xfff0) == SC_MINIMIZE) || m == WM_CLOSE)) {
    hideTray();
    return 0;
  }
  if (m == WM_SIZE && w == SIZE_MINIMIZED && h == app && hasTray) {
    hideTray();
    return 0;
  }
  if (m == WM_APP + 2) {
    if (l == WM_LBUTTONUP || l == NIN_BALLOONUSERCLICK || l == NIN_SELECT || l == NIN_KEYSELECT)
      restore();
    if (l == WM_RBUTTONUP || l == WM_CONTEXTMENU) {
      auto menu = CreatePopupMenu();
      AppendMenuW(menu, MF_STRING, 1, L"Open Chirp Circle");
      AppendMenuW(menu, MF_STRING, 2, L"Quit");
      POINT pt;
      GetCursorPos(&pt);
      SetForegroundWindow(app);
      auto choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, app, nullptr);
      DestroyMenu(menu);
      if (choice == 1)
        restore();
      if (choice == 2)
        DestroyWindow(app);
    }
    return 0;
  }
  if (m == WM_DESTROY && h == app) {
    Shell_NotifyIconW(NIM_DELETE, &icon);
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
void applyFonts() {
  static HFONT font = nullptr;
  auto next = CreateFontW(prompter() ? -17 : -18, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                          CLEARTYPE_QUALITY, 0, uiFace());
  if (searchBox)
    SendMessageW(searchBox, WM_SETFONT, (WPARAM)next, TRUE);
  for (auto f : fields)
    if (f)
      SendMessageW(f, WM_SETFONT, (WPARAM)next, TRUE);
  if (font)
    DeleteObject(font);
  font = next;
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR args, int) {
  if (W(args) != L"--smoke") {
    auto guard = CreateMutexW(nullptr, FALSE, L"Local\\ChirpCircleV1");
    if (guard && GetLastError() == ERROR_ALREADY_EXISTS) {
      auto h = FindWindowW(L"Chirp Circle", L"Chirp Circle   /   0.2.0 Beta");
      if (h)
        PostMessage(h, WM_APP + 2, 0, WM_LBUTTONUP);
      return 0;
    }
  }
  if (sodium_init() < 0)
    return 7;
  GdiplusStartupInput input;
  ULONG_PTR gd;
  GdiplusStartup(&gd, &input, nullptr);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  SetCurrentProcessExplicitAppUserModelID(L"ChirpCircle.Desktop");
  taskbar = RegisterWindowMessageW(L"TaskbarCreated");
  SetProcessDPIAware();
  wchar_t b[MAX_PATH];
  SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, b);
  dir = W(b) + L"\\ChirpCircle\\";
  CreateDirectoryW(dir.c_str(), nullptr);
  ini = dir + L"settings.ini";
  if (!filesystem::exists(ini))
    saveNew(ini, S("\xff\xfe", 2));
  GetModuleFileNameW(nullptr, b, MAX_PATH);
  for (auto t : starter)
    CopyFileW((filesystem::path(b).parent_path() / (wide(t.code) + L".wav")).c_str(),
              path(t.code).c_str(), FALSE);
  loadPreferences();
  loadCredits();
  applyTheme();
  initPeer();
  useNative = get(L"systemAlerts") == L"1";
  volume = clamp(_wtoi(get(L"volume", L"50").c_str()), 0, 100);
  quiet = get(L"quiet") == L"1";
  username = narrow(get(L"name"));
  status = "Choose a Circle to get started";
  if (W(args) != L"--smoke")
    resumeCircle();
  WNDCLASSW wc{};
  wc.lpfnWndProc = proc;
  wc.hInstance = inst;
  wc.lpszClassName = L"Chirp Circle";
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
  RegisterClassW(&wc);
  DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
  RECT r{0, 0, 1080, 686};
  AdjustWindowRect(&r, style, FALSE);
  app =
      CreateWindowW(wc.lpszClassName, L"Chirp Circle   /   0.2.0 Beta", style, CW_USEDEFAULT,
                    CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
  RECT gr{0, 0, 728, 622};
  DWORD gs = WS_CAPTION | WS_SYSMENU;
  AdjustWindowRect(&gr, gs, FALSE);
  gallery = CreateWindowW(wc.lpszClassName, L"GIF Library", gs, CW_USEDEFAULT, CW_USEDEFAULT,
                          gr.right - gr.left, gr.bottom - gr.top, app, nullptr, inst, nullptr);
  mini = CreateWindowExW(WS_EX_NOACTIVATE, wc.lpszClassName, L"GIF preview", WS_CHILD, 608, 524, 108,
                         64, app, nullptr, inst, nullptr);
  if (!app || !gallery || !mini)
    return 3;
  searchBox = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 338, 30, 188, 23,
                              gallery, nullptr, inst, nullptr);
  SendMessageW(searchBox, EM_SETLIMITTEXT, 64, 0);
  for (int i = 0; i < 5; i++) {
    W s[] = {wide(username), L"", L"", L"", L""};
    fields[i] = CreateWindowExW(0, L"EDIT", s[i].c_str(),
                                WS_CHILD | ES_AUTOHSCROLL | (i == 2 ? ES_PASSWORD : 0),
                                i == 3   ? 435
                                : i == 4 ? 170
                                         : 210,
                                i == 3   ? 110
                                : i == 4 ? 486
                                         : 169 + i * 60,
                                i == 3   ? 195
                                : i == 4 ? 453
                                         : 505,
                                31, app, nullptr, inst, nullptr);
    SendMessageW(fields[i], EM_SETLIMITTEXT, i == 4 ? 36 : 255, 0);
  }
  for (int i = 5; i <= 6; i++)
    fields[i] = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, i == 5 ? 210 : 590, 212,
                                140, 30, app, nullptr, inst, nullptr);
  MoveWindow(fields[1], 319, 337, 442, 35, TRUE);
  MoveWindow(fields[3], 274, 145, 282, 34, TRUE);
  SetWindowTextW(fields[3], wide(localIP).c_str());
  MoveWindow(fields[4], 418, 538, 300, 35, TRUE);
  MoveWindow(fields[5], 275, 239, 288, 35, TRUE);
  MoveWindow(fields[6], 647, 239, 288, 35, TRUE);
  applyFonts();
  for (auto f : fields)
    SendMessageW(f, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(9, 9));
  SendMessageW(fields[0], EM_SETLIMITTEXT, 24, 0);
  navigate(!key.empty() && get(L"created") == L"yes" ? 0 : 4);
  icon.hWnd = app;
  icon.uID = 1;
  icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  icon.hIcon = wc.hIcon;
  icon.uCallbackMessage = WM_APP + 2;
  wcscpy(icon.szTip, L"Chirp Circle");
  tray();
  RegisterHotKey(app, 1, MOD_CONTROL | MOD_ALT, 'S');
  ShowWindow(app, SW_SHOW);
  UpdateWindow(app);
  if (W(args) == L"--smoke") {
    for (int i : {4, 1, 2, 0}) {
      navigate(i);
      InvalidateRect(app, nullptr, FALSE);
      UpdateWindow(app);
    }
    ShowWindow(gallery, SW_SHOWNORMAL);
    UpdateWindow(gallery);
    closeGallery();
    bool ok = readfile(path("pop")).size() > 44 && hits.size() >= 10;
    DestroyWindow(app);
    ExitProcess(ok ? 0 : 4);
  }
  SetTimer(app, 3, 120, nullptr);
  SetTimer(app, 1, 4000, nullptr);
  syncboard();
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (page == 4 && msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
      SendMessage(app, WM_LBUTTONUP, 0, MAKELPARAM(creating ? 545 : 500, 431));
      continue;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  ExitProcess(0);
}
