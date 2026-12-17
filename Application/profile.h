// Profile-local library: combos, packs and ping history. It stores references only, never copies
// of shared sounds, and it stays on this PC.
struct Combo {
  W title;
  S code, gif;
  W message;
};
struct Pack {
  W title;
  set<S> ids;
  S cover;
};
struct Receipt {
  time_t when;
  S sender, code, title;
  W message;
  S gif;
};
vector<Combo> combos;
vector<Pack> packs;
vector<Receipt> receipts;
bool keepHistory = true;
int historyTop = 0, comboTop = 0, packTop = 0, activePack = -1, durationFilter = -1;
int section = 0;
bool floating = false;
RECT normalRect{};
int floatTop = 0;
S encodeText(W text) {
  return hexbytes(reinterpret_cast<unsigned char *>(text.data()), int(text.size() * sizeof(wchar_t)));
}
W decodeText(S encoded) {
  S raw = binary(encoded);
  if (raw.size() % sizeof(wchar_t))
    return {};
  W value(raw.size() / sizeof(wchar_t), 0);
  memcpy(value.data(), raw.data(), raw.size());
  return value;
}
W libraryPath() {
  return dir + L"library-" + wide(mycode) + L".txt";
}
bool saveLibrary() {
  W file = libraryPath(), temp = file + L".tmp";
  ofstream out(filesystem::path(temp), ios::binary);
  for (const auto &c : combos)
    out << "C " << encodeText(c.title) << ' ' << c.code << ' ' << quoted(c.gif) << ' '
        << quoted(encodeText(c.message)) << '\n';
  for (const auto &p : packs) {
    out << "P " << encodeText(p.title) << ' ' << quoted(p.cover);
    for (auto &id : p.ids)
      out << ' ' << id;
    out << '\n';
  }
  for (const auto &r : receipts)
    out << "H " << r.when << ' ' << quoted(r.sender) << ' ' << r.code << ' ' << quoted(r.title) << ' '
        << quoted(encodeText(r.message)) << ' ' << quoted(r.gif) << '\n';
  out.close();
  if (out && MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    return true;
  status = "Could not save local library";
  return false;
}
void loadLibrary() {
  combos.clear();
  packs.clear();
  receipts.clear();
  keepHistory = get(L"keepHistory", L"1") == L"1";
  ifstream file(filesystem::path(libraryPath()), ios::binary);
  S line;
  while (getline(file, line)) {
    istringstream in(line);
    char kind;
    S title, msg, id;
    if (!(in >> kind))
      continue;
    if (kind == 'C') {
      Combo c;
      if (in >> title >> c.code >> quoted(c.gif) >> quoted(msg)) {
        c.title = decodeText(title);
        c.message = decodeText(msg);
        if (!c.title.empty() && (c.gif.empty() || validGif(c.gif)))
          combos.push_back(c);
      }
    } else if (kind == 'P') {
      Pack p;
      if (!(in >> title >> quoted(p.cover)))
        continue;
      p.title = decodeText(title);
      while (in >> id)
        p.ids.insert(id);
      if (!p.title.empty() && (p.cover.empty() || validGif(p.cover)))
        packs.push_back(p);
    } else if (kind == 'H' && receipts.size() < 50) {
      Receipt r;
      if (in >> r.when >> quoted(r.sender) >> r.code >> quoted(r.title) >> quoted(msg) >> quoted(r.gif)) {
        r.message = decodeText(msg);
        if (r.gif.empty() || validGif(r.gif))
          receipts.push_back(r);
      }
    }
  }
}
void rememberPing(S sender, S code, S title, W message, S gif) {
  if (!keepHistory)
    return;
  if (!validGif(gif))
    gif.clear();
  receipts.insert(receipts.begin(), {time(nullptr), sender, code, title, message, gif});
  if (receipts.size() > 50)
    receipts.pop_back();
  saveLibrary();
  InvalidateRect(app, nullptr, FALSE);
}
const Item *lookup(const S &id) {
  for (auto &t : clips)
    if (t.code == id)
      return &t;
  return nullptr;
}
bool matchesClip(const Item &t, W query) {
  if (durationFilter >= 0 && durationFilter != t.seconds)
    return false;
  W name = wide(t.label + " " + t.by);
  auto lower = [](wchar_t c) { return towlower(c); };
  transform(query.begin(), query.end(), query.begin(), lower);
  transform(name.begin(), name.end(), name.begin(), lower);
  return name.find(query) != W::npos;
}
