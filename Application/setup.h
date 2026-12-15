S networkAddress() {
  ULONG n = 0;
  GetAdaptersInfo(nullptr, &n);
  if (!n)
    return {};
  vector<Byte> buf(n);
  auto list = (IP_ADAPTER_INFO *)buf.data();
  if (GetAdaptersInfo(list, &n) != ERROR_SUCCESS)
    return {};
  S fallback;
  for (auto a = list; a; a = a->Next) {
    S ip = a->IpAddressList.IpAddress.String;
    if (ip == "0.0.0.0" || ip.rfind("127.", 0) == 0)
      continue;
    if (S(a->GatewayList.IpAddress.String) != "0.0.0.0")
      return ip;
    if (fallback.empty())
      fallback = ip;
  }
  return fallback;
}
bool activateHost(W location) {
  root = location;
  if (!openPeer(circlePort)) {
    status = "UDP port 49317 is busy";
    return false;
  }
  if (!setupRoot()) {
    status = "Choose a writable folder without shortcuts";
    return false;
  }
  {
    lock_guard<mutex> guard(memberLock);
    invite = narrow(get(L"invite"));
    if (!isHex(invite, 32))
      invite = randomHex();
    uploads = get(L"uploads") != L"0";
    members.clear();
    loadList();
  }
  if (!startService()) {
    status = "Check the folder and port 49317";
    return false;
  }
  hostMode = true;
  hostPub = publicHex;
  localIP = narrow(get(L"advertise"));
  if (localIP.empty())
    localIP = networkAddress();
  key = invite;
  put(L"folder", location);
  put(L"role", L"host");
  put(L"invite", wide(invite));
  put(L"created", L"yes");
  status = "Indexing your Circle...";
  return true;
}
bool parseInvite(S s) {
  if (s.rfind("CC1:", 0) != 0)
    return false;
  auto cut = s.find(':', 4);
  if (cut == S::npos)
    return false;
  auto addr = s.substr(4, cut - 4), pub = s.substr(cut + 1, 64);
  if (!addressOK(addr) || !isHex(pub, 64) || s.size() != cut + 98 || s[cut + 65] != ':' ||
      pub == publicHex)
    return false;
  S token = s.substr(cut + 66);
  if (!isHex(token, 32))
    return false;
  if (!openPeer(0))
    return false;
  server = addr;
  hostPub = pub;
  key = token;
  return true;
}
void resumeCircle() {
  if (get(L"created") != L"yes")
    return;
  if (get(L"role") == L"host") {
    activateHost(get(L"folder"));
    return;
  }
  if (parseInvite(narrow(get(L"join"))))
    status = "Reconnecting...";
}
bool profile() {
  if (busy) {
    status = "Please wait for the connection";
    return false;
  }
  username = safe(field(0)).substr(0, 24);
  if (username.empty()) {
    status = "Enter a display name";
    return false;
  }
  put(L"name", wide(username));
  return true;
}
void joinCircle() {
  if (!profile())
    return;
  W input = field(1);
  if (!parseInvite(narrow(input))) {
    status = "Paste a complete Circle invite";
    return;
  }
  put(L"role", L"member");
  put(L"join", input);
  status = "Joining and syncing...";
  syncboard();
}
bool creating = false;
void chooseFolder() {
  if (!profile())
    return;
  BROWSEINFOW info{};
  info.hwndOwner = app;
  info.lpszTitle = L"Choose a dedicated folder for Sounds and GIFs";
  info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
  auto chosen = SHBrowseForFolderW(&info);
  if (!chosen)
    return;
  wchar_t folder[MAX_PATH] = {};
  bool ok = SHGetPathFromIDListW(chosen, folder);
  CoTaskMemFree(chosen);
  if (!ok || W(folder).size() > 170) {
    status = "Choose a shorter local folder path";
    return;
  }
  SetWindowTextW(fields[1], folder);
}
void confirmFolder() {
  if (!profile())
    return;
  W folder = field(1);
  if (folder.size() < 4 || folder.size() > 170 || folder[1] != L':' ||
      !fs::path(folder).is_absolute() || !plain(folder)) {
    status = "Choose an existing local folder";
    return;
  }
  if (MessageBoxW(app,
                  L"Share supported media in Sounds and GIFs inside this folder with everyone who "
                  L"joins? Other files stay private.",
                  L"Host this Circle", MB_YESNO | MB_DEFBUTTON2) != IDYES)
    return;
  if (activateHost(folder)) {
    SetWindowTextW(fields[3], wide(localIP).c_str());
    navigate(1);
    syncboard();
  }
}
void copyInvite() {
  S address = narrow(field(3));
  if (!addressOK(address)) {
    status = "Enter a reachable host address";
    return;
  }
  localIP = address;
  put(L"advertise", wide(address));
  S code = "CC1:" + address + ":" + publicHex + ":" + invite;
  if (!OpenClipboard(app))
    return;
  HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, code.size() + 1);
  if (mem) {
    void *ptr = GlobalLock(mem);
    if (ptr) {
      memcpy(ptr, code.c_str(), code.size() + 1);
      GlobalUnlock(mem);
      EmptyClipboard();
      if (SetClipboardData(CF_TEXT, mem))
        status = "Invite copied. Share privately.";
      else
        GlobalFree(mem);
    }
  }
  CloseClipboard();
}
void rotateInvite(S id = {}) {
  if (MessageBoxW(app,
                  id.empty()
                      ? L"Replace the invite? Existing members stay connected."
                      : L"Remove this member and replace the invite? Other members stay connected.",
                  L"Chirp Circle", MB_YESNO | MB_DEFBUTTON2) != IDYES)
    return;
  {
    lock_guard<mutex> guard(memberLock);
    invite = randomHex();
    put(L"invite", wide(invite));
    if (!id.empty()) {
      members.erase(id);
      saveList();
      peers.erase(codeFor(id));
      refresh();
    }
  }
  status = "Invite replaced";
  syncboard();
}
void leaveCircle() {
  if (MessageBoxW(app,
                  L"Disconnect and close Chirp Circle? Reopen to join or create another Circle. Shared "
                  L"files stay on disk. Hosting again will require a new invite.",
                  L"Leave Circle", MB_YESNO | MB_DEFBUTTON2) != IDYES)
    return;
  lock_guard<mutex> guard(memberLock);
  for (auto k : {L"role", L"created", L"join", L"invite", L"folder", L"advertise", L"secret"})
    put(k, L"");
  DeleteFileW((dir + L"members.txt").c_str());
  DestroyWindow(app);
  ExitProcess(0);
}
