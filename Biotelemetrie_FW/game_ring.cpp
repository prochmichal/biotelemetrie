// =====================================================================
//  game_ring.cpp – Ring: box proti počítači. Hráč (vlevo, obrysový) proti
//  soupeřům (vpravo, plní), kteří jsou čím dál silnější. Zápas má 3 kola,
//  vyhrává K.O. nebo více zdraví po třetím kole (na body).
//  Ovládání: BTN1 = rychlý úder, dotyk = silný hák (nebo zatnutí svalu - EMG),
//            BTN2 držet = kryt, náklon vlevo/vpravo = krok vzad/vpřed.
// =====================================================================
#include "games.h"

namespace {

inline void P(int x, int y) { if ((unsigned)x < 128u && (unsigned)y < 64u) u8g2.drawPixel(x, y); }
void L(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
  for (int n = 0; n < 400; n++) {
    P(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}
void L2(int x0, int y0, int x1, int y1) { L(x0, y0, x1, y1); L(x0 + 1, y0, x1 + 1, y1); }   // tlustší čára
void HL(int x0, int x1, int y) {
  if (y < 0 || y > 63) return;
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  if (x0 < 0) x0 = 0;
  if (x1 > 127) x1 = 127;
  if (x0 <= x1) u8g2.drawHLine(x0, y, x1 - x0 + 1);
}
void DISC(int cx, int cy, int r) {
  for (int dy = -r; dy <= r; dy++) {
    int dx = (int)sqrtf((float)(r * r - dy * dy) + 0.3f);
    HL(cx - dx, cx + dx, cy + dy);
  }
}
void CIRC(int cx, int cy, int r) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    P(cx + x, cy + y); P(cx + y, cy + x); P(cx - y, cy + x); P(cx - x, cy + y);
    P(cx - x, cy - y); P(cx - y, cy - x); P(cx + y, cy - x); P(cx + x, cy - y);
    y++;
    if (err < 0) err += 2 * y + 1;
    else { x--; err += 2 * (y - x) + 1; }
  }
}

enum : uint8_t { B_IDLE = 0, B_JAB, B_HOOK, B_BLOCK, B_HIT, B_DIZZY, B_KO, B_WIN };
enum : uint8_t { PH_INTRO = 0, PH_FIGHT, PH_ROUNDEND, PH_KO, PH_DECISION };

// časování úderů [s]
const float JAB_HIT = 0.08f, JAB_END = 0.26f, JAB_REACH = 28, JAB_DMG = 5;
const float HOOK_WIND = 0.18f, HOOK_HIT = 0.26f, HOOK_END = 0.55f, HOOK_REACH = 26, HOOK_DMG = 13;
const float ROUND_S = 45;
const int   FLOOR_Y = 60;

struct Boxer {
  float x;           // střed
  int dir;           // +1 = dívá se doprava
  float hp, hpMax;
  uint8_t st;
  float t, dur;      // čas ve stavu, délka stavu (HIT/BLOCK/DIZZY u soupeře)
  bool struck;       // úder už byl vyhodnocen
  float power;       // násobič síly aktuálního úderu
  float hitWin;      // okno pro počítání zásahů (omráčení)
  uint8_t hitCnt;
  float bob;
  float flash;       // bliknutí při zásahu
};

struct Foe { const char *name; float hp, react, block, aggr, dmg, speed, combo; };
const Foe FOES[5] = {
  {"Pepa Kladivo", 90, 0.60f, 0.15f, 0.45f, 0.90f, 20, 0.15f},
  {"Franta Blesk", 95, 0.38f, 0.30f, 0.68f, 0.85f, 30, 0.45f},
  {"Bára Železná", 115, 0.32f, 0.55f, 0.52f, 1.00f, 25, 0.35f},
  {"Tonda Tank", 150, 0.42f, 0.30f, 0.55f, 1.35f, 18, 0.25f},
  {"Mistr Kazimír", 130, 0.27f, 0.55f, 0.70f, 1.15f, 30, 0.50f},
};

struct Spark { float x, y, vx, vy, life; };

uint8_t hookMode = 0;   // 0 dotyk, 1 sval (EMG)

// ------------------------------------------------ kreslení boxera
// x = střed, dir = směr pohledu, filled = soupeř (plné tělo, obrysové rukavice)
void drawBoxer(const Boxer &b, int ox, int oy, bool filled) {
  int d = b.dir;
  int x = lroundf(b.x) + ox;
  int fy = FLOOR_Y + oy;
  float t = b.t;
  if (b.st == B_KO) {
    if (t < 0.35f) {                        // padá dozadu
      float k = t / 0.35f;
      int hx = x - d * lroundf(4 + 10 * k), hy = fy - 30 + lroundf(24 * k);
      L2(x - d * 2, fy, x - d * lroundf(3 + 6 * k), fy - 13 + lroundf(8 * k));
      L2(x - d * lroundf(3 + 6 * k), fy - 13 + lroundf(8 * k), hx + d * 2, hy + 4);
      if (filled) DISC(hx, hy, 4); else CIRC(hx, hy, 4);
      DISC(hx + d * 6, hy - 6, 3);
      return;
    }
    // leží na zemi
    int hx = x - d * 15;
    if (filled) DISC(hx, fy - 4, 4); else { u8g2.setDrawColor(0); DISC(hx, fy - 4, 4); u8g2.setDrawColor(1); CIRC(hx, fy - 4, 4); }
    for (int yy = fy - 6; yy <= fy - 2; yy++) {
      if (filled) HL(x - d * 11, x + d * 1, yy);
      else if (yy == fy - 6 || yy == fy - 2) HL(x - d * 11, x + d * 1, yy);
    }
    L2(x + d * 1, fy - 4, x + d * 9, fy - 7);
    L2(x + d * 9, fy - 7, x + d * 13, fy - 1);
    DISC(x - d * 9, fy - 9, 3);
    DISC(x - d * 4, fy - 1, 2);
    // hvězdičky nad hlavou
    for (int k = 0; k < 3; k++) {
      float a = t * 5 + k * 2.1f;
      P(hx + lroundf(6 * cosf(a)), fy - 11 + lroundf(2 * sinf(a)));
    }
    return;
  }

  float bob = sinf(b.bob) * 1.2f;
  int lean = 0;
  if (b.st == B_HIT) lean = -d * 3;
  else if (b.st == B_JAB) lean = d * 1;
  else if (b.st == B_HOOK) lean = t < HOOK_WIND ? -d * 1 : d * 2;
  else if (b.st == B_DIZZY) lean = lroundf(2 * sinf(t * 7));
  int hipY = fy - 13 + lroundf(bob);
  int shY = hipY - 13;
  int headX = x + lean + d * 1, headY = shY - 6;

  // nohy (zadní a přední)
  L2(x - d * 2, hipY, x - d * 7, fy);
  L2(x + d * 2, hipY, x + d * 5, fy);
  HL(x - d * 7 - 1, x - d * 7 + 2, fy);
  HL(x + d * 5 - 1, x + d * 5 + 2, fy);
  // trenky
  for (int yy = hipY - 4; yy <= hipY; yy++) {
    if (filled) { if (yy != hipY - 3) HL(x - 4, x + 4, yy); }
    else if (yy == hipY - 4 || yy == hipY) HL(x - 4, x + 4, yy);
    else { P(x - 4, yy); P(x + 4, yy); }
  }
  // trup
  for (int yy = shY; yy < hipY - 4; yy++) {
    int sh = lean * (hipY - 4 - yy) / 12;
    int w = yy < shY + 3 ? 5 : 4;
    if (filled) {
      u8g2.setDrawColor(1);
      HL(x - w + sh, x + w + sh, yy);
      if (yy > shY + 3 && yy < hipY - 5 && ((yy + x) & 1)) { u8g2.setDrawColor(0); P(x + sh + d * 2, yy); u8g2.setDrawColor(1); }
    } else {
      u8g2.setDrawColor(0); HL(x - w + sh, x + w + sh, yy); u8g2.setDrawColor(1);
      P(x - w + sh, yy); P(x + w + sh, yy);
      if (yy == shY) HL(x - w + sh, x + w + sh, yy);
    }
  }
  // hlava
  if (filled) {
    DISC(headX, headY, 4);
    u8g2.setDrawColor(0);
    P(headX + d * 2, headY - 1);
    if (b.st == B_HIT || b.st == B_DIZZY) { P(headX + d * 2, headY + 1); P(headX + d * 1, headY + 2); }
    HL(headX - 3, headX + 3, headY - 3);      // čelenka
    u8g2.setDrawColor(1);
  } else {
    u8g2.setDrawColor(0); DISC(headX, headY, 4); u8g2.setDrawColor(1);
    CIRC(headX, headY, 4);
    P(headX + d * 2, headY - 1);
    if (b.st == B_HIT || b.st == B_DIZZY) { P(headX + d * 2, headY + 2); P(headX + d * 3, headY + 2); }
    else HL(headX + d * 1, headX + d * 2, headY + 2);
  }

  // ruce: přední (jab) a zadní (hák)
  int sfx = x + lean + d * 4, sfy = shY + 2;      // přední rameno
  int sbx = x + lean - d * 2, sby = shY + 2;      // zadní rameno
  int fgx = x + lean + d * 9, fgy = shY;          // přední rukavice v gardě
  int bgx = x + lean + d * 5, bgy = shY - 4;      // zadní rukavice u brady
  switch (b.st) {
    case B_JAB: {
      float e = t < JAB_HIT ? t / JAB_HIT : (t < 0.12f ? 1 : max(0.0f, 1 - (t - 0.12f) / (JAB_END - 0.12f)));
      fgx = x + lean + d * lroundf(9 + 14 * e); fgy = shY - lroundf(2 * e);
    } break;
    case B_HOOK: {
      if (t < HOOK_WIND) { float k = t / HOOK_WIND; bgx = x + lean - d * lroundf(1 + 3 * k); bgy = shY + lroundf(2 * k); }
      else if (t < HOOK_HIT) {
        float k = (t - HOOK_WIND) / (HOOK_HIT - HOOK_WIND);
        bgx = x + lean + d * lroundf(-4 + 22 * k); bgy = shY + 2 - lroundf(9 * sinf(k * PI)) - lroundf(3 * k);
      } else {
        float k = min(1.0f, (t - HOOK_HIT) / (HOOK_END - HOOK_HIT));
        bgx = x + lean + d * lroundf(18 - 13 * k); bgy = shY - 3 - lroundf(1 * k);
      }
    } break;
    case B_BLOCK: fgx = x + lean + d * 7; fgy = headY + 1; bgx = x + lean + d * 6; bgy = headY - 4; break;
    case B_HIT: fgx = x + lean + d * 6; fgy = shY + 4; bgx = x + lean + d * 3; bgy = shY + 1; break;
    case B_DIZZY: fgx = x + lean + d * 6; fgy = shY + 7; bgx = x + lean + d * 2; bgy = shY + 6; break;
    case B_WIN: fgx = x + d * 4; fgy = shY - 14; bgx = x - d * 4; bgy = shY - 14; break;
    default: break;
  }
  L2(sbx, sby, bgx, bgy);
  L2(sfx, sfy, fgx, fgy);
  if (filled) {
    u8g2.setDrawColor(0); DISC(bgx, bgy, 3); DISC(fgx, fgy, 3); u8g2.setDrawColor(1);
    CIRC(bgx, bgy, 3); CIRC(fgx, fgy, 3);
    P(bgx, bgy); P(fgx, fgy);
  } else {
    DISC(bgx, bgy, 3); DISC(fgx, fgy, 3);
  }
  if (b.st == B_DIZZY) {
    for (int k = 0; k < 3; k++) {
      float a = t * 6 + k * 2.1f;
      int sx = headX + lroundf(7 * cosf(a)), sy = headY - 7 + lroundf(2 * sinf(a));
      P(sx, sy); P(sx - 1, sy); P(sx + 1, sy); P(sx, sy - 1); P(sx, sy + 1);
    }
  }
}


// =====================================================================
class GRing : public Game {
  Boxer pl, cpu;
  Spark sp[24];
  uint8_t phase = PH_INTRO;
  float phT = 0, roundT = 0;
  uint8_t round = 1;
  uint32_t wins = 0;
  Foe foe;
  char foeName[24];
  float aiT = 0, cpuMove = 0, cpuMoveT = 0, crowd = 0, emgPeak = 0, bufT = 0, bufPow = 1;
  uint8_t comboLeft = 0, bufAct = 0;     // bufAct: 1 jab, 2 hák (zásobník vstupu)
  bool reacted = false, counter = false, emgUp = false, playerWon = false;
  const char *banner = nullptr;
  float bannerT = 0;

