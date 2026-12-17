// Add sound. The waveform is a sample count at 8 kHz followed by 1024 unsigned peaks. All decoding
// happens on this PC; only the final clip is shared with the Circle.
S peaks, audioSource;
double sourceLength = 0, playUntil = 0;
int trackTicks = 0, rangeStart = 0, rangeEnd = 0;
constexpr int minTicks = 5, maxTicks = 1000, maxRange = 6000;
int rangeSize() {
  return rangeEnd - rangeStart;
}
bool rangePlaying = false;
int clipGain = 100, dragPart = 0;
unsigned auditionSerial = 0;
bool analyzing = false, publishing = false;
bool uploadDialog() {
  return page == 3 && editing.empty();
}
double trimValue(int i) {
  return wcstod(field(i).c_str(), nullptr);
}
W decimal(double t) {
  wchar_t str[48];
  swprintf(str, 48, L"%.2f", t);
  return str;
}
void setTicks(int start, int length) {
  SetWindowTextW(fields[5], decimal(start / 100.).c_str());
  SetWindowTextW(fields[6], decimal(length / 100.).c_str());
}
int ticks(int i) {
  W text = field(i);
  if (text.empty() || text.size() > 10 || text.find_first_not_of(L"0123456789.") != W::npos)
    return -1;
  auto dot = text.find(L'.');
  if (dot != W::npos && (text.size() - dot > 3 || text.find(L'.', dot + 1) != W::npos || text.size() == 1))
    return -1;
  double n = trimValue(i);
  return n > 86400 ? -1 : int(round(n * 100));
}
bool validTrim() {
  int start = ticks(5), length = ticks(6);
  return start >= rangeStart && length >= minTicks && length <= maxTicks && start + length <= rangeEnd;
}
void nudge(int i, int step) {
  int length = clamp(ticks(6), minTicks, min(maxTicks, rangeSize()));
  int start = clamp(ticks(5), rangeStart, rangeEnd - length);
  if (i == 5)
    start = clamp(start + step, rangeStart, rangeEnd - length);
  else
    length = clamp(length + step, minTicks, min(maxTicks, rangeEnd - start));
  setTicks(start, length);
}
bool readPeaks(const S &data) {
  if (data.size() != 1028)
    return false;
  uint32_t samples = 0;
  memcpy(&samples, data.data(), 4);
  if (!samples || samples > 3600 * 8000)
    return false;
  trackTicks = int(samples / 80);
  if (trackTicks < minTicks)
    return false;
  sourceLength = trackTicks / 100.;
  peaks = data.substr(4);
  rangeStart = 0;
  rangeEnd = min(maxRange, trackTicks);
  setTicks(0, min(maxTicks, rangeEnd));
  return true;
}
S trimRoute() {
  if (!validTrim())
    return "";
  return "preview/audio/" + to_string(ticks(5) / 100.) + "/" + to_string(ticks(6) / 100.);
}
S rangeRoute() {
  return "listen/audio/" + to_string(rangeStart / 100.) + "/" + to_string(rangeSize() / 100.);
}
bool auditioning() {
  return playUntil > nowMs() && playSerial == auditionSerial && !playing.empty();
}
void endAudition() {
  if (auditioning())
    stopAudio();
  playUntil = 0;
  KillTimer(app, 21);
}
void audition(bool range = false) {
  rangePlaying = range;
  endAudition();
  stopAudio();
  auditionSerial = ++playSerial;
  playing = selection;
  scaleSound(playing, volume, clipGain);
  if (PlaySoundA(playing.data(), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT)) {
    playUntil = nowMs() + (playing.size() - 44) / 88.2;
    SetTimer(app, 21, 40, nullptr);
  } else
    status = "Audio output unavailable";
}
void previewTrim(bool range = false) {
  if (auditioning()) {
    endAudition();
    return;
  }
  if (trimming || analyzing || publishing)
    return;
  S r = range ? rangeRoute() : trimRoute();
  if (audioSource.empty() || !trackTicks || r.empty()) {
    status = "Choose a valid selection up to 10 seconds";
    return;
  }
  if (!selection.empty() && r == previewRoute) {
    audition(range);
    return;
  }
  trimming = true;
  status = "Preparing preview...";
  job(r, audioSource);
}
constexpr int waveX = 339, waveWidth = 475;
double bounded(double n, double top) {
  return isfinite(n) ? clamp(n, 0., top) : 0.;
}
int wavePos(int tick, bool overview = false) {
  int left = overview ? 0 : rangeStart, width = overview ? trackTicks : rangeSize();
  return waveX + int(round(waveWidth * bounded(tick - left, width) / max(1, width)));
}
int anchorStart, anchorEnd, anchorAt, clipStart, clipLength;
int tickAt(int x, bool overview) {
  return (overview ? 0 : rangeStart) +
         int(round(bounded((x - waveX) / double(waveWidth), 1) * (overview ? trackTicks : rangeSize())));
}
void dragUpload(int x) {
  if (dragPart == 4) {
    clipGain = clamp(int(round((x - 258) * 100. / 556)), 0, 100);
    if (auditioning())
      audition(rangePlaying);
  } else {
    bool overview = dragPart > 4;
    int pos = tickAt(x, overview), low = overview ? 0 : rangeStart, high = overview ? trackTicks : rangeEnd;
    int limit = overview ? maxRange : maxTicks, mode = overview ? dragPart - 4 : dragPart;
    int a = anchorStart, b = anchorEnd;
    if (mode == 1)
      a = clamp(pos, max(low, b - limit), b - minTicks);
    if (mode == 2)
      b = clamp(pos, a + minTicks, min(high, a + limit));
    if (mode == 3) {
      int span = b - a;
      a = clamp(pos - anchorAt + anchorStart, low, high - span);
      b = a + span;
    }
    if (overview) {
      rangeStart = a;
      rangeEnd = b;
      int length = min(clipLength, b - a);
      setTicks(clamp(clipStart + (mode == 3 ? a - anchorStart : 0), a, b - length), length);
    } else
      setTicks(a, b - a);
  }
  InvalidateRect(app, nullptr, FALSE);
}
bool beginDrag(int x, int y) {
  if (!uploadDialog() || publishing || trimming || analyzing)
    return false;
  if (x >= 248 && x <= 824 && y >= 494 && y <= 524)
    dragPart = 4;
  else if (trackTicks && x >= 329 && x <= 824 && y >= 100 && y <= 216) {
    endAudition();
    bool overview = y < 141;
    clipLength = clamp(ticks(6), minTicks, min(maxTicks, rangeSize()));
    clipStart = clamp(ticks(5), rangeStart, rangeEnd - clipLength);
    anchorStart = overview ? rangeStart : clipStart;
    anchorEnd = overview ? rangeEnd : clipStart + clipLength;
    anchorAt = tickAt(x, overview);
    int l = wavePos(anchorStart, overview), r = wavePos(anchorEnd, overview);
    if (abs(x - l) <= 5 || abs(x - r) <= 5)
      dragPart = abs(x - l) < abs(x - r) ? 1 : 2;
    else {
      dragPart = 3;
      if (x < l || x > r)
        anchorAt = anchorStart + (anchorEnd - anchorStart) / 2;
    }
    if (overview)
      dragPart += 4;
  } else
    return false;
  SetCapture(app);
  dragUpload(x);
  return true;
}
void browseAudio() {
  if (trimming || analyzing || publishing)
    return;
  if (key.empty()) {
    status = "Join a Circle first";
    return;
  }
  wchar_t p[1024] = {};
  OPENFILENAMEW o{sizeof o};
  o.hwndOwner = app;
  o.lpstrFile = p;
  o.nMaxFile = 1024;
  o.lpstrFilter = L"Audio clips\0*.wav;*.mp3;*.ogg\0";
  o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (!GetOpenFileNameW(&o))
    return;
  filesystem::path file(p);
  error_code ec;
  if (filesystem::file_size(file, ec) > 64000000 || ec) {
    status = "Choose a readable file under 64 MB";
    return;
  }
  S raw = readfile(p);
  if (raw.empty()) {
    status = "Could not read audio";
    return;
  }
  endAudition();
  source = p;
  selection.clear();
  previewRoute.clear();
  sourceLength = 0;
  trackTicks = rangeStart = rangeEnd = 0;
  peaks.clear();
  W name = file.stem().wstring().substr(0, 28);
  for (auto &c : name)
    if (c > 127 || (!isalnum(c) && W(L" _.-").find(c) == W::npos))
      c = L' ';
  SetWindowTextW(fields[7], name.c_str());
  setTicks(0, 0);
  audioSource = move(raw);
  analyzing = true;
  status = "Reading waveform...";
  job("waveform", audioSource);
}
void upload() {
  if (trimming || analyzing || publishing) {
    status = "Audio is still processing";
    return;
  }
  source.clear();
  audioSource.clear();
  editing.clear();
  thumbnail.clear();
  selection.clear();
  previewRoute.clear();
  peaks.clear();
  sourceLength = 0;
  trackTicks = rangeStart = rangeEnd = 0;
  clipGain = 100;
  setTicks(0, 0);
  SetWindowTextW(fields[7], L"");
  status = "Audio is trimmed on this PC. Only the final clip is shared.";
  navigate(3);
}
void cancelUpload() {
  if (publishing)
    return;
  endAudition();
  audioSource.clear();
  selection.clear();
  source.clear();
  thumbnail.clear();
  status = ready ? (hostMode ? "Hosting   /   Circle online" : "Connected   /   Circle online") : "Reconnecting...";
  navigate(0);
}
