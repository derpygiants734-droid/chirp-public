// Check for updates: reads the newest release on the public GitHub repository,
// downloads its installer and checks it against the release's SHA256SUMS.
#include <wininet.h>
#define CHIRP_RELEASES "derpygiants734-droid/chirp-public"
struct UpdateResult {
  S version, error;
  W file;
};
atomic<bool> updateBusy{false};
S fetchURL(const S &url, S &error) {
  S out;
  error.clear();
  HINTERNET net = InternetOpenW(L"Chirp-Updater", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
  HINTERNET h = net ? InternetOpenUrlA(net, url.c_str(), "Accept: application/vnd.github+json\r\n", (DWORD)-1,
                                       INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE |
                                           INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI,
                                       0)
                    : nullptr;
  DWORD code = 0, size = sizeof code;
  if (!h)
    error = "Cannot reach GitHub";
  else if (!HttpQueryInfoW(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &code, &size, nullptr) || code != 200)
    error = code == 403 || code == 429 ? "GitHub is busy. Try again later." : "GitHub answered " + to_string(code);
  else {
    char buf[16384];
    DWORD got = 0;
    while (InternetReadFile(h, buf, sizeof buf, &got) && got) {
      out.append(buf, got);
      if (out.size() > 64u << 20) {
        error = "Download too large";
        break;
      }
    }
  }
  if (h)
    InternetCloseHandle(h);
  if (net)
    InternetCloseHandle(net);
  return error.empty() ? out : "";
}
// "1.2.3" -> {1,2,3}; anything else -> {-1}.
vector<int> versionParts(const S &v) {
  int x, y, z;
  char extra;
  if (v.size() > 14 || v.find_first_not_of("0123456789.") != S::npos ||
      sscanf(v.c_str(), "%4d.%4d.%4d%c", &x, &y, &z, &extra) != 3)
    return {-1};
  return {x, y, z};
}
void checkUpdates() {
  if (updateBusy.exchange(true))
    return;
  status = "Checking for updates...";
  InvalidateRect(app, nullptr, FALSE);
  thread([] {
    auto r = new UpdateResult;
    S &err = r->error;
    S json = fetchURL("https://api.github.com/repos/" CHIRP_RELEASES "/releases?per_page=1", err);
    // The list is newest first; take the first tag, e.g. "v0.2.1".
    size_t at = json.find("\"tag_name\"");
    at = at == S::npos ? at : json.find('"', json.find(':', at));
    S tag = at == S::npos ? "" : json.substr(at + 1, json.find('"', at + 1) - at - 1);
    if (err.empty() && (tag.size() < 2 || tag[0] != 'v' || versionParts(tag.substr(1))[0] < 0))
      err = "No release found on GitHub";
    if (err.empty() && versionParts(tag.substr(1)) > versionParts(narrow(CHIRP_VERSION_W))) {
      S v = tag.substr(1), name = "Chirp-Setup-v" + v + ".exe";
      S base = "https://github.com/" CHIRP_RELEASES "/releases/download/" + tag + "/";
      S sums = fetchURL(base + "SHA256SUMS", err), expected;
      istringstream lines(sums);
      for (S hash, file; lines >> hash >> file;)
        if (file == name || file == "*" + name)
          expected = hash;
      S installer = err.empty() ? fetchURL(base + name, err) : "";
      if (err.empty() && expected.size() != 64)
        err = "Release has no checksum for " + name;
      else if (err.empty() && sha256(installer) != expected)
        err = "Update checksum mismatch";
      if (err.empty()) {
        r->file = dir + wide(name);
        ofstream f(fs::path(r->file), ios::binary);
        f << installer;
        f.close();
        if (!f)
          err = "Cannot save update";
      }
      r->version = v;
    }
    PostMessageW(app, WM_APP + 8, 0, (LPARAM)r);
  }).detach();
}
void updateResult(UpdateResult *r) {
  updateBusy = false;
  status = !r->error.empty() ? "Update: " + r->error : r->file.empty() ? "Chirp is up to date" : "Update downloaded";
  if (!r->error.empty())
    MessageBoxW(app, wide("Could not check for updates.\n\n" + r->error).c_str(), L"Chirp", MB_OK | MB_ICONWARNING);
  else if (r->file.empty())
    MessageBoxW(app, L"You have the latest version (" CHIRP_VERSION_W L").", L"Chirp", MB_OK);
  else if (MessageBoxW(app, wide("Chirp " + r->version + " is downloaded and verified.\n\nExit Chirp and start the installer?").c_str(),
                       L"Chirp update", MB_YESNO | MB_ICONQUESTION) == IDYES &&
           (INT_PTR)ShellExecuteW(app, L"open", r->file.c_str(), nullptr, nullptr, SW_SHOW) > 32)
    DestroyWindow(app);
}
