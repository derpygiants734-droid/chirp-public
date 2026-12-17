// Run only against a disposable test Circle with generated audio and image fixtures.
#include "../Application/main.cpp"
int main(int argc, char **argv) {
  if (argc != 4 || sodium_init() < 0)
    return 1;
  WSAData ws;
  WSAStartup(MAKEWORD(2, 2), &ws);
  secret.resize(32);
  randombytes_buf(secret.data(), 32);
  Byte pub[32];
  crypto_scalarmult_base(pub, (Byte *)secret.data());
  publicHex = hexbytes(pub, 32);
  username = "Finch";
  string code;
  ifstream(argv[1]) >> code;
  if (!parseInvite(code))
    return 2;
  string mode = argv[2];
  auto call = [](S route, S data = "") { return request(server, key, route, data); };
  auto sync = call("sync/", registration());
  if (mode == "expired") {
    if (sync.error != "Invite expired or access removed")
      return 3;
    puts("Expired invite rejected");
    return 0;
  }
  if (!sync.error.empty()) {
    puts(sync.error.c_str());
    return 4;
  }
  auto folder = filesystem::path(argv[3]);
  auto read = [&](W n) { return readfile((folder / n).wstring()); };
  S clip;
  for (W f : {L"tone.mp3", L"tone.ogg", L"tone.wav"}) {
    S b = read(f);
    clip = makeClip(b, 1, 10);
    if (clip.size() != 882044 || makeClip(b, 0, 10.1).size() || makeClip(b, 1, 0.5).size() != 44144) {
      printf("Trim failed %s %zu\n", narrow(f).c_str(), clip.size());
      return 5;
    }
  }
  puts("WAV, MP3, Ogg trim and duration limits passed");
  S gif = read(L"demo.gif");
  auto sound = call("upload/Tone", clip), image = call("importgif", gif);
  if (mode == "locked") {
    if (image.error != "Uploads disabled by host" || sound.error != image.error)
      return 6;
    puts("Read-only mode passed");
    return 0;
  }
  if (!isHex(sound.data, 64) || !isHex(image.data, 64)) {
    puts(sound.error.c_str());
    puts(image.error.c_str());
    return 7;
  }
  Sleep(1500);
  auto current = call("sync/", registration());
  if (current.data.find(sound.data) == S::npos)
    return 8;
  auto wav = call("file/" + sound.data);
  if (sha256(wav.data) != sound.data || wav.data.size() != 882044)
    return 9;
  if (call("catalog").data.find(image.data) == S::npos || call("gif/" + image.data).data != gif)
    return 10;
  puts("Shared upload, refresh and content hashes passed");
  // 0.2.1: Add sound decodes on this PC; publish carries an edit code and optional artwork.
  S source = read(L"tone.mp3");
  auto wave = call("waveform", source), range = call("listen/audio/0/11", source);
  if (wave.data.size() != 1028 || range.data.size() != 44 + 11 * 88200)
    return 11;
  puts("Local waveform and 60-second range passed");
  S art(320 * 160 * 3, 'x'), editCode(64, 'a'), other(64, 'b'), piece = makeClip(source, 2, 3);
  auto shared = call("publish/art/", editCode + "\nMy Tone\n" + art + piece);
  if (!isHex(shared.data, 64))
    return puts(shared.error.c_str()), 12;
  Sleep(1500);
  S list = call("sync/", registration()).data;
  if (list.find("S " + shared.data + " My Tone\n") == S::npos || list.find("N " + shared.data) == S::npos ||
      list.find("B " + shared.data + " Finch") == S::npos || list.find("T " + shared.data + " " + sha256(art)) == S::npos)
    return 13;
  if (call("thumbnail/" + shared.data).data != art)
    return 14;
  if (call("rename/" + shared.data, other + "\nStolen\n").error.empty())
    return 15;
  if (!call("rename/" + shared.data, editCode + "\nRenamed Tone\n").error.empty())
    return 16;
  Sleep(1500);
  if (call("sync/", registration()).data.find("S " + shared.data + " Renamed Tone\n") == S::npos)
    return 17;
  puts("Publish with artwork, uploader credit, NEW, thumbnail and owner-only rename passed");
  return 0;
}
