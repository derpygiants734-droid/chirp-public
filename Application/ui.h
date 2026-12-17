using Action = function<void()>;
vector<pair<RECT, Action>> hits;
using namespace Gdiplus;
COLORREF bg = RGB(10, 26, 31), panel = RGB(24, 51, 57), ink = RGB(244, 249, 242),
         dim = RGB(165, 195, 192), accent = RGB(255, 199, 84), mint = RGB(96, 225, 189),
         side = RGB(15, 37, 43);
// Master Prompter: a console-style redesign drawn entirely in code with Consolas, which ships with
// Windows. It adds no image or font files to the package.
bool prompter() {
  return themeIndex == 1;
}
const wchar_t *uiFace() {
  return prompter() ? L"Consolas" : L"Segoe UI";
}
void applyFonts();
COLORREF mix(COLORREF a, COLORREF b, int k) {
  return RGB((GetRValue(a) * (10 - k) + GetRValue(b) * k) / 10,
             (GetGValue(a) * (10 - k) + GetGValue(b) * k) / 10,
             (GetBValue(a) * (10 - k) + GetBValue(b) * k) / 10);
}
void applyTheme() {
  if (prompter()) {
    bg = light ? RGB(243, 239, 226) : RGB(5, 8, 10);
    side = light ? RGB(251, 248, 238) : RGB(10, 16, 19);
    panel = light ? RGB(226, 220, 203) : RGB(19, 32, 38);
    ink = light ? RGB(24, 22, 18) : RGB(208, 255, 226);
    dim = light ? RGB(98, 90, 74) : RGB(104, 164, 132);
    mint = light ? RGB(150, 82, 0) : RGB(255, 190, 60);
    COLORREF dark[] = {RGB(57, 255, 156), mint, RGB(183, 167, 255), RGB(255, 152, 164)};
    COLORREF day[] = {RGB(163, 42, 28), mint, RGB(92, 62, 181), RGB(171, 39, 76)};
    accent = light ? day[paletteIndex] : dark[paletteIndex];
    return;
  }
  bg = light ? RGB(239, 246, 245) : RGB(10, 26, 31);
  side = light ? RGB(255, 255, 255) : RGB(15, 37, 43);
  panel = light ? RGB(218, 232, 231) : RGB(24, 51, 57);
  ink = light ? RGB(15, 37, 43) : RGB(244, 249, 242);
  dim = light ? RGB(67, 97, 100) : RGB(165, 195, 192);
  mint = light ? RGB(0, 112, 91) : RGB(96, 225, 189);
  COLORREF dark[] = {RGB(255, 199, 84), mint, RGB(183, 167, 255), RGB(255, 152, 164)};
  COLORREF day[] = {RGB(146, 82, 0), mint, RGB(92, 62, 181), RGB(171, 39, 76)};
  accent = light ? day[paletteIndex] : dark[paletteIndex];
}
HDC dc;
POINT cursor{-1, -1};
Color color(COLORREF c, int a = 255) {
  return Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}
