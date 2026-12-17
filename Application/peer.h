extern S selectedGif;
using Byte = unsigned char;

S binary(S hex) {
  S b(hex.size() / 2, 0);
  size_t n;
  if (sodium_hex2bin((Byte *)b.data(), b.size(), hex.data(), hex.size(), nullptr, &n, nullptr) ||
      n != b.size())
    return {};
  return b;
}
S codeFor(S pub) {
  auto h = sha256(pub).substr(0, 12);
  for (auto &c : h)
    c = toupper(c);
  return h;
}
S publicHex, secret;
SOCKET udp = INVALID_SOCKET;
sockaddr_in localAddr{};
sockaddr_in endpoint(S addr, int port) {
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  inet_pton(AF_INET, addr.c_str(), &a.sin_addr);
  return a;
}
// Status shown to the Circle: O online, A away, B busy, I invisible (shown as offline).
char myPresence = 'O';
struct Peer {
  S pub, name;
  char presence = 'O';
  sockaddr_in addr{};
  bool want = false, incoming = false;
  ULONGLONG discovered = 0, seen = 0, lastPing = 0, lastReaction = 0;
};
map<S, Peer> peers;
// Members follow the host's clock so a PC with the wrong time or time zone can still ping.
// The host sends its time with every sync. 0.1.0 hosts don't, and the offset stays 0.
long long clockOffset = 0;
long long circleTime() {
  return (long long)time(nullptr) + clockOffset;
}
ULONGLONG lastSent = 0;
void refresh() {
  people.clear();
  for (auto &[c, p] : peers)
    if (p.want || p.incoming)
      people.push_back({c, p.name.empty() ? c : p.name,
                        !p.want                                       ? 'R'
                        : !p.incoming                                 ? 'P'
                        : p.seen && GetTickCount64() - p.seen < 13000 ? 'O'
                                                                      : 'F'});
  if (first >= (int)people.size())
    first = 0;
}
void initPeer() {
  WSAData ws;
  WSAStartup(MAKEWORD(2, 2), &ws);
  secret = binary(narrow(get(L"secret")));
  if (secret.size() != 32) {
    secret.resize(32);
    randombytes_buf(secret.data(), 32);
    put(L"secret", wide(hexbytes((Byte *)secret.data(), 32)));
  }
  W saved = get(L"presence", L"O");
  if (saved.size() == 1 && W(L"OABI").find(saved[0]) != W::npos)
    myPresence = char(saved[0]);
  Byte pub[32];
  crypto_scalarmult_base(pub, (Byte *)secret.data());
  publicHex = hexbytes(pub, 32);
  mycode = codeFor(publicHex);
}
bool openPeer(int port) {
  if (udp != INVALID_SOCKET)
    closesocket(udp);
  udp = socket(AF_INET, SOCK_DGRAM, 0);
  auto a = endpoint("0.0.0.0", port);
  if (bind(udp, (sockaddr *)&a, sizeof a)) {
    closesocket(udp);
    udp = INVALID_SOCKET;
    return false;
  }
  u_long one = 1;
  ioctlsocket(udp, FIONBIO, &one);
  int n = sizeof localAddr;
  getsockname(udp, (sockaddr *)&localAddr, &n);
  return true;
}
S ipText(sockaddr_in a) {
  char buf[48] = {};
  inet_ntop(AF_INET, &a.sin_addr, buf, sizeof buf);
  return buf;
}
#include "net.h"
S registration() {
  return username + " " + to_string(ntohs(localAddr.sin_port));
}
void direct(Peer &p, S kind, S data = "") {
  if (!p.addr.sin_port)
    return;
  // HELLO carries the status letter after the name. 0.1.0 clients ignore it.
  if (kind == "HELLO" && data.empty())
    data = S(1, myPresence);
  S payload = to_string(circleTime()) + " " + kind + " " + username + " " + data;
  S pub = binary(p.pub), msg = publicHex + S(24 + 16 + payload.size(), 0);
  if (pub.size() != 32)
    return;
  auto ptr = (Byte *)msg.data();
  randombytes_buf(ptr + 64, 24);
  if (crypto_box_easy(ptr + 88, (Byte *)payload.data(), payload.size(), ptr + 64, (Byte *)pub.data(),
                      (Byte *)secret.data()))
    return;
  sendto(udp, msg.data(), msg.size(), 0, (sockaddr *)&p.addr, sizeof p.addr);
}
void discover(vector<Item> &entries) {
  set<S> active;
  for (auto &e : entries) {
    if (!isHex(e.code, 64) || e.code == publicHex)
      continue;
    S c = codeFor(e.code), ip, name;
    int port;
    istringstream in(e.label);
    if (!(in >> ip >> port >> name) || port < 0 || port > 65535)
      continue;
    auto &p = peers[c];
    if (!p.pub.empty() && p.pub != e.code)
      continue;
    active.insert(c);
    p.pub = e.code;
    p.name = name.substr(0, 24);
    p.want = p.incoming = true;
    if (get(wide("mute" + c)) == L"1")
      muted.insert(c);
    p.discovered = GetTickCount64();
    p.addr = endpoint(ip, port);
    if (e.code == hostPub)
      p.addr.sin_addr.s_addr = resolved.load();
    if (port)
      direct(p, "HELLO");
    else
      p.seen = 0;
  }
  for (auto i = peers.begin(); i != peers.end();)
    if (!active.count(i->first))
      i = peers.erase(i);
    else
      ++i;
  refresh();
}
void sendSelection(S clip, S gif, W message) {
  if (GetTickCount64() - lastSent < 2000) {
    status = "Wait two seconds";
    return;
  }
  int n = 0;
  for (auto p : people)
    if (p.state == 'O' && !excluded.count(p.code)) {
      direct(peers[p.code], "PLAY", clip + " " + (gif.empty() ? "-" : gif) + " " + narrow(message));
      n++;
    }
  status = n ? "Ping sent to " + to_string(n) : "Select an online friend";
  if (n) {
    lastSent = GetTickCount64();
    usedSound(clip);
    play(clip); // the sender hears what they sent
  }
}
void ping(S clip) {
  sendSelection(clip, selectedGif, field(4));
}
void setPresence(char presence) {
  myPresence = presence;
  put(L"presence", W(1, wchar_t(presence)));
  for (auto &[c, p] : peers)
    direct(p, "HELLO");
}
W presenceName(char p) {
  return p == 'A' ? L"Away" : p == 'B' ? L"Busy" : p == 'I' ? L"Invisible" : L"Online";
}
void receive() {
  if (udp == INVALID_SOCKET || !ready)
    return;
  static map<S, ULONGLONG> used;
  char buf[768];
  sockaddr_in from{};
  int len = sizeof from;
  for (int i = 0; i < 32; i++) {
    int n = recvfrom(udp, buf, sizeof buf, 0, (sockaddr *)&from, &len);
    if (n < 0)
      break;

    if (n <= 104)
      continue;
    S pub(buf, 64), c = codeFor(pub);
    if (!peers.count(c) || peers[c].pub != pub)
      continue;
    auto &p = peers[c];
    S raw = binary(pub), plain(n - 104, 0), nonce(buf + 64, 24);
    if (raw.size() != 32 || used.count(nonce))
      continue;
    if (crypto_box_open_easy((Byte *)plain.data(), (Byte *)buf + 88, n - 88, (Byte *)buf + 64,
                             (Byte *)raw.data(), (Byte *)secret.data()))
      continue;
    istringstream input(plain);
    long long stamp;
    S kind, name;
    // Two minutes either way: 0.1.0 members still use their own clocks.
    if (!(input >> stamp >> kind >> name) || stamp < circleTime() - 120 || stamp > circleTime() + 120)
      continue;
    auto now = GetTickCount64();
    used[nonce] = now;
    for (auto it = used.begin(); it != used.end();)
      if (now - it->second > 300000)
        it = used.erase(it);
      else
        ++it;
    if (hostMode && !memberKnown(pub))
      continue;
    p.addr = from;
    if (kind == "HELLO") {
      S extra;
      input >> extra;
      char presence = extra.size() == 1 && S("OABI").find(extra[0]) != S::npos ? extra[0] : 'O';
      bool redraw = !p.seen || now - p.seen > 9000 || presence != p.presence;
      if (hostMode)
        noteAddress(pub, from);
      p.presence = presence;
      p.seen = presence == 'I' ? 0 : now; // invisible members are shown offline
      if (redraw) {
        direct(p, "HELLO");
        refresh();
        InvalidateRect(app, nullptr, FALSE);
      }
      continue;
    }
    if (!p.want || !p.incoming || quiet || muted.count(c))
      continue;
    if (kind == "REACT") {
      S emoji;
      input >> emoji;
      if ((emoji == "LOL" || emoji == "Love") && now - p.lastReaction >= 1900 && !fullscreen()) {
        p.lastReaction = now;
        reaction(wide(p.name), emoji);
      }
      continue;
    }
    // In a fullscreen app the sound still plays. Only the popup waits.
    if (kind != "PLAY" || now - p.lastPing < 1900)
      continue;
    S code, msg, animation;
    input >> code >> animation;
    getline(input >> ws, msg);
    for (auto &t : clips)
      if (t.code == code) {
        p.lastPing = now;
        senderName = wide(p.name);
        soundTitle = wide(t.label);
        pingText = wide(msg.substr(0, 36));
        rememberPing(p.name, code, t.label, pingText, animation == "-" ? "" : animation);
        receivePing(code, wide(p.name + "  /  " + t.label + "  " + msg.substr(0, 36)), animation, c);
        break;
      }
  }
}