  void setFoe() {
    const Foe &f = FOES[wins % 5];
    uint32_t tier = wins / 5;
    foe = f;
    float m = 1 + 0.18f * tier;
    foe.hp *= m; foe.dmg *= m;
    foe.react = max(0.16f, f.react * powf(0.88f, (float)tier));
    foe.block = min(0.75f, f.block + 0.05f * tier);
    if (tier == 0) snprintf(foeName, sizeof(foeName), "%s", f.name);
    else snprintf(foeName, sizeof(foeName), "%s %lu", f.name, (unsigned long)(tier + 1));
  }
  void resetBoxer(Boxer &b, float x, int dir, float hp) {
    b.x = x; b.dir = dir; b.hp = b.hpMax = hp; b.st = B_IDLE; b.t = 0; b.dur = 0; b.struck = false;
    b.power = 1; b.hitWin = 0; b.hitCnt = 0; b.bob = gRandf(0, 6); b.flash = 0;
  }
  void newMatch(bool first) {
    setFoe();
    float php = first ? 100 : min(100.0f, pl.hp + 45);
    resetBoxer(pl, 40, 1, 100);
    pl.hp = php;
    resetBoxer(cpu, 88, -1, foe.hp);
    round = 1;
    startRound();
  }
  void startRound() {
    phase = PH_INTRO; phT = 0; roundT = ROUND_S;
    pl.x = 40; cpu.x = 88;
    pl.st = cpu.st = B_IDLE; pl.t = cpu.t = 0;
    aiT = 0.8f; comboLeft = 0; bufAct = 0;
    static const Note BELL[] = {{1568, 80}, {0, 40}, {1568, 80}, {0, 40}, {1568, 160}};
    gMelody(BELL, 5, 50);
  }
  void showBanner(const char *s) { banner = s; bannerT = 0; }

