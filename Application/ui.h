using Action = function<void()>;
vector<pair<RECT, Action>> hits;
using namespace Gdiplus;
COLORREF bg = RGB(10, 26, 31), panel = RGB(24, 51, 57), ink = RGB(244, 249, 242), dim = RGB(165, 195, 192),
         accent = RGB(255, 199, 84), mint = RGB(96, 225, 189), side = RGB(15, 37, 43);
// Every theme is console-style (Consolas, square corners, scanlines), drawn in code so it adds no assets.
// Master Prompter first, then four more terminals. The old color themes live on as backdrop tints.
const vector<W> themeNames = {L"Master Prompter", L"Root", L"Cipher", L"Daemon", L"Kernel"};
const vector<W> tintNames = {L"None", L"Lagoon", L"Midnight", L"Forest", L"Ember", L"Orchid", L"Glacier"};
bool prompter() {
  return true;
}
// Each theme has a feel of its own, not just its colors.
// shape: 0 square, 1 cut chip corners, 2 pill, 3 notched corners.
// texture: 1 scanlines, 2 warning stripes, 3 dot matrix, 4 dot grid, 5 heavy CRT scanlines.
// titleCase: 0 as written, 1 lowercase, 2 uppercase. Keep this table at file scope (GCC 13 MinGW -Os).
struct Feel {
  const wchar_t *face;
  int shape, texture, titleCase;
  const wchar_t *prefix, *tag;
};
const Feel feels[5] = {
    {L"Consolas", 0, 1, 0, L"> ", L""},                     // Master Prompter: phosphor terminal
    {L"Lucida Console", 0, 2, 0, L"# ", L"ROOT ACCESS"},    // Root: superuser shell on alert
    {L"Courier New", 1, 3, 0, L"\x00bb ", L"ENCRYPTED"},    // Cipher: typewriter code on a dot matrix
    {L"Consolas", 2, 4, 1, L"~ ", L"RUNNING"},              // Daemon: soft background service
    {L"Lucida Console", 3, 5, 2, L"$ ", L"KERNEL MODE"}};   // Kernel: heavy amber CRT hardware
const Feel &feel() {
  return feels[themeIndex < 0 || themeIndex > 4 ? 0 : themeIndex];
}
W themedTitle(W s) {
  if (feel().titleCase)
    for (auto &c : s)
      c = feel().titleCase == 1 ? towlower(c) : towupper(c);
  return feel().prefix + s;
}
const wchar_t *uiFace() {
  return feel().face;
}
void applyFonts();
void applyAppIcon();
// Keep these tables at file scope with plain index clamping: GCC 13 MinGW misread
// function-local static tables at -Os.
// Slots: 0 background, 1 sidebar, 2 panel, 3 accent, 4 text, 5 dim text, 6 second highlight.
static const unsigned themeDark[5][7]={
  {0x05080a,0x0a1013,0x132026,0x39ff9c,0xd0ffe2,0x68a484,0xffbe3c},  // Master Prompter: phosphor green, amber
  {0x0c0505,0x150909,0x281313,0xff4d4d,0xffdcd5,0xb8857e,0xffb347},  // Root: red alert shell
  {0x03090f,0x07121b,0x0f2231,0x3fe0ff,0xd6f6ff,0x6fa3b5,0xc7ff5e},  // Cipher: ice cyan, lime
  {0x0a0612,0x120b1e,0x221637,0xc77dff,0xefe2ff,0x9c88b8,0xff5fb0},  // Daemon: violet, hot pink
  {0x0b0802,0x140e04,0x261b08,0xffb000,0xffe6b0,0xb08a4a,0x66d9ef}}; // Kernel: amber CRT, cyan
static const unsigned themeDay[5][7]={
  {0xf3efe2,0xfbf8ee,0xe2dccb,0xa32a1c,0x181612,0x625a4a,0x965200},
  {0xf6ece9,0xfffaf8,0xead6d1,0xb3121b,0x2a1210,0x6e4a44,0x9a4a00},
  {0xe9f2f5,0xf8fcfd,0xd3e3ea,0x006b86,0x0c1f26,0x476470,0x4a6b00},
  {0xf2edf8,0xfcfaff,0xe2d8ef,0x6a2bb0,0x1d1229,0x5d4c72,0xa3155f},
  {0xf5efe0,0xfffbf0,0xe8dcc0,0x8a5a00,0x241a06,0x6b5a36,0x00657a}};
COLORREF themeColor(int theme,int slot){
 int t=theme<0?0:theme>4?4:theme;unsigned c=light?themeDay[t][slot]:themeDark[t][slot];
 return RGB(c>>16,c>>8,c);
}
// The old color themes, as background, sidebar and panel colors to blend toward.
// Slot 3 is the old theme's accent, shown on its swatch.
static const unsigned tintDark[6][4]={
  {0x0a1a1f,0x0f252b,0x183339,0xffc754},{0x101427,0x171d35,0x242d4b,0x9db8ff},{0x0e211a,0x152f25,0x214435,0xb6e787},
  {0x231518,0x341f21,0x492b2c,0xffac73},{0x1c1328,0x2b1d3b,0x402956,0xe1acff},{0x0a1b29,0x102b3e,0x1a4056,0x71deff}};
static const unsigned tintDay[6][4]={
  {0xeff6f5,0xffffff,0xdae8e7,0x925200},{0xf1f3ff,0xffffff,0xdde4fa,0x324da3},{0xedf7ed,0xfcfffb,0xd5ebd9,0x2e662a},
  {0xfff2e9,0xfffbf7,0xf7dfd4,0x9c401e},{0xf8effe,0xfffaff,0xebdaf6,0x713192},{0xebf7fd,0xfaffff,0xd4eaf7,0x085b84}};