void box(int x, int y, int w, int h, COLORREF c, int r = 9) {
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  if (prompter())
    r = min(r, 2);
  SolidBrush b(color(c));
  GraphicsPath p;
  int d = min({2 * r, w, h});
  if (d < 2) {
    g.FillRectangle(&b, x, y, w, h);
    return;
  }
  p.AddArc(x, y, d, d, 180, 90);
  p.AddArc(x + w - d, y, d, d, 270, 90);
  p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  p.AddArc(x, y + h - d, d, d, 90, 90);
  p.CloseFigure();
  g.FillPath(&b, &p);
}
void label(int x, int y, int w, W s, int size = 16, COLORREF col = ink, bool bold = false,
           bool center = false) {
  int px = prompter() ? max(10, size * 9 / 10) : size; // Consolas runs wider than Segoe UI
  HFONT f = CreateFontW(-px, 0, 0, 0, bold || size >= 21 ? 700 : 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                        CLEARTYPE_QUALITY, 0, uiFace());
  auto old = SelectObject(dc, f);
  SetTextColor(dc, col);
  RECT r{x, y, x + w, y + size + 12};
  DrawTextW(dc, s.c_str(), -1, &r,
            DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (center ? DT_CENTER : 0));
  SelectObject(dc, old);
  DeleteObject(f);
}
void btn(int x, int y, int w, W s, Action f, bool active = false) {
  RECT r{x, y, x + w, y + 38};
  bool hover = PtInRect(&r, cursor);
  if (prompter()) {
    // Outlined console keys; active keys are solid.
    box(x, y, w, 38, active ? (hover ? mint : accent) : hover ? accent : mix(panel, ink, 3));
    if (!active)
      box(x + 1, y + 1, w - 2, 36, hover ? mix(panel, accent, 1) : panel);
    label(x + 3, y + 10, w - 6, s, 15, active ? bg : hover ? accent : ink, true, true);
    hits.push_back({r, f});
    return;
  }
  box(x, y, w, 38,
      active  ? (hover ? mint : accent)
      : light ? (hover ? RGB(186, 216, 214) : RGB(205, 224, 222))
              : (hover ? RGB(53, 92, 98) : RGB(35, 66, 73)));
  label(x + 3, y + 9, w - 6, s, 15, active ? bg : ink, true, true);
  hits.push_back({r, f});
}
void art(int x, int y, int w, int h, int i) {
  COLORREF palette[] = {RGB(255, 204, 90),  RGB(87, 235, 181),  RGB(255, 137, 106),
                        RGB(100, 198, 244), RGB(215, 235, 122), RGB(253, 158, 181)};
  auto hue = prompter() ? mix(accent, palette[i % 6], 3) : palette[i % 6];
  box(x, y, w, h,
      prompter() ? mix(bg, hue, 1)
                 : RGB(GetRValue(hue) / 6 + 12, GetGValue(hue) / 6 + 26, GetBValue(hue) / 6 + 32),
      13);
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  int bars = w / 6;
  for (int j = 0; j < bars; j++) {
    double t = (j + .5) / bars;
    double phase = t * 6.283185;
    double ripple = abs(sin(phase * (2.1 + .23 * i) + .91 * i + .4 * sin(phase * 3)));
    double value = .08 + (.28 + .64 * ripple) * (.65 + .35 * cos(phase * (1.7 + i * .14) + i)) *
                             pow(sin(t * 3.14159), .52);
    float length = float(value * h * .84);
    Pen pen(color(hue, 150 + int(105 * ripple)), 3.1f);
    pen.SetStartCap(prompter() ? LineCapFlat : LineCapRound);
    pen.SetEndCap(prompter() ? LineCapFlat : LineCapRound);
    float px = float(x + 5 + t * (w - 10));
    g.DrawLine(&pen, px, float(y + h * .5 - length * .5), px, float(y + h * .5 + length * .5));
  }
}
// The Master Prompter mark: a console window with a prompt and cursor, drawn rather than shipped.
void prompterIcon(int x, int y, int s) {
  box(x, y, s, s, accent, 2);
  box(x + 2, y + 2, s - 4, s - 4, bg, 1);
  box(x + 2, y + 2, s - 4, max(3, s / 7), mix(bg, accent, 3), 1);
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  Pen pen(color(accent), max(2.f, s / 14.f));
  pen.SetLineJoin(LineJoinMiter);
  float u = s / 12.f;
  PointF chevron[] = {{x + 3 * u, y + 5 * u}, {x + 5.4f * u, y + 7 * u}, {x + 3 * u, y + 9 * u}};
  g.DrawLines(&pen, chevron, 3);
  box(int(x + 6.4f * u), int(y + 8.4f * u), int(3.2f * u), max(2, int(u * .8f)), mint, 0);
}
void scanlines() {
  auto t = [](int a, int b) { return a + (b - a) * 5 / 100; };
  auto brush = CreateSolidBrush(RGB(t(GetRValue(bg), GetRValue(ink)), t(GetGValue(bg), GetGValue(ink)),
                                    t(GetBValue(bg), GetBValue(ink))));
  for (int y = 0; y < 686; y += 4) {
    RECT r{0, y, 1080, y + 1};
    FillRect(dc, &r, brush);
  }
  DeleteObject(brush);
}
// A small padlock, drawn in code.
void lockIcon(int x, int y, COLORREF c) {
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  Pen pen(color(c), 3.f);
  g.DrawArc(&pen, x + 7, y + 2, 16, 18, 180, 180);
  g.DrawLine(&pen, x + 7, y + 11, x + 7, y + 15);
  g.DrawLine(&pen, x + 23, y + 11, x + 23, y + 15);
  box(x + 3, y + 14, 24, 18, c, 4);
  box(x + 13, y + 19, 4, 8, bg, 2);
}
int popup(vector<W> options) {
  auto menu = CreatePopupMenu();
  for (size_t i = 0; i < options.size(); i++)
    AppendMenuW(menu, MF_STRING, i + 1, options[i].c_str());
  POINT pt;
  GetCursorPos(&pt);
  int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, app, nullptr);
  DestroyMenu(menu);
  return choice;
}
// Status colors stay the same in every theme: green online, amber away, red busy.
COLORREF statusColor(char p) {
  return p == 'A' ? RGB(245, 170, 40) : p == 'B' ? RGB(235, 80, 80) : RGB(60, 200, 120);
}
void logo(int x, int y) {
  if (prompter()) {
    prompterIcon(x, y, 36);
    return;
  }
  static auto bird = (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 48,
                                       48, LR_DEFAULTCOLOR);
  DrawIconEx(dc, x, y, bird, 36, 36, 0, nullptr, DI_NORMAL);
}
void showTip(bool);
void updateMini() {
  if (!mini)
    return;
  bool show = page == 0 && !selectedGif.empty();
  KillTimer(mini, 1);
  miniMovie.reset();
  if (show && filesystem::exists(gifFile(selectedGif)))
    miniMovie = make_unique<Movie>(selectedGif);
  MoveWindow(fields[4], 418, 538, show ? 177 : 300, 35, TRUE);
  ShowWindow(mini, show ? SW_SHOWNOACTIVATE : SW_HIDE);
  if (show) {
    SetTimer(mini, 1, 100, nullptr);
    InvalidateRect(mini, nullptr, FALSE);
  }
  InvalidateRect(app, nullptr, FALSE);
}
LRESULT miniProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_TIMER) {
    if (IsWindowVisible(h) && miniMovie)
      InvalidateRect(h, nullptr, FALSE);
    return 0;
  }
  if (m == WM_LBUTTONUP) {
    if (LOWORD(l) >= 84 && HIWORD(l) < 26) {
      selectedGif.clear();
      updateMini();
    } else
      showGallery();
    return 0;
  }
  if (m != WM_PAINT)
    return DefWindowProcW(h, m, w, l);
  PAINTSTRUCT ps;
  auto dest = BeginPaint(h, &ps);
  auto previous = dc;
  dc = CreateCompatibleDC(dest);
  auto bm = CreateCompatibleBitmap(dest, 108, 64);
  auto old = SelectObject(dc, bm);
  SetBkMode(dc, TRANSPARENT);
  box(-10, -10, 130, 85, bg);
  box(0, 0, 108, 64, accent);
  if (miniMovie)
    miniMovie->render(dc, 3, 3, 102, 58);
  else
    label(6, 23, 85, L"Loading...", 13);
  box(85, 2, 21, 21, side, 10);
  label(85, 3, 21, L"\u00d7", 15, ink, true, true);
  BitBlt(dest, 0, 0, 108, 64, dc, 0, 0, SRCCOPY);
  SelectObject(dc, old);
  DeleteObject(bm);
  DeleteDC(dc);
  dc = previous;
  EndPaint(h, &ps);
  return 0;
}
void navigate(int p) {
  page = p;
  updateMini();
  for (int i = 0; i < 7; i++)
    ShowWindow(fields[i], (i == 0   ? (p == 4 || p == 2)
                           : i == 1 ? p == 4
                           : i == 2 ? false
                           : i == 3 ? p == 1 && hostMode
                           : i == 4 ? p == 0
                                    : p == 3)
                              ? SW_SHOW
                              : SW_HIDE);
  if (p == 4 || p == 2) {
    MoveWindow(fields[0], p == 4 ? 319 : 285, p == 4 ? 245 : 163, p == 4 ? 442 : 410, 34, TRUE);
    SetFocus(fields[0]);
  }
  InvalidateRect(app, nullptr, FALSE);
}
int hoverSound(POINT p) {
  int x = p.x - 273, y = p.y - 165;
  return page == 0 && x >= 0 && x < 786 && y >= 0 && y < 360 && x % 262 < 244 && y % 180 < 164
             ? y / 180 * 3 + x / 262
             : -1;
}
void draw() {
  hits.clear();
  box(-20, -20, 1200, 800, bg);
  if (prompter())
    scanlines();
  if (page == 4) {
    if (creating) {
      box(245, 35, 590, 616, side, 23);
      art(262, 52, 556, 82, 1);
      logo(319, 153);
      label(369, 151, 400, L"Create a Circle", 30);
      label(319, 216, 442, L"Display name", 16, dim, true);
      label(319, 307, 442, L"Shared folder", 16, dim, true);
      btn(319, 409, 155, L"Browse...", chooseFolder);
      btn(485, 409, 276, L"Start hosting", confirmFolder, true);
      label(319, 476, 450, L"Only media in Sounds and GIFs will be shared.", 16, dim);
      btn(319, 518, 442, L"Back to join", [] {
        creating = false;
        SetWindowTextW(fields[1], L"");
        status = "Paste your Circle invite";
      });
      label(260, 601, 560, wide(status), 15, mint, true, true);
      return;
    }
    box(245, 35, 590, 616, side, 23);
    art(262, 52, 556, 82, 1);
    logo(319, 153);
    label(369, 151, 400, L"Chirp Circle", 31);
    label(319, 216, 442, L"Display name", 16, dim, true);
    label(319, 307, 442, L"Circle invite", 16, dim, true);
    btn(319, 409, 442, busy ? L"Connecting..." : L"Join and sync", joinCircle, true);
    label(319, 466, 442, L"or", 15, dim, false, true);
    btn(319, 503, 442, L"Create a Circle", [] {
      creating = true;
      SetWindowTextW(fields[1], L"");
      status = "Choose a dedicated folder";
    });
    label(275, 559, 530, L"Hosts choose a folder and share an invite with friends.", 16, dim, false,
          true);
    label(266, 601, 548, wide(status), 15, mint, true, true);
    return;
  }
  box(-16, -15, 251, 730, side);
  logo(24, 26);
  label(69, 30, 161, L"Chirp Circle", 23, ink);
  label(25, 104, 175, L"MENU", 13, dim, true);
  for (int i = 0; i < 3; i++)
    btn(
        18, 132 + i * 49, 198, vector<W>{L"Sound library", L"My Circle", L"Settings"}[i],
        [i] { navigate(i); }, page == i || (i == 2 && page == 5));
  label(25, 314, 185, L"ONLINE NOW", 13, dim, true);
  int online = 0;
  for (auto &p : people)
    if (p.state == 'O' && online < 4) {
      int y = 352 + online++ * 36;
      char pr = peers[p.code].presence;
      box(26, y + 5, 9, 9, statusColor(pr));
      label(46, y, 164, wide(p.label), 16);
    }
  if (!online) {
    label(25, 350, 188, L"No friends online", 16, dim);
    label(25, 377, 193, L"See My Circle", 15, dim);
  }
  box(16, 510, 202, 150, panel, 15);
  label(30, 527, 96, wide(username), 18, ink, true);
  btn(128, 519, 84, presenceName(myPresence) + L" \u25be", [] {
    int n = popup({L"Online", L"Away", L"Busy", L"Invisible (appear offline)"});
    if (n) {
      setPresence("OABI"[n - 1]);
      status = "Status: " + narrow(presenceName(myPresence));
    }
  });
  label(30, 560, 175, hostMode ? L"CIRCLE HOST" : L"CIRCLE MEMBER", 12, dim, true);
  label(30, 579, 182, ready ? L"Online" : L"Reconnecting", 17, mint, true);
  btn(29, 609, 175, hostMode ? L"Manage Circle" : L"My Circle", [] { navigate(1); });
  label(272, 30, 600,
        W(prompter() ? L"> " : L"") +
            vector<W>{L"Sound library", L"My Circle", L"Settings", L"Trim clip", L"",
                      L"Privacy & network"}[page],
        33);
  box(276, 84, 9, 9, ready ? mint : RGB(244, 179, 94));
  label(297, 78, 560, wide(status), 15, dim);
  if (page == 0) {
    btn(883, 36, 158, L"+   Add sound", upload, true);
    vector<Item> shown;
    for (auto &t : clips)
      if (!onlyPins || pinned(t.code))
        shown.push_back(t);
    if (offset >= (int)shown.size())
      offset = max(0, ((int)shown.size() - 1) / 6 * 6);
    btn(
        273, 116, 145, L"Favorites",
        [] {
          onlyPins = true;
          offset = 0;
        },
        onlyPins);
    btn(
        428, 116, 149, L"All sounds  " + to_wstring(clips.size()),
        [] {
          onlyPins = false;
          offset = 0;
        },
        !onlyPins);
    if (shown.empty()) {
      label(273, 273, 768, L"Favorite some sounds", 25, ink, true, true);
      label(273, 314, 768, L"Choose All sounds, hover over a sound, then click Pin.", 17, dim, false,
            true);
    }
    if (shown.size() > 6) {
      btn(879, 116, 76, L"Back", [] { offset = max(0, offset - 6); });
      btn(965, 116, 76, L"Next", [n = shown.size()] {
        if (offset + 6 < (int)n)
          offset += 6;
      });
    }
    for (int i = 0; i < 6 && offset + i < (int)shown.size(); i++) {
      auto t = shown[offset + i];
      int x = 273 + i % 3 * 262, y = 165 + i / 3 * 180;
      box(x, y, 244, 164, panel, 15);
      art(x + 8, y + 8, 228, 67, offset + i);
      if (hoverSound(cursor) == i)
        btn(
            x + 178, y + 10, 55, pinned(t.code) ? L"Unpin" : L"Pin", [t] { pinItem(t.code); },
            pinned(t.code));
      label(x + 14, y + 80, 215, wide(t.label), 18, ink, true);
      if (!t.by.empty())
        label(x + 14, y + 99, 215, L"by " + wide(t.by), 12, dim);
      hits.push_back({{x, y, x + 244, y + 108}, [t] { play(t.code); }});
      btn(x + 11, y + 113, 104, L"Play", [t] { play(t.code); });
      btn(x + 126, y + 113, 106, L"Send", [t] { ping(t.code); }, true);
    }
    btn(730, 535, 151, L"Preview ping", [] {
      for (auto &t : clips)
        if (t.code == previewCode) {
          senderName = wide(username);
          soundTitle = wide(t.label);
          pingText = field(4);
          incomingGif = selectedGif;
          play(t.code, senderName + L" / " + soundTitle + L"  " + pingText);
          return;
        }
      status = "Play a sound to select it";
    });
    btn(891, 535, 146, selectedGif.empty() ? L"GIF library" : L"Change GIF", showGallery,
        !selectedGif.empty());
    label(274, 546, 182, L"Ping message", 16, dim, true);
  } else if (page == 1) {
    if (hostMode) {
      label(274, 117, 330, L"Host address", 14, dim, true);
      btn(567, 143, 158, L"Copy invite", copyInvite, true);
      btn(735, 143, 146, L"New invite", [] { rotateInvite(); });
      btn(
          892, 143, 148, uploads ? L"Uploads: On" : L"Uploads: Off",
          [] {
            lock_guard<mutex> guard(memberLock);
            uploads = !uploads;
            put(L"uploads", uploads ? L"1" : L"0");
          },
          uploads);
    } else
      label(274, 149, 754, L"Choose who receives your pings and adjust their volume.", 17, dim);
    if (people.empty()) {
      art(275, 231, 762, 132, 1);
      label(275, 395, 768, hostMode ? L"Invite your first friend" : L"Waiting for your Circle", 25);
      label(275, 439, 760,
            hostMode ? L"Copy your invite above. Keep Chirp Circle running to host."
                     : L"Reconnect automatically when your host comes online.",
            17, dim);
    }
    for (int j = 0; j < 5 && first + j < (int)people.size(); j++) {
      auto p = people[first + j];
      int y = 208 + 60 * j;
      label(274, y + 7, 195, wide(p.label), 18, ink, true);
      char pr = peers[p.code].presence;
      label(469, y + 8, 105,
            p.state == 'O'   ? presenceName(pr)
            : p.state == 'R' ? L"Request"
            : p.state == 'P' ? L"Pending"
                             : L"Offline",
            16,
            p.state != 'O' ? dim : statusColor(pr));

      if (p.state == 'O' || p.state == 'F') {
        btn(
            577, y, 95, excluded.count(p.code) ? L"Select" : L"Selected",
            [p] {
              if (!excluded.erase(p.code))
                excluded.insert(p.code);
            },
            !excluded.count(p.code));
        for (int step : {-10, 10})
          btn(step < 0 ? 680 : 775, y, 34, step < 0 ? L"-" : L"+", [p, step] {
            put(wide("gain" + p.code), to_wstring(clamp(gain(p.code) + step, 0, 100)));
          });
        label(715, y + 10, 59, to_wstring(gain(p.code)) + L"%", 15, mint, true, true);
        btn(818, y, 96, muted.count(p.code) ? L"Unmute" : L"Mute", [p] {
          if (!muted.erase(p.code))
            muted.insert(p.code);
          put(wide("mute" + p.code), muted.count(p.code) ? L"1" : L"0");
        });
      }
      if (hostMode)
        btn(924, y, 110, L"Remove", [id = peers[p.code].pub] { rotateInvite(id); });
    }
    btn(274, 524, 156, hostMode ? L"End Circle" : L"Leave Circle", leaveCircle);
    if (hostMode)
      btn(442, 524, 167, L"Open folder",
          [] { ShellExecuteW(app, L"open", root.c_str(), nullptr, nullptr, SW_SHOW); });
    btn(621, 524, 156, L"Sync now", [] {
      revision.clear();
      syncboard();
    });
    if (people.size() > 5) {
      btn(840, 524, 90, L"Back", [] { first = max(0, first - 5); });
      btn(940, 524, 90, L"Next", [] {
        if (first + 5 < (int)people.size())
          first += 5;
      });
    }
  } else if (page == 2) {
    box(270, 119, 770, 112, panel, 14);
    label(285, 133, 350, L"Display name", 16, dim, true);
    btn(
        754, 160, 253, L"Save profile",
        [] {
          auto s = safe(field(0)).substr(0, 24);
          if (!s.empty()) {
            username = s;
            put(L"name", wide(s));
            status = "Profile saved";
          }
        },
        true);
    label(273, 248, 240, L"Appearance", 20, ink, true);
    // Theme picker. Master Prompter has its own icon, drawn in its own colors.
    btn(520, 240, 200, L"Classic", [] {
      themeIndex = 0;
      put(L"theme", L"0");
      applyTheme();
      applyFonts();
      closeCards();
    }, !prompter());
    {
      RECT r{732, 236, 1036, 282};
      bool on = prompter(), hover = PtInRect(&r, cursor);
      auto keep = make_tuple(bg, accent, mint, themeIndex);
      themeIndex = 1;
      bg = light ? RGB(243, 239, 226) : RGB(5, 8, 10);
      accent = light ? RGB(163, 42, 28) : RGB(57, 255, 156);
      mint = light ? RGB(150, 82, 0) : RGB(255, 190, 60);
      box(732, 236, 304, 46, on || hover ? accent : mix(bg, accent, 3));
      box(734, 238, 300, 42, bg);
      prompterIcon(742, 241, 36);
      label(788, 248, 240, L"Master Prompter", 17, accent, true);
      tie(bg, accent, mint, themeIndex) = keep;
      hits.push_back({r, [] {
                        themeIndex = 1;
                        put(L"theme", L"1");
                        applyTheme();
                        applyFonts();
                        closeCards();
                      }});
    }
    btn(273, 285, 169, light ? L"Light mode" : L"Dark mode", [] {
      light = !light;
      put(L"light", light ? L"1" : L"0");
      applyTheme();
      closeCards();
      InvalidateRect(fields[0], nullptr, TRUE);
    });
    for (int i = 0; i < 4; i++)
      btn(
          454 + i * 148, 285, 138, vector<W>{prompter() ? L"Phosphor" : L"Honey", prompter() ? L"Amber" : L"Mint", L"Iris", L"Rose"}[i],
          [i] {
            paletteIndex = i;
            put(L"accent", to_wstring(i));
            applyTheme();
            closeCards();
          },
          i == paletteIndex);
    btn(273, 352, 212, L"Sync Soundboard", [] {
      status = "Syncing...";
      revision.clear();
      syncboard();
    });
    btn(504, 352, 225, L"Check for updates", [] {
      // No default publisher or remote executable source in the standalone beta.
      constexpr auto releases = L"";
      if (*releases)
        ShellExecuteW(app, L"open", releases, nullptr, nullptr, SW_SHOW);
      else
        MessageBoxW(app,
                    L"Chirp Circle 0.2.0 Beta. This build has no release feed. Install updates "
                    L"manually from your trusted publisher.",
                    L"Updates", MB_OK);
    });
    label(273, 425, 220, L"Notifications", 20, ink, true);
    btn(504, 421, 245, L"Privacy & network", [] { navigate(5); });
    btn(
        765, 352, 271, autoQuiet ? L"Fullscreen DND: On" : L"Fullscreen DND: Off",
        [] {
          autoQuiet = !autoQuiet;
          put(L"fullscreen", autoQuiet ? L"1" : L"0");
        },
        autoQuiet);
    btn(
        765, 421, 271, animateCards ? L"Animations: On" : L"Animations: Off",
        [] {
          animateCards = !animateCards;
          put(L"motion", animateCards ? L"1" : L"0");
        },
        animateCards);
    btn(
        765, 483, 271,
        useNative ? L"Style: Windows"
        : compact ? L"Style: Compact"
                  : L"Style: Chirp",
        [] {
          if (useNative) {
            useNative = false;
            compact = false;
          } else if (compact) {
            compact = false;
            useNative = true;
          } else
            compact = true;
          put(L"compact", compact ? L"1" : L"0");
          put(L"systemAlerts", useNative ? L"1" : L"0");
          closeCards();
        },
        true);
    btn(273, 483, 210, L"Send test alert", [] { showTip(false); });
    btn(504, 483, 245, L"Windows notifications",
        [] { ShellExecuteW(app, L"open", L"ms-settings:notifications", nullptr, nullptr, SW_SHOW); });
    label(274, 544, 750,
          L"Do not disturb turns off every Chirp notification. Fullscreen DND only during games.", 15,
          dim);
  } else if (page == 5) {
    // Plain-language summary of everything Chirp does on the network. Keep it true to the code:
    // the app only talks to the Circle host from the invite (TCP 49317) and to Circle members (UDP).
    label(274, 112, 760, L"What Chirp sends, where it goes, and what stays with you.", 17, dim);
    struct Point {
      W title, text;
    };
    vector<Point> points = {
        {L"No accounts. No company servers.",
         L"Nothing goes to the makers of Chirp. No sign-in, tracking, ads or analytics."},
        {hostMode ? L"Your PC is the Circle" : L"Your Circle lives on a friend's PC",
         hostMode ? L"Friends connect to this PC on port 49317. Shared sounds stay in your folder."
                  : L"Chirp only connects to the host in your invite, on port 49317."},
        {L"Only people with the invite get in",
         L"The host can make a new invite or remove someone at any time."},
        {L"Everything is encrypted",
         L"Pings and library syncs are locked between your PC and your friends' PCs."},
        {L"What your Circle can see",
         L"Your name, a random ID made on this PC, your status and your address for pings."},
        {L"Your data stays on this PC",
         L"Profile and downloads stay in AppData\\Local\\ChirpCircle, even after uninstalling."}};
    for (size_t i = 0; i < points.size(); i++) {
      int x = 270 + int(i % 2) * 388, y = 148 + int(i / 2) * 128;
      box(x, y, 378, 116, panel, 14);
      lockIcon(x + 16, y + 18, i == 0 ? accent : mint);
      label(x + 58, y + 18, 306, points[i].title, 16, ink, true);
      HFONT f = CreateFontW(prompter() ? -14 : -15, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                            CLEARTYPE_QUALITY, 0, uiFace());
      auto old = SelectObject(dc, f);
      SetTextColor(dc, dim);
      RECT r{x + 58, y + 46, x + 364, y + 108};
      DrawTextW(dc, points[i].text.c_str(), -1, &r, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
      SelectObject(dc, old);
      DeleteObject(f);
    }
    label(274, 540, 560, L"If a network blocks direct pings, Chirp does not reroute them.", 14, dim);
    label(274, 562, 560, L"Shared sounds go to the host. Removed members keep copies they downloaded.", 14,
          dim);
    btn(890, 545, 146, L"Back", [] { navigate(2); });
  } else {
    label(275, 144, 755, filesystem::path(source).filename().wstring(), 22);
    label(275, 207, 270, L"Start in seconds", 16, dim);
    label(647, 207, 350, L"Length in seconds (up to 10)", 16, dim);
    btn(275, 317, 210, L"Preview selection", [] {
      if (trimming)
        return;
      S r = trimRoute();
      if (r.empty()) {
        status = "Check start and length (up to 10 s)";
        return;
      }
      selection.clear();
      trimming = true;
      status = "Preparing preview...";
      job(r, readfile(source));
    });
    btn(
        505, 317, 195, L"Share selection",
        [] {
          if (trimming || selection.empty() || previewRoute != trimRoute()) {
            status = "Preview this selection first";
            return;
          }
          job("upload/" + safe(filesystem::path(source).stem().wstring()).substr(0, 28),
              move(selection));
          navigate(0);
          status = "Sharing...";
          onlyPins = false;
          offset = 0;
        },
        true);
    btn(722, 317, 112, L"Cancel", [] {
      navigate(0);
      stop();
    });
    label(275, 411, 768,
          L"Preview stays on this device. Only your selection is shared with the Circle.", 16, dim);
    if (!selection.empty())
      label(275, 465, 700,
            L"Preview length   " + to_wstring((selection.size() - 44) / 88200.) + L" seconds", 18,
            mint);
  }
  box(260, 597, 795, 66, side, 15);
  label(277, 619, 126, L"Volume " + to_wstring(volume) + L"%", 16, ink, true);
  for (int i : {-1, 1})
    btn(i < 0 ? 410 : 465, 611, 44, i < 0 ? L"-" : L"+", [i] {
      volume = clamp(volume + i * 10, 0, 100);
      put(L"volume", to_wstring(volume));
    });
  btn(
      545, 611, 223, quiet ? L"Do not disturb: On" : L"Do not disturb: Off",
      [] {
        quiet = !quiet;
        put(L"quiet", quiet ? L"1" : L"0");
        if (quiet)
          stop();
      },
      quiet);
  btn(824, 611, 211, L"Stop    Ctrl + Alt + S", stop, true);
}
