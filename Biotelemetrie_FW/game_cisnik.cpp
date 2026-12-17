// =====================================================================
//  game_cisnik.cpp – Číšník: neseš tác se sklenicemi a nesmíš nic shodit.
//
//  Pohled shora na tác, který číšník nese. Sklenice po tácu kloužou
//  (statické a smykové tření), pohání je náklon desky a setrvačné síly
//  z chůze: každý krok tác trochu postrčí a odlehčí (tření na okamžik
//  klesne). Náhodné události ohlásí ikona a šipka 0,6 s předem: náraz
//  hosta, prudká zatáčka, mokrý tác (kluzko), dveře (zastavení a rozjezd)
//  a práh (poskočení). Hladina v sklenici šplouchá – při prudkém trhnutí
//  se vylévá. Sklenice, jejíž střed přejede okraj tácu, spadne a rozbije
//  se (přijdeš o život, 3 životy). Asi každých 30 s dojdeš ke stolu:
//  nejstarší sklenice se doručí (bonus podle toho, kolik v ní zbylo),
//  přibude nová (až 3) a všechno se trochu ztíží.
// =====================================================================
#include "games.h"

namespace {

// ------------------------------------------------ hřiště
const int VIEW_Y = 8;
const float TCX = 64, TCY = 37;             // střed tácu [px]
const float THX = 42, THY = 23, TCR = 7;    // vnitřek tácu: poloviční rozměry, zaoblení rohů
const float TABLE_X = 121;                  // stůl vpravo u tácu

// ------------------------------------------------ fyzika (ladit na desce)
const float GLASS_R = 4;            // poloměr sklenice [px]
const float TILT_DEG = 25;          // plná výchylka náklonu (+2° mrtvá zóna)
const float TILT_ACC = 170;         // zrychlení po tácu při plné výchylce [px/s²]
const float MU_S = 36;              // statické tření: sklenice drží do tohoto zrychlení [px/s²] (~7° náklonu)
const float MU_D = 26;              // smykové tření [px/s²]
const float GLASS_E = 0.35f;        // odrazivost sklenic mezi sebou
const float WET_MUL = 0.3f;         // tření na mokrém tácu (násobek)
const float STEP_HZ = 1.8f;         // kroky za sekundu
const float STEP_LIFT = 0.35f;      // odlehčení při kroku (tření na chvíli klesne o 35 %)
const float STEP_FWD = 14;          // houpání vpřed/vzad při chůzi [px/s²]
const float STEP_SIDE = 10;         // houpání do stran (levá/pravá noha) [px/s²]
const float BUMP_A = 175;           // náraz hosta [px/s²] (roste s úrovní)
const float BUMP_T = 0.14f;         // délka nárazu [s]
const float TURN_A = 55;            // zatáčka – odstředivé zrychlení [px/s²]
const float TURN_T = 1.5f;          // délka zatáčky [s]
const float DOOR_A = 65;            // dveře – zabrzdění / rozjezd [px/s²]
const float SILL_FWD = 45;          // práh – škubnutí vpřed při poskočení [px/s²]
const float WET_T = 6.0f;           // jak dlouho je tác mokrý [s]
const float STOP_A = 34;            // brzdění / rozjezd u stolu [px/s²]
const float WARN_T = 0.6f;          // ohlášení události předem [s]
const float SLOSH_W = 15.7f;        // vlastní frekvence šplouchání hladiny (2,5 Hz) [rad/s]
const float SLOSH_Z = 0.12f;        // tlumení šplouchání
const float SLOSH_GAIN = 3.0f;      // výchylka hladiny na zrychlení
const float SPILL_S = 2.6f;         // od této výchylky hladiny se vylévá [px]
const float SPILL_RATE = 0.22f;     // ztráta obsahu za s na px překročení
const float LEG_M = 30;             // vzdálenost mezi stoly [m] (chůze 1 m/s = 30 s)
const float WALK_V = 1.0f;          // rychlost chůze [m/s]
const float FLOOR_PX = 14;          // posun podlahy na metr [px]
const uint32_t ACCENT = 0xFFE060;
const int MAXG = 3;

// druhy nádobí: násobek statického a smykového tření, náchylnost k šplouchání
struct GType { float mus, mud, slosh; const char *name; };
const GType KINDS[3] = {{1.0f, 1.0f, 1.0f, "sklenice"}, {1.25f, 1.2f, 0.75f, "hrnek"}, {0.8f, 0.85f, 1.35f, "pohár"}};

enum : uint8_t { EVT_NONE = 0, EVT_BUMP, EVT_TURN, EVT_WET, EVT_DOOR, EVT_SILL };
// ikony událostí 7x7 (bit 6 = levý sloupec)
const uint8_t EVICON[6][7] = {
  {0, 0, 0, 0, 0, 0, 0},
  {0x49, 0x2A, 0x1C, 0x7F, 0x1C, 0x2A, 0x49},   // náraz
  {0x04, 0x06, 0x7F, 0x46, 0x44, 0x40, 0x40},   // zatáčka
  {0x08, 0x1C, 0x1C, 0x3E, 0x2E, 0x3E, 0x1C},   // mokro (kapka)
  {0x7C, 0x44, 0x44, 0x4C, 0x44, 0x44, 0x7F},   // dveře
  {0x00, 0x07, 0x04, 0x1C, 0x10, 0x70, 0x00},   // práh (schod)
};
const char *const EVNAME[6] = {"", "náraz!", "zatáčka", "mokro", "dveře", "práh"};

struct Glass {
  bool on;                 // je na tácu
  uint8_t type;            // index do GT
  float x, y, vx, vy;
  bool stuck;              // drží statickým třením
  float fill;              // obsah 0..1
  float sx, sy, svx, svy;  // výchylka hladiny (šplouchání) [px]
  float spawnT;            // animace postavení 0..1
  uint32_t serial;         // pořadí postavení (doručí se nejstarší)
};
struct Faller { bool on; float x, y, vx, vy, t; uint8_t type; };
struct Part { float x, y, vx, vy, life; uint8_t kind; };   // kind 0 střep, 1 kapka

Glass glasses[MAXG];
Faller fallers[MAXG];
Part parts[36];

// vzdálenost od okraje tácu (záporná uvnitř)
float traySdf(float x, float y) {
  float qx = fabsf(x - TCX) - (THX - TCR), qy = fabsf(y - TCY) - (THY - TCR);
  if (qx > 0 && qy > 0) return sqrtf(qx * qx + qy * qy) - TCR;
  return max(qx, qy) - TCR;
}

inline void px(int x, int y) { if ((unsigned)x < 128 && (unsigned)y < 64) u8g2.drawPixel(x, y); }
void discS(int cx, int cy, int r) {
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++)
      if (x * x + y * y <= r * r + r) px(cx + x, cy + y);
}
void ringS(int cx, int cy, int r, bool dotted = false) {
  for (int y = -r - 1; y <= r + 1; y++)
    for (int x = -r - 1; x <= r + 1; x++) {
      int d = x * x + y * y;
      if (d <= r * r + r && d > r * r - r && (!dotted || ((x + y) & 1) == 0)) px(cx + x, cy + y);
    }
}
void icon7(int x, int y, const uint8_t *rows) {
  for (int j = 0; j < 7; j++)
    for (int i = 0; i < 7; i++)
      if (rows[j] & (0x40 >> i)) px(x + i, y + j);
}
// šipka se středem (cx, cy) ve směru (dx, dy)
void arrow(int cx, int cy, float dx, float dy, int len) {
  float l = sqrtf(dx * dx + dy * dy);
  if (l < 1e-3f) return;
  dx /= l; dy /= l;
  float h = len * 0.5f;
  int x0 = (int)lroundf(cx - dx * h), y0 = (int)lroundf(cy - dy * h);
  int x1 = (int)lroundf(cx + dx * (h - 2)), y1 = (int)lroundf(cy + dy * (h - 2));
  drawThickLine(x0, y0, x1, y1);
  int tx = (int)lroundf(cx + dx * (h + 1)), ty = (int)lroundf(cy + dy * (h + 1));
  int bx = (int)lroundf(cx + dx * (h - 4)), by = (int)lroundf(cy + dy * (h - 4));
  u8g2.drawTriangle(tx, ty, bx - (int)lroundf(dy * 4), by + (int)lroundf(dx * 4), bx + (int)lroundf(dy * 4), by - (int)lroundf(dx * 4));
}

