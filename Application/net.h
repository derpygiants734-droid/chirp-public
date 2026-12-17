// One encrypted request per TCP connection. Each side contributes fresh randomness.
#include "library.h"
constexpr int circlePort = 49317;
bool hostMode = false;
S hostPub, invite, localIP;
struct Member {
  S name, ip;
  int port = 0;
  ULONGLONG seen = 0;
};
mutex memberLock;
map<S, Member> members;
bool uploads = true;
atomic<int> clients{0};
atomic<bool> live{false};
S randomHex() {
  Byte bytes[16];
  randombytes_buf(bytes, 16);
  return hexbytes(bytes, 16);
}
bool isHex(const S &s, size_t n) {
  return s.size() == n && s.find_first_not_of("0123456789abcdef") == S::npos;
}
bool addressOK(S s) {
  return !s.empty() && s.size() <= 120 &&
         s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") ==
             S::npos;
}
void saveList() {
  W all;
  for (auto &[id, m] : members)
    all += wide(id + " " + m.name + "\n");
  ofstream f(fs::path(dir + L"members.txt"), ios::binary);
  f << narrow(all);
}
void loadList() {
  ifstream f(fs::path(dir + L"members.txt"));
  S id, name;
  while (f >> id >> name)
    if (isHex(id, 64) && members.size() < 32)
      members[id].name = name;
}
bool memberKnown(S pub) {
  lock_guard<mutex> lock(memberLock);
  return members.count(pub);
}
void noteAddress(S pub, sockaddr_in from) {
  lock_guard<mutex> lock(memberLock);
  if (members.count(pub)) {
    auto &m = members[pub];
    m.ip = ipText(from);
    m.port = ntohs(from.sin_port);
    m.seen = GetTickCount64();
  }
}
Response serve(S peer, S token, S route, const S &data, S ip) {
  bool owner = peer == publicHex;
  bool sync = route.rfind("sync/", 0) == 0, allow;
  S listing = "I ready\nC " + to_string((long long)time(nullptr)) + "\n";
  {
    lock_guard<mutex> lock(memberLock);
    if (!owner) {
      if (!members.count(peer)) {
        if (!sync || token.size() != invite.size() ||
            sodium_memcmp(token.data(), invite.data(), invite.size()))
          return {{}, "Invite expired or access removed"};
        if (members.size() >= 32)
          return {{}, "Circle full"};
      }
      if (sync) {
        S name;
        int port;
        istringstream in(data);
        if (!(in >> name >> port) || name.size() > 24 || safe(wide(name)) != name || port < 1 ||
            port > 65535)
          return {{}, "Invalid member"};
        auto &entry = members[peer];
        if (entry.name != name) {
          entry.name = name;
          saveList();
        }
        if (entry.ip != ip || GetTickCount64() - entry.seen > 40000) {
          entry.ip = ip;
          entry.port = port;
        }
        entry.seen = GetTickCount64();
      }
    }
    allow = owner || uploads;
    if (sync) {
      if (!owner)
        listing +=
            "D " + publicHex + " host " + to_string(circlePort) + " " + narrow(get(L"name")) + "\n";
      for (auto &[id, m] : members)
        if (id != peer && (owner || (m.port && GetTickCount64() - m.seen < 40000)))
          listing += "D " + id + " " + (m.ip.empty() ? "offline" : m.ip) + " " +
                     to_string(GetTickCount64() - m.seen < 40000 ? m.port : 0) + " " + m.name + "\n";
    }
  }
  if (!sync) {
    S by;
    {
      lock_guard<mutex> lock(memberLock);
      by = owner ? narrow(get(L"name")) : members.count(peer) ? members[peer].name : "";
    }
    auto result = mediaRoute(route, data, allow, by, owner);
    if (result.error.empty() && (route == "importgif" || route.rfind("upload/", 0) == 0 ||
                                 route.rfind("publish/", 0) == 0 || route.rfind("rename/", 0) == 0))
      scanLibrary();
    return result;
  }
  lock_guard<mutex> lock(libLock);
  if (library.version.empty())
    return {{}, "Waiting for shared folder"};
  if (library.version != route.substr(5))
    listing += "V " + library.version + "\n" + library.manifest;
  return {move(listing), {}};
}
struct Channel {
  SOCKET fd = INVALID_SOCKET;
  ~Channel() {
    if (fd != INVALID_SOCKET)
      closesocket(fd);
  }
  void timeouts() {
    int t = 10000;
    for (int opt : {SO_RCVTIMEO, SO_SNDTIMEO})
      setsockopt(fd, SOL_SOCKET, opt, (char *)&t, sizeof t);
  }
  bool io(bool write, char *p, int n) {
    while (n > 0) {
      int k = write ? send(fd, p, n, 0) : recv(fd, p, n, 0);
      if (k <= 0)
        return false;
      n -= k;
      p += k;
    }
    return true;
  }
  bool sendText(S s) {
    uint32_t n = htonl(s.size());
    return io(true, (char *)&n, 4) && io(true, s.data(), s.size());
  }
  S readText(unsigned limit) {
    uint32_t n;
    if (!io(false, (char *)&n, 4) || (n = ntohl(n)) > limit)
      return {};
    S s(n, 0);
    return io(false, s.data(), n) ? s : S();
  }
};
S cryptBox(bool encrypt, const S &in, const S &nonce, const S &pub) {
  if (nonce.size() != 24 || pub.size() != 32 || secret.size() != 32 || (!encrypt && in.size() < 16))
    return {};
  S out(encrypt ? in.size() + 16 : in.size() - 16, 0);
  auto fn = encrypt ? crypto_box_easy : crypto_box_open_easy;
  if (fn((Byte *)out.data(), (Byte *)in.data(), in.size(), (Byte *)nonce.data(), (Byte *)pub.data(),
         (Byte *)secret.data()))
    return {};
  return out;
}
void acceptClient(SOCKET fd, S ip) {
  Channel connection{fd};
  connection.timeouts();
  S challenge(24, 0);
  randombytes_buf(challenge.data(), 24);
  if (!connection.sendText(challenge))
    return;
  S head = connection.readText(64);
  if (head.size() != 64)
    return;
  S pub = head.substr(0, 32), id = hexbytes((Byte *)pub.data(), 32);
  if (id == publicHex)
    return;
  S transcript = "Circle request v1" + challenge + head;
  S nonce = binary(sha256(transcript)).substr(0, 24);
  S plain = cryptBox(false, connection.readText(8000500), nonce, pub);
  auto pos = plain.find('\n');
  if (pos == S::npos || pos < 34 || pos > 200 || plain[32] != ' ')
    return;
  Response r = serve(id, plain.substr(0, 32), plain.substr(33, pos - 33), plain.substr(pos + 1), ip);
  nonce[0] ^= 1;
  connection.sendText(cryptBox(true, r.error.empty() ? "+" + r.data : "-" + r.error, nonce, pub));
}
bool startService() {
  if (live)
    return true;
  if (!setupRoot())
    return false;
  SOCKET listener = socket(AF_INET, SOCK_STREAM, 0);
  auto addr = endpoint("0.0.0.0", circlePort);
  if (bind(listener, (sockaddr *)&addr, sizeof addr) || listen(listener, 8)) {
    closesocket(listener);
    return false;
  }
  live = true;
  thread([] {
    for (;;) {
      rescan = false;
      try {
        scanLibrary();
      } catch (...) {
      }
      for (int i = 0; i < 50 && !rescan; i++)
        Sleep(100);
    }
  }).detach();
  thread([listener] {
    for (;;) {
      sockaddr_in a{};
      int n = sizeof a;
      SOCKET client = accept(listener, (sockaddr *)&a, &n);
      if (client == INVALID_SOCKET) {
        Sleep(200);
        continue;
      }
      if (clients >= 8) {
        closesocket(client);
        continue;
      }
      ++clients;
      thread([client, ip = ipText(a)] {
        try {
          acceptClient(client, ip);
        } catch (...) {
        }
        --clients;
      }).detach();
    }
  }).detach();
  return true;
}
atomic<ULONG> resolved{0};
// Add sound works on this PC: the waveform, the range and the final clip are decoded here.
bool localRoute(const S &route) {
  return route == "waveform" || route.rfind("preview/audio/", 0) == 0 ||
         route.rfind("listen/audio/", 0) == 0;
}
Response request(S host, S token, S route, S data = "") {
  try {
    if (route == "waveform") {
      S peaks = waveform(data);
      if (peaks.empty())
        return {{}, "Could not read this audio"};
      return {move(peaks), {}};
    }
    if (localRoute(route)) {
      bool range = route[0] == 'l';
      double start = 0, length = 0;
      if (sscanf(route.c_str() + (range ? 13 : 14), "%lf/%lf", &start, &length) == 2) {
        auto wav = makeClip(data, start, length, range ? 60 : 10);
        if (!wav.empty())
          return {move(wav), {}};
      }
      return {{}, "Cannot decode this selection"};
    }
    if (hostMode)
      return serve(publicHex, "", route, data, "");
    if (!addressOK(host) || !isHex(token, 32) || !isHex(hostPub, 64))
      return {{}, "Join a Circle first"};
    addrinfo hint{}, *list = nullptr;
    hint.ai_family = AF_INET;
    hint.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), to_string(circlePort).c_str(), &hint, &list))
      return {{}, "Cannot resolve host"};
    sockaddr_in dst = *(sockaddr_in *)list->ai_addr;
    freeaddrinfo(list);
    Channel c{socket(AF_INET, SOCK_STREAM, 0)};
    c.timeouts();
    if (connect(c.fd, (sockaddr *)&dst, sizeof dst))
      return {{}, "Host offline"};
    S nonce = c.readText(24), head = binary(publicHex) + S(32, 0);
    if (nonce.size() != 24)
      return {{}, "No Circle response"};
    randombytes_buf(head.data() + 32, 32);
    S transcript = "Circle request v1" + nonce + head;
    nonce = binary(sha256(transcript)).substr(0, 24);
    S pub = binary(hostPub);
    if (!c.sendText(head) || !c.sendText(cryptBox(true, token + " " + route + "\n" + data, nonce, pub)))
      return {{}, "Connection lost"};
    nonce[0] ^= 1;
    S reply = cryptBox(false, c.readText(8000500), nonce, pub);
    if (reply.empty())
      return {{}, "Check invite and host"};
    if (reply.front() != '+')
      return {{}, reply.substr(1, 75)};
    resolved = dst.sin_addr.s_addr;
    return {reply.substr(1), {}};
  } catch (...) {
    return {{}, "Media or connection error"};
  }
}
