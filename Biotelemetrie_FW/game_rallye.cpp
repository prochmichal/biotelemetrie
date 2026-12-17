// =====================================================================
//  game_rallye.cpp – Rallye: závod po horské silnici (pseudo-3D)
//
//  Trať je smyčka krátkých úseků (segmentů). Každý úsek má zakřivení,
//  výšku (kopce) a případně objekt u silnice. Úseky se promítají do
//  perspektivy od nejbližšího k nejvzdálenějšímu; vzdálenější úsek se kreslí
//  jen nad tím, co už je nakreslené (tak se silnice schová za vrchol kopce).
//  Objekty a soupeři se pak kreslí odzadu dopředu, oříznutí podle svého úseku.
// =====================================================================
#include "games.h"

namespace {

// ------------------------------------------------------------ konstanty trati
const int   SEGN     = 1600;            // úseků ve smyčce
const float SEGL     = 200.0f;          // délka úseku
const float ROADW    = 1600.0f;         // poloviční šířka silnice
const float CAMH     = 1000.0f;         // výška kamery nad silnicí
const float CAMD     = 0.84f;           // 1 / tan(FOV/2)
const int   DRAWN    = 70;              // kolik úseků dopředu kreslit
const float MAXSPD   = SEGL * 40;       // max. rychlost [jednotek/s]
const float PLAYERZ  = CAMH * CAMD;     // hráč je kousek před kamerou
const float TRACKL   = SEGN * SEGL;
const int   CP_EVERY = 400;             // kontrolní brána každých N úseků
const int   HORIZ    = 31;              // řádek středu promítání
const float KMH_MAX  = 220;
const float CARWF    = 0.38f;           // šířka auta v polovičních šířkách silnice
const int   NCAR     = 10;
const int   NDUST    = 16;
const int   BAND     = 4;               // úseků v jednom barevném pruhu (pocit rychlosti)

enum : uint8_t { S_NONE = 0, S_TREE, S_PINE, S_ROCK, S_SIGNL, S_SIGNR, S_FANS, S_POSTS, S_GATE, S_START };

struct Seg  { float y; int8_t curve10; uint8_t spr; int8_t sprX; };   // sprX = posun * 10 (poloviční šířky)
struct Proj { float x1, w1, x2, w2, s1, s2; int16_t y1, y2, clip; bool ok; };
struct Car  { float z, x, spd; uint8_t style; };
struct Dust { float x, y, vx, vy, life; };

Seg  *seg = nullptr;   // trať (12,8 kB) se alokuje na haldě při prvním startu – statická RAM je plná
Proj pr[DRAWN];
Car  cars[NCAR];
Dust dust[NDUST];
int  nseg = 0;
float lastEndY = 0;

// ------------------------------------------------------------ bezpečné kreslení (záporné souřadnice)
inline void px(int x, int y) { if ((unsigned)x < 128 && (unsigned)y < 64) u8g2.drawPixel(x, y); }
void hl(int x0, int x1, int y) {
  if (y < 0 || y > 63) return;
  if (x0 < 0) x0 = 0;
  if (x1 > 127) x1 = 127;
  if (x1 >= x0) u8g2.drawHLine(x0, y, x1 - x0 + 1);
}
void hlD(int x0, int x1, int y, float lvl) {
  if (y < 0 || y > 63) return;
  if (x0 < 0) x0 = 0;
  if (x1 > 127) x1 = 127;
  for (int x = x0; x <= x1; x++) if (gDither(x, y, lvl)) u8g2.drawPixel(x, y);
}
void boxD(int x, int y, int w, int h, float lvl) { for (int j = 0; j < h; j++) hlD(x, x + w - 1, y + j, lvl); }
void lineS(int x0, int y0, int x1, int y1) {
  // Cohen–Sutherland ořez na displej (u8g2 bere souřadnice bez znaménka)
  auto code = [](int x, int y) { return (x < 0) | ((x > 127) << 1) | ((y < 0) << 2) | ((y > 63) << 3); };
  int c0 = code(x0, y0), c1 = code(x1, y1);
  for (int it = 0; it < 6; it++) {
    if (!(c0 | c1)) { u8g2.drawLine(x0, y0, x1, y1); return; }
    if (c0 & c1) return;
    int c = c0 ? c0 : c1, x = 0, y = 0;
    if (c & 8)      { x = x0 + (x1 - x0) * (63 - y0) / (y1 - y0); y = 63; }
    else if (c & 4) { x = x0 + (x1 - x0) * (0 - y0) / (y1 - y0);  y = 0; }
    else if (c & 2) { y = y0 + (y1 - y0) * (127 - x0) / (x1 - x0); x = 127; }
    else            { y = y0 + (y1 - y0) * (0 - x0) / (x1 - x0);   x = 0; }
    if (c == c0) { x0 = x; y0 = y; c0 = code(x0, y0); } else { x1 = x; y1 = y; c1 = code(x1, y1); }
  }
}
void discS(int cx, int cy, int r, float lvl) {
  for (int dy = -r; dy <= r; dy++) {
    int dx = (int)sqrtf((float)(r * r - dy * dy));
    if (lvl >= 1) hl(cx - dx, cx + dx, cy + dy); else hlD(cx - dx, cx + dx, cy + dy, lvl);
  }
}
void circleS(int cx, int cy, int r) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    px(cx + x, cy + y); px(cx - x, cy + y); px(cx + x, cy - y); px(cx - x, cy - y);
    px(cx + y, cy + x); px(cx - y, cy + x); px(cx + y, cy - x); px(cx - y, cy - x);
    y++;
    if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; }
  }
}