class GCisnik : public Game {
  enum : uint8_t { WK_WALK = 0, WK_STOP, WK_TABLE, WK_GO };
  uint8_t wk = WK_WALK;
  float wkT = 0;
  int lives = 3, deliveries = 0;
  float scoreF = 0;
  uint32_t serialN = 0;
  float legLeft = LEG_M, walk = 1, floorOff = 0, sideOff = 0, stepPh = 0;
  float tableY = -99;
  bool tableGlass = false;          // na stole stojí doručená sklenice
  uint8_t tableGlassType = 0;
  float delivT = -1, delivX = 0, delivY = 0, delivFill = 0;   // animace doručení
  uint32_t lastBonus = 0;
  float bonusT = 0;
  float splashT = 0, splashX = 0, splashY = 0;   // louže a nápis po rozbití
  float refillT = 0;                // náhradní sklenice po rozbití všech
  float wetT = 0;                   // zbývající čas mokrého tácu
  float zeroT = 0;
  float clinkCd = 0, spillCd = 0;
  int bob = 0;
  float worst = 0;
  // události
  uint8_t evType = EVT_NONE, lastEv = EVT_NONE;
  float evT = 0, evDur = 0, evDx = 0, evDy = 0, evMag = 0, nextEv = 4;

  float diff() const { return min(2.2f, 1.0f + 0.12f * deliveries); }

  int count() const {
    int n = 0;
    for (auto &g : glasses) if (g.on) n++;
    return n;
  }