COLORREF tintColor(int tint,int slot){
 int t=tint<1?0:tint>6?5:tint-1;unsigned c=light?tintDay[t][slot]:tintDark[t][slot];
 return RGB(c>>16,c>>8,c);
}
const W secondName() {
  return vector<W>{L"Amber", L"Ember", L"Lime", L"Pink", L"Cyan"}[themeIndex < 0 || themeIndex > 4 ? 0 : themeIndex];
}
COLORREF accentColor(int index) {
  COLORREF colors[] = {themeColor(themeIndex, 3), themeColor(themeIndex, 6), light ? RGB(92, 62, 181) : RGB(183, 167, 255),
                       light ? RGB(171, 39, 76) : RGB(255, 152, 164)};
  return colors[index];
}
COLORREF mix(COLORREF a, COLORREF b, int k);
void applyTheme() {
  bg = themeColor(themeIndex, 0);
  side = themeColor(themeIndex, 1);
  panel = themeColor(themeIndex, 2);
  if (tintIndex > 0) {
    bg = mix(bg, tintColor(tintIndex, 0), 7);
    side = mix(side, tintColor(tintIndex, 1), 7);
    panel = mix(panel, tintColor(tintIndex, 2), 7);
  }
  ink = themeColor(themeIndex, 4);
  dim = themeColor(themeIndex, 5);
  mint = themeColor(themeIndex, 6);
  accent = accentColor(paletteIndex);
}
COLORREF mix(COLORREF a, COLORREF b, int k) {
  return RGB((GetRValue(a) * (10 - k) + GetRValue(b) * k) / 10, (GetGValue(a) * (10 - k) + GetGValue(b) * k) / 10,
             (GetBValue(a) * (10 - k) + GetBValue(b) * k) / 10);
}
HDC dc;
POINT cursor{-1, -1};
Color color(COLORREF c, int a = 255) {
  return Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}