// ------------------------------------------------------------ stavba trati
float easeIn(float a, float b, float p) { return a + (b - a) * p * p; }
float easeIO(float a, float b, float p) { return a + (b - a) * (-cosf(p * PI) / 2 + 0.5f); }
float segEndY(int i) { return seg[(i + 1) % SEGN].y; }

void addSeg(float curve, float yEnd) {
  if (nseg >= SEGN) return;
  seg[nseg].y = lastEndY;
  seg[nseg].curve10 = (int8_t)lroundf(clampf(curve, -12, 12) * 10);
  seg[nseg].spr = S_NONE;
  seg[nseg].sprX = 0;
  lastEndY = yEnd;
  nseg++;
}
void addRoad(int enter, int hold, int leave, float curve, float height) {
  float y0 = lastEndY, y1 = y0 + height * SEGL;
  int total = max(1, enter + hold + leave);
  for (int i = 0; i < enter; i++) addSeg(easeIn(0, curve, (float)i / enter), easeIO(y0, y1, (float)(i + 1) / total));
  for (int i = 0; i < hold; i++) addSeg(curve, easeIO(y0, y1, (float)(enter + i + 1) / total));
  for (int i = 0; i < leave; i++) addSeg(easeIO(curve, 0, (float)i / leave), easeIO(y0, y1, (float)(enter + hold + i + 1) / total));
}

void buildTrack() {
  nseg = 0;
  lastEndY = 0;
  addRoad(0, 40, 0, 0, 0);                             // rovinka se startem
  while (nseg < SEGN - 200) {
    float c = gRandf(2.0f, 5.5f) * (gRand(2) ? 1 : -1);
    float h = (gRand(3) ? gRandf(-35, 35) : 0) - lastEndY / SEGL;   // cílová absolutní výška
    switch (gRand(7)) {
      case 0: addRoad(20, 25 + gRand(30), 20, 0, h); break;                          // rovinka přes kopec
      case 1:
      case 2: addRoad(15 + gRand(10), 25 + gRand(40), 15 + gRand(10), c, h); break;  // zatáčka
      case 3: addRoad(15, 20 + gRand(15), 15, c, 0); addRoad(15, 20 + gRand(15), 15, -c, h); break;   // esíčko
      case 4: for (int k = 0; k < 4; k++) addRoad(8, 0, 8, 0, (k % 2 ? -1 : 1) * gRandf(4, 8)); break; // vlny
      case 5: addRoad(25, 40 + gRand(20), 25, c * 0.5f, h); break;                   // dlouhý oblouk
      default: addRoad(10, 15, 10, c * 1.3f, 0); break;                             // ostrá vracečka
    }
  }
  int rem = SEGN - nseg;                               // dojezd zpět na výšku 0 (smyčka bez skoku)
  addRoad(rem / 3, rem - 2 * (rem / 3), rem / 3, 0, -lastEndY / SEGL);
  while (nseg < SEGN) addSeg(0, 0);

  // objekty u silnice
  int lastSign = -100;
  for (int i = 0; i < SEGN; i++) {
    Seg &s = seg[i];
    if (i % CP_EVERY == 0) { s.spr = S_GATE; continue; }
    if (i == 14) { s.spr = S_START; continue; }
    float cAhead = seg[(i + 10) % SEGN].curve10 / 10.0f;
    if (fabsf(cAhead) > 2.5f && fabsf(s.curve10) < 6 && i - lastSign > 25) {
      // výstražná značka na vnější straně zatáčky
      s.spr = cAhead > 0 ? S_SIGNR : S_SIGNL;
      s.sprX = cAhead > 0 ? -14 : 14;
      lastSign = i;
      continue;
    }
    int toGate = CP_EVERY - (i % CP_EVERY);
    if (toGate < 14 && i % 3 == 0) { s.spr = S_FANS; s.sprX = (i % 2 ? 1 : -1) * (15 + gRand(4)); continue; }
    if (i % 8 == 0) { s.spr = S_POSTS; continue; }
    uint32_t r = gRand(100);
    int side = gRand(2) ? 1 : -1;
    if (r < 10)      { s.spr = S_TREE; s.sprX = side * (15 + gRand(20)); }
    else if (r < 19) { s.spr = S_PINE; s.sprX = side * (15 + gRand(20)); }
    else if (r < 23) { s.spr = S_ROCK; s.sprX = side * (14 + gRand(10)); }
  }
}

bool collidable(uint8_t t) { return t == S_TREE || t == S_PINE || t == S_ROCK || t == S_SIGNL || t == S_SIGNR || t == S_FANS; }

