void restore();
struct Card;
vector<Card *> stacked;
void reflow();
RECT cardArea() {
  MONITORINFO info{sizeof info};
  HMONITOR mon = MonitorFromWindow(app, MONITOR_DEFAULTTOPRIMARY);
  RECT r{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
  if (GetMonitorInfoW(mon, &info)) {
    RECT work{};
    r = IntersectRect(&work, &info.rcMonitor, &info.rcWork) ? work : info.rcMonitor;
    if (info.dwFlags & MONITORINFOF_PRIMARY) {
      RECT primary{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
      if (IntersectRect(&work, &r, &primary))
        r = work;
    }
  }
  return r;
}
struct Card {
  HWND popup{};
  unsigned soundSerial = 0;
  W senderName, soundTitle, pingText;
  S incomingGif, from;
  bool cardWithGif = false, trayTip = false;
  unique_ptr<Movie> pingMovie;
  double began = 0, barStart = 1, barLeft = 1, position = 0;
  UINT duration = 0;
  int down = -1, hover = -1;
  void hide() {
    KillTimer(popup, 6);
    if (GetCapture() == popup)
      ReleaseCapture();
    ShowWindow(popup, SW_HIDE);
    pingMovie.reset();
    stacked.erase(remove(stacked.begin(), stacked.end(), this), stacked.end());
  }
  void loaded(const S &hash) {
    if (hash != incomingGif || !cardWithGif || pingMovie)
      return;
    pingMovie = openMovie(hash);
    // Give a GIF that arrives late its own viewing time.
    if (!pingMovie)
      return;
    barStart = barLeft;
    began = nowMs();
    pauseStart = 0;
    paused = 0;
    duration = max(duration, 5200u);
    InvalidateRect(popup, nullptr, FALSE);
  }
  int cardWidth, cardHeight, cardX, cardY;
  bool motion;
  double pauseStart = 0, paused = 0;
  void moveCard() {
    auto now = nowMs();
    auto elapsed = now - began;
    RECT rect;
    POINT pt;
    GetWindowRect(popup, &rect);
    GetCursorPos(&pt);
    if (elapsed > 250 && PtInRect(&rect, pt) && paused < 15000) {
      if (!pauseStart)
        pauseStart = now;
      auto extra = min(now - pauseStart, 15000. - paused);
      began += extra;
      paused += extra;
      pauseStart = now;
      elapsed = now - began;
    } else
      pauseStart = 0;
    if (elapsed >= duration) {
      hide();
      reflow();
      return;
    }
    double enter = clamp(elapsed / 320., 0., 1.), exit = clamp((duration - elapsed) / 200., 0., 1.);
    double ease = 1 + 2.5 * pow(enter - 1, 3) + 1.5 * pow(enter - 1, 2);
    position =
        motion ? position + (cardY - position) * (1 - exp(-max(0., now - lastMove) / 52.)) : cardY;
    lastMove = now;
    int y = lround(position + (motion ? 22 * (1 - ease) + 14 * (1 - exit) * (1 - exit) : 0));
    if (rect.top != y || rect.left != cardX)
      SetWindowPos(popup, HWND_TOPMOST, cardX, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    if (motion) {
      int opacity = int(255 * min({1., enter * 2.5, exit}));
      if (opacity != alpha)
        SetLayeredWindowAttributes(popup, 0, alpha = opacity, LWA_ALPHA);
    }
    // Decode GIF frames at their own cadence. Most ticks touch only the countdown strip.
    double nextLeft = barStart * (1. - elapsed / duration);
    bool frameDue = pingMovie && pingMovie->count > 1 && GetTickCount64() >= pingMovie->next;
    if (frameDue)
      InvalidateRect(popup, nullptr, FALSE);
    else if (abs(nextLeft - barLeft) > 1e-8) {
      RECT strip{14, cardHeight - 16, cardWidth - 14, cardHeight - 6};
      InvalidateRect(popup, &strip, FALSE);
    }
    barLeft = nextLeft;
  }
  int alpha = 255;
  double lastMove = 0;
  void start() {
    if (!popup) {
      popup = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, L"Chirp Circle", L"",
                              WS_POPUP, 0, 0, 340, 95, nullptr, nullptr, GetModuleHandleW(nullptr),
                              nullptr);
      if (!popup)
        return;
      SetWindowLongPtrW(popup, GWLP_USERDATA, (LONG_PTR)this);
    }
    down = hover = -1;
    cardWithGif = !compact && validGif(incomingGif);
    pingMovie.reset();
    if (cardWithGif && !(pingMovie = openMovie(incomingGif)))
      ensureGif(incomingGif);
    RECT r = cardArea();
    BOOL animate = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0);
    motion = animateCards && animate;
    cardWidth = cardWithGif ? 348 : 308;
    cardHeight = (cardWithGif ? 334 : 124) + (pingText.empty() ? 0 : (pingText.size() > 28 ? 50 : 29));
    cardX = r.right - cardWidth - 18;
    cardY = r.bottom - cardHeight - 18;
    pauseStart = paused = 0;
    barLeft = barStart = 1.;
    if (cardWithGif && cardHeight > r.bottom - r.top - 36) {
      cardHeight -= 210;
      cardWithGif = false;
      pingMovie.reset();
    }
    stacked.insert(stacked.begin(), this);
    reflow();
    position = cardY;
    began = lastMove = nowMs();
    SetLayeredWindowAttributes(popup, 0, alpha = motion ? 0 : 255, LWA_ALPHA);
    SetWindowRgn(popup, nullptr, FALSE);
    SetWindowPos(popup, HWND_TOPMOST, cardX, cardY + (motion ? 14 : 0), cardWidth, cardHeight,
                 SWP_NOACTIVATE);
    auto region = CreateRoundRectRgn(0, 0, cardWidth + 1, cardHeight + 1, 32, 32);
    if (!SetWindowRgn(popup, region, FALSE))
      DeleteObject(region);
    ShowWindow(popup, SW_SHOWNOACTIVATE);
    SetTimer(popup, 6, 16, nullptr);
    InvalidateRect(popup, nullptr, FALSE);
    UpdateWindow(popup);
  }
  // 4 px capsule. Fractional coverage on the rounded tip keeps subpixel motion visible.
  void paintDuration(HDC target) {
    constexpr int rows = 10;
    int w = cardWidth - 28;
    DWORD pixels[348 * rows];
    auto mix = [](COLORREF a, COLORREF b, double f) {
      auto ch = [f](int x, int y) { return DWORD(x + (y - x) * f + .5); };
      return (ch(GetRValue(a), GetRValue(b)) << 16) | (ch(GetGValue(a), GetGValue(b)) << 8) |
             ch(GetBValue(a), GetBValue(b));
    };
    double tip = 2. + (w - 4) * clamp(barLeft, 0., 1.);
    for (int row = 0; row < rows; row++) {
      double y = row + .5 - rows / 2.;
      double inset = 4. - sqrt(max(0., 4. - y * y));
      for (int x = 0; x < w; x++) {
        double track = abs(y) > 2 ? 0. : clamp(min(x + 1. - inset, w - x - inset), 0., 1.);
        double fill = min(track, clamp(tip - x + 2. - inset, 0., 1.));
        COLORREF rail = RGB(48, 82, 85);
        DWORD pixel = mix(side, rail, track);
        if (fill > 0) {
          DWORD c = mix(rail, mint, fill / track);
          pixel = mix(side, RGB((c >> 16) & 255, (c >> 8) & 255, c & 255), track);
        }
        pixels[row * w + x] = pixel;
      }
    }
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -rows;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    SetDIBitsToDevice(target, 14, cardHeight - 16, w, rows, 0, 0, 0, rows, pixels, &bi, DIB_RGB_COLORS);
  }
  void paintCard() {
    int y = cardWithGif ? 224 : 14;
    box(-1, -1, cardWidth + 2, cardHeight + 2, accent, 17);
    box(2, 2, cardWidth - 4, cardHeight - 4, side, 14);
    if (pingMovie) {
      box(9, 9, 330, 206, bg, 12);
      pingMovie->render(dc, 10, 10, 328, 205);
    } else if (cardWithGif) {
      art(10, 10, 328, 205, 0);
      bool failed = gifFailed.count(incomingGif) && !gifLoading.count(incomingGif);
      box(90, 95, 168, 36, side);
      label(90, 103, 168, failed ? L"GIF unavailable" : L"Loading GIF...", 15, ink, true, true);
    }
    logo(16, y + 4);
    label(65, y, cardWidth - 113, senderName, 18, mint, true);
    label(65, y + 24, cardWidth - 82, soundTitle, 15, dim);
    label(cardWidth - 36, y, 28, L"\u00d7", 21, dim);
    if (!pingText.empty()) {
      RECT rect{17, y + 51, cardWidth - 15, y + 99};
      auto f = CreateFontW(prompter() ? -15 : -17, 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                           uiFace());
      auto old = SelectObject(dc, f);
      SetTextColor(dc, ink);
      DrawTextW(dc, pingText.c_str(), -1, &rect, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
      SelectObject(dc, old);
      DeleteObject(f);
    }
    for (int i = 0; i < count(); i++) {
      RECT b = button(i);
      bool pressed = down == i && hover == i;
      COLORREF fill = pressed ? mint : i == 0 ? accent : hover == i ? dim : panel;
      box(b.left, b.top + pressed, b.right - b.left, 31 - pressed, fill, 8);
      label(b.left, b.top + 6 + pressed, b.right - b.left,
            i == 0             ? L"Open"
            : i == count() - 1 ? L"Dismiss"
            : i == 1           ? L"LOL"
                               : L"Love",
            14, i == 0 || hover == i ? bg : ink, true, true);
    }
    paintDuration(dc);
  }
  int count() { return from.empty() ? 2 : 4; }
  RECT button(int i) {
    int step = (cardWidth - 26) / count(), x = 16 + step * i;
    return {x, cardHeight - 54, x + step - 6, cardHeight - 23};
  }
  int hit(POINT pt) {
    int base = cardWithGif ? 224 : 14;
    if (pt.y >= base - 9 && pt.y < base + 36 && pt.x > cardWidth - 50 && pt.x < cardWidth)
      return 4;
    for (int i = 0; i < count(); i++) {
      auto b = button(i);
      if (PtInRect(&b, pt))
        return i;
    }
    RECT r{0, 0, cardWidth, cardHeight};
    return trayTip && PtInRect(&r, pt) ? 0 : -1;
  }
  LRESULT event(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER) {
      moveCard();
      return 0;
    }
    if (m == WM_MOUSEACTIVATE)
      return MA_NOACTIVATE;
    if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT) {
      POINT p;
      GetCursorPos(&p);
      ScreenToClient(h, &p);
      SetCursor(LoadCursor(nullptr, hit(p) >= 0 ? IDC_HAND : IDC_ARROW));
      return TRUE;
    }
    if (m == WM_MOUSELEAVE || m == WM_CAPTURECHANGED) {
      if (m == WM_CAPTURECHANGED)
        down = -1;
      hover = -1;
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    }
    if (m == WM_LBUTTONDOWN || m == WM_MOUSEMOVE || m == WM_LBUTTONUP) {
      int id = hit({short(LOWORD(l)), short(HIWORD(l))});
      if (hover != id) {
        hover = id;
        InvalidateRect(h, nullptr, FALSE);
      }
      if (m == WM_MOUSEMOVE) {
        TRACKMOUSEEVENT track{sizeof track, TME_LEAVE, h, 0};
        TrackMouseEvent(&track);
        return 0;
      }
      if (m == WM_LBUTTONDOWN) {
        if (id >= 0) {
          down = id;
          SetCapture(h);
          InvalidateRect(h, nullptr, FALSE);
          UpdateWindow(h);
        }
        return 0;
      }
      int pressed = down;
      down = -1;
      if (GetCapture() == h)
        ReleaseCapture();
      if (id < 0 || pressed != id)
        return 0;
      if (!from.empty() && (id == 1 || id == 2)) {
        auto it = peers.find(from);
        if (it != peers.end() && it->second.want && it->second.incoming && it->second.addr.sin_port) {
          direct(it->second, "REACT", id == 1 ? "LOL" : "Love");
          soundTitle = id == 1 ? L"LOL sent" : L"Love sent";
        } else
          soundTitle = L"Friend unavailable";
        from.clear();
        duration = 1200;
        began = nowMs();
        paused = 15000;
        barStart = barLeft;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
      }
      if (id == 4 && !trayTip && soundSerial == playSerial)
        stopAudio();
      hide();
      reflow();
      if (id == 0)
        restore();
      return 0;
    }
    if (m == WM_CLOSE) {
      hide();
      reflow();
      return 0;
    }
    if (m == WM_PAINT) {
      PAINTSTRUCT ps;
      auto d = BeginPaint(h, &ps);
      RECT r;
      GetClientRect(h, &r);
      if (h == popup && ps.rcPaint.top >= cardHeight - 16 && ps.rcPaint.bottom <= cardHeight - 6 &&
          ps.rcPaint.left >= 14 && ps.rcPaint.right <= cardWidth - 14) {
        paintDuration(d);
        EndPaint(h, &ps);
        return 0;
      }
      auto prior = dc;
      dc = CreateCompatibleDC(d);
      auto bitmap = CreateCompatibleBitmap(d, r.right, r.bottom);
      auto old = SelectObject(dc, bitmap);
      SetBkMode(dc, TRANSPARENT);
      paintCard();
      BitBlt(d, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
      SelectObject(dc, old);
      DeleteObject(bitmap);
      DeleteDC(dc);
      dc = prior;
      EndPaint(h, &ps);
      return 0;
    }
    return DefWindowProcW(h, m, w, l);
  }
};
Card pool[3];
void reflow() {
  RECT r = cardArea();
  int bottom = r.bottom - 18;
  for (size_t i = 0; i < stacked.size(); i++) {
    auto c = stacked[i];
    if (i && bottom - c->cardHeight < r.top + 8) {
      while (stacked.size() > i)
        stacked.back()->hide();
      return;
    }
    c->cardX = r.right - c->cardWidth - 18;
    c->cardY = bottom - c->cardHeight;
    bottom = c->cardY - 10;
  }
}
void closeCards() {
  while (!stacked.empty())
    stacked.back()->hide();
}
void showMovie(UINT duration, S from, bool tip) {
  if (stacked.size() == size(pool))
    stacked.back()->hide();
  for (auto &c : pool)
    if (find(stacked.begin(), stacked.end(), &c) == stacked.end()) {
      c.soundSerial = tip ? 0 : playSerial;
      c.senderName = senderName;
      c.soundTitle = soundTitle;
      c.pingText = pingText;
      c.from = from;
      c.incomingGif = incomingGif;
      c.duration = duration;
      c.trayTip = tip;
      c.start();
      break;
    }
}
void reaction(W name, S emoji) {
  senderName = name;
  soundTitle = L"Reacted with " + wide(emoji);
  pingText.clear();
  incomingGif.clear();
  if (useNative)
    notifyTray(name, soundTitle);
  else
    showMovie(3800, "", true);
}
void showTip(bool trayNotice) {
  // Do not disturb turns off every Chirp notification, including the tray notice and test alerts.
  if (quiet) {
    if (!trayNotice)
      status = "Notifications are off (Do not disturb)";
    return;
  }
  if (trayNotice && (!stacked.empty() || fullscreen()))
    return;
  if (useNative) {
    notifyTray(L"Chirp Circle",
               trayNotice ? L"Still online in the tray. Click to open." : L"Test notification");
    return;
  }
  senderName = L"Chirp Circle";
  soundTitle = trayNotice ? L"Still online in the tray" : L"Custom ping";
  pingText = trayNotice ? L"Click to open. Right-click the tray icon to quit." : L"";
  incomingGif.clear();
  showMovie(4000, "", true);
}