  bool spawnGlass() {
    int slot = -1;
    for (int i = 0; i < MAXG; i++) if (!glasses[i].on) { slot = i; break; }
    if (slot < 0) return false;
    // volné místo co nejblíž středu
    float bx = TCX, by = TCY;
    bool found = false;
    for (int r = 0; r < 6 && !found; r++)
      for (int k = 0; k < 8 && !found; k++) {
        float a = k * PI / 4 + r * 0.4f;
        float x = TCX + cosf(a) * r * 5, y = TCY + sinf(a) * r * 4;
        bool ok = traySdf(x, y) < -GLASS_R - 3;
        for (auto &g : glasses) if (g.on && hypotf(g.x - x, g.y - y) < 2 * GLASS_R + 3) ok = false;
        if (ok) { bx = x; by = y; found = true; }
      }
    if (!found) return false;
    uint8_t types = deliveries >= 2 ? 3 : (deliveries >= 1 ? 2 : 1);
    Glass &g = glasses[slot];
    g = Glass{true, (uint8_t)gRand(types), bx, by, 0, 0, true, 1.0f, 0, 0, 0, 0, 0, ++serialN};
    gTone(1760, 25, 25);
    return true;
  }

  // ---------------------------------------------------------- události
  void scheduleNext() {
    float gap = max(2.0f, 5.5f - 0.35f * deliveries);
    nextEv = gap + gRandf(0, 2.5f);
  }
  void startEvent() {
    uint8_t opts[8];
    int n = 0;
    opts[n++] = EVT_BUMP; opts[n++] = EVT_BUMP; opts[n++] = EVT_TURN; opts[n++] = EVT_DOOR;
    if (deliveries >= 1 && wetT <= 0) opts[n++] = EVT_WET;
    if (deliveries >= 1) opts[n++] = EVT_SILL;
    if (deliveries >= 3) opts[n++] = EVT_TURN;
    uint8_t t;
    do t = opts[gRand(n)]; while (t == lastEv && n > 2 && t != EVT_BUMP);
    evType = lastEv = t;
    evT = 0;
    float k = diff();
    switch (t) {
      case EVT_BUMP: {
        float a = gRand(8) * PI / 4;
        evDx = cosf(a); evDy = sinf(a);
        evMag = BUMP_A * k * gRandf(0.85f, 1.15f); evDur = BUMP_T;
      } break;
      case EVT_TURN:
        evDx = gRand(2) ? 1 : -1; evDy = 0;
        evMag = TURN_A * k * gRandf(0.9f, 1.2f); evDur = TURN_T;
        break;
      case EVT_WET: evDx = evDy = 0; evMag = 0; evDur = 0.3f; break;
      case EVT_DOOR: evDx = 0; evDy = -1; evMag = DOOR_A * k; evDur = 1.3f; break;
      case EVT_SILL: evDx = 0; evDy = -1; evMag = SILL_FWD * k; evDur = 0.3f; break;
      default: break;
    }
    gTone(1320, 40, 30);
  }

  // setrvačné síly události (fx, fy), násobek přítlaku a rychlosti chůze
  void eventForce(float dt, float &fx, float &fy, float &nMul, float &walkMul) {
    if (evType == EVT_NONE || evT < WARN_T) return;
    float t = evT - WARN_T;
    switch (evType) {
      case EVT_BUMP:
        if (t < evDur) { fx += evDx * evMag; fy += evDy * evMag; }
        break;
      case EVT_TURN: {
        float env = sinf(PI * clampf(t / evDur, 0, 1));
        fx += evDx * evMag * env;
        sideOff += evDx * env * 40 * dt;
      } break;
      case EVT_DOOR:
        if (t < 0.35f) { fy -= evMag; walkMul = 1 - t / 0.35f; }
        else if (t < 0.9f) walkMul = 0;
        else if (t < 1.3f) { fy += evMag * 0.7f; walkMul = (t - 0.9f) / 0.4f; }
        break;
      case EVT_SILL:
        if (t < 0.16f) { nMul *= 0.1f; fy -= evMag; }
        else if (t < 0.3f) nMul *= 1.5f;
        break;
      default: break;
    }
  }