// ------------------------------------------------------------ kreslení objektů
void drawTree(int cx, int by, int h) {
  if (h < 4) { hl(cx, cx, by - 1); if (h >= 2) px(cx, by - 2); return; }
  int tw = max(1, h / 9);
  fillRectS(cx - tw / 2, by - h * 35 / 100, tw, h * 35 / 100);
  int r = max(2, h * 36 / 100), cy = by - h * 62 / 100;
  discS(cx, cy, r, 0.55f);
  circleS(cx, cy, r);
  if (r > 4) { px(cx - r / 3, cy - r / 3); px(cx - r / 3 + 1, cy - r / 3); }
}
void drawPine(int cx, int by, int h) {
  if (h < 4) { hl(cx, cx, by - 1); if (h >= 2) px(cx, by - 2); if (h >= 3) px(cx, by - 3); return; }
  int tw = max(1, h / 10);
  fillRectS(cx - tw / 2, by - h * 18 / 100, tw, h * 18 / 100);
  for (int k = 0; k < 3; k++) {
    int top = by - h + k * h * 24 / 100, base = by - h * 45 / 100 + k * h * 14 / 100;
    int hw = h * (16 + k * 8) / 100 + 1;
    u8g2.drawTriangle(cx, top, cx - hw, base, cx + hw, base);
    if (h > 10) { u8g2.setDrawColor(0); hl(cx - hw + 1, cx + hw - 1, base); u8g2.setDrawColor(1); }
  }
}
void drawRock(int cx, int by, int w, int h) {
  if (h < 2) { hl(cx - 1, cx + 1, by - 1); return; }
  for (int dy = 0; dy < h; dy++) {
    float q = 1.0f - (float)(h - dy) / h;
    int hw = (int)(w / 2 * sqrtf(max(0.0f, 1 - (1 - q) * (1 - q))));
    int y = by - h + dy;
    hlD(cx - hw, cx + hw, y, 0.45f);
    px(cx - hw, y); px(cx + hw, y);
  }
  hl(cx - w / 6, cx + w / 6, by - h);
}
void drawSign(int cx, int by, int h, bool right) {
  if (h < 4) { hl(cx, cx, by - 1); px(cx, by - 2); return; }
  int pw = max(1, h / 14);
  fillRectS(cx - pw / 2, by - h * 6 / 10, pw, h * 6 / 10);
  int sw = h * 9 / 10, sh = h * 5 / 10, sx = cx - sw / 2, sy = by - h;
  rboxS(sx, sy, sw, sh, 1);
  if (sw >= 6) {
    u8g2.setDrawColor(0);
    int my = sy + sh / 2, a = sh / 2 - 1, l = sw * 3 / 10;
    if (right) { u8g2.drawTriangle(cx + l, my, cx - l / 2, my - a, cx - l / 2, my + a); }
    else       { u8g2.drawTriangle(cx - l, my, cx + l / 2, my - a, cx + l / 2, my + a); }
    if (sw >= 14) {   // druhá šipka (ostrá zatáčka)
      int d = right ? -l : l;
      if (right) u8g2.drawTriangle(cx + l + d, my, cx - l / 2 + d, my - a, cx - l / 2 + d, my + a);
      else       u8g2.drawTriangle(cx - l + d, my, cx + l / 2 + d, my - a, cx + l / 2 + d, my + a);
    }
    u8g2.setDrawColor(1);
  }
}
void drawFans(int cx, int by, int h, uint32_t t) {
  if (h < 5) { hl(cx - 1, cx + 1, by - 1); px(cx, by - 2); return; }
  for (int k = -1; k <= 1; k++) {
    int fx = cx + k * h / 2;
    int head = max(1, h / 10);
    int top = by - h;
    discS(fx, top + head, head, 1);
    lineS(fx, top + 2 * head, fx, by - h * 4 / 10);
    lineS(fx, by - h * 4 / 10, fx - h / 6, by);
    lineS(fx, by - h * 4 / 10, fx + h / 6, by);
    bool up = ((t / 250) + k) % 2;   // mávají
    int sy = top + head * 3;
    lineS(fx, sy, fx - h / 4, up ? top : sy + h / 6);
    lineS(fx, sy, fx + h / 4, up ? top : sy + h / 6);
  }
}
void drawPosts(int xl, int xr, int by, int h) {
  if (h < 2) { px(xl, by - 1); px(xr, by - 1); return; }
  int w = max(1, h / 5);
  fillRectS(xl - w / 2, by - h, w, h);
  fillRectS(xr - w / 2, by - h, w, h);
  if (h >= 6) { u8g2.setDrawColor(0); hl(xl - w / 2, xl + w / 2, by - h * 2 / 3); hl(xr - w / 2, xr + w / 2, by - h * 2 / 3); u8g2.setDrawColor(1); }
}
void drawGate(int cx, int by, float W, float k, const char *txt) {
  int xl = lroundf(cx - W * 1.25f), xr = lroundf(cx + W * 1.25f);
  int h = lroundf(k * 1700), bh = max(2, (int)lroundf(k * 380));
  if (h < 3) { px(xl, by - 1); px(xr, by - 1); return; }
  int pw = max(1, h / 16);
  fillRectS(xl - pw / 2, by - h, pw, h);
  fillRectS(xr - pw / 2, by - h, pw, h);
  int top = by - h - bh;
  fillRectS(xl, top, xr - xl + 1, bh);
  u8g2.setFont(FONT_TINY);
  if (bh >= 7 && xr - xl > textW(txt) + 4) {
    u8g2.setDrawColor(0);
    textC(cx, top + bh / 2 + 3, txt);
    u8g2.setDrawColor(1);
  } else if (bh >= 3) {
    u8g2.setDrawColor(0);   // šachovnice
    for (int y = top; y < top + bh; y++) for (int x = max(0, xl); x <= min(127, xr); x++) if (((x - xl) / 2 + (y - top) / 2) % 2) px(x, y);
    u8g2.setDrawColor(1);
  }
}
void drawCarSprite(int cx, int by, int w, uint8_t style) {
  if (w < 3) { hl(cx - 1, cx, by - 1); return; }
  int h = max(2, w * 55 / 100);
  int ww = max(1, w / 6), wh = max(1, h / 4);
  fillRectS(cx - w / 2, by - wh, ww, wh);                 // kola
  fillRectS(cx + w / 2 - ww, by - wh, ww, wh);
  if (style == 1) {                                        // dodávka
    int bh = h * 120 / 100;
    boxD(cx - w / 2, by - wh - bh, w, bh, 0.5f);
    frameRectS(cx - w / 2, by - wh - bh, w, bh);
    if (w >= 10) { u8g2.setDrawColor(0); fillRectS(cx - w / 2 + 2, by - wh - 3, 2, 1); fillRectS(cx + w / 2 - 4, by - wh - 3, 2, 1); u8g2.setDrawColor(1); }
    return;
  }
  int bodyH = max(1, h * 45 / 100), bodyY = by - wh - bodyH + 1;
  if (style == 0) { boxD(cx - w / 2, bodyY, w, bodyH, 0.55f); frameRectS(cx - w / 2, bodyY, w, bodyH); }
  else fillRectS(cx - w / 2, bodyY, w, bodyH);
  int ch = max(1, h * 35 / 100), tw = w * 32 / 100, bw = w * 44 / 100;
  u8g2.drawTriangle(cx - bw, bodyY, cx + bw, bodyY, cx - tw, bodyY - ch);
  u8g2.drawTriangle(cx + bw, bodyY, cx - tw, bodyY - ch, cx + tw, bodyY - ch);
  if (w >= 9) {
    u8g2.setDrawColor(0);
    fillRectS(cx - tw + 1, bodyY - ch + 1, 2 * tw - 1, max(1, ch - 2));
    if (style == 2) { fillRectS(cx - w / 2 + 1, bodyY + 1, max(1, w / 8), 1); fillRectS(cx + w / 2 - 1 - max(1, w / 8), bodyY + 1, max(1, w / 8), 1); }
    u8g2.setDrawColor(1);
  }
  if (style == 2 && w >= 8) { hl(cx - w / 2, cx + w / 2, bodyY - ch - 1); }   // spoiler sportovního vozu
}

