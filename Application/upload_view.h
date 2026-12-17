void uploadView() {
  box(211, 14, 658, 658, side, 21);
  label(249, 38, 470, L"Upload a Sound", 26, ink, true);
  btn(789, 31, 43, L"×", cancelUpload);
  label(250, 75, 250, L"Preview", 16, ink, true);
  label(410, 75, 420,
        trackTicks ? decimal(sourceLength) + L"s     /     Range " + decimal(rangeSize() / 100.) +
                         L"s     /     Clip " + decimal(max(0, ticks(6)) / 100.) + L"s"
                   : L"WAV, MP3 or OGG   /   64 MB",
        15, dim);
  box(249, 99, 581, 122, bg, 11);
  for (bool overview : {true, false}) {
    int y = overview ? 120 : 181, half = overview ? 14 : 30;
    btn(256, y - 19, 70,
        auditioning() && rangePlaying == overview ? L"Stop" : overview ? L"▷ Part" : L"▶ Clip",
        [overview] { previewTrim(overview); });
    if (peaks.empty())
      continue;
    int start = overview ? rangeStart : clamp(ticks(5), rangeStart, rangeEnd);
    int span = overview ? rangeSize() : clamp(ticks(6), 0, maxTicks);
    int left = wavePos(start, overview), right = wavePos(start + span, overview);
    int current = auditioning() && rangePlaying == overview
                      ? wavePos(start + span - int((playUntil - nowMs()) / 10), overview)
                      : left;
    int high = max(1, int(*max_element((unsigned char *)peaks.data(), (unsigned char *)peaks.data() + peaks.size())));
    auto sample = [&](int i) { return min(1023, int(1024LL * tickAt(waveX + i * 3, overview) / trackTicks)); };
    for (int i = 0; i < 158; i++) {
      int x = waveX + i * 3;
      unsigned peak = 0;
      for (int j = sample(i); j <= sample(i + 1); j++)
        peak = max(peak, unsigned((unsigned char)peaks[j]));
      int a = 1 + int(peak * (half - 2) / high);
      box(x, y - a, 2, 2 * a, x < left || x > right ? panel : x < current ? accent : dim, 0);
    }
    for (int x : {left, right}) {
      box(x - 1, y - half, 3, 2 * half, accent, 1);
      box(x - 4, y - 9, 9, 18, accent, 4);
    }
  }
  if (peaks.empty())
    label(331, 151, 470, analyzing ? L"Reading waveform..." : L"Choose a file to see its waveform", 16, dim, false,
          true);
  for (int i : {5, 6}) {
    int x = i == 5 ? 250 : 556;
    label(x, 237, 70, i == 5 ? L"Start" : L"Length", 15, dim, true);
    for (int step : {-1, 1})
      btn(x + (step < 0 ? 58 : 195), 226, 36, step < 0 ? L"−" : L"+", [i, step] {
        if (trackTicks)
          nudge(i, step);
      });
    label(x + 238, 238, 32, L"sec", 14, dim);
  }
  label(250, 279, 210, L"File *", 16, ink, true);
  box(249, 302, 581, 48, panel, 10);
  label(263, 316, 437, source.empty() ? L"Choose audio" : filesystem::path(source).filename().wstring(), 16, ink);
  btn(714, 307, 110, L"Browse", browseAudio);
  label(250, 368, 249, L"Sound Name *", 16, ink, true);
  label(560, 368, 264, L"Thumbnail   (optional)", 16, ink, true);
  box(249, 394, 289, 48, panel, 10);
  box(558, 394, 272, 48, panel, 10);
  if (thumbnail.empty())
    btn(564, 399, 260, L"+   Select PNG or JPEG", pickThumbnail);
  else {
    drawThumbnail(565, 398, 80, 40, thumbnail);
    btn(655, 399, 111, L"Replace", pickThumbnail);
    btn(777, 399, 47, L"×", [] { thumbnail.clear(); });
  }
  label(250, 465, 350, L"Sound Volume", 16, ink, true);
  label(767, 465, 64, to_wstring(clipGain) + L"%", 16, accent, true);
  int x = 258 + 556 * clipGain / 100;
  box(258, 507, 556, 5, panel, 2);
  if (x > 258)
    box(258, 507, x - 258, 5, accent, 2);
  box(x - 9, 500, 19, 19, ink, 9);
  label(250, 563, 580, L"Top range up to 60s   /   Final clip 0.05–10.00s   /   Step 0.01s", 14, dim, false,
        true);
  label(248, 537, 584, wide(status), 15, dim, false, true);
  btn(249, 596, 281, L"Never mind", cancelUpload);
  bool valid = !publishing && !trimming && !selection.empty() && previewRoute == trimRoute() &&
               field(7).find_first_not_of(L" ") != W::npos;
  btn(547, 596, 283, publishing ? L"Uploading..." : L"Upload", submitSound, valid);
  if (publishing)
    hits.clear();
}