  // ---------------------------------------------------------- fyzika sklenic
  void physics(float dt, float fx, float fy, float nMul) {
    float tx = gTiltX(TILT_DEG) * TILT_ACC, ty = gTiltY(TILT_DEG) * TILT_ACC;
    float dfx = tx + fx, dfy = ty + fy;                // hnací zrychlení po tácu
    float fric = max(0.6f, 1.0f - 0.04f * deliveries) * nMul;
    if (wetT > 0) fric *= WET_MUL + (1 - WET_MUL) * clampf(1 - wetT / 0.5f, 0, 1);   // ke konci osychá
    const int SUB = 2;
    float h = dt / SUB;
    float clink = 0;
    for (int s = 0; s < SUB; s++) {
      for (auto &g : glasses) {
        if (!g.on) continue;
        const GType &T = KINDS[g.type];
        float fs = MU_S * T.mus * fric, fd = MU_D * T.mud * fric;
        float dm = sqrtf(dfx * dfx + dfy * dfy);
        float ovx = g.vx, ovy = g.vy;
        if (g.stuck) {
          if (dm <= fs) { g.vx = g.vy = 0; continue; }
          g.stuck = false;
        }
        float sp = sqrtf(g.vx * g.vx + g.vy * g.vy), ax = dfx, ay = dfy;
        if (sp > 1e-3f) { ax -= fd * g.vx / sp; ay -= fd * g.vy / sp; }
        else if (dm > 1e-3f) { ax -= fd * dfx / dm; ay -= fd * dfy / dm; }
        g.vx += ax * h; g.vy += ay * h;
        // tření sklenici zastaví (neotočí ji) -> znovu drží staticky
        if ((g.vx * ovx + g.vy * ovy < 0 || g.vx * g.vx + g.vy * g.vy < 0.25f) && dm <= fs) {
          g.vx = g.vy = 0; g.stuck = true;
        }
        g.x += g.vx * h; g.y += g.vy * h;
      }
      // sklenice o sklenici
      for (int i = 0; i < MAXG; i++)
        for (int j = i + 1; j < MAXG; j++) {
          Glass &a = glasses[i], &b = glasses[j];
          if (!a.on || !b.on) continue;
          float dx = b.x - a.x, dy = b.y - a.y, d2 = dx * dx + dy * dy, md = 2 * GLASS_R;
          if (d2 >= md * md) continue;
          float d = sqrtf(d2), nx, ny;
          if (d < 1e-4f) { nx = 1; ny = 0; } else { nx = dx / d; ny = dy / d; }
          float push = (md - d) * 0.5f;
          a.x -= nx * push; a.y -= ny * push; b.x += nx * push; b.y += ny * push;
          float vn = (b.vx - a.vx) * nx + (b.vy - a.vy) * ny;
          if (vn < 0) {
            float jj = -(1 + GLASS_E) * vn * 0.5f;
            a.vx -= jj * nx; a.vy -= jj * ny; b.vx += jj * nx; b.vy += jj * ny;
            a.stuck = b.stuck = false;
            clink = max(clink, -vn);
            // náraz rozhoupe hladinu
            a.svx -= jj * nx * 0.6f; a.svy -= jj * ny * 0.6f;
            b.svx += jj * nx * 0.6f; b.svy += jj * ny * 0.6f;
          }
        }
    }
    clinkCd = max(0.0f, clinkCd - dt);
    if (clink > 8 && clinkCd <= 0) {
      gTone(3500 + (int)min(1500.0f, clink * 20), 10, (uint8_t)min(45.0f, 12 + clink));
      clinkCd = 0.08f;
      if (clink > 30) gVibe(15);
    }

    // hladina: tlumený oscilátor buzený zrychlením vůči sklence
    spillCd = max(0.0f, spillCd - dt);
    for (auto &g : glasses) {
      if (!g.on) continue;
      // hladinu rozhoupe náklon i trhnutí tácu (kloužou-li sklenice, nebo ne)
      float ex = dfx, ey = dfy;
      float k = SLOSH_GAIN * KINDS[g.type].slosh;
      float axs = k * ex - SLOSH_W * SLOSH_W * g.sx - 2 * SLOSH_Z * SLOSH_W * g.svx;
      float ays = k * ey - SLOSH_W * SLOSH_W * g.sy - 2 * SLOSH_Z * SLOSH_W * g.svy;
      g.svx += axs * dt; g.svy += ays * dt;
      g.sx += g.svx * dt; g.sy += g.svy * dt;
      float sm = sqrtf(g.sx * g.sx + g.sy * g.sy);
      if (sm > SPILL_S && g.fill > 0) {
        float loss = (sm - SPILL_S) * SPILL_RATE * dt * KINDS[g.type].slosh;
        g.fill = max(0.0f, g.fill - loss);
        if (gRandf() < 0.5f) spawnPart(g.x + g.sx / sm * (GLASS_R + 1), g.y + g.sy / sm * (GLASS_R + 1),
                                       g.sx / sm * 25 + gRandf(-8, 8), g.sy / sm * 25 + gRandf(-8, 8), 1, 0.35f);
        if (spillCd <= 0) { gTone(420, 25, 18); spillCd = 0.25f; }
      }
    }
  }

  void spawnPart(float x, float y, float vx, float vy, uint8_t kind, float life) {
    for (auto &p : parts)
      if (p.life <= 0) { p = Part{x, y, vx, vy, life * gRandf(0.7f, 1.2f), kind}; return; }
  }

  void checkFalls() {
    for (int i = 0; i < MAXG; i++) {
      Glass &g = glasses[i];
      if (!g.on || traySdf(g.x, g.y) <= 0) continue;
      g.on = false;
      for (auto &f : fallers)
        if (!f.on) { f = Faller{true, g.x, g.y, g.vx, g.vy, 0, g.type}; break; }
      gTone(880, 60, 30);
    }
  }

  void shatter(Faller &f) {
    float x = clampf(f.x, 10, 117), y = clampf(f.y, VIEW_Y + 7, 57);
    splashT = 1.3f; splashX = x; splashY = y;
    for (int k = 0; k < 14; k++) {
      float a = gRandf(0, 2 * PI), s = gRandf(35, 100);
      spawnPart(x, y, cosf(a) * s, sinf(a) * s, 0, 0.9f);
    }
    for (int k = 0; k < 8; k++) {
      float a = gRandf(0, 2 * PI), s = gRandf(10, 40);
      spawnPart(x, y, cosf(a) * s, sinf(a) * s, 1, 0.7f);
    }
    gSfxBoom();
    gVibe(220);
    gShake(300, 2);
    ledsFlash(0xFF2000, 350);
    if (gameIsOver()) return;
    lives--;
    if (lives <= 0) { lives = 0; gameOver(score(), "Rozbito!"); }
  }

  uint32_t score() const { return (uint32_t)scoreF; }