// ------------------------------------------------------------ hra
const char *const OPT[2] = {"řízení: náklon", "řízení: tlačítka"};
uint8_t ctlMode = 0;

class GRallye : public Game {
  float position = 0, totalPos = 0, speed = 0, playerX = 0, steerVis = 0, skyOff = 0;
  float timeLeft = 30, dist = 0, cpBanner = 0, countdown = 0, goBanner = 0, offTimer = 0, engAcc = 0, bounce = 0;
  int cpCount = 0, cpBonus = 0, lastBeep = -1, lastCount = -1, nActive = 4;
  uint32_t lastSfx = 0;
  bool braking = false, offroad = false, gasOn = false;

  bool tilt() const { return gHasImu() && ctlMode == 0; }
  int playerSeg() const { return ((int)((position + PLAYERZ) / SEGL)) % SEGN; }
  void spawnDust(float x, float y, float vx, float vy) {
    for (auto &d : dust) if (d.life <= 0) { d.x = x; d.y = y; d.vx = vx; d.vy = vy; d.life = gRandf(0.25f, 0.5f); return; }
  }
  void crash(float newSpeed, bool hard) {
    speed = newSpeed;
    gSfxHit();
    lastSfx = millis();
    gShake(hard ? 260 : 170, hard ? 3 : 2);
    gVibe(hard ? 200 : 110);
    ledsFlash(hard ? 0xFF0000 : 0xFF6000, 200);
    for (int k = 0; k < 5; k++) spawnDust(64 + gRandf(-14, 14), 52, gRandf(-40, 40), gRandf(-50, -10));
  }

public:
  const char *name() const override { return "Rallye"; }
  const char *tagline() const override { return "závod po horské silnici"; }
  const char *ctl1() const override { return tilt() ? "náklon = volant   " KO " plyn" : KU " doleva   " KD " doprava"; }
  const char *ctl2() const override { return tilt() ? KD " brzda   brány = víc času" : KO " plyn   brány = víc času"; }
  const char *unit() const override { return "m"; }
  uint32_t accent() const override { return 0xFFC000; }
  const char *option() const override { return gHasImu() ? OPT[ctlMode] : OPT[1]; }
  void nextOption() override { if (gHasImu()) ctlMode ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    for (int i = 0; i < 32; i++) {                                  // hory
      int h = 3 + lroundf(2.0f * sinf(i * 0.45f) + 1.2f * sinf(i * 1.1f + 1));
      px(x + i, y + 11 - h);
    }
    discS(x + 25, y + 4, 2, 1);                                     // slunce
    lineS(x + 14, y + 12, x + 1, y + 31);                           // silnice
    lineS(x + 18, y + 12, x + 31, y + 31);
    for (int yy = 12; yy < 32; yy++) {                              // tráva
      int e = (yy - 12) * 13 / 19;
      for (int xx = 0; xx < 32; xx++) if ((xx < 13 - e || xx > 19 + e) && gDither(xx, yy, 0.2f)) px(x + xx, y + yy);
    }
    float ph = (t % 500) / 500.0f;
    for (int k = 0; k < 3; k++) {                                   // přerušovaná čára jede k nám
      float p = fmodf(ph + k / 3.0f, 1.0f), p2 = min(1.0f, p + 0.12f);
      lineS(x + 16, y + 12 + lroundf(19 * p * p), x + 16, y + 12 + lroundf(19 * p2 * p2));
    }
    int b = t ? (int)((t / 120) % 2) : 0;
    drawCarSprite(x + 16, y + 31 - b, 13, 2);
  }

