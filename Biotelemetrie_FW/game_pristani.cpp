// =====================================================================
//  game_pristani.cpp – Přistání: dosedni s raketou na přistávací plošinu.
//
//  Boční pohled na zubatou krajinu (svět je dokola, 3 obrazovky široký).
//  Náklon desky doleva/doprava natáčí raketu (cílový úhel až ±70°, plynulé
//  otáčení), držený dotyk zapaluje hlavní motor ve směru osy rakety.
//  Palivo dochází. Bezpečné přistání = malá svislá i vodorovná rychlost,
//  raketa skoro svisle a obě nohy na plošině. Menší plošina = vyšší násobek
//  (×2 / ×3 / ×5). Každá další úroveň má drsnější terén, méně paliva a od
//  3. úrovně poryvy větru (šipka v horní liště). Kamera jede za raketou
//  a u země se plynule přiblíží 2×.
// =====================================================================
#include "games.h"

namespace {

const int   WORLD_W = 384;            // šířka světa [px], svět je dokola
const int   MAX_VERT = 96;            // vrcholy terénu
const int   MAX_PADS = 3;
const int   NSTARS = 30, NPARTS = 32, NSTREAKS = 6;
const float GRAVITY = 7.0f;           // [px/s²]
const float THRUST = 17.5f;           // zrychlení motoru [px/s²]
const float BURN = 9.0f;              // spotřeba paliva [jednotek/s]
const float ROT_MAX = 70.0f;          // největší natočení podle náklonu [°]
const float ROT_TILT_DEG = 45.0f;     // náklon desky pro plné natočení [°]
const float ROT_BTN_SPEED = 130.0f;   // otáčení tlačítky [°/s]
const float SAFE_VY = 10.0f;          // bezpečná svislá rychlost [px/s]
const float SAFE_VX = 6.0f;           // bezpečná vodorovná rychlost
const float SAFE_ANG = 20.0f;         // bezpečný náklon rakety [°]
const float SOFT_VY = 4.0f;           // "měkké" přistání = bonus
const float CEIL_Y = 11.0f;           // strop (pod horní lištou)
const float TERR_TOP = 25.0f, TERR_BOT = 61.0f;
const int   WIND_LEVEL = 3;           // od této úrovně fouká vítr
const float SHIP_MIN_SCALE = 1.3f;    // raketa se kreslí aspoň 1,3× (při 1× by byla jen šmouha)

const int   SHIP_NL_MAX = 11;          // počet čar rakety = počet trosek
struct Pad { int16_t x0, x1; float y; uint8_t mult; };
// statická RAM je na ESP32 vzácná: rychlosti částic v 1/16 px/s, život v 1/100 s
struct Part { float x, y; int16_t vx, vy; uint8_t life; };
struct Debris { float x, y, vx, vy, a, va, len, life; };
struct Streak { float x, y, life; };

int16_t tvx[MAX_VERT];
uint8_t tvy[MAX_VERT];                 // výška vrcholu v 1/4 px
int nvert = 0;
Pad pads[MAX_PADS];
int npads = 0;
Part parts[NPARTS];
Debris debris[SHIP_NL_MAX];
Streak streaks[NSTREAKS];
uint32_t starSeed = 1;                 // hvězdy se počítají z hashe (bez paměti)

inline float terrY(int i) { return tvy[i] * 0.25f; }

// tvar rakety (lokální souřadnice, y dolů, 1 = 1 px při zvětšení 1×): špička, trup, nohy, tryska
const float SHIP_TRI[][6] = {
  {0, -4.5f, -2.5f, -1, 2.5f, -1},
  {-2.5f, -1, 2.5f, -1, 2.5f, 1.5f}, {-2.5f, -1, 2.5f, 1.5f, -2.5f, 1.5f},
};
const float SHIP_LINES[][4] = {
  {0, -4.5f, -2.5f, -1}, {0, -4.5f, 2.5f, -1}, {-2.5f, -1, -2.5f, 1.5f}, {2.5f, -1, 2.5f, 1.5f}, {-2.5f, 1.5f, 2.5f, 1.5f},
  {-1.8f, 1.5f, -4, 4}, {1.8f, 1.5f, 4, 4},                           // nohy
  {-5, 4, -3, 4}, {3, 4, 5, 4},                                       // patky
  {-1, 1.5f, -1.6f, 2.8f}, {1, 1.5f, 1.6f, 2.8f},                     // tryska
};
const int SHIP_NL = sizeof(SHIP_LINES) / sizeof(SHIP_LINES[0]);
static_assert(SHIP_NL == SHIP_NL_MAX, "trosky = čáry rakety");
const float FOOT_X = 4.5f, FOOT_Y = 4.0f;       // patky (dotyk se zemí)

float follow(float cur, float tgt, float tau, float dt) { return cur + (tgt - cur) * (1.0f - expf(-dt / tau)); }
float wrapX(float x) { float m = fmodf(x, (float)WORLD_W); return m < 0 ? m + WORLD_W : m; }
// nejbližší kopie bodu světa x k místu ref (svět je dokola)
float nearCopy(float x, float ref) { return x + WORLD_W * roundf((ref - x) / WORLD_W); }

float groundY(float x) {
  x = wrapX(x);
  int lo = 0, hi = nvert - 1;
  while (hi - lo > 1) {
    int mid = (lo + hi) / 2;
    if (tvx[mid] <= x) lo = mid; else hi = mid;
  }
  float t = (x - tvx[lo]) / (float)max(1, tvx[hi] - tvx[lo]);
  return terrY(lo) + (terrY(hi) - terrY(lo)) * t;
}
int padAt(float x) {
  x = wrapX(x);
  for (int i = 0; i < npads; i++) if (x >= pads[i].x0 && x <= pads[i].x1) return i;
  return -1;
}

// ------------------------------------------------------------ kreslení s ořezem
inline void px(int x, int y) { if ((unsigned)x < 128 && (unsigned)y < 64) u8g2.drawPixel(x, y); }
void hl(int x0, int x1, int y) {
  if (y < 0 || y > 63) return;
  if (x0 < 0) x0 = 0;
  if (x1 > 127) x1 = 127;
  if (x1 >= x0) u8g2.drawHLine(x0, y, x1 - x0 + 1);
}
void vl(int x, int y0, int y1) {
  if (x < 0 || x > 127) return;
  if (y0 < 0) y0 = 0;
  if (y1 > 63) y1 = 63;
  if (y1 >= y0) u8g2.drawVLine(x, y0, y1 - y0 + 1);
}
void lineS(int x0, int y0, int x1, int y1) {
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
int iclamp(float v) { return (int)lroundf(clampf(v, -3000, 3000)); }

// raketa: střed (cx, cy) na displeji, úhel a [rad], měřítko s, plamen délky flame (0 = bez)
void drawShipAt(float cx, float cy, float a, float s, float flame, bool solid) {
  float ca = cosf(a) * s, sa = sinf(a) * s;
  auto tx = [&](float lx, float ly) { return iclamp(cx + lx * ca - ly * sa); };
  auto ty = [&](float lx, float ly) { return iclamp(cy + lx * sa + ly * ca); };
  if (solid)
    for (auto &t : SHIP_TRI) u8g2.drawTriangle(tx(t[0], t[1]), ty(t[0], t[1]), tx(t[2], t[3]), ty(t[2], t[3]), tx(t[4], t[5]), ty(t[4], t[5]));
  for (int i = 0; i < SHIP_NL; i++) {
    const float *l = SHIP_LINES[i];
    lineS(tx(l[0], l[1]), ty(l[0], l[1]), tx(l[2], l[3]), ty(l[2], l[3]));
  }
  if (solid && s >= 1.5f) {                  // okénko
    u8g2.setDrawColor(0);
    px(tx(0, -0.6f), ty(0, -0.6f));
    if (s >= 1.9f) px(tx(0.5f, -0.6f), ty(0.5f, -0.6f));
    u8g2.setDrawColor(1);
  }
  if (flame > 0.2f) {
    float fl = 2.8f + flame;
    lineS(tx(-1.3f, 2.8f), ty(-1.3f, 2.8f), tx(0, fl), ty(0, fl));
    lineS(tx(1.3f, 2.8f), ty(1.3f, 2.8f), tx(0, fl), ty(0, fl));
    if (flame > 1.5f) lineS(tx(0, 2.8f), ty(0, 2.8f), tx(0, 2.8f + flame * 0.6f), ty(0, 2.8f + flame * 0.6f));
  }
}

// malé ikonky do lišty
void glyphFuel(int x, int y) {      // kanystr 4x5
  u8g2.drawFrame(x, y + 1, 4, 5);
  u8g2.drawHLine(x + 1, y, 2);
  u8g2.drawPixel(x + 1, y + 3);
}
void glyphAlt(int x, int y) {       // výška: šipka nahoru nad zemí
  u8g2.drawVLine(x + 1, y, 5);
  u8g2.drawPixel(x, y + 1); u8g2.drawPixel(x + 2, y + 1);
  u8g2.drawHLine(x, y + 5, 3);
}
void glyphArrowH(int x, int y, int dir) {   // 5x3, dir = ±1
  u8g2.drawHLine(x, y + 2, 5);
  int tip = dir > 0 ? x + 4 : x;
  u8g2.drawPixel(tip - dir, y + 1); u8g2.drawPixel(tip - dir, y + 3);
}
void glyphArrowV(int x, int y, int dir) {   // 3x5, dir = +1 dolů
  u8g2.drawVLine(x + 1, y + 1, 5);
  int tip = dir > 0 ? y + 5 : y + 1;
  u8g2.drawPixel(x, tip - dir); u8g2.drawPixel(x + 2, tip - dir);
}

class GPristani : public Game {
  enum : uint8_t { ST_READY = 0, ST_FLY, ST_LANDED, ST_CRASH };
  uint8_t opt = 0;                      // 0 náklon, 1 tlačítka
  uint8_t st = ST_READY;
  float stT = 0;
  int level = 1, lives = 3, attempt = 1;
  uint32_t score = 0, lastGain = 0;
  int lastMult = 0, lastBase = 0, lastFuelB = 0, lastSoft = 0;
  // raketa
  float sx = 0, sy = 0, vx = 0, vy = 0, ang = 0;   // ang [°], + = nos doprava
  float fuel = 100, fuelMax = 100;
  bool thrusting = false;
  float flame = 0, puffT = 0, warnT = 0, noFuelT = 0;
  float startX = 0, startVx = 0, touchVy = 0;
  // vítr
  float wind = 0, windTgt = 0, windT = 0, windMax = 0;
  // kamera
  float camX = 0, camT = 0, zoom = 1;
  float zoomTgt = 1;

  bool buttons() const { return opt == 1 || !gHasImu(); }

  // ------------------------------------------------------------ terén
  static void addVert(int x, float y) {
    if (nvert >= MAX_VERT - 1) return;           // poslední místo patří koncovému bodu
    if (nvert > 0 && x <= tvx[nvert - 1]) return;
    tvx[nvert] = (int16_t)x; tvy[nvert] = (uint8_t)lroundf(clampf(y, 0, 63.75f) * 4); nvert++;
  }
  void gapFill(int xa, float ya, int xb, float yb, float rough) {
    int x = xa;
    float y = ya;
    while (true) {
      int step = 5 + (int)gRand(7);
      if (x + step > xb - 5) break;
      x += step;
      float f = (x - xa) / (float)(xb - xa);
      float walk = y + gRandf(-rough, rough);
      if ((int)gRand(100) < 10 + level * 2) walk -= gRandf(4, rough + 5);   // ostrá špička
      walk += (47 - walk) * 0.08f;                                         // drží se kolem středu
      y = clampf(lerpf(walk, yb + gRandf(-2, 2), f * f * 0.85f), TERR_TOP, TERR_BOT);
      addVert(x, y);
    }
  }
  void genTerrain() {
    npads = level <= 2 ? 3 : (level <= 5 ? 2 : 1 + (int)gRand(2));
    uint8_t mults[MAX_PADS] = {2, 3, 5};
    if (npads == 2) { mults[0] = gRand(2) ? 2 : 3; mults[1] = 5; }
    if (npads == 1) mults[0] = gRand(2) ? 3 : 5;
    for (int i = npads - 1; i > 0; i--) { int j = gRand(i + 1); uint8_t t = mults[i]; mults[i] = mults[j]; mults[j] = t; }
    float sec = WORLD_W / (float)npads;
    for (int i = 0; i < npads; i++) {
      int w = mults[i] == 2 ? 22 : (mults[i] == 3 ? 16 : 12);
      if (level >= 6 && w > 12) w -= 2;
      int x0 = (int)(i * sec + gRandf(18, sec - w - 18));
      pads[i] = {(int16_t)x0, (int16_t)(x0 + w), roundf(gRandf(36, 54) * 4) * 0.25f, mults[i]};   // výška v 1/4 px jako terén
    }
    float rough = min(17.0f, 4.5f + 2.2f * level);
    float y0 = gRandf(44, 56);
    nvert = 0;
    addVert(0, y0);
    int cx = 0;
    float cy = y0;
    for (int i = 0; i < npads; i++) {
      gapFill(cx, cy, pads[i].x0, pads[i].y, rough);
      addVert(pads[i].x0, pads[i].y);
      addVert(pads[i].x1, pads[i].y);
      cx = pads[i].x1; cy = pads[i].y;
    }
    gapFill(cx, cy, WORLD_W, y0, rough);
    tvx[nvert] = WORLD_W; tvy[nvert] = tvy[0]; nvert++;
    starSeed = 1 + gRand(100000);
  }

  // ------------------------------------------------------------ průběh hry
  void newLevel() {
    genTerrain();
    fuelMax = max(45.0f, 100.0f - 8.0f * (level - 1));
    windMax = level >= WIND_LEVEL ? min(3.2f, 0.9f + 0.35f * (level - WIND_LEVEL)) : 0;
    // start daleko od plošiny
    int k = gRand(npads);
    float c = (pads[k].x0 + pads[k].x1) * 0.5f, dir = gRand(2) ? 1.0f : -1.0f;
    if (level == 1) {                     // nejširší plošina, start přímo nad ní
      for (int i = 0; i < npads; i++) if (pads[i].x1 - pads[i].x0 > pads[k].x1 - pads[k].x0) k = i;
      c = (pads[k].x0 + pads[k].x1) * 0.5f;
    }
    float d = level == 1 ? 0 : level == 2 ? gRandf(25, 40) : gRandf(60, 100);
    startX = c + dir * d;
    if (level > 1) for (int i = 0; i < 12 && (groundY(startX) < 34 || padAt(startX) >= 0); i++) startX += dir * 9;
    startVx = level >= 2 ? -dir * gRandf(1.5f, 2.0f + level * 0.6f) : 0;
    attempt = 1;
    respawn();
  }
  void respawn() {
    sx = startX; sy = CEIL_Y + 4; vx = startVx; vy = 0; ang = 0;
    fuel = fuelMax;
    thrusting = false; flame = 0; noFuelT = 0;
    wind = windTgt = 0; windT = 1.5f;
    for (auto &k : streaks) k.life = 0;
    camX = sx; camT = 0; zoom = zoomTgt = 1;
    st = ST_READY; stT = 0;
  }

  void emit(float x, float y, float vx0, float vy0, float spread, float life) {
    for (auto &p : parts) if (p.life == 0) {
      p.x = x; p.y = y;
      p.vx = (int16_t)(clampf(vx0 + gRandf(-spread, spread), -2000, 2000) * 16);
      p.vy = (int16_t)(clampf(vy0 + gRandf(-spread, spread), -2000, 2000) * 16);
      p.life = (uint8_t)clampf(life * gRandf(0.6f, 1.0f) * 100, 1, 255);
      return;
    }
  }

  void land(int pi) {
    st = ST_LANDED; stT = 0;
    touchVy = vy;
    sy = pads[pi].y - FOOT_Y;
    vx = vy = 0;
    thrusting = false;
    lastMult = pads[pi].mult;
    lastBase = 40 + 10 * level;
    lastFuelB = (int)fuel;
    lastSoft = touchVy < SOFT_VY ? 25 : 0;
    lastGain = lastBase * lastMult + lastFuelB + lastSoft;
    score += lastGain;
    gSfxLevel();
    gVibe(70);
    ledsFlash(0x40FF40, 300);
    for (int i = 0; i < 10; i++) emit(sx + gRandf(-6, 6), sy + FOOT_Y, gRandf(-14, 14), gRandf(-8, -2), 3, 0.6f);
  }

  void crash() {
    st = ST_CRASH; stT = 0;
    lives--;
    thrusting = false;
    float a = ang * DEG_TO_RAD, ca = cosf(a), sa = sinf(a);
    for (int i = 0; i < SHIP_NL; i++) {
      Debris &d = debris[i];
      const float *l = SHIP_LINES[i];
      float mx = (l[0] + l[2]) * 0.5f, my = (l[1] + l[3]) * 0.5f;
      d.x = sx + mx * ca - my * sa;
      d.y = sy + mx * sa + my * ca;
      d.len = 0.5f * sqrtf((l[2] - l[0]) * (l[2] - l[0]) + (l[3] - l[1]) * (l[3] - l[1]));
      d.a = a + atan2f(l[3] - l[1], l[2] - l[0]);
      d.vx = vx * 0.3f + mx * gRandf(3, 7) + gRandf(-6, 6);
      d.vy = min(vy, 0.0f) * 0.3f - gRandf(10, 26);
      d.va = gRandf(-9, 9);
      d.life = gRandf(2.5f, 4.0f);
    }
    for (int i = 0; i < 24; i++) {
      float aa = gRandf(0, 2 * PI), sp = gRandf(8, 34);
      emit(sx, sy, cosf(aa) * sp, sinf(aa) * sp - 8, 0, gRandf(0.5f, 1.2f));
    }
    gSfxBoom();
    gVibe(350);
    gShake(450, 3);
    ledsFlash(0xFF2000, 500);
  }

  void fly(float dt) {
    // natočení rakety
    if (buttons()) {
      float r = (gHeld(K_DOWN) ? 1.0f : 0.0f) - (gHeld(K_UP) ? 1.0f : 0.0f);
      ang = clampf(ang + r * ROT_BTN_SPEED * dt, -90, 90);
    } else {
      float tgt = gTiltX(ROT_TILT_DEG) * ROT_MAX;
      float d = tgt - ang;
      ang += clampf(d * 9.0f * dt, -220 * dt, 220 * dt);
    }
    // motor
    bool want = gHeld(K_OK);
    thrusting = want && fuel > 0;
    if (want && fuel <= 0 && noFuelT <= 0) { noFuelT = 0.6f; gTone(180, 60, 30); }
    noFuelT = max(0.0f, noFuelT - dt);
    float a = ang * DEG_TO_RAD, ca = cosf(a), sa = sinf(a);
    float ax = wind, ay = GRAVITY;
    if (thrusting) {
      ax += sa * THRUST;
      ay -= ca * THRUST;
      fuel = max(0.0f, fuel - BURN * dt);
      if (fuel <= 0) { gTone(300, 90, 45); gVibe(60); }
      puffT -= dt;
      if (puffT <= 0) { puffT = gRandf(0.05f, 0.09f); gTone(110 + gRand(110), 45, 30); }
      flame = gRandf(1.5f, 4.5f);
      for (int k = 0; k < 2; k++) {
        float ex = sx - sa * 3.0f, ey = sy + ca * 3.0f;
        float sp = gRandf(22, 40);
        emit(ex, ey, vx - sa * sp, vy + ca * sp, 4, 0.45f);
      }
    } else flame = 0;
    // vítr
    if (windMax > 0) {
      windT -= dt;
      if (windT <= 0) {
        windT = gRandf(1.5f, 4.0f);
        windTgt = gRand(3) == 0 ? 0 : gRandf(-windMax, windMax);
      }
      wind = follow(wind, windTgt, 0.7f, dt);
      // proužky větru na obloze
      if (fabsf(wind) > 0.6f && gRandf() < fabsf(wind) * 1.6f * dt)
        for (auto &k : streaks) if (k.life <= 0) {
          k.x = camX - copysignf(70.0f / zoom, wind) + gRandf(-20, 20);
          k.y = gRandf(CEIL_Y, 40); k.life = gRandf(1.5f, 3.0f);
          break;
        }
    }
    vx += ax * dt;
    vy += ay * dt;
    sx += vx * dt;
    sy += vy * dt;
    if (sy < CEIL_Y) { sy = CEIL_Y; if (vy < 0) vy = 0; }

    // varování: rychle u země
    float h = groundY(sx) - (sy + FOOT_Y);
    bool fast = vy > SAFE_VY || fabsf(vx) > SAFE_VX;
    warnT -= dt;
    if (fast && h < 14 && warnT <= 0) { warnT = 0.35f; gTone(2200, 25, 25); }

    // kolize: patky, trup, hroty terénu uvnitř rakety
    auto wpx = [&](float lx, float ly) { return sx + lx * ca - ly * sa; };
    auto wpy = [&](float lx, float ly) { return sy + lx * sa + ly * ca; };
    float lfx = wpx(-FOOT_X, FOOT_Y), lfy = wpy(-FOOT_X, FOOT_Y), rfx = wpx(FOOT_X, FOOT_Y), rfy = wpy(FOOT_X, FOOT_Y);
    bool lc = lfy >= groundY(lfx), rc = rfy >= groundY(rfx);
    bool body = false;
    static const float BODY_PTS[][2] = {{-2.5f, 1.5f}, {2.5f, 1.5f}, {-2.5f, -1}, {2.5f, -1}, {0, -4.5f}, {0, 2.8f}};
    for (auto &p : BODY_PTS) if (wpy(p[0], p[1]) >= groundY(wpx(p[0], p[1]))) body = true;
    for (int i = 0; i < nvert; i++) {
      float vxw = nearCopy(tvx[i], sx), dx = vxw - sx, dy = terrY(i) - sy;
      if (fabsf(dx) > 6) continue;
      float lx = dx * ca + dy * sa, ly = -dx * sa + dy * ca;
      if (fabsf(lx) < 2.5f + 0.5f * clampf(ly + 4.5f, 0, 1) && ly > -4.5f && ly < 1.5f) body = true;
      else if (fabsf(lx) < 5 && ly >= 1.5f && ly < FOOT_Y) lc = true;
    }
    if (lc || rc || body) {
      int pl = padAt(lfx), pr = padAt(rfx);
      bool onPad = !body && pl >= 0 && pl == pr;
      bool soft = vy < SAFE_VY && fabsf(vx) < SAFE_VX && fabsf(ang) < SAFE_ANG;
      if (onPad && soft) land(pl); else crash();
    }
  }

  void updateFx(float dt) {
    for (auto &k : streaks) if (k.life > 0) {
      k.life -= dt;
      k.x += wind * 16 * dt;
      if (k.y > groundY(k.x) - 2) k.life = 0;
    }
    uint8_t dl = (uint8_t)clampf(dt * 100 + 0.5f, 1, 10);
    for (auto &p : parts) if (p.life) {
      p.life = p.life > dl ? p.life - dl : 0;
      float pvx = p.vx / 16.0f, pvy = p.vy / 16.0f + GRAVITY * 0.5f * dt;
      p.x += pvx * dt; p.y += pvy * dt;
      float g = groundY(p.x);
      if (p.y > g) { p.y = g - 0.5f; pvy = -fabsf(pvy) * 0.25f; pvx *= 0.6f; }
      p.vx = (int16_t)(pvx * 16); p.vy = (int16_t)(pvy * 16);
    }
    for (auto &d : debris) if (d.life > 0) {
      d.life -= dt;
      d.vy += GRAVITY * 1.4f * dt;
      d.x += d.vx * dt; d.y += d.vy * dt; d.a += d.va * dt;
      float g = groundY(d.x);
      if (d.y > g - 0.5f) { d.y = g - 0.5f; d.vy = -fabsf(d.vy) * 0.35f; d.vx *= 0.7f; d.va *= 0.6f; }
    }
  }

  void camera(float dt) {
    float lead = clampf(vx * 0.6f, -24, 24);
    camX = follow(camX, sx + lead, 0.3f, dt);
    float gb = groundY(sx);
    float h = gb - (sy + FOOT_Y);
    if (st == ST_FLY || st == ST_LANDED) {
      if (h < 14) zoomTgt = 2;
      else if (h > 22) zoomTgt = 1;
    } else if (st == ST_READY) zoomTgt = 1;
    zoom = follow(zoom, zoomTgt, 0.35f, dt);
    float viewH = 64.0f / zoom;
    float bottom = min(64.0f, max(gb + 8, sy + 12));
    float tt = clampf(bottom - viewH, 0, 64 - viewH);
    if (sy - 8 < tt) tt = max(0.0f, sy - 8);
    camT = follow(camT, tt, 0.15f, dt);
    camT = clampf(camT, 0, 64 - viewH);
  }

  void leds() {
    float f = fuelMax > 0 ? fuel / fuelMax : 0;
    if (st == ST_LANDED) { for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(0.33f + 0.05f * sinf(stT * 6 + i), 1, 0.25f + 0.25f * wave01(0.5f, i * 0.2f)); return; }
    uint32_t c = f > 0.5f ? 0x30FF20 : (f > 0.2f ? 0xFFA000 : 0xFF1000);
    if (f <= 0.2f && st == ST_FLY && fmodf(gameTime(), 0.5f) < 0.25f) c = rgbScale(c, 0.3f);
    gLedsBar(f, c, 0.03f);
  }

  // ------------------------------------------------------------ kreslení
  float camL() const { return camX - 64.0f / zoom; }
  float scrX(float wx, float cl) const { return (wx - cl) * zoom; }
  float scrY(float wy) const { return (wy - camT) * zoom; }

  void drawStars(float cl, int ox, int oy) {
    float sc = cl * 0.4f;
    for (int i = 0; i < NSTARS; i++) {
      uint32_t h = (starSeed + i) * 2654435761u;
      h ^= h >> 13;
      int sxw = h & 255, ys = 9 + (h >> 8) % 30, tw = ((h >> 16) & 7) == 0 ? 1 + ((h >> 19) & 255) : 0;
      int x = (int)lroundf(fmodf(sxw - sc, 256.0f));
      if (x < 0) x += 256;
      if (x > 127) continue;
      float wx = cl + (x + 0.5f) / zoom;
      if (ys >= scrY(groundY(wx)) - 2) continue;
      if (tw && ((millis() / 90 + tw) % 40) < 3) {
        px(x + ox - 1, ys + oy); px(x + ox + 1, ys + oy); px(x + ox, ys + oy - 1); px(x + ox, ys + oy + 1);
      }
      px(x + ox, ys + oy);
    }
  }

  void drawTerrain(float cl, int ox, int oy) {
    float viewW = 128.0f / zoom;
    int k0 = (int)floorf(cl / WORLD_W);
    for (int k = k0; k <= k0 + 1; k++)
      for (int i = 0; i + 1 < nvert; i++) {
        float a = tvx[i] + (float)k * WORLD_W, b = tvx[i + 1] + (float)k * WORLD_W;
        if (b < cl - 1 || a > cl + viewW + 1) continue;
        int x0 = iclamp(scrX(a, cl)) + ox, y0 = iclamp(scrY(terrY(i))) + oy;
        int x1 = iclamp(scrX(b, cl)) + ox, y1 = iclamp(scrY(terrY(i + 1))) + oy;
        lineS(x0, y0, x1, y1);
        lineS(x0, y0 + 1, x1, y1 + 1);
      }
    // výplň horniny: řídké tečky ukotvené ve světě
    int bx = (int)lroundf(wrapX(cl) * zoom) - ox, by = (int)lroundf(camT * zoom) - oy;
    for (int x = 0; x < 128; x++) {
      float wx = cl + (x - ox + 0.5f) / zoom;
      int gy = iclamp(scrY(groundY(wx))) + oy + 3;
      uint32_t hx = (uint32_t)(x + bx) * 73856093u;
      for (int y = max(gy, 0); y < 64; y++) {
        uint32_t hsh = hx ^ ((uint32_t)(y + by) * 19349663u);
        hsh ^= hsh >> 13;
        if ((hsh & 7) == 0) u8g2.drawPixel(x, y);
      }
    }
  }

  void drawPads(float cl, int ox, int oy, uint32_t t) {
    for (int i = 0; i < npads; i++) {
      const Pad &p = pads[i];
      float c = nearCopy((p.x0 + p.x1) * 0.5f, camX);
      float a = c - (p.x1 - p.x0) * 0.5f, b = c + (p.x1 - p.x0) * 0.5f;
      int x0 = iclamp(scrX(a, cl)) + ox, x1 = iclamp(scrX(b, cl)) + ox, y = iclamp(scrY(p.y)) + oy;
      if (x1 < -20 || x0 > 147) continue;
      int th = zoom > 1.5f ? 3 : 2;
      fillRectS(x0, y, x1 - x0 + 1, th);
      int ph = zoom > 1.5f ? 7 : 4;
      vl(x0, y - ph, y);
      vl(x1, y - ph, y);
      bool on = ((t / 250) + i) % 2;
      if (on) { px(x0, y - ph - 1); px(x1, y - ph - 1); if (zoom > 1.5f) { px(x0 - 1, y - ph); px(x1 + 1, y - ph); } }
      char b2[8];
      snprintf(b2, sizeof(b2), "×%d", p.mult);
      u8g2.setFont(FONT_TINY);
      int w = textW(b2), tx = (x0 + x1) / 2 - w / 2, ty = y + th + 7;
      if (ty > 63) ty = 63;
      if (tx > -w && tx < 128) {
        u8g2.setDrawColor(0);
        fillRectS(tx - 1, ty - 6, w + 2, 7);
        u8g2.setDrawColor(1);
        if (tx >= 0 && tx + w <= 128) u8g2.drawUTF8(tx, ty, b2);
      }
    }
  }

  // šipka k nejbližší plošině, když žádná není vidět
  void drawPadArrow(float cl) {
    float best = 1e9f, bdx = 0;
    int bi = -1;
    for (int i = 0; i < npads; i++) {
      float c = nearCopy((pads[i].x0 + pads[i].x1) * 0.5f, sx);
      float s = scrX(c, cl);
      if (s > -4 && s < 132) return;               // nějaká je vidět
      float d = fabsf(c - sx);
      if (d < best) { best = d; bi = i; bdx = c - sx; }
    }
    if (bi < 0 || (millis() / 400) % 3 == 0) return;
    char b[8];
    snprintf(b, sizeof(b), "×%d", pads[bi].mult);
    u8g2.setFont(FONT_TINY);
    int y = 34;
    if (bdx > 0) {
      u8g2.drawTriangle(127, y, 123, y - 4, 123, y + 4);
      textR(121, y + 3, b);
    } else {
      u8g2.drawTriangle(0, y, 4, y - 4, 4, y + 4);
      u8g2.drawUTF8(6, y + 3, b);
    }
  }

  void drawFx(float cl, int ox, int oy) {
    for (auto &k : streaks) if (k.life > 0) {
      int x = iclamp(scrX(nearCopy(k.x, camX), cl)) + ox, y = iclamp(scrY(k.y)) + oy;
      int len = 2 + (int)fabsf(wind * 1.5f), dir = wind >= 0 ? -1 : 1;
      for (int i = 0; i < len; i += (i < 2 ? 1 : 2)) px(x + dir * i, y);
    }
    for (auto &p : parts) if (p.life) {
      int x = iclamp(scrX(p.x, cl)) + ox, y = iclamp(scrY(p.y)) + oy;
      px(x, y);
      if (zoom > 1.5f && p.life > 25) px(x + 1, y);
    }
    for (auto &d : debris) if (d.life > 0) {
      if (d.life < 0.6f && fmodf(d.life, 0.16f) < 0.08f) continue;
      float cx = scrX(d.x, cl) + ox, cy = scrY(d.y) + oy, l = d.len * zoom;
      float ca = cosf(d.a) * l, sa = sinf(d.a) * l;
      lineS(iclamp(cx - ca), iclamp(cy - sa), iclamp(cx + ca), iclamp(cy + sa));
    }
  }

  void drawHud() {
    // černý podklad lišty
    u8g2.setDrawColor(0);
    u8g2.drawBox(0, 0, 128, 8);
    u8g2.setDrawColor(1);
    u8g2.setFont(FONT_TINY);
    char b[12];
    // palivo
    float f = fuelMax > 0 ? fuel / fuelMax : 0;
    bool lowBlink = f < 0.2f && (millis() / 200) % 2;
    glyphFuel(0, 0);
    u8g2.drawFrame(6, 1, 24, 5);
    int fw = (int)lroundf(20 * clampf(fuel / 100.0f, 0, 1));
    if (fw > 0 && !lowBlink) u8g2.drawBox(8, 3, fw, 1);
    if (fw > 0 && !lowBlink) u8g2.drawBox(8, 2, fw, 1);
    int mx = 8 + (int)lroundf(20 * fuelMax / 100.0f);       // značka plné nádrže úrovně
    if (mx < 28) u8g2.drawPixel(mx, 4);
    // výška
    float h = max(0.0f, groundY(sx) - (sy + FOOT_Y));
    bool near = h < 25 && st == ST_FLY;
    glyphAlt(33, 0);
    snprintf(b, sizeof(b), "%d", (int)lroundf(h));
    u8g2.drawUTF8(37, 6, b);
    // rychlosti (blikají, když jsou na přistání moc velké)
    bool blink = (millis() / 150) % 2;
    int avx = (int)lroundf(fabsf(vx)), avy = (int)lroundf(fabsf(vy));
    bool badX = fabsf(vx) >= SAFE_VX && near, badY = vy >= SAFE_VY && near;
    snprintf(b, sizeof(b), "%d", avx);
    if (badX && blink) { u8g2.drawBox(50, 0, 16, 7); u8g2.setDrawColor(0); }
    glyphArrowH(51, 1, vx >= 0 ? 1 : -1);
    u8g2.drawUTF8(57, 6, b);
    u8g2.setDrawColor(1);
    snprintf(b, sizeof(b), "%d", avy);
    if (badY && blink) { u8g2.drawBox(67, 0, 14, 7); u8g2.setDrawColor(0); }
    glyphArrowV(68, 0, vy >= 0 ? 1 : -1);
    u8g2.drawUTF8(72, 6, b);
    u8g2.setDrawColor(1);
    // vítr: šipka (délka = síla), u silného větru dvojitá
    if (windMax > 0) {
      int cx = 93;
      u8g2.drawPixel(cx, 0); u8g2.drawPixel(cx, 6);              // středová značka
      int len = (int)lroundf(fabsf(wind) / 3.2f * 10);
      if (len >= 2) {
        int dir = wind >= 0 ? 1 : -1, tip = cx + dir * len;
        hl(min(cx, tip), max(cx, tip), 3);
        u8g2.drawPixel(tip - dir, 2); u8g2.drawPixel(tip - dir, 4);
        u8g2.drawPixel(tip - 2 * dir, 1); u8g2.drawPixel(tip - 2 * dir, 5);
        if (len >= 7) hl(min(cx, tip - 3 * dir), max(cx, tip - 3 * dir), 5);
      } else { u8g2.drawPixel(cx - 1, 3); u8g2.drawPixel(cx + 1, 3); }
    }
    // životy: malé rakety
    for (int i = 0; i < 3; i++) {
      int x = 106 + i * 8;
      if (i < lives) {
        u8g2.drawBox(x + 1, 1, 3, 3);
        u8g2.drawPixel(x + 2, 0);
        u8g2.drawPixel(x, 4); u8g2.drawPixel(x + 4, 4);
        u8g2.drawPixel(x, 5); u8g2.drawPixel(x + 4, 5);
      } else {
        u8g2.drawPixel(x + 2, 3);
      }
    }
  }

  void drawBanner() {
    char b[32];
    if (st == ST_READY && !gameIsOver()) {
      float k = easeOutBack(clampf(stT / 0.4f, 0, 1));
      int py = (int)lerpf(-34, 24, k);
      if (stT > 1.2f) py = (int)lerpf(24, 70, clampf((stT - 1.2f) / 0.3f, 0, 1));
      gPanel(18, py, 92, 33);
      u8g2.setFont(FONT_BOLD);
      snprintf(b, sizeof(b), attempt > 1 ? "Pokus %d/3" : "Úroveň %d", attempt > 1 ? attempt : level);
      textC(64, py + 13, b);
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "palivo %d   skóre %lu", (int)fuelMax, (unsigned long)score);
      textC(64, py + 21, b);
      textC(64, py + 29, windMax > 0 ? "pozor, fouká vítr!" : (level == 1 ? "drž dotyk = motor" : "doleť na plošinu ×"));
    } else if (st == ST_LANDED && stT > 0.3f) {
      float k = easeOutBack(clampf((stT - 0.3f) / 0.45f, 0, 1));
      int ph = lastSoft ? 41 : 33;
      int py = (int)lerpf(-44, lastSoft ? 11 : 14, k);
      gPanel(18, py, 92, ph);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 13, "Přistání!");
      u8g2.setFont(FONT_SMALL);
      snprintf(b, sizeof(b), "+%lu b.", (unsigned long)lastGain);
      textC(64, py + 23, b);
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "%d×%d + palivo %d", lastBase, lastMult, lastFuelB);
      textC(64, py + 30, b);
      if (lastSoft) {
        snprintf(b, sizeof(b), "+%d měkké dosednutí", lastSoft);
        textC(64, py + 38, b);
      }
    } else if (st == ST_CRASH && lives > 0 && stT > 0.5f) {
      u8g2.setFont(FONT_BOLD);
      int w = textW("Havárie!");
      u8g2.setDrawColor(0);
      u8g2.drawBox(64 - w / 2 - 3, 13, w + 6, 12);
      u8g2.setDrawColor(1);
      textC(64, 23, "Havárie!");
    }
    if (st == ST_FLY && fuel > 0) {
      float h = groundY(sx) - (sy + FOOT_Y);
      if (h < 22) {
        int pl = padAt(sx);
        const char *m;
        if (pl < 0) m = "nad plošinu!";
        else if (vy >= SAFE_VY) m = "pomaleji - drž motor!";
        else if (fabsf(vx) >= SAFE_VX) m = "moc rychle do strany";
        else if (fabsf(ang) >= SAFE_ANG) m = "narovnej raketu";
        else m = "dobře, dosedni";
        u8g2.setFont(FONT_TINY);
        int w = textW(m);
        u8g2.setDrawColor(0);
        u8g2.drawBox(64 - w / 2 - 2, 56, w + 4, 8);
        u8g2.setDrawColor(1);
        textC(64, 63, m);
      }
    }
    if (st == ST_FLY && fuel <= 0 && (millis() / 300) % 2) {
      u8g2.setFont(FONT_TINY);
      int w = textW("došlo palivo!");
      u8g2.setDrawColor(0);
      u8g2.drawBox(64 - w / 2 - 2, 9, w + 4, 8);
      u8g2.setDrawColor(1);
      textC(64, 15, "došlo palivo!");
    }
  }