  void setState(Boxer &b, uint8_t st, float dur = 0) { b.st = st; b.t = 0; b.dur = dur; b.struck = false; }
  bool canAct(const Boxer &b) const { return b.st == B_IDLE || b.st == B_BLOCK; }

  void startJab(Boxer &b) { setState(b, B_JAB); b.power = 1; gTone(&b == &pl ? 1300 : 1100, 12, 15); }
  void startHook(Boxer &b, float power) { setState(b, B_HOOK); b.power = power; }

  void spark(float x, float y, int n) {
    for (auto &s : sp) {
      if (s.life > 0) continue;
      float a = gRandf(0, 6.283f), v = gRandf(25, 70);
      s.x = x; s.y = y; s.vx = cosf(a) * v; s.vy = sinf(a) * v - 15; s.life = gRandf(0.18f, 0.4f);
      if (--n <= 0) break;
    }
  }

  // vyhodnocení úderu a -> b
  void strike(Boxer &a, Boxer &b, bool hook) {
    a.struck = true;
    float dist = fabsf(b.x - a.x);
    float reach = hook ? HOOK_REACH : JAB_REACH;
    if (dist > reach || b.st == B_KO) { gTone(hook ? 400 : 600, 15, 12); return; }   // vzduch
    bool isPl = (&b == &pl);
    float hx = b.x - b.dir * 1, hy = FLOOR_Y - 32;
    if (b.st == B_BLOCK) {
      float dmg = hook ? 2.0f * a.power : 0;
      if (&a == &cpu) dmg *= foe.dmg;
      b.hp -= dmg;
      b.x -= b.dir * (hook ? 4 : 2);
      gTone(900, 20, 30);
      spark(hx + b.dir * 6, hy + 2, 3);
      if (isPl) gVibe(20);
      else if (gRand(100) < (int)((foe.combo + 0.2f) * 100)) { counter = true; aiT = 0.1f; }
      if (b.hp <= 0) { b.hp = 1; }
      return;
    }
    float dmg = (hook ? HOOK_DMG : JAB_DMG) * a.power * gRandf(0.85f, 1.15f);
    if (&a == &cpu) dmg *= foe.dmg;
    if (b.st == B_DIZZY) dmg *= 1.3f;
    b.hp -= dmg;
    b.flash = 0.12f;
    b.x -= b.dir * (hook ? 7 : 3);
    // počet zásahů v krátkém okně -> omráčení
    if (b.hitWin <= 0) b.hitCnt = 0;
    b.hitWin = 1.6f;
    b.hitCnt++;
    crowd = min(1.0f, crowd + (hook ? 0.5f : 0.25f));
    spark(hx, hy, hook ? 8 : 4);
    gSfxHit();
    gShake(hook ? 170 : 80, hook ? 3 : 1);
    if (isPl) { gVibe(hook ? 140 : 60); ledsFlash(0xFF0000, hook ? 220 : 120); }
    else { gVibe(hook ? 50 : 20); ledsFlash(0xFFFFFF, 70); }
    if (b.hp <= 0) {
      b.hp = 0;
      setState(b, B_KO);
      setState(a, B_WIN);
      phase = PH_KO; phT = 0;
      showBanner("K.O.!");
      gSfxBoom();
      gShake(350, 3);
      gVibe(isPl ? 400 : 120);
      crowd = 1;
      return;
    }
    if (b.hitCnt >= 4 || (hook && b.hp < b.hpMax * 0.2f && gRand(3) == 0)) {
      setState(b, B_DIZZY, 1.4f); b.hitCnt = 0;
      gTone(300, 120, 30);
    } else setState(b, B_HIT, hook ? 0.32f : 0.2f);
  }