  void start() override {
    if (!seg) seg = (Seg *)malloc(sizeof(Seg) * SEGN);
    if (!seg) { gameOver(0, "Málo paměti"); return; }
    buildTrack();
    for (int k = 0; k < NCAR; k++) {
      Car &c = cars[k];
      c.z = (40 + gRand(SEGN - 80)) * SEGL;
      c.x = (int)(gRand(3) - 1) * 0.6f + gRandf(-0.1f, 0.1f);
      c.spd = MAXSPD * gRandf(0.32f, 0.58f);
      c.style = gRand(3);
    }
    for (auto &d : dust) d.life = 0;
    position = totalPos = speed = playerX = steerVis = skyOff = 0;
    timeLeft = 30; dist = 0; cpBanner = 0; goBanner = 0; offTimer = 0; engAcc = 0; bounce = 0;
    countdown = 3.4f; cpCount = 0; cpBonus = 0; lastBeep = -1; lastCount = -1; nActive = 4;
    braking = offroad = gasOn = false;
  }

  void stop() override { gLedsFill(0); }

  void update(float dt) override {
    if (!seg) return;
    bool over = gameIsOver();
    uint32_t now = millis();
    for (auto &d : dust) if (d.life > 0) { d.x += d.vx * dt; d.y += d.vy * dt; d.vy += 90 * dt; d.life -= dt; }
    // ---- odpočet startu
    if (countdown > 0) {
      countdown -= dt;
      int sec = (int)ceilf(countdown - 0.4f);
      if (sec != lastCount) {
        lastCount = sec;
        if (sec > 0) gTone(880, 140, 45); else { gTone(1760, 350, 55); gVibe(90); goBanner = 0.9f; }
      }
      for (int i = 0; i < LED_COUNT; i++)
        ledBase[i] = sec <= 0 ? 0x00FF00 : (i < 4 - sec ? 0xFF0000 : 0x080000);
      if ((now / 90) % 2 && gHeld(K_OK)) spawnDust(54 + gRandf(-2, 2), 61, gRandf(-30, -5), gRandf(-20, -5));   // túrování
      return;
    }
    goBanner -= dt;
    cpBanner -= dt;

    int pIdx = playerSeg();
    Seg &ps = seg[pIdx];
    float pc = ps.curve10 / 10.0f;
    float spdPct = speed / MAXSPD;
    float dx = dt * 2.0f * spdPct;

    float steer = 0;
    if (!over) {
      if (tilt()) steer = gTiltX(22);
      else steer = (gHeld(K_DOWN) ? 1.0f : 0.0f) - (gHeld(K_UP) ? 1.0f : 0.0f);
    }
    gasOn = !over && (gHeld(K_OK) || (tilt() && gHeld(K_UP)));
    braking = over || (tilt() && gHeld(K_DOWN));
    playerX += dx * steer;
    playerX -= dx * spdPct * pc * 0.32f;                 // odstředivá síla v zatáčce
    steerVis = approach(steerVis, steer, 0.07f);

    if (gasOn) speed += MAXSPD / 4.5f * dt;
    else if (braking) speed -= MAXSPD * 0.9f * dt;
    else speed -= MAXSPD / 7.0f * dt;

    offroad = fabsf(playerX) > 1.0f;
    if (offroad) {
      if (speed > MAXSPD / 4) speed -= MAXSPD / 1.5f * dt;
      offTimer += dt;
      if (offTimer > 0.22f && speed > MAXSPD * 0.05f) { offTimer = 0; gVibe(25); gShake(110, 1); }
      if (speed > MAXSPD * 0.05f && gRand(2)) spawnDust(64 + gRandf(-16, 16), 60, gRandf(-35, 35) - steer * 30, gRandf(-45, -15));
      if (collidable(ps.spr) && speed > MAXSPD * 0.12f && fabsf(playerX - ps.sprX / 10.0f) < 0.5f) {
        crash(MAXSPD / 7, true);
        position -= SEGL * 0.6f;
        if (position < 0) position += TRACKL;
      }
    }
    speed = clampf(speed, 0, MAXSPD);
    playerX = clampf(playerX, -2.6f, 2.6f);
    bounce = offroad && speed > MAXSPD * 0.05f ? (float)gRand(2) : ((now / 70) % 2 && speed > MAXSPD * 0.3f ? 0.6f : 0.0f);

    // ---- soupeři
    for (int k = 0; k < nActive; k++) {
      Car &c = cars[k];
      c.z += c.spd * dt;
      if (c.z >= TRACKL) c.z -= TRACKL;
      int ci = ((int)(c.z / SEGL)) % SEGN;
      if (ci == pIdx && speed > c.spd && fabsf(playerX - c.x) < CARWF) {
        crash(c.spd * (c.spd / speed), false);
        position = c.z - PLAYERZ - 1;
        if (position < 0) position += TRACKL;
      }
    }

    position += speed * dt;
    totalPos += speed * dt;
    while (position >= TRACKL) position -= TRACKL;
    dist += spdPct * KMH_MAX / 3.6f * dt;
    skyOff += pc * spdPct * dt * 14;

    // ---- kontrolní brány a čas
    int cpNow = (int)floorf((totalPos + PLAYERZ) / (CP_EVERY * SEGL));
    if (cpNow > cpCount && !over) {
      cpCount = cpNow;
      cpBonus = max(9, 17 - (cpCount - 1));
      timeLeft += cpBonus;
      cpBanner = 1.8f;
      gSfxLevel();
      lastSfx = now;
      ledsFlash(0x00FF40, 400);
      gVibe(60);
      nActive = min(NCAR, 4 + cpCount);
    }
    if (!over) {
      timeLeft -= dt;
      int s = (int)ceilf(timeLeft);
      if (timeLeft < 10 && s != lastBeep && s > 0) { lastBeep = s; gTone(1400, 50, 35); lastSfx = now; }
      if (timeLeft <= 0) { timeLeft = 0; gSfxHit(); gameOver((uint32_t)dist, "Došel čas"); }
    }

    // ---- motor: krátké "putt" podle otáček (žádný trvalý tón)
    engAcc += dt * (3 + spdPct * 12);
    if (engAcc >= 1) { engAcc -= 1; if (!over && now - lastSfx > 350) gTone(55 + spdPct * 110, 9, 7); }
    if (gasOn && spdPct < 0.6f && (now / 80) % 3 == 0) spawnDust(53, 60, gRandf(-25, -5), gRandf(-15, -3));   // výfuk

    // ---- LED otáčkoměr
    static const uint32_t TC[5] = {0x00FF00, 0x60FF00, 0xFFC000, 0xFF6000, 0xFF0000};
    float f = spdPct * 5;
    for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbScale(TC[i], 0.03f + 0.55f * clampf(f - i, 0, 1));
    if (!over && timeLeft < 5 && (now / 200) % 2) ledBase[4] = 0xFF0000;
  }