  void deliver() {
    int best = -1;
    for (int i = 0; i < MAXG; i++)
      if (glasses[i].on && (best < 0 || glasses[i].serial < glasses[best].serial)) best = i;
    if (best < 0) return;
    Glass &g = glasses[best];
    g.on = false;
    delivT = 0; delivX = g.x; delivY = g.y; delivFill = g.fill;
    tableGlassType = g.type;
    lastBonus = (uint32_t)((100 + 150 * g.fill) * (1 + 0.25f * deliveries));
    scoreF += lastBonus;
    bonusT = 1.4f;
    gSfxCoin();
    gVibe(40);
    ledsFlash(0x00FF40, 300);
    gameSaveProgress(score());
  }

  // ---------------------------------------------------------- kreslení
  void drawTray(int ox, int oy) {
    int x0 = (int)(TCX - THX) + ox, y0 = (int)(TCY - THY) + oy, w = (int)(2 * THX) + 1, hh = (int)(2 * THY) + 1;
    u8g2.drawRBox(x0 - 2, y0 - 2, w + 4, hh + 4, TCR + 2);
    u8g2.setDrawColor(0);
    u8g2.drawRBox(x0, y0, w, hh, TCR);
    u8g2.setDrawColor(1);
    // dno: jemný rastr, šikmý odlesk; mokrý tác se třpytí
    uint32_t t = millis();
    for (int y = y0 + 1; y < y0 + hh - 1; y++)
      for (int x = x0 + 1; x < x0 + w - 1; x++) {
        int dg = (x - x0) - (y - y0) * 2;
        float lvl = (dg > 18 && dg < 30) ? 0.25f : 0.07f;
        bool on = gDither(x, y, lvl);
        if (wetT > 0 && !on) on = ((x * 7 + y * 13 + (int)(t / 90)) % 41) == 0;
        if (on && traySdf(x - ox, y - oy) < -1) u8g2.drawPixel(x, y);
      }
    // stín pod tácem
    for (int x = x0 + 2; x < x0 + w + 2; x += 2) px(x, y0 + hh + 2);
    for (int y = y0 + 2; y < y0 + hh + 2; y += 2) px(x0 + w + 2, y);
  }

  void drawFloor() {
    // parkety po stranách tácu ujíždějí dolů (chůze), v zatáčce do strany
    int base = (int)floorOff, off = base % 12, so = ((int)sideOff % 18 + 18) % 18;
    for (int k = 0; k < 6; k++) {
      int y = VIEW_Y + off - 12 + 12 * k;
      if (y >= VIEW_Y) {
        for (int x = 0; x < 18; x += 2) px(x, y);
        for (int x = 111; x < 128; x += 2) px(x, y);
      }
      bool row = ((k - base / 12) & 1) != 0;
      int xl = ((row ? 4 : 12) + so) % 18, xr = 111 + ((row ? 6 : 14) + so) % 17;
      for (int j = 1; j < 12; j += 2) {
        if (y + j < VIEW_Y) continue;
        px(xl, y + j);
        px(xr, y + j);
      }
    }
  }

  void drawTable() {
    if (tableY < -30 || tableY > 100) return;
    int cy = (int)lroundf(tableY);
    // kulatý stolek s ubrusem, vykukuje zprava
    for (int y = cy - 15; y <= cy + 15; y++)
      for (int x = 109; x < 128; x++) {
        float d = hypotf(x - 133.0f, (float)(y - cy));
        if (d > 24) continue;
        if (y < VIEW_Y || y > 63) continue;
        u8g2.setDrawColor(d > 22.5f || gDither(x, y, 0.2f) ? 1 : 0);
        u8g2.drawPixel(x, y);
      }
    u8g2.setDrawColor(1);
    if (tableGlass) drawGlassAt(TABLE_X, tableY, tableGlassType, delivFill, 0, 0, 1, false);
  }

  void drawGlassAt(float fx, float fy, uint8_t type, float fill, float sx, float sy, float scale, bool tip) {
    int cx = (int)lroundf(fx), cy = (int)lroundf(fy);
    int r = scale >= 1 ? 4 : max(1, (int)lroundf(4 * scale));
    u8g2.setDrawColor(0);
    discS(cx, cy, r + 1);
    u8g2.setDrawColor(1);
    if (tip && ((millis() / 90) & 1)) { ringS(cx, cy, r, true); return; }
    if (type == 1) {                      // hrnek: silná stěna a ucho
      ringS(cx, cy, r);
      if (r >= 3) ringS(cx, cy, r - 1);
      if (r >= 4) { px(cx + r + 1, cy - 1); px(cx + r + 2, cy); px(cx + r + 1, cy + 1); px(cx + r + 1, cy); }
    } else if (type == 2) {               // pohár: tenké sklo, třpytka
      ringS(cx, cy, r, true);
      ringS(cx, cy, max(1, r - 2), true);
      if (r >= 4) px(cx - 2, cy - 3);
    } else ringS(cx, cy, r);              // sklenice
    if (scale < 1 || fill <= 0.02f) return;
    int lx = cx + (int)lroundf(clampf(sx * 0.6f, -1, 1)), ly = cy + (int)lroundf(clampf(sy * 0.6f, -1, 1));
    if (fill > 0.66f) discS(lx, ly, type == 1 ? 1 : 2);
    else if (fill > 0.33f) discS(lx, ly, 1);
    else px(lx, ly);
  }

