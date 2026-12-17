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
    h = FindWindowA("Chirp Circle", "Chirp Circle   /   0.2.3 Beta");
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
    edit(276, "Robin");
    CreateDirectoryW(L"C:\\Shared", nullptr);
    click(540, 499);
    edit(352, "C:\\Shared");
    PostMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(620, 423));
    HWND d = dialog("Host this Circle");
    PostMessage(d, WM_COMMAND, IDYES, 0);
    Sleep(1400);
  }
  if (mode == "copy") {
    click(117, 196);
    edit(145, "127.0.0.1");
    click(690, 161);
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
    edit(276, "Lark");
    edit(352, code);
    click(540, 423);
    Sleep(1600);
  }
  if (mode == "circle")
    click(117, 196);
  if (mode == "all") {
    click(117, 108);
    click(327, 135);
  }
  if (mode == "send") {
    click(117, 108);
    click(327, 135);
    SendMessage(h, WM_MOUSEMOVE, 0, MAKELPARAM(440, 190)); // Send appears on hover
    Sleep(300);
    click(445, 190);
  }
  if (mode == "uploads") {
    click(117, 196);
    click(970, 161);
  }
  if (mode == "rotate") {
    click(117, 196);
    PostMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(834, 161));
    PostMessage(dialog("Chirp Circle"), WM_COMMAND, IDYES, 0);
  }
  if (mode == "remove") {
    click(117, 196);
    PostMessage(h, WM_LBUTTONUP, 0, MAKELPARAM(978, 224));
    PostMessage(dialog("Chirp Circle"), WM_COMMAND, IDYES, 0);
  }
  if (mode == "check") {
    HWND p = FindWindowA("Chirp Circle", "");
    if (!p || !IsWindowVisible(p))
      return 9;
    puts("PING RECEIVED");
  }
  if (mode == "gif") {
    click(117, 108);
    click(964, 554);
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