  void stepBoxer(Boxer &b, Boxer &o, float dt) {
    b.t += dt;
    if (b.hitWin > 0) b.hitWin -= dt;
    if (b.flash > 0) b.flash -= dt;
    b.bob += dt * (b.st == B_IDLE ? 7.5f : 3.0f);
    switch (b.st) {
      case B_JAB:
        if (!b.struck && b.t >= JAB_HIT) strike(b, o, false);
        if (b.st == B_JAB && b.t >= JAB_END) setState(b, B_IDLE);
        break;
      case B_HOOK:
        if (!b.struck && b.t >= HOOK_HIT) strike(b, o, true);
        if (b.st == B_HOOK && b.t >= HOOK_END) setState(b, B_IDLE);
        break;
      case B_HIT:
      case B_DIZZY:
        if (b.t >= b.dur) setState(b, B_IDLE);
        break;
      default: break;
    }
  }

  void aiStep(float dt) {
    if (cpu.st == B_KO || cpu.st == B_WIN) return;
    float d = cpu.x - pl.x;
    // reakce na hák hráče (vidí nápřah)
    if ((pl.st == B_HOOK || pl.st == B_JAB) && !reacted && pl.t >= foe.react * (pl.st == B_HOOK ? 0.55f : 0.35f) && d < 34) {
      reacted = true;
      float chance = foe.block * (pl.st == B_HOOK ? 1.0f : 0.45f);
      if (canAct(cpu) && gRandf() < chance) setState(cpu, B_BLOCK, 0.45f);
    }
    if (pl.st != B_HOOK && pl.st != B_JAB) reacted = false;
    if (cpu.st == B_BLOCK) {
      if (cpu.t >= cpu.dur) setState(cpu, B_IDLE);
      return;
    }
    if (cpu.st != B_IDLE) return;
    // pohyb
    if (cpuMoveT > 0) {
      cpuMoveT -= dt;
      cpu.x += cpuMove * foe.speed * dt;
    }
    aiT -= dt;
    if (aiT > 0) return;
    aiT = foe.react * gRandf(0.6f, 1.3f);
    if (counter || comboLeft > 0) {
      bool hook = gRand(100) < 40;
      if (hook) startHook(cpu, 1); else startJab(cpu);
      if (comboLeft > 0) comboLeft--;
      counter = false;
      aiT = 0.08f;
      return;
    }
    if (d > 29) { cpuMove = -1; cpuMoveT = aiT; return; }
    if (cpu.hp < cpu.hpMax * 0.3f && gRandf() < 0.3f) { cpuMove = 1; cpuMoveT = aiT; return; }
    if (pl.st == B_DIZZY || pl.st == B_HIT) { startHook(cpu, 1); return; }
    float r = gRandf();
    if (r < foe.aggr) {
      if (gRandf() < 0.65f) startJab(cpu); else startHook(cpu, 1);
      comboLeft = gRandf() < foe.combo ? 1 + gRand(2) : 0;
    } else if (r < foe.aggr + foe.block * 0.5f) setState(cpu, B_BLOCK, gRandf(0.3f, 0.7f));
    else { cpuMove = gRand(2) ? 1 : -1; cpuMoveT = 0.25f; }
  }