  void drawHud() {
    char b[24];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%lu", (unsigned long)score());
    u8g2.drawUTF8(0, 6, b);
    for (int i = 0; i < 3; i++) {             // životy = pohárky
      int x = 25 + i * 7;
      if (i < lives) {
        u8g2.drawVLine(x, 0, 3); u8g2.drawVLine(x + 4, 0, 3); u8g2.drawHLine(x + 1, 2, 3);
        u8g2.drawHLine(x + 1, 3, 3); u8g2.drawPixel(x + 2, 4); u8g2.drawHLine(x + 1, 5, 3);
      } else { u8g2.drawPixel(x, 2); u8g2.drawPixel(x + 4, 1); u8g2.drawPixel(x + 2, 5); u8g2.drawPixel(x + 1, 4); }
    }
    if (wk == WK_WALK) snprintf(b, sizeof(b), "stůl za %d m", (int)ceilf(max(0.0f, legLeft)));
    else snprintf(b, sizeof(b), "u stolu");
    textC(78, 6, b);
    if (evType != EVT_NONE && (evT >= WARN_T || ((millis() / 100) & 1))) icon7(120, 0, EVICON[evType]);
    else if (wetT > 0) icon7(120, 0, EVICON[EVT_WET]);
  }

  void drawWarning() {
    if (evType == EVT_NONE) return;
    bool warn = evT < WARN_T;
    if (warn && ((millis() / 100) & 1)) return;
    if (!warn && evT - WARN_T > max(evDur, 0.5f)) return;
    if (evType == EVT_BUMP || evType == EVT_TURN) {
      // šipka ukazuje, kam to sklenice ponese; je na straně, odkud to přijde
      int cy = (int)TCY;
      if (evDx > 0.3f) arrow(9, cy + (int)lroundf(evDy * 10), evDx, evDy, 14);
      else if (evDx < -0.3f) arrow(118, cy + (int)lroundf(evDy * 10), evDx, evDy, 14);
      else { arrow(9, cy, 0, evDy, 14); arrow(118, cy, 0, evDy, 14); }
    } else if (evType == EVT_DOOR || evType == EVT_SILL) {
      arrow(9, (int)TCY, 0, -1, 14); arrow(118, (int)TCY, 0, -1, 14);
    } else if (evType == EVT_WET) {
      icon7(5, (int)TCY - 3, EVICON[EVT_WET]); icon7(115, (int)TCY - 3, EVICON[EVT_WET]);
    }
    if (warn) {
      u8g2.setFont(FONT_TINY);
      int w = textW(EVNAME[evType]) + 6;
      u8g2.setDrawColor(0);
      u8g2.drawBox(64 - w / 2, 9, w, 8);
      u8g2.setDrawColor(1);
      u8g2.drawFrame(64 - w / 2, 9, w, 8);
      textC(64, 15, EVNAME[evType]);
    }
  }

public:
  const char *name() const override { return "Číšník"; }
  const char *tagline() const override { return "nes tác a nic nerozlij"; }
  const char *ctl1() const override { return "nakláněj = sklenice kloužou"; }
  const char *ctl2() const override { return "šipka varuje, " KO " vyrovnat"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return ACCENT; }
  uint8_t needs() const override { return NEED_IMU; }

  void icon(int x, int y, uint32_t t) override {
    // tác z boku na dlani, pohár po něm klouže a víno v něm šplouchá
    float s = t / 1000.0f;
    float a = t ? 0.12f * sinf(s * 2.4f) : 0;            // náklon tácu
    float g = t ? -5.5f * sinf(s * 2.4f - 0.9f) : 0;     // poloha poháru na tácu
    float sl = t ? 1.6f * sinf(s * 2.4f - 1.9f) : 0;     // šplouchání hladiny
    float ca = cosf(a), sa = sinf(a);
    const float CX = x + 16, CY = y + 22;
    auto L = [&](float u0, float v0, float u1, float v1) {
      u8g2.drawLine((int)lroundf(CX + u0 * ca - v0 * sa), (int)lroundf(CY + u0 * sa + v0 * ca),
                    (int)lroundf(CX + u1 * ca - v1 * sa), (int)lroundf(CY + u1 * sa + v1 * ca));
    };
    // tác s okrajem
    L(-14, 0, 14, 0); L(-14, 1, 14, 1); L(-15, -1, -14, 0); L(15, -1, 14, 0);
    // dlaň a předloktí
    u8g2.drawBox(x + 12, y + 24, 9, 2);
    u8g2.drawLine(x + 13, y + 26, x + 9, y + 31);
    u8g2.drawLine(x + 14, y + 26, x + 10, y + 31);
    u8g2.drawLine(x + 15, y + 26, x + 11, y + 31);
    // pohár: patka, stopka, kalich
    L(g - 3, -1, g + 3, -1);
    L(g, -2, g, -5);
    L(g - 2, -6, g + 2, -6);
    L(g - 2, -6, g - 4, -9); L(g + 2, -6, g + 4, -9);
    L(g - 4, -9, g - 4, -15); L(g + 4, -9, g + 4, -15);
    // víno: hladina se naklání proti pohybu
    for (float v = -7; v >= -12.5f; v -= 0.5f) {
      float w = v > -7.6f ? 2 : 3;
      L(g - w, v, g + w, v);
    }
    L(g - 3, -13 + sl, g + 3, -13 - sl);
    L(g - 3, -12.5f + sl * 0.5f, g + 3, -12.5f - sl * 0.5f);
    // kapka, když to šplouchne moc
    if (t && fabsf(sl) > 1.4f) L(sl > 0 ? g - 6 : g + 6, -15, sl > 0 ? g - 6 : g + 6, -15);
  }

