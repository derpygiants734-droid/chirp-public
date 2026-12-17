enum NameAction { NewPack, EditPack, NewCombo, EditCombo };
NameAction naming;
int nameIndex = -1, returnPage = 0;
S pendingClip;
void nameEntry(NameAction action, int index = -1, S clip = "") {
  naming = action;
  nameIndex = index;
  returnPage = page;
  pendingClip = clip;
  W value = action == EditPack                     ? packs[index].title
            : action == EditCombo                  ? combos[index].title
            : action == NewCombo && lookup(clip) ? wide(lookup(clip)->label)
                                                   : L"";
  navigate(9);
  SetWindowTextW(fields[7], value.c_str());
  SetFocus(fields[7]);
  SendMessageW(fields[7], EM_SETSEL, 0, -1);
}
void saveEntry() {
  W title = field(7);
  auto first = title.find_first_not_of(L" ");
  if (first == W::npos) {
    status = "Enter a name";
    return;
  }
  title = title.substr(first, title.find_last_not_of(L" ") - first + 1);
  if (naming == NewPack) {
    Pack p{title, {}, {}};
    if (!pendingClip.empty())
      p.ids.insert(pendingClip);
    packs.insert(packs.begin(), p);
    if (activePack >= 0)
      activePack++;
    packTop = 0;
    status = "Pack created";
    navigate(pendingClip.empty() ? 5 : returnPage);
  } else if (naming == EditPack) {
    packs[nameIndex].title = title;
    navigate(5);
  } else {
    if (naming == NewCombo)
      combos.insert(combos.begin(), {title, pendingClip, selectedGif, field(4)});
    else
      combos[nameIndex].title = title;
    comboTop = 0;
    status = "Combo saved to Favorites";
    navigate(8);
  }
  saveLibrary();
}
int popup(vector<W> options) {
  auto menu = CreatePopupMenu();
  int i = 0;
  for (auto text : options) {
    W safeText;
    for (auto c : text) {
      safeText += c;
      if (c == L'&')
        safeText += c;
    }
    AppendMenuW(menu, MF_STRING, ++i, safeText.c_str());
  }
  POINT p;
  GetCursorPos(&p);
  int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, app, nullptr);
  DestroyMenu(menu);
  return choice;
}
void managePack(S id) {
  vector<W> items = {L"+  New pack"};
  for (auto &p : packs)
    items.push_back((p.ids.count(id) ? L"✓  " : L"     ") + p.title);
  int n = popup(items);
  if (n == 1)
    nameEntry(NewPack, -1, id);
  if (n >= 2) {
    auto &p = packs[n - 2];
    if (!p.ids.erase(id))
      p.ids.insert(id);
    saveLibrary();
  }
}
void pageControls(int &firstRow, int size, int step, int y) {
  firstRow = clamp(firstRow, 0, max(0, (size - 1) / step * step));
  if (firstRow)
    btn(875, y, 76, L"Back", [&firstRow, step] { firstRow -= step; });
  if (firstRow + step < size)
    btn(962, y, 76, L"Next", [&firstRow, step] { firstRow += step; });
}
void openPack(int n) {
  activePack = n;
  onlyPins = false;
  offset = 0;
  SetWindowTextW(fields[8], L"");
  durationFilter = -1;
  navigate(0);
}
void packView() {
  btn(273, 116, 153, L"+  New pack", [] { nameEntry(NewPack); }, true);
  label(443, 126, 420, L"Use a sound’s ··· menu to add or remove it.", 15, dim);
  pageControls(packTop, int(packs.size()), 4, 116);
  if (packs.empty())
    label(273, 275, 765, L"Create a collection of your favorite sounds.", 21, dim, false, true);
  for (int i = packTop; i < min(int(packs.size()), packTop + 4); i++) {
    auto &p = packs[i];
    int y = 169 + (i - packTop) * 99;
    box(273, y, 765, 88, panel, 14);
    if (p.cover.empty())
      art(282, y + 9, 140, 70, i);
    else {
      static map<S, S> cache;
      auto &pixels = cache[p.cover];
      if (pixels.empty())
        pixels = readfile(dir + wide(p.cover) + L".bgr");
      if (validThumb(pixels.size()))
        drawThumbnail(282, y + 9, 140, 70, pixels);
      else
        art(282, y + 9, 140, 70, i);
    }
    label(442, y + 16, 350, p.title, 20, ink, true);
    label(442, y + 48, 350, to_wstring(p.ids.size()) + L" sounds   /   On this PC", 15, dim);
    btn(810, y + 25, 136, L"Open pack", [i] { openPack(i); });
    btn(958, y + 25, 65, L"···", [i] {
      int choice = popup({L"Rename", L"Choose cover", L"Remove cover", L"Delete pack"});
      if (choice == 1)
        nameEntry(EditPack, i);
      if (choice == 2) {
        thumbnail.clear();
        pickThumbnail();
        if (!thumbnail.empty()) {
          S id = sha256(thumbnail);
          ofstream out(filesystem::path(dir + wide(id) + L".bgr"), ios::binary);
          out << thumbnail;
          out.close();
          if (out)
            packs[i].cover = id;
          else
            status = "Cannot save cover";
          thumbnail.clear();
        }
      }
      if (choice == 3)
        packs[i].cover.clear();
      if (choice == 4 && MessageBoxW(app, L"Delete this pack? Its sounds stay in the library.",
                                     L"Delete pack", MB_YESNO) == IDYES) {
        packs.erase(packs.begin() + i);
        activePack = -1;
      }
      saveLibrary();
    });
  }
}
void replay(S id, S gif, W message) {
  auto t = lookup(id);
  if (!t) {
    status = "Sound unavailable";
    return;
  }
  senderName = wide(username);
  soundTitle = wide(t->label);
  incomingGif = gif;
  pingText = message;
  previewCode = id;
  play(id, senderName + L" / " + soundTitle + L"  " + message);
}
void comboView() {
  btn(273, 116, 160, L"‹  Favorites", [] {
    activePack = -1;
    onlyPins = true;
    offset = 0;
    navigate(0);
  });
  btn(445, 116, 202, L"+  Save current ping", [] {
    if (!lookup(previewCode)) {
      status = "Play a sound first";
      return;
    }
    nameEntry(NewCombo, -1, previewCode);
  }, true);
  pageControls(comboTop, int(combos.size()), 4, 116);
  if (combos.empty()) {
    label(273, 261, 765, L"Save a sound, GIF and message together", 22, ink, true, true);
    label(273, 303, 765, L"Play a sound in the library, add a message or GIF, then choose Save current ping.",
          16, dim, false, true);
  }
  for (int i = comboTop; i < min(int(combos.size()), comboTop + 4); i++) {
    auto c = combos[i];
    auto t = lookup(c.code);
    int y = 170 + (i - comboTop) * 98;
    box(273, y, 765, 86, panel, 13);
    label(291, y + 13, 443, c.title, 19, ink, true);
    label(291, y + 46, 443,
          (t ? wide(t->label) : L"Unavailable") + (c.gif.empty() ? W() : L"  + GIF") + L"    " + c.message, 15,
          dim);
    btn(747, y + 24, 91, L"Play", [c] { replay(c.code, c.gif, c.message); });
    btn(848, y + 24, 94, L"Send", [c] {
      if (lookup(c.code))
        sendSelection(c.code, c.gif, c.message);
      else
        status = "Sound unavailable";
    }, true);
    btn(954, y + 24, 67, L"···", [i, c] {
      int choice = popup({L"Load into library", L"Rename", L"Delete combo"});
      if (choice == 1) {
        if (!lookup(c.code)) {
          status = "Sound unavailable";
          return;
        }
        previewCode = c.code;
        selectedGif = c.gif;
        SetWindowTextW(fields[4], c.message.c_str());
        navigate(0);
        status = "Combo loaded";
      }
      if (choice == 2)
        nameEntry(EditCombo, i);
      if (choice == 3 && MessageBoxW(app, L"Remove this combo?", L"Favorites", MB_YESNO) == IDYES) {
        combos.erase(combos.begin() + i);
        saveLibrary();
      }
    });
  }
}
void historyView() {
  btn(273, 116, 170, keepHistory ? L"Recording on" : L"Recording off", [] {
    keepHistory = !keepHistory;
    put(L"keepHistory", keepHistory ? L"1" : L"0");
  }, keepHistory);
  btn(456, 116, 130, L"Clear history", [] {
    if (MessageBoxW(app, L"Clear recent pings from this profile?", L"Ping history", MB_YESNO) == IDYES) {
      receipts.clear();
      historyTop = 0;
      saveLibrary();
    }
  });
  label(603, 126, 263, L"Last 50 received on this PC", 15, dim);
  pageControls(historyTop, int(receipts.size()), 5, 116);
  if (receipts.empty())
    label(273, 270, 764, L"No recent pings", 22, dim, true, true);
  for (int i = historyTop; i < min(int(receipts.size()), historyTop + 5); i++) {
    auto r = receipts[i];
    int y = 168 + (i - historyTop) * 81;
    box(273, y, 765, 73, panel, 12);
    wchar_t stamp[42] = {};
    tm t{};
    if (!localtime_s(&t, &r.when))
      wcsftime(stamp, 42, L"%b %d  %H:%M", &t);
    label(290, y + 10, 515, wide(r.sender) + L"   /   " + wide(r.title), 17, ink, true);
    label(290, y + 39, 579, (r.gif.empty() ? W() : L"GIF   ") + r.message, 15, dim);
    label(754, y + 12, 141, stamp, 15, dim);
    btn(904, y + 17, 116, L"Replay", [r] { replay(r.code, r.gif, r.message); });
  }
}
void toggleFloat() {
  if (!floating)
    GetWindowRect(app, &normalRect);
  floating = !floating;
  floatTop = 0;
  RECT r{0, 0, 365, 421};
  AdjustWindowRect(&r, GetWindowLongW(app, GWL_STYLE), FALSE);
  if (floating)
    SetWindowPos(app, HWND_TOPMOST, normalRect.right - r.right + r.left, normalRect.top, r.right - r.left,
                 r.bottom - r.top, 0);
  else
    SetWindowPos(app, HWND_NOTOPMOST, normalRect.left, normalRect.top, normalRect.right - normalRect.left,
                 normalRect.bottom - normalRect.top, 0);
  navigate(page);
}
void floatView() {
  label(18, 19, 207, L"Mini Chirp", 23, ink, true);
  btn(229, 13, 119, L"Expand", toggleFloat);
  label(18, 58, 330, wide(status), 14, dim);
  vector<Item> fav;
  for (auto &t : clips)
    if (pinned(t.code))
      fav.push_back(t);
  floatTop = min(floatTop, max(0, (int(fav.size()) - 1) / 5 * 5));
  if (fav.empty())
    label(17, 163, 330, L"Add favorites in the sound library.", 16, dim, false, true);
  for (int i = 0; i < 5 && i + floatTop < int(fav.size()); i++) {
    auto t = fav[i + floatTop];
    int y = 90 + i * 51;
    btn(16, y, 239, L"▶   " + wide(t.label), [t] { play(t.code); });
    btn(263, y, 85, L"Send", [t] { sendSelection(t.code, "", L""); }, true);
  }
  btn(16, 362, 94, L"Stop", stop);
  if (floatTop)
    btn(124, 362, 96, L"Back", [] { floatTop -= 5; });
  if (floatTop + 5 < int(fav.size()))
    btn(232, 362, 116, L"Next", [] { floatTop += 5; });
}
