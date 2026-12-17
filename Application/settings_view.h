void applyLook(int i) {
  themeIndex = i;
  put(L"style", to_wstring(i));
  paletteIndex = 0;
  put(L"accent", L"0");
  applyTheme();
  applyFonts();
  closeCards();
  applyAppIcon();
}
void settingsView() {
  const vector<W> sections = {L"Profile", L"Appearance", L"Notifications", L"Sync & Privacy"};
  for (int i = 0; i < 4; i++)
    btn(274 + 193 * i, 119, 184, sections[i], [i] {
      section = i;
      navigate(2);
    }, section == i);
  box(274, 178, 763, 387, side, 16);
  auto row = [](int i, W title, W note) {
    int y = 199 + i * 86;
    label(297, y + 3, 430, title, 18, ink, true);
    label(297, y + 32, 450, note, 15, dim);
    if (i < 3)
      box(297, y + 69, 715, 1, panel, 0);
  };
  if (section == 0) {
    label(297, 207, 350, L"Display name", 17, ink, true);
    btn(748, 246, 242, L"Save profile", [] {
      auto s = safe(field(0)).substr(0, 24);
      if (!s.empty()) {
        username = s;
        put(L"name", wide(s));
        status = "Profile saved";
      }
    }, true);
    if (hostMode) {
      row(2, L"You host this Circle", L"Friends join with your invite. Keep Chirp open or in the tray.");
      btn(758, 380, 232, L"Copy invite", copyInvite);
    } else {
      row(2, L"Your Circle", L"Hosted at " + wide(server) + L". Only that PC receives your requests.");
      btn(758, 380, 232, L"My Circle", [] { navigate(1); });
    }
    row(3, L"Your library", L"Favorites, combos, packs and history stay on this PC.");
  } else if (section == 1) {
    label(297, 201, 376, L"Theme", 18, ink, true);
    btn(813, 190, 191, light ? L"Light mode" : L"Dark mode", [] {
      light = !light;
      put(L"light", light ? L"1" : L"0");
      applyTheme();
      closeCards();
      InvalidateRect(fields[0], nullptr, TRUE);
    });
    for (int i = 0; i < (int)themeNames.size(); i++) {
      int x = 298 + i * 144, y = 238;
      box(x, y, 135, 78, i == themeIndex ? accent : panel, 12);
      box(x + 2, y + 2, 131, 74, themeColor(i, 0), 10);
      // Each card shows its own icon and name in its own colors, whatever theme is active.
      auto keepBg = bg, keepAccent = accent, keepMint = mint;
      bg = themeColor(i, 0);
      accent = themeColor(i, 3);
      mint = themeColor(i, 6);
      themeIcon(i, x + 10, y + 20, 38);
      if (i == 0) {
        label(x + 56, y + 16, 76, L"Master", 15, accent, true);
        label(x + 56, y + 38, 76, L"Prompter", 15, accent, true);
      } else
        label(x + 56, y + 28, 76, themeNames[i], 16, accent, true);
      bg = keepBg;
      accent = keepAccent;
      mint = keepMint;
      hits.push_back({{x, y, x + 135, y + 78}, [i] { applyLook(i); }});
    }
    label(297, 330, 280, L"Tint", 17, ink, true);
    for (int i = 0; i < (int)tintNames.size(); i++) {
      int x = 297 + i * 103, y = 362;
      RECT r{x, y, x + 97, y + 40};
      bool on = i == tintIndex, hover = PtInRect(&r, cursor);
      box(x, y, 97, 40, on ? accent : hover ? mix(panel, accent, 3) : panel);
      if (!on)
        box(x + 1, y + 1, 95, 38, hover ? mix(panel, accent, 1) : panel);
      // Swatch: the tint's backdrop with its old accent in the corner (None shows the theme's own).
      box(x + 9, y + 11, 18, 18, mix(ink, bg, 6));
      box(x + 10, y + 12, 16, 16, i ? tintColor(i, 0) : themeColor(themeIndex, 0));
      box(x + 16, y + 18, 8, 8, i ? tintColor(i, 3) : themeColor(themeIndex, 3));
      label(x + 32, y + 11, 62, tintNames[i], 13, on ? bg : ink, true);
      hits.push_back({r, [i] {
                        tintIndex = i;
                        put(L"tint", to_wstring(i));
                        applyTheme();
                        closeCards();
                      }});
    }
    label(297, 423, 280, L"Accent color", 17, ink, true);
    for (int i = 0; i < 4; i++) {
      int x = 297 + i * 180;
      if (i == paletteIndex)
        box(x, 461, 162, 52, panel, 11);
      box(x + 13, 476, 22, 22, accentColor(i), 11);
      label(x + 49, 476, 110, vector<W>{L"Theme", secondName(), L"Iris", L"Rose"}[i], 16, ink, true);
      hits.push_back({{x, 461, x + 162, 513}, [i] {
                        paletteIndex = i;
                        put(L"accent", to_wstring(i));
                        applyTheme();
                        closeCards();
                      }});
    }
  } else if (section == 2) {
    row(0, L"Alert style",
        quiet ? L"Off: Do not disturb is on. No pings, sounds or popups on this PC."
              : L"Fullscreen games hide popups. Sounds still play.");
    btn(772, 205, 233, quiet ? L"Off  ▾" : useNative ? L"Windows  ▾" : compact ? L"Compact  ▾" : L"Chirp  ▾", [] {
      int n = popup({L"Chirp", L"Compact", L"Windows", L"Off (Do not disturb)"});
      if (!n)
        return;
      // Off is the same switch as Do not disturb at the bottom. Picking a style turns it back on.
      quiet = n == 4;
      put(L"quiet", quiet ? L"1" : L"0");
      if (quiet)
        stop();
      else {
        useNative = n == 3;
        compact = n == 2;
        put(L"compact", compact ? L"1" : L"0");
        put(L"systemAlerts", useNative ? L"1" : L"0");
      }
      closeCards();
    });
    row(1, L"Animations", L"Animate Chirp notification cards.");
    btn(847, 291, 158, animateCards ? L"On" : L"Off", [] {
      animateCards = !animateCards;
      put(L"motion", animateCards ? L"1" : L"0");
    }, animateCards);
    row(2, L"Preview", L"Show the current style without contacting friends.");
    btn(772, 377, 233, L"Send test alert", [] { showTip(false); });
    row(3, L"Windows notifications", L"Manage system permissions for Chirp.");
    btn(772, 463, 233, L"Open settings",
        [] { ShellExecuteW(app, L"open", L"ms-settings:notifications", nullptr, nullptr, SW_SHOW); });
  } else {
    row(0, L"Privacy & network", L"What Chirp sends, where it goes and what stays on this PC.");
    btn(772, 205, 233, L"Open", [] { navigate(10); }, true);
    row(1, L"Soundboard", to_wstring(clips.size()) + L" sounds available");
    btn(772, 291, 233, L"Sync sounds", [] {
      revision.clear();
      syncboard();
      status = "Syncing...";
    });
    row(2, L"GIF library", gifBusy ? L"Refreshing..." : wide(gifStatus.empty() ? "Refresh folders and attachments" : gifStatus));
    btn(772, 377, 233, L"Refresh GIFs", [] { fetchGIFs(); });
    row(3, L"Chirp Circle", L"Installed version " CHIRP_VERSION_W L" Beta");
    btn(772, 463, 233, updateBusy ? L"Checking..." : L"Check for updates", [] { checkUpdates(); });
  }
}
void newsView() {
  label(275, 126, 750, L"CHIRP CIRCLE     /     v" CHIRP_VERSION_W L" BETA", 16, accent, true);
  vector<pair<W, W>> news = {
      {L"A simpler Chirp", L"Sound packs, combos, Ping history, Mini Chirp and Settings in four tabs."},
      {L"See who shared each sound", L"List view and the ··· menu show who shared it. Search finds them too."},
      {L"Hear what you send, set your status",
       L"Sending plays the sound for you too. Pick Online, Away, Busy or Invisible under your name."},
      {L"Notifications can be turned off",
       L"Alert style → Off turns on Do not disturb for this PC: no pings, sounds or popups."},
      {L"Every theme has its own feel",
       L"Root, Cipher, Daemon and Kernel get their own font, shapes and texture. Chirp\x2019s icon follows your theme."}};
  for (int i = 0; i < 5; i++) {
    int y = 160 + i * 80;
    box(274, y, 765, 70, panel, 12);
    label(291, y + 19, 54, L"0" + to_wstring(i + 1), 20, accent, true);
    label(350, y + 9, 673, news[i].first, 17, ink, true);
    label(350, y + 36, 672, news[i].second, 15, dim);
  }
}
// Plain-language summary of everything Chirp does on the network. Keep it true to the code:
// the app only talks to the Circle host from the invite (TCP 49317) and to Circle members (UDP).
void privacyView() {
  label(274, 116, 600, L"What Chirp sends, where it goes, and what stays with you.", 17, dim);
  btn(890, 112, 146, L"‹  Settings", [] {
    section = 3;
    navigate(2);
  });
  struct Point {
    W title, text;
  };
  vector<Point> points = {
      {L"No accounts. No company servers.",
       L"Nothing goes to the makers of Chirp. No sign-in, tracking, ads or analytics."},
      {hostMode ? L"Your PC is the Circle" : L"Your Circle lives on a friend's PC",
       hostMode ? L"Friends connect to this PC on port 49317. Shared sounds stay in your folder."
                : L"Chirp only connects to the host in your invite, on port 49317."},
      {L"Only people with the invite get in", L"The host can make a new invite or remove someone at any time."},
      {L"Everything is encrypted", L"Pings and library syncs are locked between your PC and your friends' PCs."},
      {L"What your Circle can see",
       L"Your name, a random ID made on this PC, your status and your address for pings."},
      {L"Your data stays on this PC",
       L"Profile, packs, history and downloads stay in AppData\\Local\\ChirpCircle, even after uninstalling."}};
  for (size_t i = 0; i < points.size(); i++) {
    int x = 270 + int(i % 2) * 388, y = 160 + int(i / 2) * 124;
    box(x, y, 378, 112, panel, 14);
    lockIcon(x + 16, y + 18, i == 0 ? accent : mint);
    label(x + 58, y + 16, 306, points[i].title, 16, ink, true);
    HFONT f = CreateFontW(prompter() ? -14 : -15, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY,
                          0, uiFace());
    auto old = SelectObject(dc, f);
    SetTextColor(dc, dim);
    RECT r{x + 58, y + 44, x + 364, y + 106};
    DrawTextW(dc, points[i].text.c_str(), -1, &r, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, old);
    DeleteObject(f);
  }
  label(274, 538, 760,
        L"If a network blocks direct pings, Chirp does not reroute them. Add sound trims audio on this PC.", 14,
        dim);
  label(274, 560, 760, L"Check for updates contacts GitHub only when you press it. Removed members keep their copies.",
        14, dim);
}