  // ---------------------------------------------------------- kreslení
  void drawSky(int ox, int oy) {
    float so = fmodf(skyOff * 0.6f, 220.0f);
    if (so < 0) so += 220;
    int sunX = 98 - (int)so + ox;
    if (sunX < -20) sunX += 220;
    int sunY = 14 + oy;
    discS(sunX, sunY, 4, 1);
    float a0 = millis() / 2500.0f;
    for (int k = 0; k < 8; k++) {
      float a = a0 + k * PI / 4;
      lineS(sunX + lroundf(6 * cosf(a)), sunY + lroundf(6 * sinf(a)), sunX + lroundf(8 * cosf(a)), sunY + lroundf(8 * sinf(a)));
    }
    for (int x = 0; x < 128; x++) {
      float u = x + skyOff * 0.35f;
      float h = 9 + 4 * sinf(u * 0.045f) + 3 * sinf(u * 0.11f + 1.3f) + 1.5f * sinf(u * 0.29f);
      int y = HORIZ + 1 - lroundf(h) + oy;
      px(x + ox, y);
      if (h > 13.5f) { px(x + ox, y + 1); if (h > 15) px(x + ox, y + 2); }   // sníh na vrcholcích
      float u2 = x + skyOff * 0.8f;
      float h2 = 4 + 2.5f * sinf(u2 * 0.07f + 2) + 1.5f * sinf(u2 * 0.19f);
      int y2 = HORIZ + 1 - lroundf(h2) + oy;
      if (y2 > y) {   // bližší kopce před horami
        u8g2.setDrawColor(0);
        for (int yy = y2; yy <= HORIZ + 1 + oy; yy++) px(x + ox, yy);
        u8g2.setDrawColor(1);
      }
      px(x + ox, y2);
      for (int yy = y2 + 1; yy <= HORIZ + 1 + oy; yy++) if (gDither(x, yy, 0.18f)) px(x + ox, yy);
    }
  }

