namespace fs = std::filesystem;
extern "C" int decode(const void *, size_t, double, double, void *);
extern "C" int analyze(const void *, size_t, unsigned char *, unsigned *);
// Shared clips are at most 10 seconds. Range previews in Add sound may be up to 60 seconds and
// never leave this PC.
S makeClip(const S &input, double start, double length, int limit = 10) {
  if (input.empty() || input.size() > 64000000 ||
      !(start >= 0 && start <= 86400 && length > 0 && length <= limit))
    return {};
  S wav(44 + 88200 * limit, 0);
  int n = decode(input.data(), input.size(), start, length, wav.data() + 44);
  if (n <= 0 || n > 88200 * limit)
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
// Sample count at 8 kHz followed by 1024 peaks, the format the Add sound view reads.
S waveform(const S &input) {
  if (input.empty() || input.size() > 64000000)
    return {};
  S out(1028, 0);
  unsigned samples = 0;
  if (!analyze(input.data(), input.size(), (unsigned char *)out.data() + 4, &samples))
    return {};
  memcpy(out.data(), &samples, 4);
  return out;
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
  map<S, fs::path> paths;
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
// Host only: a hash of each uploader's private edit code, so they can rename their own sound.
// Artwork is kept as raw 320 x 160 pixels in Artwork beside the settings, never in the shared folder.
map<S, S> editHashes, artHashes;
constexpr size_t artBytes = 320 * 160 * 3;
fs::path artFile(const S &id) {
  return fs::path(dir) / L"Artwork" / wide(id + ".bgr");
}
void loadEdits() {
  lock_guard<mutex> lock(creditLock);
  ifstream f(fs::path(dir + L"edits.txt"));
  S id, hash;
  while (f >> id >> hash && editHashes.size() < 2000)
    if (id.size() == 64 && hash.size() == 64)
      editHashes[id] = hash;
}
void saveEdit(const S &id, S token) {
  lock_guard<mutex> lock(creditLock);
  if (editHashes.count(id))
    return;
  editHashes[id] = sha256(token);
  ofstream f(fs::path(dir + L"edits.txt"), ios::app | ios::binary);
  f << id << " " << editHashes[id] << "\n";
}
bool mayEdit(const S &id, S token) {
  lock_guard<mutex> lock(creditLock);
  auto it = editHashes.find(id);
  return it != editHashes.end() && token.size() == 64 && sha256(token) == it->second;
}
S artFor(const S &id) {
  {
    lock_guard<mutex> lock(creditLock);
    auto it = artHashes.find(id);
    if (it != artHashes.end())
      return it->second;
  }
  S pixels = readfile(artFile(id).wstring()), hash = pixels.size() == artBytes ? sha256(pixels) : "";
  lock_guard<mutex> lock(creditLock);
  return artHashes[id] = hash;
}
// Folder names carry the first eight characters of the id. The list shows the name alone.
S listTitle(const fs::path &p, const S &id) {
  W stem = p.stem().wstring();
  if (stem.size() > 9 && stem[stem.size() - 9] == L'-' && narrow(stem.substr(stem.size() - 8)) == id.substr(0, 8))
    stem.resize(stem.size() - 9);
  return displayLabel(stem);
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
  // Newest first, like the sound library lists them. Lines other than S are skipped by 0.1.0.
  vector<pair<fs::file_time_type, fs::path>> found;
  for (auto &p : children(root / L"Sounds")) {
    W e = ext(p);
    error_code ec;
    if (e == L".wav" || e == L".mp3" || e == L".ogg")
      found.push_back({fs::last_write_time(p, ec), p});
  }
  sort(found.begin(), found.end(), [](auto &a, auto &b) { return a.first > b.first; });
  for (auto &[when, p] : found) {
    if (next.sounds.size() >= 250)
      break;
    S id = index(p, false);
    if (!id.empty() && next.sounds.insert(id).second) {
      next.manifest += "S " + id + " " + listTitle(p, id) + "\n";
      S by = creditFor(id), art = artFor(id);
      if (!by.empty())
        next.manifest += "N " + id + "\nB " + id + " " + by + "\n"; // shared through the app
      if (!art.empty())
        next.manifest += "T " + id + " " + art + "\n";
      next.paths[id] = p;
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
// Names a sound may use: letters, numbers, spaces, dots, dashes and underscores, up to 28.
S cleanTitle(const S &name) {
  if (name.empty() || name.size() > 28 || name.front() == ' ' || name.back() == ' ' ||
      name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._-") != S::npos ||
      name.find("..") != S::npos)
    return {};
  return name;
}
Response mediaRoute(S route, const S &data, bool canUpload, S by = "", bool owner = false) {
  lock_guard<mutex> lock(libLock);
  if (route == "catalog")
    return {library.catalog, {}};
  if (route.rfind("file/", 0) == 0 && library.sounds.count(route.substr(5)))
    return {readfile(path(route.substr(5))), {}};
  if (route.rfind("thumbnail/", 0) == 0 && library.sounds.count(route.substr(10))) {
    S pixels = readfile(artFile(route.substr(10)).wstring());
    if (pixels.size() == artBytes)
      return {move(pixels), {}};
    return {{}, "No artwork"};
  }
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
  // Renaming keeps the sound and its id. The host or the member who shared it may rename it.
  if (route.rfind("rename/", 0) == 0) {
    S id = route.substr(7), token, name;
    istringstream in(data);
    getline(in, token);
    getline(in, name);
    auto it = library.paths.find(id);
    if (it == library.paths.end())
      return {{}, "Sound unavailable"};
    if (!owner && !mayEdit(id, token))
      return {{}, "Only the member who shared this sound can rename it"};
    if (cleanTitle(name).empty())
      return {{}, "Invalid name"};
    auto target = it->second.parent_path() / wide(name + "-" + id.substr(0, 8) + it->second.extension().string());
    error_code ec;
    if (target != it->second && (fs::exists(target) || (fs::rename(it->second, target, ec), ec)))
      return {{}, "Cannot rename this file"};
    rescan = true;
    return {id, {}};
  }
  if (!canUpload)
    return {{}, "Uploads disabled by host"};
  if (!setupRoot())
    return {{}, "Shared folder unavailable"};
  bool gif = route == "importgif", publish = route == "publish/art/" || route == "publish/-/";
  if (!gif && !publish && route.rfind("upload/", 0) != 0)
    return {{}, "Item unavailable"};
  if (gif && !gifOK(data))
    return {{}, "Invalid GIF or too many pixels"};
  // publish: edit code, name, optional artwork, then the clip. upload/ is the 0.1.0 form.
  S token, title, pixels, audio;
  if (publish) {
    auto a = data.find('\n'), b = a == S::npos ? S::npos : data.find('\n', a + 1);
    if (b == S::npos || a != 64 || data.substr(0, 64).find_first_not_of("0123456789abcdef") != S::npos)
      return {{}, "Invalid upload"};
    token = data.substr(0, 64);
    title = cleanTitle(data.substr(a + 1, b - a - 1));
    size_t at = b + 1;
    if (route == "publish/art/") {
      if (data.size() < at + artBytes)
        return {{}, "Invalid sound thumbnail"};
      pixels = data.substr(at, artBytes);
      at += artBytes;
    }
    audio = data.substr(at);
    if (title.empty())
      return {{}, "Invalid name"};
  } else if (!gif)
    title = safe(wide(route.substr(7))).substr(0, 28);
  S b = gif ? data : makeClip(publish ? audio : data, 0, 10);
  if (b.empty())
    return {{}, "Invalid clip"};
  S id = sha256(b);
  if ((gif && library.gifs.count(id)) || (!gif && library.sounds.count(id)))
    return {id, {}};
  if ((gif && library.gifs.size() >= 1500) || (!gif && library.sounds.size() >= 250))
    return {{}, "Library full"};
  auto p =
      gif ? root / L"GIFs" / L"Uploaded" / wide(id + ".gif")
          : root / L"Sounds" / wide((title.empty() ? "Clip" : title) + "-" + id.substr(0, 8) + ".wav");
  if (!saveNew(p, b))
    return {{}, "Cannot save item"};
  if (!gif) {
    credit(id, by);
    if (publish)
      saveEdit(id, token);
    if (!pixels.empty() && ensure(fs::path(dir) / L"Artwork")) {
      error_code ec;
      fs::remove(artFile(id), ec);
      if (saveNew(artFile(id), pixels)) {
        lock_guard<mutex> guard(creditLock);
        artHashes.erase(id);
      }
    }
  }
  rescan = true;
  return {id, {}};
}