  void playerAct(uint8_t act, float power) {
    if (phase != PH_FIGHT || !canAct(pl)) { if (phase == PH_FIGHT) { bufAct = act; bufT = 0.18f; bufPow = power; } return; }
    if (act == 1) startJab(pl);
    else startHook(pl, power);
  }

public:
  const char *name() const override { return "Ring"; }
  const char *tagline() const override { return "box proti počítači"; }
  const char *ctl1() const override { return hookMode ? KU " rychlý úder, sval = hák" : KU " rychlý úder   " KO " silný hák"; }
  const char *ctl2() const override { return KD " drž = kryt, náklon = krok"; }
  const char *unit() const override { return "výher"; }
  uint32_t accent() const override { return 0xFF2000; }
  uint8_t needs() const override { return hookMode ? NEED_EMG : 0; }
  const char *option() const override { return hookMode ? "silný úder: sval (EMG)" : "silný úder: dotyk"; }
  void nextOption() override { hookMode ^= 1; }

  void icon(int x, int y, uint32_t tm) override {
    // dva malí boxeři, střídavě do sebe buší
    int ph = tm ? (int)((tm / 380) % 4) : 0;
    HL(x + 1, x + 30, y + 29);
    for (int k = 0; k < 30; k += 2) P(x + 1 + k, y + 9);
    for (int side = 0; side < 2; side++) {
      int d = side ? -1 : 1;
      int cx = x + (side ? 22 : 9);
      bool punch = (ph == 1 && side == 0) || (ph == 3 && side == 1);
      bool hit = (ph == 1 && side == 1) || (ph == 3 && side == 0);
      int lean = hit ? -d * 2 : 0;
      L(cx - 1, y + 21, cx - d * 3, y + 29); L(cx + 1, y + 21, cx + d * 2, y + 29);
      for (int yy = y + 14; yy <= y + 21; yy++) {
        if (side) HL(cx - 2 + lean, cx + 2 + lean, yy);
        else { P(cx - 2 + lean, yy); P(cx + 2 + lean, yy); }
      }
      if (side) DISC(cx + lean, y + 11, 3);
      else { u8g2.setDrawColor(0); DISC(cx + lean, y + 11, 3); u8g2.setDrawColor(1); CIRC(cx + lean, y + 11, 3); }
      int gx = cx + lean + d * (punch ? 9 : 4), gy = y + (punch ? 12 : 15);
      L(cx + lean, y + 15, gx, gy);
      DISC(gx, gy, 2);
      if (hit) { int sx = cx - d * 4, sy = y + 8; P(sx, sy - 2); P(sx, sy + 2); P(sx - 2, sy); P(sx + 2, sy); P(sx - 1, sy - 1); P(sx + 1, sy + 1); P(sx + 1, sy - 1); P(sx - 1, sy + 1); }
    }
  }