  void drawRoad(int base, int ox, int oy) {
    float basePct = fmodf(position, SEGL) / SEGL;
    int pIdx = playerSeg();
    float pPct = fmodf(position + PLAYERZ, SEGL) / SEGL;
    float camY = lerpf(seg[pIdx].y, segEndY(pIdx), pPct) + CAMH;
    int maxy = 64;
    float x = 0, dx = -(seg[base].curve10 / 10.0f * basePct);
    for (int n = 0; n < DRAWN; n++) {
      int i = (base + n) % SEGN;
      bool looped = i < base;
      float camZ = position - (looped ? TRACKL : 0);
      float z1 = i * SEGL - camZ, z2 = z1 + SEGL;
      float c = seg[i].curve10 / 10.0f;
      Proj &p = pr[n];
      p.ok = false;
      p.clip = maxy;
      if (z1 <= CAMD) { x += dx; dx += c; continue; }
      float s1 = CAMD / z1, s2 = CAMD / z2;
      float cx1 = playerX * ROADW - x, cx2 = playerX * ROADW - x - dx;
      p.s1 = s1; p.s2 = s2;
      p.x1 = 64 - s1 * cx1 * 64 + ox;
      p.x2 = 64 - s2 * cx2 * 64 + ox;
      p.w1 = s1 * ROADW * 64;
      p.w2 = s2 * ROADW * 64;
      float y1f = HORIZ - s1 * (seg[i].y - camY) * 32 + oy;
      float y2f = HORIZ - s2 * (segEndY(i) - camY) * 32 + oy;
      p.y1 = (int16_t)clampf(y1f, -2000, 2000);
      p.y2 = (int16_t)clampf(y2f, -2000, 2000);
      p.ok = true;
      x += dx;
      dx += c;
      if (y2f >= y1f || p.y2 >= maxy) continue;     // schované za kopcem / odvrácené
      bool bandA = (i / BAND) % 2;
      int yTop = max(0, (int)ceilf(y2f)), yBot = min(maxy - 1, min(63, (int)floorf(y1f)));
      float g = bandA ? 0.50f : 0.28f;
      for (int y = yTop; y <= yBot; y++) {
        float t = (y - y2f) / (y1f - y2f);
        float cx = p.x2 + (p.x1 - p.x2) * t, w = p.w2 + (p.w1 - p.w2) * t;
        int L = lroundf(cx - w), R = lroundf(cx + w);
        int rw = max(1, (int)(w * 0.12f));
        u8g2.setDrawColor(0);
        hl(0, 127, y);                                // zakryje oblohu/hory pod silnicí
        u8g2.setDrawColor(1);
        hlD(0, L - rw - 1, y, g);                     // tráva
        hlD(R + rw + 1, 127, y, g);
        if (bandA) { hl(L - rw, L, y); hl(R, R + rw, y); }           // obrubník: bílý / černý s okrajovou čarou
        else { u8g2.setDrawColor(0); hl(L - rw, L - 1, y); hl(R + 1, R + rw, y); u8g2.setDrawColor(1); px(L, y); px(R, y); px(L - rw - 1, y); px(R + rw + 1, y); }
        if (bandA && w > 6) {                         // dělicí čáry pruhů
          int lw = (int)(w * 0.02f);
          int l1 = lroundf(cx - w * 0.33f), l2 = lroundf(cx + w * 0.33f);
          hl(l1 - lw, l1 + lw, y);
          hl(l2 - lw, l2 + lw, y);
        }
      }
      maxy = p.y2;
    }
  }

  void drawObjects(int base) {
    int carN[NCAR];
    for (int k = 0; k < NCAR; k++) {
      carN[k] = -1;
      if (k >= nActive) continue;
      int ci = ((int)(cars[k].z / SEGL)) % SEGN;
      int n = (ci - base + SEGN) % SEGN;
      if (n < DRAWN) carN[k] = n;
    }
    uint32_t t = millis();
    for (int n = DRAWN - 1; n >= 0; n--) {
      Proj &p = pr[n];
      if (!p.ok || p.clip <= 0) continue;
      int i = (base + n) % SEGN;
      pushClip(0, 0, 128, p.clip);
      const Seg &s = seg[i];
      if (s.spr && (n < 48 || s.spr == S_GATE || s.spr == S_START)) {   // u obzoru jen brány (méně "šumu")
        float k = p.s1 * 64;
        int sx = lroundf(p.x1 + s.sprX / 10.0f * p.w1), by = p.y1;
        int half = lroundf(k * 1100);                  // mimo obrazovku nebo obří (těsně u kamery) = nekreslit
        bool wide = s.spr == S_POSTS || s.spr == S_GATE || s.spr == S_START;
        bool vis = wide || !(sx + half < -2 || sx - half > 129 || half > 220);
        if (vis) switch (s.spr) {
          case S_TREE:  drawTree(sx, by, lroundf(k * 1500)); break;
          case S_PINE:  drawPine(sx, by, lroundf(k * 1800)); break;
          case S_ROCK:  drawRock(sx, by, lroundf(k * 900), lroundf(k * 420)); break;
          case S_SIGNL: drawSign(sx, by, lroundf(k * 1000), false); break;
          case S_SIGNR: drawSign(sx, by, lroundf(k * 1000), true); break;
          case S_FANS:  drawFans(sx, by, lroundf(k * 650), t); break;
          case S_POSTS: drawPosts(lroundf(p.x1 - p.w1 * 1.12f), lroundf(p.x1 + p.w1 * 1.12f), by, lroundf(k * 350)); break;
          case S_GATE:  drawGate(lroundf(p.x1), by, p.w1, k, "KONTROLA"); break;
          case S_START: drawGate(lroundf(p.x1), by, p.w1, k, "START"); break;
        }
      }
      for (int c = 0; c < NCAR; c++) {
        if (carN[c] != n) continue;
        float pct = fmodf(cars[c].z, SEGL) / SEGL;
        float W = lerpf(p.w1, p.w2, pct);
        int cx = lroundf(lerpf(p.x1, p.x2, pct) + cars[c].x * W);
        int by = lroundf(lerpf((float)p.y1, (float)p.y2, pct));
        drawCarSprite(cx, by, lroundf(CARWF * W), cars[c].style);
      }
      popClip();
    }
  }