  void start() override {
    for (auto &g : glasses) g.on = false;
    for (auto &f : fallers) f.on = false;
    for (auto &p : parts) p.life = 0;
    lives = 3; deliveries = 0; scoreF = 0; serialN = 0;
    wk = WK_WALK; wkT = 0; legLeft = LEG_M; walk = 1; floorOff = 0; sideOff = 0; stepPh = 0;
    tableY = -99; tableGlass = false; delivT = -1; bonusT = 0; splashT = 0; refillT = 0; wetT = 0; zeroT = 0;
    evType = EVT_NONE; lastEv = EVT_NONE; nextEv = 4.0f;
    worst = 0;
    spawnGlass();
  }

  void onEvent(const Event &e) override {
    if (gameIsOver()) return;
    if (e.key == K_OK && e.type == EV_PRESS) { gTiltZero(); zeroT = 0.9f; gTone(1319, 25, 25); }
  }

  void update(float dt) override {
    for (auto &p : parts) if (p.life > 0) {
      p.x += p.vx * dt; p.y += p.vy * dt;
      float k = p.kind ? 0.9f : 0.88f;
      p.vx *= k; p.vy *= k; p.life -= dt;
    }
    for (auto &f : fallers) if (f.on) {
      f.t += dt; f.x += f.vx * dt; f.y += f.vy * dt;
      if (f.t > 0.35f) { f.on = false; shatter(f); }
    }
    bonusT = max(0.0f, bonusT - dt);
    splashT = max(0.0f, splashT - dt);
    zeroT = max(0.0f, zeroT - dt);
    if (delivT >= 0) { delivT += dt; if (delivT > 0.6f) { delivT = -1; tableGlass = true; } }
    if (gameIsOver()) { gLedsFill(rgbScale(0xFF2000, 0.05f)); return; }

    float fx = 0, fy = 0, nMul = 1, walkMul = 1;
    // chůze a stoly
    wkT += dt;
    if (wk == WK_WALK) {
      legLeft -= WALK_V * walk * dt;
      if (legLeft <= 0.5f && evType == EVT_NONE) { wk = WK_STOP; wkT = 0; }
    } else if (wk == WK_STOP) {           // zabrzdit u stolu: sklenice to táhne dopředu
      walkMul = 1 - clampf(wkT / 1.0f, 0, 1);
      fy -= STOP_A;
      if (wkT > 1.0f) { wk = WK_TABLE; wkT = 0; }
    } else if (wk == WK_TABLE) {
      walkMul = 0;
      if (wkT > 0.15f && wkT - dt <= 0.15f) deliver();
      if (wkT > 1.0f && wkT - dt <= 1.0f) {
        deliveries++;
        int target = min(MAXG, 1 + deliveries);
        while (count() < target && spawnGlass()) {}
      }
      if (wkT > 1.6f) { wk = WK_GO; wkT = 0; }
    } else if (wk == WK_GO) {             // rozejít se: sklenice to táhne dozadu
      walkMul = clampf(wkT / 0.8f, 0, 1);
      fy += STOP_A;
      if (wkT > 0.8f) { wk = WK_WALK; wkT = 0; legLeft = LEG_M; scheduleNext(); }
    }
    // události
    if (evType == EVT_NONE) {
      if (wk == WK_WALK && legLeft > 4) {
        nextEv -= dt;
        if (nextEv <= 0) startEvent();
      }
    } else {
      evT += dt;
      if (evType == EVT_WET && evT >= WARN_T && wetT <= 0) { wetT = WET_T; gTone(2000, 30, 25); }
      if (evType == EVT_BUMP && evT >= WARN_T && evT - dt < WARN_T) { gSfxHit(); gVibe(70); gShake(160, 1); }
      if (evType == EVT_SILL && evT >= WARN_T && evT - dt < WARN_T) { gVibe(40); gTone(200, 50, 30); }
      if (evType == EVT_DOOR && evT >= WARN_T && evT - dt < WARN_T) gTone(330, 120, 25);
      eventForce(dt, fx, fy, nMul, walkMul);
      if (evT > WARN_T + evDur) { evType = EVT_NONE; scheduleNext(); }
    }
    wetT = max(0.0f, wetT - dt);
    walk = approach(walk, walkMul, 0.12f);
    if (wk == WK_STOP || wk == WK_TABLE || wk == WK_GO) walk = walkMul;

    // kroky: houpání a odlehčení
    float sk = 1 + 0.08f * deliveries;
    stepPh += STEP_HZ * walk * dt;
    float fr = stepPh - floorf(stepPh);
    float lift = fr < 0.25f ? sinf(fr / 0.25f * PI) : 0;
    nMul *= 1 - STEP_LIFT * min(1.5f, sk) * lift * walk;
    fy += STEP_FWD * sk * sinf(2 * PI * stepPh) * walk;
    fx += STEP_SIDE * sk * sinf(PI * stepPh) * walk;
    bob = lift > 0.5f ? -1 : 0;
    float dist = WALK_V * walk * dt * FLOOR_PX;
    floorOff += dist;
    if (tableY > -90) tableY += dist;
    if (wk == WK_WALK && legLeft < 6) tableY = TCY - legLeft * FLOOR_PX;
    if (tableY > 110) { tableY = -99; tableGlass = false; }

    physics(dt, fx, fy, nMul);
    checkFalls();

    // náhradní sklenice, když všechny spadly
    if (count() == 0 && wk == WK_WALK) {
      refillT += dt;
      if (refillT > 1.2f) { spawnGlass(); refillT = 0; }
    } else refillT = 0;
    for (auto &g : glasses) if (g.on && g.spawnT < 1) g.spawnT = min(1.0f, g.spawnT + dt * 4);

    // body za čas: za každou nesenou sklenici
    scoreF += dt * count() * (2 + deliveries);

    // LED: jak daleko od středu je nejhůř postavená sklenice (zelená -> červená)
    worst = 0;
    for (auto &g : glasses) if (g.on) worst = max(worst, clampf(1 + traySdf(g.x, g.y) / THY, 0, 1));
    if (count() == 0) gLedsFill(rgbScale(ACCENT, 0.03f));
    else gLedsBar(0.2f + 0.8f * worst, hsv((1 - worst) * 0.33f, 1, 1), 0.03f);
  }