  void start() override {
    wins = 0;
    for (auto &s : sp) s.life = 0;
    crowd = 0; banner = nullptr; emgUp = false; counter = false; reacted = false; playerWon = false;
    newMatch(true);
  }

  void onEvent(const Event &e) override {
    if (gameIsOver()) return;
    if (e.key == K_UP && e.type == EV_PRESS) playerAct(1, 1);
    if (e.key == K_OK && e.type == EV_PRESS) playerAct(2, 1);
  }

  void update(float dt) override {
    for (auto &s : sp) if (s.life > 0) { s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 120 * dt; s.life -= dt; }
    crowd = max(0.0f, crowd - dt * 0.35f);
    bannerT += dt;
    phT += dt;
    if (gameIsOver()) { pl.t += dt; cpu.t += dt; cpu.bob += dt * 7; return; }

    switch (phase) {
      case PH_INTRO:
        pl.t += dt; cpu.t += dt; pl.bob += dt * 7.5f; cpu.bob += dt * 7.5f;
        if (phT > 2.6f) { phase = PH_FIGHT; phT = 0; showBanner("BOJ!"); gTone(1760, 120, 50); }
        return;
      case PH_KO:
        stepBoxer(pl, cpu, dt); stepBoxer(cpu, pl, dt);
        if (phT > 2.8f) {
          if (pl.st == B_KO) { gameOver(wins, "K.O.!"); return; }
          wins++;
          gSfxLevel();
          newMatch(false);
        }
        return;
      case PH_ROUNDEND:
        pl.t += dt; cpu.t += dt;
        if (phT > 1.8f) {
          round++;
          pl.hp = min(pl.hpMax, pl.hp + 12);
          cpu.hp = min(cpu.hpMax, cpu.hp + 12);
          startRound();
        }
        return;
      case PH_DECISION:
        pl.t += dt; cpu.t += dt;
        if (phT > 2.6f) {
          if (!playerWon) { gameOver(wins, "Prohra na body"); return; }
          wins++;
          gSfxLevel();
          newMatch(false);
        }
        return;
    }

    // ---------------- boj
    roundT -= dt;
    if (roundT <= 0) {
      roundT = 0;
      static const Note BELL[] = {{1568, 120}, {0, 60}, {1568, 220}};
      gMelody(BELL, 3, 50);
      if (round >= 3) {
        playerWon = pl.hp / pl.hpMax > cpu.hp / cpu.hpMax;
        setState(playerWon ? pl : cpu, B_WIN);
        phase = PH_DECISION; phT = 0;
        showBanner(playerWon ? "VÝHRA NA BODY" : "PROHRA NA BODY");
      } else { phase = PH_ROUNDEND; phT = 0; showBanner("KONEC KOLA"); }
      return;
    }

    // EMG hák: zatnutí spustí hák, síla podle vrcholu během nápřahu
    if (hookMode == 1) {
      float e = gEmg();
      if (!emgUp && e > 0.5f) { emgUp = true; emgPeak = e; playerAct(2, clampf(0.6f + 0.6f * e, 0.6f, 1.6f)); }
      else if (emgUp && e < 0.3f) emgUp = false;
      if (emgUp && pl.st == B_HOOK && pl.t < HOOK_HIT && e > emgPeak) { emgPeak = e; pl.power = clampf(0.6f + 0.6f * e, 0.6f, 1.6f); }
    }
    // kryt
    bool guard = gHeld(K_DOWN);
    if (guard && pl.st == B_IDLE) setState(pl, B_BLOCK);
    if (!guard && pl.st == B_BLOCK) setState(pl, B_IDLE);
    // zásobník vstupu (úder zmáčknutý těsně před koncem jiného)
    if (bufT > 0) {
      bufT -= dt;
      if (pl.st == B_IDLE) { uint8_t a = bufAct; bufT = 0; if (a == 1) startJab(pl); else startHook(pl, bufPow); }
    }
    // pohyb hráče
    if (pl.st == B_IDLE || pl.st == B_BLOCK) {
      if (gHasImu()) pl.x += gTiltX(20) * 34 * dt;
      else {
        float d = cpu.x - pl.x;
        if (d > 25) pl.x += 16 * dt;
        else if (d < 19) pl.x -= 12 * dt;
      }
    }
    stepBoxer(pl, cpu, dt);
    stepBoxer(cpu, pl, dt);
    aiStep(dt);
    // hranice ringu a minimální vzdálenost
    pl.x = clampf(pl.x, 12, 116);
    cpu.x = clampf(cpu.x, 12, 116);
    if (cpu.x - pl.x < 17) {
      float c = (cpu.x + pl.x) * 0.5f;
      pl.x = c - 8.5f; cpu.x = c + 8.5f;
      if (pl.x < 12) { pl.x = 12; cpu.x = 29; }
      if (cpu.x > 116) { cpu.x = 116; pl.x = 99; }
    }
    // LED = zdraví hráče
    float f = pl.hp / pl.hpMax;
    uint32_t c = rgbLerp(0xFF0000, 0x00FF00, f);
    if (pl.st == B_DIZZY && ((millis() / 120) & 1)) c = 0xFFC000;
    gLedsBar(f, c, 0.02f);
  }

