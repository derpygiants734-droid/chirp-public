// UI checks for disposable profiles on an isolated virtual desktop.
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <cstdio>
#include <fstream>
using namespace std;
int main(int argc, char **argv) {
  if (argc < 2)
    return 1;
  string mode = argv[1];
  HWND h = nullptr;
  for (int i = 0; !h && i < 160; i++) {
    h = FindWindowA("Chirp Circle", "Chirp Circle   /   0.2.0 Beta");
    Sleep(100);
  }
  if (!h)
    return 2;
  auto click = [&](int x, int y) {
    SendMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    Sleep(300);
  };
  auto edit = [&](int y, string text) {
    HWND e = 0;
    while ((e = FindWindowExA(h, e, "Edit", 0)))
      if (IsWindowVisible(e)) {
        RECT r;
        GetWindowRect(e, &r);
        POINT p{r.left, r.top};
        ScreenToClient(h, &p);
        if (abs(p.y - y) < 6) {
          SetWindowTextA(e, text.c_str());
          return;
        }
      }
    printf("edit missing %d\n", y);
    ExitProcess(3);
  };
  auto dialog = [&](const char *title) {
    HWND d = 0;
    for (int i = 0; i < 50 && !d; i++) {
      Sleep(100);
      d = FindWindowA("#32770", title);
    }
    if (!d)
      ExitProcess(4);
    return d;
  };
  if (mode == "host") {
    edit(245, "Robin");
    CreateDirectoryW(L"C:\\Shared", nullptr);
    click(510, 519);
    edit(337, "C:\\Shared");
    PostMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(530, 430));
    HWND d = dialog("Host this Circle");
    PostMessage(d, WM_COMMAND, IDYES, 0);
    Sleep(1400);
  }
  if (mode == "copy") {
    click(90, 198);
    edit(145, "127.0.0.1");
    click(640, 159);
    if (!OpenClipboard(h))
      return 5;
    auto mem = GetClipboardData(CF_TEXT);
    if (!mem)
      return 6;
    string code = (char *)GlobalLock(mem);
    GlobalUnlock(mem);
    CloseClipboard();
    if (code.find("CC1:") != 0 || argc < 3)
      return 7;
    ofstream(argv[2]) << code;
  }
  if (mode == "join") {
    if (argc < 3)
      return 8;
    string code;
    ifstream(argv[2]) >> code;
    edit(245, "Lark");
    edit(337, code);
    click(450, 430);
    Sleep(1600);
  }
  if (mode == "circle")
    click(90, 198);
  if (mode == "all") {
    click(90, 147);
    click(487, 134);
  }
  if (mode == "send") {
    click(90, 147);
    click(487, 134);
    click(437, 296);
  }
  if (mode == "uploads") {
    click(90, 198);
    click(970, 161);
  }
  if (mode == "rotate") {
    click(90, 198);
    PostMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(777, 161));
    PostMessage(dialog("Chirp Circle"), WM_COMMAND, IDYES, 0);
  }
  if (mode == "remove") {
    click(90, 198);
    PostMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(968, 224));
    PostMessage(dialog("Chirp Circle"), WM_COMMAND, IDYES, 0);
  }
  if (mode == "check") {
    HWND p = FindWindowA("Chirp Circle", "");
    if (!p || !IsWindowVisible(p))
      return 9;
    puts("PING RECEIVED");
  }
  if (mode == "gif") {
    click(90, 147);
    click(940, 551);
    Sleep(1800);
  }
  if (mode == "quit") {
    DWORD pid;
    GetWindowThreadProcessId(h, &pid);
    auto proc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    TerminateProcess(proc, 0);
    CloseHandle(proc);
  }
  return 0;
}