  void draw() override {
    int sx, sy;
    gShakeOff(sx, sy);
    drawFloor();
    drawTable();
    drawTray(sx, bob + sy);
    for (auto &g : glasses) {
      if (!g.on) continue;
      bool tip = traySdf(g.x, g.y) > -GLASS_R;
      drawGlassAt(g.x + sx, g.y + bob + sy, g.type, g.fill, g.sx, g.sy, g.spawnT < 1 ? g.spawnT : 1, tip);
    }
    if (delivT >= 0) {
      float k = easeInOutCubic(delivT / 0.6f);
      drawGlassAt(lerpf(delivX, TABLE_X, k), lerpf(delivY, tableY, k) - sinf(k * PI) * 6, tableGlassType, delivFill, 0, 0, 1, false);
    }
    for (auto &f : fallers) if (f.on) drawGlassAt(f.x + sx, f.y + sy, f.type, 0, 0, 0, 1 - f.t / 0.4f, false);
    for (auto &p : parts) if (p.life > 0) {
      int x = (int)lroundf(p.x) + sx, y = (int)lroundf(p.y) + sy;
      if (p.kind == 0) {                      // střep: krátká čárka
        px(x, y);
        if (fabsf(p.vx) > fabsf(p.vy)) px(x + (p.vx > 0 ? 1 : -1), y); else px(x, y + (p.vy > 0 ? 1 : -1));
      } else if (p.life > 0.15f || ((millis() / 60) & 1)) px(x, y);
    }
    if (splashT > 0) {                        // louže a "cink!"
      int cx = (int)splashX + sx, cy = (int)splashY + sy;
      float age = 1.3f - splashT;
      if (age < 0.3f) ringS(cx, cy, 3 + (int)(age * 30), true);
      int r = 3 + (int)(min(age, 0.4f) * 8);
      for (int y = -r; y <= r; y++)
        for (int x = -r - 2; x <= r + 2; x++)
          if (x * x * 0.5f + y * y * 1.0f <= r * r * 0.6f && gDither(cx + x, cy + y, 0.5f * min(1.0f, splashT))) px(cx + x, cy + y);
      if (splashT > 0.4f) {
        u8g2.setFont(FONT_TINY);
        int ty = cy - 7 - (int)(age * 6);
        if (ty < 14) ty = cy + 13;
        int w = textW("cink!");
        int tx = clampf(cx - w / 2, 1, 126 - w);
        u8g2.setDrawColor(0); u8g2.drawBox(tx - 1, ty - 6, w + 2, 7); u8g2.setDrawColor(1);
        u8g2.drawUTF8(tx, ty, "cink!");
      }
    }
    drawWarning();
    drawDottedH(0, 127, 7);
    drawHud();
    if (bonusT > 0) {
      char b[16];
      snprintf(b, sizeof(b), "+%lu", (unsigned long)lastBonus);
      u8g2.setFont(FONT_BOLD);
      int y = 30 + (int)(bonusT * 8);
      int w = textW(b) + 4;
      u8g2.setDrawColor(0); u8g2.drawBox(126 - w, y - 9, w, 11); u8g2.setDrawColor(1);
      textR(125, y, b);
    }
    if (zeroT > 0) {
      gPanel(40, 30, 48, 12);
      u8g2.setFont(FONT_TINY);
      textC(64, 38, "vyrovnáno");
    }
    if (gameTime() < 1.6f && !gameIsOver()) {
      gPanel(26, 24, 76, 22);
      u8g2.setFont(FONT_BOLD);
      textC(64, 35, "Nes opatrně!");
      u8g2.setFont(FONT_TINY);
      textC(64, 43, "stůl je za 30 m");
    }
  }
};

GCisnik inst;
}  // namespace

Game &G_CISNIK = inst;