void box(int x, int y, int w, int h, COLORREF c, int r = 9) {
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  SolidBrush b(color(c));
  if (r > 0) {
    int s = feel().shape;
    if (s == 1 || s == 3) {
      // Cipher cuts each corner like a chip; Kernel notches it like a circuit board.
      int k = min({s == 1 ? max(4, min(r, 10)) : 3, w / 4, h / 4});
      if (k >= 2 && s == 1) {
        Point q[8] = {{x + k, y}, {x + w - k, y}, {x + w, y + k}, {x + w, y + h - k},
                      {x + w - k, y + h}, {x + k, y + h}, {x, y + h - k}, {x, y + k}};
        g.FillPolygon(&b, q, 8);
        return;
      }
      if (k >= 2) {
        Point q[12] = {{x + k, y}, {x + w - k, y}, {x + w - k, y + k}, {x + w, y + k},
                       {x + w, y + h - k}, {x + w - k, y + h - k}, {x + w - k, y + h}, {x + k, y + h},
                       {x + k, y + h - k}, {x, y + h - k}, {x, y + k}, {x + k, y + k}};
        g.FillPolygon(&b, q, 12);
        return;
      }
      r = 0;
    } else if (s == 2)
      r = h <= 60 ? h / 2 : min(r, 14); // Daemon: pills and soft panels
    else
      r = themeIndex == 1 ? 0 : min(r, 2); // Root: hard square; Master Prompter: barely rounded
  }
  GraphicsPath p;
  int d = min({2 * r, w, h});
  if (d < 2) {
    g.FillRectangle(&b, x, y, w, h);
    return;
  }
  p.AddArc(x, y, d, d, 180, 90);
  p.AddArc(x + w - d, y, d, d, 270, 90);
  p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  p.AddArc(x, y + h - d, d, d, 90, 90);
  p.CloseFigure();
  g.FillPath(&b, &p);
}
void label(int x, int y, int w, W s, int size = 16, COLORREF col = ink, bool bold = false, bool center = false) {
  int px = prompter() ? max(10, size * 9 / 10) : size; // Consolas runs wider than Segoe UI
  HFONT f = CreateFontW(-px, 0, 0, 0, bold || size >= 21 ? 700 : 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                        CLEARTYPE_QUALITY, 0, uiFace());
  auto old = SelectObject(dc, f);
  SetTextColor(dc, col);
  RECT r{x, y, x + w, y + size + 12};
  DrawTextW(dc, s.c_str(), -1, &r, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX | (center ? DT_CENTER : 0));
  SelectObject(dc, old);
  DeleteObject(f);
}
void btn(int x, int y, int w, W s, Action f, bool active = false) {
  RECT r{x, y, x + w, y + 38};
  bool hover = PtInRect(&r, cursor);
  if (prompter()) {
    // Outlined console keys; active keys are solid phosphor.
    // Root: thick alert-red frames that fill solid on hover. Cipher: [ bracketed ] commands. Daemon: 2px pill rims.
    bool root = themeIndex == 1, solid = active || (root && hover);
    int edge = root || themeIndex == 3 ? 2 : 1;
    box(x, y, w, 38, active ? (hover ? mint : accent) : hover ? accent : root ? mix(panel, accent, 6) : mix(panel, ink, 3));
    if (!solid)
      box(x + edge, y + edge, w - 2 * edge, 38 - 2 * edge, hover ? mix(panel, accent, 1) : panel);
    label(x + 3, y + 10, w - 6, themeIndex == 2 ? L"[ " + s + L" ]" : s, 15, solid ? bg : hover ? accent : ink, true,
          true);
    hits.push_back({r, f});
    return;
  }
  box(x, y, w, 38, active ? (hover ? mint : accent) : mix(panel, ink, hover ? 2 : 1));
  label(x + 3, y + 9, w - 6, s, 15, active ? bg : ink, true, true);
  hits.push_back({r, f});
}
// Choose who hears your pings.
void pingSwitch(int x, int y, S code) {
  RECT r{x, y, x + 46, y + 32};
  bool on = !excluded.count(code);
  if (PtInRect(&r, cursor))
    box(x, y, 46, 32, panel, 12);
  box(x + 4, y + 6, 38, 20, on ? mint : dim, 10);
  box(x + (on ? 25 : 7), y + 9, 14, 14, bg, 7);
  hits.push_back({r, [code] {
                    if (!excluded.erase(code))
                      excluded.insert(code);
                  }});
}
void art(int x, int y, int w, int h, int i) {
  COLORREF palette[] = {RGB(255, 204, 90),  RGB(87, 235, 181),  RGB(255, 137, 106),
                        RGB(100, 198, 244), RGB(215, 235, 122), RGB(253, 158, 181)};
  auto hue = palette[i % 6];
  if (prompter())
    hue = mix(accent, palette[i % 6], 3);
  box(x, y, w, h,
      prompter() ? mix(bg, hue, 1) : RGB(GetRValue(hue) / 6 + 12, GetGValue(hue) / 6 + 26, GetBValue(hue) / 6 + 32),
      13);
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  int bars = w / 6;
  for (int j = 0; j < bars; j++) {
    double t = (j + .5) / bars;
    double phase = t * 6.283185;
    double ripple = abs(sin(phase * (2.1 + .23 * i) + .91 * i + .4 * sin(phase * 3)));
    double value =
        .08 + (.28 + .64 * ripple) * (.65 + .35 * cos(phase * (1.7 + i * .14) + i)) * pow(sin(t * 3.14159), .52);
    float length = float(value * h * .84);
    Pen pen(color(hue, 150 + int(105 * ripple)), 3.1f);
    bool flat = feel().shape != 2;
    pen.SetStartCap(flat ? LineCapFlat : LineCapRound);
    pen.SetEndCap(flat ? LineCapFlat : LineCapRound);
    float px = float(x + 5 + t * (w - 10));
    g.DrawLine(&pen, px, float(y + h * .5 - length * .5), px, float(y + h * .5 + length * .5));
  }
}
// Share only normalized pixels. Image metadata and the original stay local.
// The whole picture is kept: it is scaled to fit and the spare area is filled with a
// softened, darkened copy of the same picture instead of cropping the edges away.
void fitArt(Graphics &g, Image &image, int iw, int ih, int x, int y, int w, int h, bool backdrop) {
  if (iw <= 0 || ih <= 0 || w <= 0 || h <= 0)
    return;
  if (backdrop) {
    double cover = max(double(w) / iw, double(h) / ih);
    int bw = max(1, int(iw * cover + .5)), bh = max(1, int(ih * cover + .5));
    // Downscale then upscale for a cheap blur.
    int sw = max(1, bw / 12), sh = max(1, bh / 12);
    Bitmap small(sw, sh, PixelFormat24bppRGB);
    {
      Graphics sg(&small);
      sg.SetInterpolationMode(InterpolationModeHighQualityBilinear);
      sg.DrawImage(&image, 0, 0, sw, sh);
    }
    g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    g.DrawImage(&small, Rect(x + (w - bw) / 2, y + (h - bh) / 2, bw, bh), 0, 0, sw, sh, UnitPixel);
    SolidBrush shade(Color(120, 0, 0, 0));
    g.FillRectangle(&shade, x, y, w, h);
  }
  double fit = min(double(w) / iw, double(h) / ih);
  int fw = max(1, int(iw * fit + .5)), fh = max(1, int(ih * fit + .5));
  g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
  g.SetPixelOffsetMode(PixelOffsetModeHalf);
  g.DrawImage(&image, Rect(x + (w - fw) / 2, y + (h - fh) / 2, fw, fh), 0, 0, iw, ih, UnitPixel);
}
bool loadThumbnail(const W &file) {
  error_code ec;
  if (filesystem::file_size(file, ec) > 16000000 || ec)
    return false;
  Bitmap image(file.c_str());
  if (image.GetLastStatus() != Ok)
    return false;
  int w = image.GetWidth(), h = image.GetHeight();
  if (w <= 0 || h <= 0 || 1LL * w * h > 32000000)
    return false;
  S pixels(thumbBytes, 0);
  Bitmap tile(thumbW, thumbH, thumbW * 3, PixelFormat24bppRGB, (BYTE *)pixels.data());
  {
    Graphics g(&tile);
    g.Clear(color(panel));
    fitArt(g, image, w, h, 0, 0, thumbW, thumbH, true);
    g.Flush(FlushIntentionSync);
  }
  if (tile.GetLastStatus() != Ok)
    return false;
  thumbnail = move(pixels);
  return true;
}
void pickThumbnail() {
  wchar_t file[1024] = {};
  OPENFILENAMEW o{sizeof o};
  o.hwndOwner = app;
  o.lpstrFile = file;
  o.nMaxFile = 1024;
  o.lpstrFilter = L"Picture (PNG, JPEG, GIF, BMP)\0*.png;*.jpg;*.jpeg;*.gif;*.bmp\0";
  o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&o) && !loadThumbnail(file))
    status = "Choose a valid picture up to 16 MB and 32 megapixels";
}
// Show the whole thumbnail inside any tile shape. Extra space gets a dimmed fill of the art.
void drawThumbnail(int x, int y, int w, int h, S &pixels) {
  if (pixels.size() != size_t(thumbBytes) || w <= 0 || h <= 0)
    return;
  Bitmap tile(thumbW, thumbH, thumbW * 3, PixelFormat24bppRGB, (BYTE *)pixels.data());
  Graphics g(dc);
  GraphicsPath clip;
  int d = min({18, w, h});
  clip.AddArc(x, y, d, d, 180, 90);
  clip.AddArc(x + w - d, y, d, d, 270, 90);
  clip.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  clip.AddArc(x, y + h - d, d, d, 90, 90);
  clip.CloseFigure();
  g.SetClip(&clip);
  double ratio = double(w) / h;
  fitArt(g, tile, thumbW, thumbH, x, y, w, h, ratio < 1.85 || ratio > 2.15);
}
// Theme marks: a small console window with a glyph that matches the theme's name. Drawn, not shipped as files.
void themeIcon(int theme,int x,int y,int s){
 box(x,y,s,s,accent,2);box(x+2,y+2,s-4,s-4,bg,1);
 box(x+2,y+2,s-4,max(3,s/7),mix(bg,accent,3),1);
 Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
 float u=s/12.f,w=max(2.f,s/14.f);
 Pen pen(color(accent),w);pen.SetLineJoin(LineJoinMiter);
 SolidBrush fill(color(accent)),hole(color(bg)),hi(color(mint));
 if(theme==1){
  // Root: the superuser prompt #, with a cursor.
  g.DrawLine(&pen,x+4.3f*u,y+9.6f*u,x+5.1f*u,y+3.6f*u);g.DrawLine(&pen,x+6.5f*u,y+9.6f*u,x+7.3f*u,y+3.6f*u);
  g.DrawLine(&pen,x+3.2f*u,y+5.5f*u,x+8.4f*u,y+5.5f*u);g.DrawLine(&pen,x+3.f*u,y+7.7f*u,x+8.2f*u,y+7.7f*u);
  box(int(x+8.6f*u),int(y+8.6f*u),int(1.8f*u),max(2,int(u*.8f)),mint,0);
 }else if(theme==2){
  // Cipher: a padlock with a keyhole.
  Pen shackle(color(accent),w);g.DrawArc(&shackle,x+4.1f*u,y+3.f*u,3.8f*u,4.4f*u,180.f,180.f);
  g.DrawLine(&shackle,x+4.1f*u,y+5.2f*u,x+4.1f*u,y+6.3f*u);g.DrawLine(&shackle,x+7.9f*u,y+5.2f*u,x+7.9f*u,y+6.3f*u);
  g.FillRectangle(&fill,x+3.1f*u,y+6.1f*u,5.8f*u,4.3f*u);
  g.FillEllipse(&hole,x+5.35f*u,y+6.9f*u,1.3f*u,1.3f*u);g.FillRectangle(&hole,x+5.7f*u,y+7.8f*u,.6f*u,1.6f*u);
  g.FillRectangle(&hi,x+8.9f*u,y+9.6f*u,1.4f*u,.8f*u);
 }else if(theme==3){
  // Daemon: a gear always running in the background.
  float cx=x+6.f*u,cy=y+6.9f*u,ro=3.7f*u,ri=2.7f*u;PointF p[32];
  for(int k=0;k<8;k++){
   double c=k*3.14159265/4,a=.2,b=.13;
   p[k*4]={float(cx+ri*cos(c-a)),float(cy+ri*sin(c-a))};p[k*4+1]={float(cx+ro*cos(c-b)),float(cy+ro*sin(c-b))};
   p[k*4+2]={float(cx+ro*cos(c+b)),float(cy+ro*sin(c+b))};p[k*4+3]={float(cx+ri*cos(c+a)),float(cy+ri*sin(c+a))};
  }
  g.FillPolygon(&fill,p,32);g.FillEllipse(&hole,cx-1.3f*u,cy-1.3f*u,2.6f*u,2.6f*u);g.FillEllipse(&hi,cx-.6f*u,cy-.6f*u,1.2f*u,1.2f*u);
 }else if(theme==4){
  // Kernel: a processor chip with pins and a lit core.
  float cx=x+6.f*u,cy=y+6.9f*u,h=2.3f*u;
  for(int k=-1;k<=1;k++){
   float o=k*1.4f*u-.3f*u,l=1.1f*u,t=.6f*u;
   g.FillRectangle(&fill,cx+o,cy-h-l,t,l);g.FillRectangle(&fill,cx+o,cy+h,t,l);
   g.FillRectangle(&fill,cx-h-l,cy+o,l,t);g.FillRectangle(&fill,cx+h,cy+o,l,t);
  }
  g.FillRectangle(&fill,cx-h,cy-h,2*h,2*h);g.FillRectangle(&hole,cx-h+.7f*u,cy-h+.7f*u,2*h-1.4f*u,2*h-1.4f*u);
  g.FillRectangle(&hi,cx-.8f*u,cy-.8f*u,1.6f*u,1.6f*u);
 }else{
  // Master Prompter: a prompt chevron and cursor.
  PointF chevron[]={{x+3*u,y+5*u},{x+5.4f*u,y+7*u},{x+3*u,y+9*u}};
  g.DrawLines(&pen,chevron,3);
  box(int(x+6.4f*u),int(y+8.4f*u),int(3.2f*u),max(2,int(u*.8f)),mint,0);
 }
}
void scanlines() {
  // Faint horizontal rules, about 5% toward the text color.
  auto t = [](int a, int b) { return a + (b - a) * 5 / 100; };
  auto brush = CreateSolidBrush(
      RGB(t(GetRValue(bg), GetRValue(ink)), t(GetGValue(bg), GetGValue(ink)), t(GetBValue(bg), GetBValue(ink))));
  for (int y = 0; y < 686; y += 4) {
    RECT r{0, y, 1080, y + 1};
    FillRect(dc, &r, brush);
  }
  DeleteObject(brush);
}
// The theme's backdrop texture, drawn over the background only (panels cover it).
void texture() {
  int t = feel().texture;
  if (t == 1) {
    scanlines();
    return;
  }
  auto tone = [](int k) {
    return RGB(GetRValue(bg) + (GetRValue(ink) - GetRValue(bg)) * k / 100,
               GetGValue(bg) + (GetGValue(ink) - GetGValue(bg)) * k / 100,
               GetBValue(bg) + (GetBValue(ink) - GetBValue(bg)) * k / 100);
  };
  RECT all{0, 0, 1080, 686};
  if (t == 5) {
    // Kernel: dense, strong CRT rows.
    auto b = CreateSolidBrush(tone(9));
    for (int y = 0; y < 686; y += 3) {
      RECT r{0, y, 1080, y + 1};
      FillRect(dc, &r, b);
    }
    DeleteObject(b);
    return;
  }
  int n = t == 2 ? 18 : t == 3 ? 6 : 12;
  HDC mem = CreateCompatibleDC(dc);
  HBITMAP tile = CreateCompatibleBitmap(dc, n, n);
  auto old = SelectObject(mem, tile);
  auto fill = CreateSolidBrush(bg);
  RECT r{0, 0, n, n};
  FillRect(mem, &r, fill);
  DeleteObject(fill);
  if (t == 2) // Root: diagonal warning stripes
    for (int i = 0; i < n; i++) {
      SetPixel(mem, i, n - 1 - i, tone(7));
      SetPixel(mem, (i + 1) % n, n - 1 - i, tone(7));
    }
  else if (t == 3) // Cipher: dot matrix
    SetPixel(mem, 0, 0, tone(11));
  else // Daemon: dot grid
    for (int k = 0; k < 4; k++)
      SetPixel(mem, k % 2, k / 2, tone(9));
  SelectObject(mem, old);
  DeleteDC(mem);
  auto pattern = CreatePatternBrush(tile);
  FillRect(dc, &all, pattern);
  DeleteObject(pattern);
  DeleteObject(tile);
}
// A small padlock, drawn in code.
void lockIcon(int x, int y, COLORREF c) {
  Graphics g(dc);
  g.SetSmoothingMode(SmoothingModeAntiAlias);
  Pen pen(color(c), 3.f);
  g.DrawArc(&pen, x + 7, y + 2, 16, 18, 180, 180);
  g.DrawLine(&pen, x + 7, y + 11, x + 7, y + 15);
  g.DrawLine(&pen, x + 23, y + 11, x + 23, y + 15);
  box(x + 3, y + 14, 24, 18, c, 4);
  box(x + 13, y + 19, 4, 8, bg, 2);
}
// Status colors stay the same in every theme: green online, amber away, red busy.
COLORREF statusColor(char p) {
  return p == 'A' ? RGB(245, 170, 40) : p == 'B' ? RGB(235, 80, 80) : RGB(60, 200, 120);
}
void logo(int x, int y) {
  if (prompter()) {
    themeIcon(themeIndex, x, y, 36);
    return;
  }
  static auto bird =
      (HICON)LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR);
  DrawIconEx(dc, x, y, bird, 36, 36, 0, nullptr, DI_NORMAL);
}
void showTip(bool);
int tileSize = 1;
bool listView = false, viewOpen = false;
void positionMessage() {
  if (!fields[4] || !mini)
    return;
  MoveWindow(fields[4], 418, 538, selectedGif.empty() ? 300 : 177, 35, TRUE);
  MoveWindow(mini, 608, 524, 108, 64, TRUE);
}
void sizeAt(int x) {
  int size = clamp((x - 684) / 58, 0, 2);
  if (size != tileSize) {
    tileSize = size;
    offset = 0;
    put(L"tileSize", to_wstring(size));
    InvalidateRect(app, nullptr, FALSE);
  }
}
void updateMini() {
  if (!mini)
    return;
  bool show = !floating && page == 0 && !selectedGif.empty();
  KillTimer(mini, 1);
  miniMovie.reset();
  if (show && !(miniMovie = openMovie(selectedGif)))
    ensureGif(selectedGif);
  positionMessage();
  ShowWindow(mini, show ? SW_SHOWNOACTIVATE : SW_HIDE);
  if (show) {
    SetTimer(mini, 1, 100, nullptr);
    InvalidateRect(mini, nullptr, FALSE);
  }
  InvalidateRect(app, nullptr, FALSE);
}
LRESULT miniProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_TIMER) {
    if (IsWindowVisible(h) && miniMovie)
      InvalidateRect(h, nullptr, FALSE);
    return 0;
  }
  if (m == WM_LBUTTONUP) {
    if (LOWORD(l) >= 84 && HIWORD(l) < 26) {
      selectedGif.clear();
      updateMini();
    } else
      showGallery();
    return 0;
  }
  if (m != WM_PAINT)
    return DefWindowProcW(h, m, w, l);
  PAINTSTRUCT ps;
  auto dest = BeginPaint(h, &ps);
  auto previous = dc;
  dc = CreateCompatibleDC(dest);
  auto bm = CreateCompatibleBitmap(dest, 108, 64);
  auto old = SelectObject(dc, bm);
  SetBkMode(dc, TRANSPARENT);
  box(-10, -10, 130, 85, bg);
  box(0, 0, 108, 64, accent);
  if (miniMovie)
    miniMovie->render(dc, 3, 3, 102, 58);
  else
    label(6, 23, 85, gifFailed.count(selectedGif) ? L"Unavailable" : L"Loading...", 13);
  box(85, 2, 21, 21, side, 10);
  label(85, 3, 21, L"\u00d7", 15, ink, true, true);
  BitBlt(dest, 0, 0, 108, 64, dc, 0, 0, SRCCOPY);
  SelectObject(dc, old);
  DeleteObject(bm);
  DeleteDC(dc);
  dc = previous;
  EndPaint(h, &ps);
  return 0;
}
// Pages: 0 sound library, 1 My Circle, 2 settings, 3 add or rename a sound, 4 join or create,
// 5 sound packs, 6 ping history, 7 what's new, 8 combos, 9 name a pack or combo, 10 privacy.
void navigate(int p) {
  viewOpen = false;
  page = p;
  if (p == 7)
    put(L"releaseSeen", CHIRP_VERSION_W);
  bool profile = p == 2 && section == 0;
  bool visible[] = {profile || p == 4, p == 4, false, p == 1 && hostMode, p == 0, uploadDialog(), uploadDialog(),
                    p == 3 || p == 9,  p == 0};
  MoveWindow(fields[7], uploadDialog() ? 255 : 295, uploadDialog() ? 401 : 159, uploadDialog() ? 277 : 455, 35, TRUE);
  if (profile || p == 4)
    MoveWindow(fields[0], p == 4 ? 335 : 297, p == 4 ? 276 : 247, 410, 34, TRUE);
  for (int i = 0; i < 9; i++)
    ShowWindow(fields[i], !floating && visible[i] ? SW_SHOW : SW_HIDE);
  updateMini();
  if ((p == 4 || profile) && !floating)
    SetFocus(fields[0]);
  InvalidateRect(app, nullptr, FALSE);
}
#include "collections.h"
#include "settings_view.h"
#include "upload_view.h"
int hoverSound(POINT p) {
  return page == 0 && !viewOpen ? Grid(tileSize, listView).index(p.x, p.y) : -1;
}
// The host and the member who shared a sound may rename it.
bool canRename(const Item &t) {
  return t.code.size() == 64 && (hostMode || !get(soundKey("edit", t.code)).empty());
}
void soundMenu(Item t) {
  auto menu = CreatePopupMenu();
  W about = t.code.size() != 64 ? L"Built-in sound"
            : t.by.empty()      ? L"Added to the shared folder"
                                : L"Shared by " + wide(t.by);
  AppendMenuW(menu, MF_STRING | MF_GRAYED, 9, about.c_str());
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, 1, pinned(t.code) ? L"Remove from favorites" : L"Add to favorites");
  AppendMenuW(menu, MF_STRING, 3, L"Save sound combo");
  AppendMenuW(menu, MF_STRING, 4, L"Add to or remove from pack");
  if (canRename(t))
    AppendMenuW(menu, MF_STRING, 2, L"Rename sound");
  POINT pt;
  GetCursorPos(&pt);
  int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, app, nullptr);
  DestroyMenu(menu);
  if (choice == 3)
    nameEntry(NewCombo, -1, t.code);
  if (choice == 4)
    managePack(t.code);
  if (choice == 1)
    pinItem(t.code);
  if (choice == 2) {
    editing = t.code;
    SetWindowTextW(fields[7], wide(t.label).c_str());
    navigate(3);
    SetFocus(fields[7]);
    SendMessageW(fields[7], EM_SETSEL, 0, -1);
  }
}
void joinView() {
  box(260, 46, 560, 587, side, 23);
  art(277, 63, 526, 110, 1);
  logo(334, 196);
  label(387, 193, 390, creating ? L"Create a Circle" : L"Join a Circle", 28);
  label(335, 250, 410, L"Display name", 16, dim, true);
  label(335, 326, 410, creating ? L"Shared folder" : L"Circle invite", 16, dim, true);
  if (creating) {
    btn(335, 404, 150, L"Browse...", chooseFolder);
    btn(497, 404, 248, L"Start hosting", confirmFolder, true);
    label(335, 452, 410, L"Only media in Sounds and GIFs will be shared.", 15, dim, false, true);
    btn(335, 480, 410, L"Back to join", [] {
      creating = false;
      SetWindowTextW(fields[1], L"");
      status = "Paste your Circle invite";
    });
    label(300, 535, 480, L"Chirp creates Sounds and GIFs inside the folder.", 15, dim, false, true);
  } else {
    btn(335, 404, 410, busy ? L"Connecting..." : L"Join and sync", joinCircle, true);
    label(335, 452, 410, L"or", 15, dim, false, true);
    btn(335, 480, 410, L"Create a Circle", [] {
      creating = true;
      SetWindowTextW(fields[1], L"");
      status = "Choose a dedicated folder";
    });
    label(300, 535, 480, L"Hosts choose a folder and share an invite with friends.", 15, dim, false, true);
  }
  label(280, 580, 520, wide(status), 16, mint, true, true);
}
void circleView() {
  if (hostMode) {
    label(274, 152, 140, L"Host address", 17, dim, true);
    btn(620, 142, 140, L"Copy invite", copyInvite, true);
    btn(770, 142, 128, L"New invite", [] { rotateInvite(); });
    btn(908, 142, 130, uploads ? L"Uploads: On" : L"Uploads: Off", [] {
      lock_guard<mutex> guard(memberLock);
      uploads = !uploads;
      put(L"uploads", uploads ? L"1" : L"0");
    }, uploads);
  } else
    label(274, 152, 760, L"Choose who hears your pings and set their volume.", 17, dim);
  if (people.empty()) {
    art(275, 231, 762, 132, 1);
    label(275, 398, 768, hostMode ? L"Invite your first friend" : L"Waiting for your Circle", 25);
    label(275, 444, 760,
          hostMode ? L"Copy your invite above. Keep Chirp running to host."
                   : L"Chirp reconnects when your host comes online.",
          17, dim);
  }
  for (int j = 0; j < 5 && first + j < (int)people.size(); j++) {
    auto p = people[first + j];
    int y = 208 + 60 * j;
    char pr = peers[p.code].presence;
    label(274, y + 7, 195, wide(p.label), 18, ink, true);
    label(469, y + 8, 105, p.state == 'O' ? presenceName(pr) : p.state == 'R' ? L"Request" : p.state == 'P' ? L"Pending" : L"Offline",
          16, p.state != 'O' ? dim : statusColor(pr));
    if (p.state == 'O' || p.state == 'F') {
      label(574, y + 10, 44, L"Ping", 15, dim, true);
      pingSwitch(616, y + 3, p.code);
      for (int step : {-10, 10})
        btn(step < 0 ? 680 : 775, y, 34, step < 0 ? L"-" : L"+", [p, step] {
          put(wide("gain" + p.code), to_wstring(clamp(gain(p.code) + step, 0, 100)));
        });
      label(715, y + 10, 59, to_wstring(gain(p.code)) + L"%", 15, mint, true, true);
      btn(818, y, 96, muted.count(p.code) ? L"Unmute" : L"Mute", [p] {
        if (!muted.erase(p.code))
          muted.insert(p.code);
        put(wide("mute" + p.code), muted.count(p.code) ? L"1" : L"0");
      });
    }
    if (hostMode)
      btn(924, y, 110, L"Remove", [id = peers[p.code].pub] { rotateInvite(id); });
  }
  btn(274, 524, 156, hostMode ? L"End Circle" : L"Leave Circle", leaveCircle);
  if (hostMode)
    btn(442, 524, 167, L"Open folder", [] { ShellExecuteW(app, L"open", root.c_str(), nullptr, nullptr, SW_SHOW); });
  btn(hostMode ? 621 : 442, 524, 156, L"Sync now", [] {
    revision.clear();
    syncboard();
  });
  if (people.size() > 5) {
    btn(840, 524, 90, L"Back", [] { first = max(0, first - 5); });
    btn(940, 524, 90, L"Next", [] {
      if (first + 5 < (int)people.size())
        first += 5;
    });
  }
}
void libraryView() {
  btn(735, 36, 158, L"+   Add sound", upload, true);
  vector<Item> shown;
  W query = field(8);
  for (auto &t : clips)
    if ((activePack >= 0 ? packs[activePack].ids.count(t.code) : !onlyPins || pinned(t.code)) &&
        matchesClip(t, query))
      shown.push_back(t);
  Grid grid(tileSize, listView);
  int count = grid.count();
  offset = max(0, min(offset, int(shown.size()) - 1)) / count * count;
  btn(273, 116, 103, L"All sounds", [] {
    activePack = -1;
    onlyPins = false;
    offset = 0;
  }, !onlyPins && activePack < 0);
  btn(384, 116, 105, L"Favorites", [] {
    activePack = -1;
    onlyPins = true;
    offset = 0;
  }, onlyPins && activePack < 0);
  if (onlyPins && activePack < 0)
    btn(497, 116, 106, L"Combos", [] { navigate(8); });
  else if (activePack >= 0)
    btn(497, 116, 106, L"‹ Packs", [] { navigate(5); });
  else
    label(498, 126, 100, to_wstring(shown.size()) + L" sounds", 15, dim, false, true);
  btn(611, 116, 112,
      durationFilter < 0    ? L"Length  ▾"
      : durationFilter == 0 ? L"< 0.5s  ▾"
                            : L"≈ " + to_wstring(durationFilter) + L"s  ▾",
      [] {
        vector<W> choices = {L"Any length", L"Under 0.5s"};
        for (int n = 1; n <= 10; n++)
          choices.push_back(L"Nearest " + to_wstring(n) + L"s");
        int choice = popup(choices);
        if (choice) {
          durationFilter = choice - 2;
          offset = 0;
        }
      },
      durationFilter >= 0);
  btn(731, 116, 139, W(listView ? L"List" : L"Grid") + L" / " + vector<W>{L"Small", L"Medium", L"Large"}[tileSize] + L"  ▾",
      [] { viewOpen = true; }, viewOpen);
  if (shown.empty()) {
    bool filtered = !query.empty() || durationFilter >= 0;
    label(273, 262, 768, filtered ? L"No matching sounds" : activePack >= 0 ? L"This pack is empty" : L"No favorites yet",
          24, ink, true, true);
    if (filtered)
      btn(555, 319, 184, L"Reset filters", [] {
        SetWindowTextW(fields[8], L"");
        durationFilter = -1;
        offset = 0;
      });
    else
      label(273, 314, 768, L"Open All sounds and use the ··· menu on a sound.", 17, dim, false, true);
  }
  if (int(shown.size()) > count) {
    if (offset)
      btn(879, 116, 76, L"Back", [count] { offset -= count; });
    if (offset + count < int(shown.size()))
      btn(965, 116, 76, L"Next", [count] { offset += count; });
  }
  for (int i = 0; i < count && offset + i < (int)shown.size(); i++) {
    auto t = shown[offset + i];
    int x = 273 + i % grid.cols * grid.width, y = 165 + i / grid.cols * grid.height, w = grid.width - 12,
        h = grid.height - 12;
    bool hover = hoverSound(cursor) == i;
    box(x, y, w, h, panel, 12);
    int aw = listView ? (h - 10) * 2 : w - 10, ah = listView ? h - 10 : h - 35;
    if (t.art)
      drawThumbnail(x + 5, y + 5, aw, ah, *t.art);
    else
      art(x + 5, y + 5, aw, ah, int(hash<S>{}(t.code) % 6));
    if (hover) {
      int controls = y + (listView ? (h - 38) / 2 : 5);
      btn(x + w - 106, controls, 58, L"Send", [t] { ping(t.code); }, true);
      btn(x + w - 44, controls, 39, L"···", [t] { soundMenu(t); });
    }
    if (t.recent && get(soundKey("used", t.code)).empty() && (!hover || w >= 162)) {
      box(x + 8, y + 9, 46, 22, accent, 7);
      label(x + 8, y + 12, 46, L"NEW", 12, bg, true, true);
    }
    if (listView)
      label(x + aw + 24, y + h / 2 - 10, w - aw - 150,
            L"▶  " + wide(t.label) +
                (t.seconds < 0 ? W() : t.seconds == 0 ? L"    < 0.5s" : L"    ≈ " + to_wstring(t.seconds) + L"s") +
                (t.by.empty() ? W() : L"    by " + wide(t.by)),
            17, ink, true);
    else
      label(x + 8, y + h - 26, w - 16, L"▶  " + wide(t.label), tileSize == 0 ? 14 : 16, ink, true);
    hits.push_back({{x, y, x + w, y + h}, [t] { play(t.code); }});
  }
  if (viewOpen) {
    hits.clear();
    box(572, 159, 290, 120, dim, 14);
    box(573, 160, 288, 118, side, 13);
    for (int i = 0; i < 2; i++)
      btn(585 + i * 135, 172, 128, i ? L"List" : L"Grid", [i] {
        listView = i;
        put(L"listView", i ? L"1" : L"0");
        offset = 0;
      }, listView == bool(i));
    label(584, 233, 110, vector<W>{L"Small", L"Medium", L"Large"}[tileSize], 15, ink, true, true);
    box(713, 241, 116, 4, dim, 2);
    for (int i = 0; i < 3; i++)
      box(708 + i * 58, 238, 10, 10, dim, 5);
    box(704 + 58 * tileSize, 234, 18, 18, accent, 9);
    hits.push_back({{572, 159, 862, 279}, [] {}});
    hits.push_back({{0, 0, 1080, 686}, [] { viewOpen = false; }});
  }
  btn(730, 535, 151, L"Preview ping", [] {
    for (auto &t : clips)
      if (t.code == previewCode) {
        senderName = wide(username);
        soundTitle = wide(t.label);
        pingText = field(4);
        incomingGif = selectedGif;
        play(t.code, senderName + L" / " + soundTitle + L"  " + pingText);
        return;
      }
    status = "Play a sound to select it";
  });
  btn(891, 535, 146, selectedGif.empty() ? L"GIF library" : L"Change GIF", showGallery, !selectedGif.empty());
  label(274, 546, 182, L"Ping message", 16, dim, true);
}
void draw() {
  hits.clear();
  box(-20, -20, 1080 + 40, 686 + 40, bg);
  texture();
  if (themeIndex == 1)
    box(0, 0, 1080, 3, accent, 0); // Root: a red alert bar along the top
  if (floating) {
    floatView();
    return;
  }
  if (uploadDialog()) {
    uploadView();
    return;
  }
  if (page == 4) {
    joinView();
    return;
  }
  box(-16, -15, 251, 686 + 32, side);
  logo(24, 26);
  label(71, 24, 158, L"Chirp", 30, ink);
  if (*feel().tag)
    label(73, 63, 150, feel().tag, 10, accent, true); // the theme's status tag
  const vector<W> titles = {L"Sound library", L"My Circle",    L"Settings",
                            L"Rename sound",  L"Join",         L"Sound packs",
                            L"Ping history",  L"What’s new",   L"Favorites   /   Sound combos",
                            L"Name your collection", L"Privacy & network"};
  int navY = 89;
  for (int i : {0, 5, 1, 6, 7, 2}) {
    btn(18, navY, 198, titles[i], [i] {
      if (i == 0) {
        activePack = -1;
        offset = 0;
      }
      navigate(i);
    }, page == i || (i == 0 && page == 8) || (i == 2 && page == 10));
    navY += 44;
  }
  label(25, 366, 185, L"ONLINE NOW", 13, dim, true);
  int online = 0;
  for (auto &p : people)
    if (p.state == 'O' && online < 3) {
      int y = 395 + online++ * 36;
      char pr = peers[p.code].presence;
      box(26, y + 5, 9, 9, statusColor(pr));
      label(46, y, 121, wide(p.label), 16);
      pingSwitch(170, y - 6, p.code);
    }
  if (!online) {
    label(25, 401, 188, L"No friends online", 16, dim);
    label(25, 430, 193, hostMode ? L"Share your invite" : L"See My Circle", 15, dim);
  }
  box(16, 510, 202, 150, panel, 15);
  label(30, 527, 96, wide(username), 18, ink, true);
  btn(128, 519, 84, presenceName(myPresence) + L" ▾", [] {
    int n = popup({L"Online", L"Away", L"Busy", L"Invisible (appear offline)"});
    if (n) {
      setPresence("OABI"[n - 1]);
      status = "Status: " + narrow(presenceName(myPresence));
    }
  });
  label(30, 560, 175, hostMode ? L"CIRCLE HOST" : L"CIRCLE MEMBER", 12, dim, true);
  label(30, 579, 182, ready ? (hostMode ? L"Hosting" : L"Connected") : L"Reconnecting", 18, mint, true);
  if (hostMode)
    btn(29, 609, 175, L"Copy invite", copyInvite);
  else
    btn(29, 609, 175, L"My Circle", [] { navigate(1); });
  label(272, 30, page == 0 ? 227 : 595,
        themedTitle(page == 0 && activePack >= 0 ? packs[activePack].title : titles[page]),
        page == 0 ? 29 : 31);
  if (page != 3 && page != 9)
    btn(910, 36, 130, L"Mini Chirp  ↗", toggleFloat);
  box(276, 84, 9, 9, ready ? mint : RGB(244, 179, 94));
  label(297, 78, 560, wide(status), 15, dim);
  if (page == 0)
    libraryView();
  else if (page == 1)
    circleView();
  else if (page == 2)
    settingsView();
  else if (page == 5)
    packView();
  else if (page == 6)
    historyView();
  else if (page == 7)
    newsView();
  else if (page == 8)
    comboView();
  else if (page == 10)
    privacyView();
  else if (page == 9) {
    box(272, 113, 768, 260, side, 16);
    label(295, 128, 660, naming == NewCombo || naming == EditCombo ? L"Combo name" : L"Pack name", 16, dim, true);
    if (naming == NewCombo && lookup(pendingClip))
      label(295, 216, 690,
            wide(lookup(pendingClip)->label) + (selectedGif.empty() ? W() : L"   + GIF") + L"    " + field(4), 16,
            ink);
    btn(295, 275, 156, L"Save", saveEntry, true);
    btn(465, 275, 112, L"Cancel", [] { navigate(returnPage); });
  } else {
    box(272, 113, 768, 172, side, 16);
    label(295, 128, 455, L"Sound name   /   28 characters", 16, dim, true);
    btn(295, 220, 156, L"Save name", submitSound, true);
    btn(465, 220, 112, L"Cancel", [] { navigate(0); });
  }
  box(260, 597, 795, 66, side, 15);
  label(277, 619, 126, L"Volume " + to_wstring(volume) + L"%", 16, ink, true);
  for (int i : {-1, 1})
    btn(i < 0 ? 410 : 465, 611, 44, i < 0 ? L"-" : L"+", [i] {
      volume = clamp(volume + i * 10, 0, 100);
      put(L"volume", to_wstring(volume));
    });
  btn(545, 611, 223, quiet ? L"Do not disturb: On" : L"Do not disturb: Off", [] {
    quiet = !quiet;
    put(L"quiet", quiet ? L"1" : L"0");
    if (quiet)
      stop();
  }, quiet);
  btn(824, 611, 211, L"Stop    Ctrl + Alt + S", stop, true);
}