  void drawPlayer(int ox, int oy) {
    int cx = 64 + ox, by = 63 + oy - (int)bounce;
    int L = lroundf(steerVis * 2);
    // pneumatiky
    fillRectS(cx - 18, by - 7, 6, 7);
    fillRectS(cx + 12, by - 7, 6, 7);
    u8g2.setDrawColor(0);
    int tr = (millis() / 60) % 3;
    if (speed < 1) tr = 0;
    for (int yy = by - 6 + tr; yy < by; yy += 3) { hl(cx - 17, cx - 14, yy); hl(cx + 13, cx + 16, yy); }
    u8g2.setDrawColor(1);
    // karoserie
    rboxS(cx - 17, by - 13, 34, 9, 2);
    u8g2.drawTriangle(cx - 13 + L, by - 13, cx + 13 + L, by - 13, cx - 9 + 2 * L, by - 19);
    u8g2.drawTriangle(cx + 13 + L, by - 13, cx - 9 + 2 * L, by - 19, cx + 9 + 2 * L, by - 19);
    hl(cx - 15 + 2 * L, cx + 15 + 2 * L, by - 21);                 // spoiler
    fillRectS(cx - 11 + 2 * L, by - 20, 1, 1);
    fillRectS(cx + 10 + 2 * L, by - 20, 1, 1);
    u8g2.setDrawColor(0);
    u8g2.drawTriangle(cx - 10 + L, by - 14, cx + 10 + L, by - 14, cx - 7 + 2 * L, by - 18);   // zadní okno
    u8g2.drawTriangle(cx + 10 + L, by - 14, cx - 7 + 2 * L, by - 18, cx + 7 + 2 * L, by - 18);
    fillRectS(cx - 15, by - 11, 5, 2);                              // světla
    fillRectS(cx + 10, by - 11, 5, 2);
    fillRectS(cx - 4, by - 9, 8, 3);                                // SPZ
    u8g2.setDrawColor(1);
    hl(cx - 3, cx + 3, by - 8);
    if (braking && speed > 1) {                                     // brzdová světla září
      px(cx - 13, by - 11); px(cx + 12, by - 11);
      if ((millis() / 100) % 2) { lineS(cx - 18, by - 10, cx - 21, by - 9); lineS(cx + 17, by - 10, cx + 20, by - 9); }
    }
    for (auto &d : dust) if (d.life > 0) {
      int x = lroundf(d.x) + ox, y = lroundf(d.y) + oy;
      if (d.life > 0.3f) fillRectS(x, y, 2, 2); else px(x, y);
    }
  }

  void drawHud() {
    uint32_t t = millis();
    char b[20];
    bool warn = timeLeft < 10 && !gameIsOver();
    u8g2.setDrawColor(0);
    fillRectS(0, 0, 128, 9);
    u8g2.setDrawColor(1);
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(1, 7, "ČAS");
    if (!warn || (t / 250) % 2) {
      u8g2.setFont(FONT_BOLD);
      snprintf(b, sizeof(b), "%d", (int)ceilf(timeLeft));
      u8g2.drawUTF8(15, 8, b);
    }
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%d km/h", (int)lroundf(speed / MAXSPD * KMH_MAX));
    textC(66, 7, b);
    snprintf(b, sizeof(b), "%lu m", (unsigned long)dist);
    textR(127, 7, b);
    // malý ukazatel rychlosti pod textem
    int sw = lroundf(speed / MAXSPD * 30);
    hl(51, 51 + sw, 9);
  }

  void draw() override {
    if (!seg) return;
    int ox, oy;
    gShakeOff(ox, oy);
    int base = ((int)(position / SEGL)) % SEGN;
    drawSky(ox, oy);
    drawRoad(base, ox, oy);
    drawObjects(base);
    drawPlayer(ox, oy);
    drawHud();
    if (countdown > 0) {
      int sec = (int)ceilf(countdown - 0.4f);
      gPanel(44, 13, 40, 24);
      u8g2.setFont(FONT_BIG);
      char b[4] = {(char)('0' + max(0, sec)), 0};
      if (sec > 0) textC(64, 32, b); else { u8g2.setFont(FONT_BOLD); textC(64, 29, "START!"); }
      // semafor
      for (int k = 0; k < 3; k++) {
        bool on = sec > 0 && k < 4 - sec;
        if (on) discS(53 + k * 11, 41, 3, 1); else circleS(53 + k * 11, 41, 3);
      }
    } else if (goBanner > 0) {
      gPanel(40, 14, 48, 16);
      u8g2.setFont(FONT_BOLD);
      textC(64, 26, "JEĎ!");
    } else if (cpBanner > 0 && ((millis() / 150) % 2 || cpBanner < 1.3f)) {
      char b[20];
      snprintf(b, sizeof(b), "ČAS +%d s", cpBonus);
      gPanel(30, 13, 68, 16);
      u8g2.setFont(FONT_BOLD);
      textC(64, 25, b);
    }
    if (!gameIsOver() && offroad && speed > MAXSPD * 0.1f && (millis() / 300) % 2) {
      u8g2.setFont(FONT_TINY);
      u8g2.setDrawColor(0);
      fillRectS(44, 11, 40, 8);
      u8g2.setDrawColor(1);
      textC(64, 17, "MIMO SILNICI");
    }
  }
};

GRallye inst;

}  // namespace

Game &G_RALLYE = inst;
