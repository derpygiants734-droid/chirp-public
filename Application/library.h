namespace fs = std::filesystem;
extern "C" int decode(const void *, size_t, double, double, void *);
S makeClip(const S &input, double start, double length) {
  if (input.empty() || input.size() > 64000000 ||
      !(start >= 0 && start <= 86400 && length > 0 && length <= 10))
    return {};
  S wav(882044, 0);
  int n = decode(input.data(), input.size(), start, length, wav.data() + 44);
  if (n <= 0 || n > 882000)
    return {};
  memcpy(wav.data(), "RIFF", 4);
  memcpy(wav.data() + 8, "WAVEfmt ", 8);
  memcpy(wav.data() + 36, "data", 4);
  auto le = [&](int pos, int value, int bytes = 4) { memcpy(wav.data() + pos, &value, bytes); };
  le(4, n + 36);
  le(16, 16);
  le(20, 1, 2);
  le(22, 1, 2);
  le(24, 44100);
  le(28, 88200);
  le(32, 2, 2);
  le(34, 16, 2);
  le(40, n);
  wav.resize(44 + n);
  return wav;
}
bool gifOK(const S &b) {
  if (b.size() < 14 || b.size() > 8000000 || (b.compare(0, 6, "GIF89a") && b.compare(0, 6, "GIF87a")))
    return false;
  auto u = [&](size_t p) { return (unsigned char)b[p]; };
  auto word = [&](size_t p) { return u(p) + 256 * u(p + 1); };
  auto colors = [](int f) { return f & 128 ? 6 << (f & 7) : 0; };
  int w = word(6), h = word(8), count = 0;
  if (!w || !h || w > 1920 || h > 1920 || w * h > 2100000)
    return false;
  size_t i = 13 + colors(u(10));
  while (i < b.size()) {
    int tag = u(i++);
    if (tag == 59)
      return count > 0 && i == b.size();
    if (tag == 44) {
      if (i + 10 > b.size() || word(i) + word(i + 4) > w || word(i + 2) + word(i + 6) > h ||
          ++count > 300 || count * w * h > 45000000)
        return false;
      i += 10 + colors(u(i + 8));
    } else if (tag == 33)
      i++;
    else
      return false;
    while (i < b.size() && u(i))
      i += 1 + u(i);
    ++i;
  }
  return false;
}
bool plain(const fs::path &p) {
  auto a = GetFileAttributesW(p.c_str());
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}
bool ensure(const fs::path &p) {
  error_code ec;
  fs::create_directory(p, ec);
  return plain(p) && fs::is_directory(p, ec);
}
bool saveNew(const fs::path &p, const S &data) {
  HANDLE f =
      CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE)
    return false;
  DWORD n = 0;
  bool ok = WriteFile(f, data.data(), data.size(), &n, nullptr) && n == data.size();
  CloseHandle(f);
  if (!ok)
    DeleteFileW(p.c_str());
  return ok;
}
S displayLabel(W s) {
  S out;
  for (auto c : s)
    if (c >= 32 && c < 127)
      out += char(c);
  return out.empty() ? "Clip" : out.substr(0, 36);
}
S utf8(const W &s) {
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), nullptr, 0, nullptr, nullptr);
  S out(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), s.size(), out.data(), n, nullptr, nullptr);
  return out;
}
fs::path root;
struct FileInfo {
  fs::file_time_type time;
  uintmax_t bytes;
  S id;
};
struct Library {
  map<fs::path, FileInfo> known;
  map<S, fs::path> gifs;
  set<S> sounds;
  S catalog, manifest, version;
};
Library library;
mutex libLock, scanLock;
// Host only: who shared each uploaded sound. Kept beside settings, never in the shared folder.
mutex creditLock;
map<S, S> credits;
void loadCredits() {
  lock_guard<mutex> lock(creditLock);
  ifstream f(fs::path(dir + L"uploaders.txt"));
  S id, name;
  while (f >> id >> name && credits.size() < 2000)
    if (id.size() == 64 && name.size() <= 24)
      credits[id] = name;
}
void credit(S id, S name) {
  if (name.empty() || name.size() > 24)
    return;
  lock_guard<mutex> lock(creditLock);
  if (credits.count(id))
    return;
  credits[id] = name;
  ofstream f(fs::path(dir + L"uploaders.txt"), ios::app | ios::binary);
  f << id << " " << name << "\n";
}
S creditFor(const S &id) {
  lock_guard<mutex> lock(creditLock);
  auto it = credits.find(id);
  return it == credits.end() ? "" : it->second;
}
atomic<bool> rescan{true};
bool setupRoot() {
  return !root.empty() && plain(root) && ensure(root / L"Sounds") && ensure(root / L"GIFs") &&
         ensure(root / L"GIFs" / L"Uploaded");
}
void scanLibrary() {
  lock_guard<mutex> sync(scanLock);
  Library next;
  if (!setupRoot()) {
    lock_guard<mutex> lock(libLock);
    library = {};
    return;
  }
  auto index = [&](fs::path p, bool gif) -> S {
    if (!plain(p) || !fs::is_regular_file(p))
      return {};
    auto size = fs::file_size(p);
    auto time = fs::last_write_time(p);
    if (size == 0 || size > (gif ? 8000000 : 64000000))
      return {};
    auto old = library.known.find(p);
    if (old != library.known.end() && old->second.time == time && old->second.bytes == size) {
      next.known[p] = old->second;
      return old->second.id;
    }
    S b = readfile(p.wstring()), id;
    if (gif) {
      if (gifOK(b))
        id = sha256(b);
    } else {
      S clip = makeClip(b, 0, 10);
      if (!clip.empty()) {
        id = sha256(clip);
        if (!fs::exists(path(id)) && !saveNew(path(id), clip))
          return {};
      }
    }
    next.known[p] = {time, size, id};
    return id;
  };
  map<W, vector<S>> groups;
  groups[L"Uploaded"];
  auto children = [](fs::path folder) {
    vector<fs::path> entries;
    error_code ec;
    for (auto &e : fs::directory_iterator(folder, ec)) {
      if (entries.size() >= 3000)
        break;
      entries.push_back(e.path());
    }
    sort(entries.begin(), entries.end());
    return entries;
  };
  auto ext = [](fs::path p) {
    W e = p.extension().wstring();
    CharLowerBuffW(e.data(), e.size());
    return e;
  };
  for (auto &p : children(root / L"Sounds")) {
    if (next.sounds.size() >= 250)
      break;
    W e = ext(p);
    if (e != L".wav" && e != L".mp3" && e != L".ogg")
      continue;
    S id = index(p, false);
    if (!id.empty() && next.sounds.insert(id).second) {
      next.manifest += "S " + id + " " + displayLabel(p.stem().wstring()) + "\n";
      S by = creditFor(id);
      if (!by.empty())
        next.manifest += "B " + id + " " + by + "\n"; // 0.1.0 clients skip this line
    }
  }
  auto add = [&](fs::path p, W group) {
    if (ext(p) != L".gif" || next.gifs.size() >= 1500)
      return;
    S id = index(p, true);
    if (id.empty())
      return;
    next.gifs[id] = p;
    groups[group].push_back(id);
  };
  for (auto &p : children(root / L"GIFs")) {
    if (!plain(p))
      continue;
    if (fs::is_directory(p)) {
      W group = p.filename().wstring();
      if (group.find_first_of(L"\t\r\n") != W::npos || groups.size() > 128)
        continue;
      for (auto &f : children(p))
        add(f, group);
    } else
      add(p, L"General");
  }
  for (auto &[name, ids] : groups) {
    next.catalog += utf8(name) + "\t" + (ids.empty() ? "-" : ids.front());
    for (auto &id : ids)
      next.catalog += " " + id;
    next.catalog += "\n";
  }
  next.version = sha256(next.manifest);
  lock_guard<mutex> lock(libLock);
  library = move(next);
}
Response mediaRoute(S route, const S &data, bool canUpload, S by = "") {
  lock_guard<mutex> lock(libLock);
  if (route == "catalog")
    return {library.catalog, {}};
  if (route.rfind("file/", 0) == 0 && library.sounds.count(route.substr(5)))
    return {readfile(path(route.substr(5))), {}};
  if (route.rfind("gif/", 0) == 0) {
    S id = route.substr(4);
    auto it = library.gifs.find(id);
    if (it != library.gifs.end()) {
      auto p = it->second;
      if (plain(root) && plain(root / L"GIFs") && plain(p.parent_path()) && plain(p) &&
          fs::file_size(p) <= 8000000) {
        S b = readfile(p.wstring());
        if (sha256(b) == id)
          return {move(b), {}};
      }
    }
  }
  if (!canUpload)
    return {{}, "Uploads disabled by host"};
  if (!setupRoot())
    return {{}, "Shared folder unavailable"};
  bool gif = route == "importgif";
  if (!gif && route.rfind("upload/", 0) != 0)
    return {{}, "Item unavailable"};
  if (gif && !gifOK(data))
    return {{}, "Invalid GIF or too many pixels"};
  S b = gif ? data : makeClip(data, 0, 10);
  if (b.empty())
    return {{}, "Invalid clip"};
  S id = sha256(b);
  if ((gif && library.gifs.count(id)) || (!gif && library.sounds.count(id)))
    return {id, {}};
  if ((gif && library.gifs.size() >= 1500) || (!gif && library.sounds.size() >= 250))
    return {{}, "Library full"};
  S title = gif ? "" : safe(wide(route.substr(7))).substr(0, 28);
  auto p =
      gif ? root / L"GIFs" / L"Uploaded" / wide(id + ".gif")
          : root / L"Sounds" / wide((title.empty() ? "Clip" : title) + "-" + id.substr(0, 8) + ".wav");
  if (!saveNew(p, b))
    return {{}, "Cannot save item"};
  if (!gif)
    credit(id, by);
  rescan = true;
  return {id, {}};
}
