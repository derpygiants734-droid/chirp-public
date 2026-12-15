int tileAt(int x, int y) {
  x -= 22;
  y -= 98;
  if (x < 0 || y < 0 || x >= 696 || y >= 450 || x % 232 >= 218 || y % 150 >= 138)
    return -1;
  int slot = y / 150 * 3 + x / 232;
  return slot < (int)movies.size() ? slot : -1;
}
void turnPage(int dir) {
  int next = gifPage + 9 * dir;
  if (next < 0 || next >= (int)gifList.size())
    return;
  gifPage = next;
  loadMovies();
}
LRESULT galleryProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_CLOSE) {
    closeGallery();
    return 0;
  }
  if (m == WM_CTLCOLOREDIT) {
    auto d = (HDC)w;
    SetBkColor(d, panel);
    SetTextColor(d, ink);
    SetDCBrushColor(d, panel);
    return (LRESULT)GetStockObject(DC_BRUSH);
  }
  if (m == WM_COMMAND && HIWORD(w) == EN_CHANGE && (HWND)l == searchBox) {
    wchar_t b[80]{};
    GetWindowTextW(searchBox, b, 80);
    queryText = b;
    gifPage = 0;
    loadMovies();
    return 0;
  }
  if (m == WM_TIMER) {
    if (w == 8) {
      fetchGIFs();
      return 0;
    }
    if (!movies.empty() && (!category.empty() || hoverTile >= 0))
      InvalidateRect(h, nullptr, FALSE);
    return 0;
  }
  if (m == WM_MOUSEWHEEL) {
    turnPage(GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1);
    return 0;
  }
  if (m == WM_MOUSEMOVE || m == WM_MOUSELEAVE) {
    int slot = m == WM_MOUSELEAVE ? -1 : tileAt(LOWORD(l), HIWORD(l));
    if (slot != hoverTile) {
      hoverTile = slot;
      InvalidateRect(h, nullptr, FALSE);
      TRACKMOUSEEVENT track{sizeof track, TME_LEAVE, h, 0};
      TrackMouseEvent(&track);
    }
    if (slot >= 0)
      SetCursor(LoadCursor(nullptr, IDC_HAND));
    return 0;
  }
  if (m == WM_LBUTTONUP) {
    int x = LOWORD(l), y = HIWORD(l), i = tileAt(x, y);
    if (y >= 20 && y < 62 && x >= 552)
      importGIF();
    else if (y < 65 && x < 145 && !category.empty()) {
      category.clear();
      gifPage = backPage;
      loadMovies();
    } else if (y >= 558 && x >= 201 && x < 338) {
      category = L"★ Favorites";
      gifPage = 0;
      loadMovies();
    } else if (y >= 558 && x < 201) {
      selectedGif.clear();
      closeGallery();
    } else if (y >= 558 && x >= 466)
      turnPage(x < 590 ? -1 : 1);
    else if (i >= 0) {
      if (category.empty()) {
        if (groups[matches[gifPage + i]].ids.empty()) {
          importGIF();
          return 0;
        }
        backPage = gifPage;
        category = groups[matches[gifPage + i]].title;
        gifPage = 0;
        loadMovies();
      } else if ((x - 22) % 232 >= 155 && (y - 98) % 150 < 44) {
        pinItem(gifList[gifPage + i]);
        if (category == L"★ Favorites")
          loadMovies();
      } else if (movies[i] && movies[i]->img.GetWidth()) {
        selectedGif = gifList[gifPage + i];
        closeGallery();
      }
    }
    InvalidateRect(h, nullptr, FALSE);
    return 0;
  }
  if (m != WM_PAINT)
    return DefWindowProcW(h, m, w, l);
  PAINTSTRUCT ps;
  auto d = BeginPaint(h, &ps);
  auto prior = dc;
  dc = CreateCompatibleDC(d);
  auto bm = CreateCompatibleBitmap(d, 728, 622);
  auto old = SelectObject(dc, bm);
  SetBkMode(dc, TRANSPARENT);
  box(-15, -15, 770, 670, bg);
  bool folders = category.empty();
  if (folders) {
    label(23, 21, 211, L"GIF library", 28);
    box(244, 21, 294, 40, panel);
    label(256, 31, 79, L"Search", 15, dim, true);
  } else {
    box(22, 21, 116, 40, panel);
    label(22, 31, 116, L"<   Folders", 15, ink, true, true);
    label(153, 25, 376, category == L"★ Favorites" ? L"Favorites" : category, 23);
  }
  W info = to_wstring(gifList.size()) +
           (folders ? L" folders    /    Hover to preview" : L" GIFs    /    Choose one for your ping");
  if (!gifStatus.empty())
    info += L"     " + wide(gifStatus);
  label(25, 67, 675, info, 15, dim);
  box(552, 21, 150, 40, accent);
  label(552, 31, 150, L"+   Upload GIF", 15, bg, true, true);
  if (movies.empty() && !gifBusy) {
    art(25, 143, 676, 160, 5);
    label(25, 344, 675,
          folders                      ? L"No matching folders"
          : category == L"★ Favorites" ? L"No favorites yet"
                                       : L"No uploads yet",
          23, ink, true, true);
    label(25, 386, 675,
          folders                      ? L"Try a different search."
          : category == L"★ Favorites" ? L"Pin GIFs in a folder to keep them here."
                                       : L"Upload a GIF and it will appear here.",
          16, dim, false, true);
  }
  for (int i = 0; i < (int)movies.size(); i++) {
    int x = 22 + i % 3 * 232, y = 98 + i / 3 * 150;
    box(x, y, 218, 138,
        hoverTile == i || (!folders && gifList[gifPage + i] == selectedGif) ? accent : panel, 11);
    if (folders) {
      auto &g = groups[matches[gifPage + i]];
      if (movies[i])
        movies[i]->render(dc, x + 5, y + 5, 208, 96, hoverTile == i);
      else if (g.ids.empty()) {
        art(x + 5, y + 5, 208, 96, 0);
        box(x + 87, y + 30, 44, 44, accent, 22);
        label(x + 87, y + 33, 44, L"+", 30, bg, true, true);
      } else
        label(x + 5, y + 42, 208, L"Loading...", 15, dim, false, true);
      box(x + 12, y + 111, 11, 6, mint, 2);
      box(x + 12, y + 114, 18, 11, mint, 2);
      label(x + 38, y + 108, 137, g.title, 15, hoverTile == i ? bg : ink, true);
      label(x + 177, y + 109, 35, to_wstring(g.ids.size()), 14, hoverTile == i ? bg : ink, true, true);
    } else if (movies[i])
      movies[i]->render(dc, x + 5, y + 4, 208, 130);
    else
      label(x + 5, y + 55, 208, L"Loading...", 15, dim, false, true);
    if (!folders) {
      bool pin = pinned(gifList[gifPage + i]);
      box(x + 155, y + 6, 57, 32, pin ? accent : side);
      label(x + 155, y + 13, 57, pin ? L"Unpin" : L"Pin", 14, pin ? bg : ink, true, true);
    }
  }
  box(22, 560, 165, 38, panel);
  label(22, 569, 165, L"Clear selection", 15, ink, true, true);
  box(201, 560, 137, 38, category == L"★ Favorites" ? accent : panel);
  label(201, 569, 137, L"Favorites", 15, category == L"★ Favorites" ? bg : ink, true, true);
  label(340, 570, 128,
        to_wstring(gifPage / 9 + 1) + L"  /  " + to_wstring(max(1, (int(gifList.size()) + 8) / 9)), 16,
        dim, false, true);
  for (int i = 0; i < 2; i++) {
    int x = 471 + i * 120;
    box(x, 560, 110, 38, panel);
    label(x, 569, 110, i ? L"Next" : L"Back", 15, ink, true, true);
  }
  BitBlt(d, 0, 0, 728, 622, dc, 0, 0, SRCCOPY);
  SelectObject(dc, old);
  DeleteObject(bm);
  DeleteDC(dc);
  dc = prior;
  EndPaint(h, &ps);
  return 0;
}
