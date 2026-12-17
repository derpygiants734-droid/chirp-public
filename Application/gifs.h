HWND gallery;
S selectedGif, incomingGif;
W gifFile(S h) {
  W name = wide(h) + L".gif";
  return dir + name;
}
bool validGif(S h) {
  return h.size() == 64 && h.find_first_not_of("0123456789abcdef") == S::npos;
}
struct Movie {
  Gdiplus::Image img;
  UINT count = 1, index = 0;
  ULONGLONG next = 0;
  vector<UINT> delays;
  bool ok = false;
  Movie(S h) : img(gifFile(h).c_str()) {
    ok = img.GetLastStatus() == Gdiplus::Ok && img.GetWidth() && img.GetHeight();
    count = max(1u, img.GetFrameCount(&Gdiplus::FrameDimensionTime));
    auto n = img.GetPropertyItemSize(PropertyTagFrameDelay);
    if (n) {
      vector<Byte> b(n);
      auto item = (Gdiplus::PropertyItem *)b.data();
      if (img.GetPropertyItem(PropertyTagFrameDelay, n, item) == Gdiplus::Ok)
        for (UINT i = 0; i < item->length / 4; i++)
          delays.push_back(max(60u, ((UINT *)item->value)[i] * 10));
    }
  }
  void render(HDC d, int x, int y, int w, int h, bool animate = true) {
    if (!img.GetWidth() || !img.GetHeight())
      return;
    if (animate && count > 1 && GetTickCount64() >= next) {
      img.SelectActiveFrame(&Gdiplus::FrameDimensionTime, index);
      next = GetTickCount64() + (index < delays.size() ? delays[index] : 100);
      index = (index + 1) % count;
    }
    double s = min(double(w) / img.GetWidth(), double(h) / img.GetHeight());
    int a = img.GetWidth() * s, b = img.GetHeight() * s;
    Gdiplus::Graphics g(d);
    g.DrawImage(&img, x + (w - a) / 2, y + (h - b) / 2, a, b);
  }
};
unique_ptr<Movie> miniMovie;
HWND mini;
void updateMini();
// One shared downloader for every GIF a ping card, preview or the mini selection needs.
// Completed files are verified by SHA-256 and announced with WM_APP+5; failures with WM_APP+6.
set<S> gifLoading, gifFailed;
bool gifReady(const S &h) {
  if (!validGif(h))
    return false;
  error_code ec;
  auto size = filesystem::file_size(gifFile(h), ec);
  return !ec && size > 6;
}
// Opens a cached GIF. A damaged cache file is removed so it can be fetched again.
unique_ptr<Movie> openMovie(const S &h) {
  if (!gifReady(h))
    return nullptr;
  auto m = make_unique<Movie>(h);
  if (m->ok)
    return m;
  m.reset();
  DeleteFileW(gifFile(h).c_str());
  return nullptr;
}
void ensureGif(const S &h) {
  if (!validGif(h) || gifReady(h) || gifLoading.count(h) || key.empty())
    return;
  gifLoading.insert(h);
  gifFailed.erase(h);
  thread([h, host = server, token = key] {
    bool ok = false;
    for (int attempt = 0; attempt < 2 && !ok; attempt++) {
      if (attempt)
        Sleep(800);
      auto r = request(host, token, "gif/" + h);
      if (!r.error.empty() || sha256(r.data) != h || !gifOK(r.data))
        continue;
      W target = gifFile(h), tmp = target + L"." + to_wstring(GetCurrentThreadId()) + L".part";
      {
        ofstream f(filesystem::path(tmp), ios::binary);
        f << r.data;
        f.close();
        ok = bool(f);
      }
      if (ok && !MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
        ok = GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES;
      DeleteFileW(tmp.c_str());
    }
    PostMessageW(app, ok ? WM_APP + 5 : WM_APP + 6, 0, (LPARAM) new S(h));
  }).detach();
}

struct Group {
  W title;
  S cover;
  vector<S> ids;
};
vector<Group> groups;
HWND searchBox;
W category, queryText;
vector<int> matches;
vector<S> gifList;
vector<unique_ptr<Movie>> movies;
int gifPage = 0, backPage = 0, hoverTile = -1;
S gifStatus, lastCatalog;
bool gifBusy = false;
atomic<unsigned> generation{0};
W decodeTitle(S bytes) {
  int n = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), bytes.size(), nullptr, 0);
  W out(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, bytes.data(), bytes.size(), out.data(), n);
  return out;
}
W fold(W t) {
  CharLowerBuffW(t.data(), t.size());
  return t;
}
struct GIFResult {
  S catalog, error, pick;
};
struct Download {
  unsigned gen;
  int slot;
  S hash;
};
void loadMovies() {
  auto gen = ++generation;
  movies.clear();
  matches.clear();
  gifList.clear();
  hoverTile = -1;
  auto group = find_if(groups.begin(), groups.end(), [](auto &g) { return g.title == category; });
  if (category == L"★ Favorites") {
    set<S> uniqueIds;
    for (auto &g : groups)
      for (auto &id : g.ids)
        if (uniqueIds.insert(id).second && pinned(id))
          gifList.push_back(id);
  } else if (group == groups.end())
    category.clear();
  if (category.empty()) {
    for (int i = 0; i < (int)groups.size(); i++)
      if (fold(groups[i].title).find(fold(queryText)) != W::npos) {
        matches.push_back(i);
        gifList.push_back(groups[i].cover);
      }
  } else if (category != L"★ Favorites")
    gifList = group->ids;
  ShowWindow(searchBox, category.empty() ? SW_SHOW : SW_HIDE);
  if (gifPage >= (int)gifList.size())
    gifPage = 0;
  vector<pair<int, S>> missing;
  for (int i = gifPage; i < gifPage + 9 && i < (int)gifList.size(); i++) {
    S id = gifList[i];
    movies.push_back(nullptr);
    if (!validGif(id))
      continue;
    if (!(movies.back() = openMovie(id)))
      missing.push_back({i - gifPage, id});
  }
  InvalidateRect(gallery, nullptr, FALSE);
  if (!missing.empty())
    thread([gen, missing, host = server, token = key] {
      for (auto [slot, h] : missing) {
        if (gen != generation)
          return;
        auto item = request(host, token, "gif/" + h);
        if (sha256(item.data) != h || !gifOK(item.data))
          continue;
        W tmp = gifFile(h) + L"." + to_wstring(gen) + L".part";
        ofstream f(filesystem::path(tmp), ios::binary);
        f << item.data;
        f.close();
        if (!f || !MoveFileExW(tmp.c_str(), gifFile(h).c_str(), MOVEFILE_REPLACE_EXISTING))
          DeleteFileW(tmp.c_str());
        if (gen == generation)
          PostMessageW(app, WM_APP + 7, 0, (LPARAM) new Download{gen, slot, h});
      }
    }).detach();
}
void fetchGIFs(W file = L"") {
  if (gifBusy)
    return;
  gifBusy = true;
  gifStatus = file.empty() ? (groups.empty() ? "Refreshing..." : "") : "Uploading GIF...";
  InvalidateRect(gallery, nullptr, FALSE);
  thread([file, host = server, token = key] {
    auto result = new GIFResult;
    if (!file.empty()) {
      auto r = request(host, token, "importgif", readfile(file));
      result->error = r.error;
      result->pick = r.data;
    }
    auto r = request(host, token, "catalog");
    if (!r.error.empty())
      result->error = r.error;
    result->catalog = move(r.data);
    PostMessageW(app, WM_APP + 4, 0, (LPARAM)result);
  }).detach();
}
void catalogResult(GIFResult &result) {
  gifBusy = false;
  gifStatus = result.error;
  if (result.catalog.empty()) {
    if (gifStatus.empty())
      gifStatus = "Indexing...";
    InvalidateRect(gallery, nullptr, FALSE);
    return;
  }
  if (result.catalog == lastCatalog && result.pick.empty()) {
    InvalidateRect(gallery, nullptr, FALSE);
    return;
  }
  lastCatalog = result.catalog;
  groups.clear();
  istringstream in(result.catalog);
  S line;
  while (getline(in, line)) {
    auto pos = line.find('\t');
    if (pos == S::npos)
      continue;
    Group g;
    g.title = decodeTitle(line.substr(0, pos));
    istringstream row(line.substr(pos + 1));
    row >> g.cover;
    S h;
    while (row >> h)
      if (validGif(h))
        g.ids.push_back(h);
    groups.push_back(move(g));
  }
  if (validGif(result.pick)) {
    selectedGif = result.pick;
    category = L"Uploaded";
    gifPage = 0;
    gifStatus = "Shared and attached";
    for (auto &g : groups)
      if (g.title == category) {
        auto it = find(g.ids.begin(), g.ids.end(), selectedGif);
        if (it != g.ids.end())
          gifPage = int(it - g.ids.begin()) / 9 * 9;
      }
  }
  if (IsWindowVisible(gallery))
    loadMovies();
  if (validGif(result.pick))
    updateMini();
  InvalidateRect(app, nullptr, FALSE);
}
void importGIF() {
  if (gifBusy)
    return;
  wchar_t p[1024] = {};
  OPENFILENAMEW o{sizeof o};
  o.hwndOwner = gallery;
  o.lpstrFile = p;
  o.nMaxFile = 1024;
  o.lpstrTitle = L"Upload GIF to Shared Library";
  o.lpstrFilter = L"Animated GIF\0*.gif\0";
  o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&o)) {
    if (filesystem::file_size(p) > 8000000) {
      gifStatus = "8 MB maximum";
      return;
    }
    if (MessageBoxW(gallery, L"Add this GIF to Uploaded for everyone in your Circle?", L"Upload GIF",
                    MB_YESNO) == IDYES)
      fetchGIFs(p);
  }
}
void showGallery() {
  RECT r;
  GetWindowRect(app, &r);
  SetWindowPos(gallery, HWND_TOP, max(0L, r.left + 176), max(0L, r.top + 15), 0, 0, SWP_NOSIZE);
  category.clear();
  gifPage = backPage = 0;
  SetWindowTextW(searchBox, L"");
  queryText.clear();
  loadMovies();
  ShowWindow(gallery, SW_SHOWNORMAL);
  SetForegroundWindow(gallery);
  SetTimer(gallery, 5, 110, nullptr);
  SetTimer(gallery, 8, 20000, nullptr);
  fetchGIFs();
}
void closeGallery() {
  ShowWindow(gallery, SW_HIDE);
  KillTimer(gallery, 5);
  KillTimer(gallery, 8);
  ++generation;
  movies.clear();
  updateMini();
  InvalidateRect(app, nullptr, FALSE);
}
void receivePing(S code, W text, S hash, S from) {
  if (fullscreen()) {
    play(code, L"", from);
    return;
  }
  incomingGif = validGif(hash) ? hash : "";
  // Cache the GIF for history replays even when the current style hides it.
  if (!incomingGif.empty())
    ensureGif(incomingGif);
  play(code, text, from);
}