public:
  const char *name() const override { return "Přistání"; }
  const char *tagline() const override { return "přistaň s raketou na plošině"; }
  const char *ctl1() const override { return buttons() ? KU KD " natáčení rakety" : "náklon vlevo/vpravo = natočení"; }
  const char *ctl2() const override { return KO " držet = motor   šetři palivo"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0xFF8040; }
  const char *option() const override { return buttons() ? "řízení: tlačítka" : "řízení: náklon"; }
  void nextOption() override { if (gHasImu()) opt ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    // krajina s plošinou, raketa sestupuje s blikajícím plamenem a dosedne
    static const int8_t TER[][2] = {{0, 27}, {4, 23}, {7, 26}, {10, 24}, {11, 25}, {21, 25}, {23, 21}, {26, 26}, {29, 22}, {31, 24}};
    for (unsigned i = 0; i + 1 < sizeof(TER) / sizeof(TER[0]); i++)
      lineS(x + TER[i][0], y + TER[i][1], x + TER[i + 1][0], y + TER[i + 1][1]);
    hl(x + 11, x + 21, y + 26);
    vl(x + 11, y + 22, y + 25);
    vl(x + 21, y + 22, y + 25);
    for (int k = 0; k < 7; k++) px(x + 2 + k * 4 + (k % 2), y + 29 + (k % 3 == 0));
    px(x + 4, y + 4); px(x + 27, y + 7); px(x + 20, y + 2); px(x + 9, y + 12);
    float p = t ? fmodf(t / 3600.0f, 1.0f) : 0.35f;
    float desc = clampf(p / 0.7f, 0, 1);
    float cy = lerpf(5, 20, easeOutCubic(desc));
    float cx = 16 + 6 * (1 - desc) * cosf(desc * 4);
    float a = (1 - desc) * 0.35f * sinf(desc * 7);
    bool fire = desc < 1 && (t == 0 || (t / 60) % 3 != 0);
    drawShipAt(x + cx, y + cy, a, 1.25f, fire ? 2.0f + (t / 40 % 3) : 0, true);
    if (desc >= 1 && (t / 200) % 2) { px(x + 11, y + 21); px(x + 21, y + 21); }
  }

  void start() override {
    level = 1; lives = 3; score = 0;
    for (auto &p : parts) p.life = 0;
    for (auto &k : streaks) k.life = 0;
    for (auto &d : debris) d.life = 0;
    newLevel();
  }

  void update(float dt) override {
    updateFx(dt);
    if (gameIsOver()) { flame = 0; gLedsFill(rgbScale(0xFF2000, 0.05f)); return; }
    stT += dt;
    switch (st) {
      case ST_READY:
        if (stT > 1.5f) { st = ST_FLY; stT = 0; gTone(1568, 50, 30); }
        break;
      case ST_FLY:
        fly(dt);
        break;
      case ST_LANDED:
        ang = follow(ang, 0, 0.15f, dt);
        if (stT > 3.0f) { level++; newLevel(); }
        break;
      case ST_CRASH:
        if (stT > 1.7f) {
          if (lives <= 0) gameOver(score, "Havárie!");
          else { attempt++; respawn(); }
        }
        break;
    }
    camera(dt);
    leds();
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    float cl = camL();
    uint32_t t = millis();
    drawStars(cl, ox, oy);
    drawTerrain(cl, ox, oy);
    drawPads(cl, ox, oy, t);
    drawFx(cl, ox, oy);
    if (st != ST_CRASH) {
      float cx = scrX(nearCopy(sx, camX), cl) + ox, cy = scrY(sy) + oy;
      float bob = st == ST_READY ? sinf(stT * 6) * 0.6f : 0;
      drawShipAt(cx, cy + bob, ang * DEG_TO_RAD, max(zoom, SHIP_MIN_SCALE), thrusting ? flame * (zoom > 1.5f ? 1.3f : 1.0f) : 0, true);
    }
    drawHud();
    if (st == ST_FLY) drawPadArrow(cl);
    drawBanner();
  }
};

GPristani inst;
}  // namespace

Game &G_PRISTANI = inst;
