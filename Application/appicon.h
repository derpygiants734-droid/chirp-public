// The app icon follows the theme: the window, the tray and Chirp's own shortcuts (desktop, Start menu,
// startup, pinned taskbar). Terminal icons are drawn by themeIcon() and saved as one .ico per theme in the
// profile folder (one file per theme, so Explorer's icon cache never shows a stale one).
#include <shobjidl.h>
// Draw a theme's mark into top-down 32-bit pixels. Untouched pixels stay transparent.
vector<DWORD> iconPixels(int theme, int s) {
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = s;
  bi.bmiHeader.biHeight = -s;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void *bits = nullptr;
  HDC mem = CreateCompatibleDC(nullptr);
  HBITMAP bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  vector<DWORD> px;
  if (!bmp) {
    DeleteDC(mem);
    return px;
  }
  auto old = SelectObject(mem, bmp);
  memset(bits, 0, size_t(s) * s * 4);
  HDC keepDc = dc;
  int keepTheme = themeIndex;
  auto keepBg = bg, keepAccent = accent, keepMint = mint;
  dc = mem;
  themeIndex = theme;
  bg = themeColor(theme, 0);
  accent = themeColor(theme, 3);
  mint = themeColor(theme, 6);
  themeIcon(theme, 0, 0, s);
  dc = keepDc;
  themeIndex = keepTheme;
  bg = keepBg;
  accent = keepAccent;
  mint = keepMint;
  GdiFlush();
  px.assign((DWORD *)bits, (DWORD *)bits + size_t(s) * s);
  SelectObject(mem, old);
  DeleteObject(bmp);
  DeleteDC(mem);
  for (auto &p : px)
    p = (p & 0xffffff) ? (p | 0xff000000) : 0;
  return px;
}
// A standard .ico with 32-bit images at several sizes.
bool writeIco(const W &file, int theme) {
  const int sizes[] = {16, 24, 32, 48, 64, 256};
  S out;
  auto put16 = [&](unsigned v) { out += char(v & 255); out += char(v >> 8 & 255); };
  auto put32 = [&](unsigned v) { put16(v & 0xffff); put16(v >> 16); };
  put16(0);
  put16(1);
  put16(6);
  unsigned offset = 6 + 16 * 6;
  vector<vector<DWORD>> images;
  for (int s : sizes) {
    images.push_back(iconPixels(theme, s));
    if (images.back().size() != size_t(s) * s)
      return false;
    unsigned mask = unsigned((s + 31) / 32 * 4) * s, size = 40 + s * s * 4 + mask;
    out += char(s >= 256 ? 0 : s);
    out += char(s >= 256 ? 0 : s);
    out += '\0';
    out += '\0';
    put16(1);
    put16(32);
    put32(size);
    put32(offset);
    offset += size;
  }
  for (int i = 0; i < 6; i++) {
    int s = sizes[i];
    put32(40);
    put32(s);
    put32(s * 2);
    put16(1);
    put16(32);
    put32(0);
    put32(s * s * 4 + (s + 31) / 32 * 4 * s);
    put32(0);
    put32(0);
    put32(0);
    put32(0);
    for (int y = s - 1; y >= 0; y--)
      out.append((const char *)&images[i][size_t(y) * s], size_t(s) * 4);
    out.append(size_t((s + 31) / 32 * 4) * s, '\0');
  }
  ofstream f(filesystem::path(file), ios::binary);
  f << out;
  return bool(f);
}
// Point Chirp's own shortcuts at the icon. Only .lnk files whose target is this program are touched.
void themeShortcuts(W exe, W location) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  vector<W> folders;
  wchar_t b[MAX_PATH];
  for (int csidl : {CSIDL_DESKTOPDIRECTORY, CSIDL_PROGRAMS, CSIDL_STARTUP})
    if (SUCCEEDED(SHGetFolderPathW(nullptr, csidl, nullptr, 0, b)))
      folders.push_back(b);
  if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, b)))
    folders.push_back(W(b) + L"\\Microsoft\\Internet Explorer\\Quick Launch\\User Pinned\\TaskBar");
  bool changed = false;
  for (auto &folder : folders) {
    error_code ec;
    for (auto &e : filesystem::directory_iterator(folder, ec)) {
      if (e.path().extension() != L".lnk")
        continue;
      IShellLinkW *link = nullptr;
      IPersistFile *file = nullptr;
      if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void **)&link)))
        continue;
      if (SUCCEEDED(link->QueryInterface(IID_IPersistFile, (void **)&file)) &&
          SUCCEEDED(file->Load(e.path().c_str(), STGM_READWRITE))) {
        wchar_t target[MAX_PATH] = {}, current[MAX_PATH] = {};
        int index = 0;
        link->GetPath(target, MAX_PATH, nullptr, 0);
        link->GetIconLocation(current, MAX_PATH, &index);
        if (_wcsicmp(target, exe.c_str()) == 0 && (_wcsicmp(current, location.c_str()) != 0 || index != 0)) {
          link->SetIconLocation(location.c_str(), 0);
          if (SUCCEEDED(file->Save(e.path().c_str(), TRUE))) {
            SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, e.path().c_str(), nullptr);
            changed = true;
          }
        }
      }
      if (file)
        file->Release();
      link->Release();
    }
  }
  if (changed)
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
  CoUninitialize();
}
void applyAppIcon() {
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  static HICON big = nullptr, small = nullptr;
  HICON nextBig = nullptr, nextSmall = nullptr;
  W location = exe;
  {
    W ico = dir + L"theme-icon-" + to_wstring(themeIndex) + L".ico";
    if (writeIco(ico, themeIndex)) {
      nextBig = (HICON)LoadImageW(nullptr, ico.c_str(), IMAGE_ICON, 48, 48, LR_LOADFROMFILE);
      nextSmall = (HICON)LoadImageW(nullptr, ico.c_str(), IMAGE_ICON, 16, 16, LR_LOADFROMFILE);
      location = ico;
    }
  }
  if (!nextBig || !nextSmall) {
    if (nextBig)
      DestroyIcon(nextBig);
    if (nextSmall)
      DestroyIcon(nextSmall);
    nextBig = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, 0);
    nextSmall = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0);
    location = exe;
  }
  for (HWND h : {app, gallery})
    if (h) {
      SendMessageW(h, WM_SETICON, ICON_BIG, (LPARAM)nextBig);
      SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)nextSmall);
    }
  icon.hIcon = nextSmall;
  if (hasTray)
    Shell_NotifyIconW(NIM_MODIFY, &icon);
  if (big)
    DestroyIcon(big);
  if (small)
    DestroyIcon(small);
  big = nextBig;
  small = nextSmall;
  thread(themeShortcuts, W(exe), location).detach();
}