  void drawHpBar(int x, int w, float frac, bool rightAlign, float flash) {
    u8g2.drawFrame(x, 0, w, 6);
    int fw = (int)((w - 2) * clampf(frac, 0, 1) + 0.5f);
    if (fw > 0) {
      if (rightAlign) u8g2.drawBox(x + w - 1 - fw, 1, fw, 4);
      else u8g2.drawBox(x + 1, 1, fw, 4);
    }
    if (flash > 0) { u8g2.setDrawColor(2); u8g2.drawBox(x, 0, w, 6); u8g2.setDrawColor(1); }
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    // ---------------- obecenstvo
    for (int i = 0; i < 19; i++) {
      int hx = 4 + i * 7 + ox;
      float jump = crowd * fabsf(sinf(millis() / 110.0f + i * 1.7f)) * 3;
      int hy = 18 - lroundf(jump) + ((i * 5) % 3) + oy;
      CIRC(hx, hy, 2);
      HL(hx - 3, hx + 3, hy + 4);
      if (crowd > 0.5f && (i % 3) == 0) { P(hx - 3, hy - 1 - lroundf(jump)); P(hx + 3, hy - 1 - lroundf(jump)); }   // ruce nahoře
    }
    // ---------------- ring: sloupky, lana, podlaha
    for (int yy = 26; yy <= FLOOR_Y; yy++) { P(1 + ox, yy + oy); P(2 + ox, yy + oy); P(125 + ox, yy + oy); P(126 + ox, yy + oy); }
    for (int r = 0; r < 3; r++) {
      int ry = 28 + r * 6 + oy;
      for (int xx = 3; xx < 125; xx += 2) P(xx + ox, ry);
    }
    HL(0, 127, FLOOR_Y + 1 + oy);
    for (int xx = 0; xx < 128; xx++) if (((xx + 1) & 3) == 0) P(xx, FLOOR_Y + 3 + oy);

    // ---------------- boxeři (zezadu napřed ten, kdo neútočí)
    bool cpuFront = cpu.st == B_JAB || cpu.st == B_HOOK;
    if (cpuFront) { drawBoxer(pl, ox, oy, false); drawBoxer(cpu, ox, oy, true); }
    else { drawBoxer(cpu, ox, oy, true); drawBoxer(pl, ox, oy, false); }

    // ---------------- jiskry
    for (auto &s : sp) if (s.life > 0) {
      int x = lroundf(s.x) + ox, y = lroundf(s.y) + oy;
      P(x, y);
      if (s.life > 0.2f) { P(x + 1, y); P(x, y + 1); }
    }

    // ---------------- HUD
    u8g2.setDrawColor(0);
    u8g2.drawBox(0, 0, 128, 13);
    u8g2.setDrawColor(1);
    drawHpBar(0, 50, pl.hp / pl.hpMax, false, pl.flash);
    drawHpBar(78, 50, cpu.hp / cpu.hpMax, true, cpu.flash);
    char b[24];
    snprintf(b, sizeof(b), "%d", (int)ceilf(roundT));
    u8g2.setFont(FONT_TINY);
    textC(64, 6, b);
    for (int r = 0; r < 3; r++) {
      int cx = 59 + r * 5;
      if (r < round) u8g2.drawBox(cx - 1, 8, 3, 3); else u8g2.drawFrame(cx - 1, 8, 3, 3);
    }
    u8g2.drawUTF8(0, 12, "TY");
    textR(127, 12, foeName);

    // ---------------- nápisy
    if (phase == PH_INTRO) {
      if (phT < 1.4f) {
        float k = easeOutBack(min(1.0f, phT / 0.4f));
        int y = lroundf(lerpf(-10, 28, k));
        gPanel(14, y - 10, 100, 22);
        u8g2.setFont(FONT_TINY);
        snprintf(b, sizeof(b), "%lu. SOUPEŘ", (unsigned long)(wins + 1));
        if (round == 1) textC(64, y - 3, b); else textC(64, y - 3, "PŘIPRAV SE");
        u8g2.setFont(FONT_BOLD);
        textC(64, y + 8, foeName);
      } else {
        float k = easeOutBack(min(1.0f, (phT - 1.4f) / 0.35f));
        int y = lroundf(lerpf(-10, 34, k));
        snprintf(b, sizeof(b), "%u. KOLO", round);
        gPanel(30, y - 13, 68, 18);
        u8g2.setFont(FONT_BOLD);
        textC(64, y, b);
      }
    }
    if (banner && phase != PH_INTRO) {
      float life = (phase == PH_FIGHT) ? 0.6f : 3.0f;
      if (bannerT < life) {
        float k = easeOutBack(min(1.0f, bannerT / 0.3f));
        int y = lroundf(lerpf(-12, phase == PH_FIGHT ? 27 : 36, k));
        u8g2.setFont(FONT_BIG);
        int w = textW(banner) + 10;
        if (w > 124) { u8g2.setFont(FONT_BOLD); w = textW(banner) + 10; }
        gPanel(64 - w / 2, y - 16, w, 21);
        textC(64, y, banner);
      }
    }
    if (phase == PH_FIGHT && pl.st == B_DIZZY) { u8g2.setFont(FONT_TINY); if ((millis() / 200) & 1) textC(64, 21, "OMRÁČEN!"); }
  }
};

GRing inst;

}  // namespace

Game &G_RING = inst;
