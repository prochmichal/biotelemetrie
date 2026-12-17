// =====================================================================
//  game_had.cpp – Had: náklonem desky řiď hada, sbírej jídlo, nenaraz.
//
//  Hřiště 31x13 políček po 4 px. Směr určuje převažující osa náklonu
//  (nad ~0,35 = asi 9°): nakloň doprava = had zatočí doprava, horní okraj
//  k sobě = dolů. Do protisměru zatočit nejde; zamýšlený směr ukazuje
//  šipka u hlavy. Jídlo prodlouží hada a zrychlí ho, občas se na chvíli
//  objeví blikající bonus. Každých 5 jídel nová úroveň s jinými zdmi,
//  na některých se dá projít okrajem na druhou stranu (čárkovaný okraj).
//  Držený dotyk = zrychlení, jídlo snědené ve zrychlení má dvojnásobek bodů.
// =====================================================================
#include "games.h"

namespace {

const int GRID_W = 31, GRID_H = 13;
const int CELL = 4;
const int ORG_X = 2, ORG_Y = 10;            // levý horní roh hřiště [px]
const int MAX_LEN = GRID_W * GRID_H;
const int FOODS_PER_LEVEL = 5;
const int GROW_FOOD = 2, GROW_BONUS = 1;
const float TILT_DEG = 20.0f;               // gTilt(20): 0,35 ~ 9° náklonu
const float TILT_THR = 0.35f;
const float STEP_START = 0.17f;             // interval kroku na 1. úrovni [s]
const float STEP_MIN = 0.065f;
const float BOOST_MIN = 0.045f;             // zrychlení: nejvýš ~1 krok na snímek (25 fps)
const float BONUS_TIME = 6.0f;
const int CARRY_MAX = 40;                   // délka, kterou had přenese do další úrovně
const int RING = 404;                       // kruhová paměť směrů hada (násobek 4, > MAX_LEN)

const int8_t DIR_X[4] = {0, 1, 0, -1}, DIR_Y[4] = {-1, 0, 1, 0};   // nahoru, doprava, dolů, doleva

struct WallRect { int8_t x, y, w, h; };
struct LevelDef { const char *name; bool wrap; uint8_t n; WallRect r[14]; };
const LevelDef LEVEL_DEFS[] = {
  {"Louka", false, 0, {}},
  {"Ploty", true, 2, {{6, 3, 19, 1}, {6, 9, 19, 1}}},
  {"Sloupy", false, 5, {{6, 2, 2, 2}, {23, 2, 2, 2}, {6, 9, 2, 2}, {23, 9, 2, 2}, {14, 5, 3, 3}}},
  {"Kříž", true, 4, {{15, 0, 1, 4}, {15, 9, 1, 4}, {3, 6, 8, 1}, {20, 6, 8, 1}}},
  {"Komory", false, 4, {{10, 0, 1, 4}, {10, 9, 1, 4}, {20, 0, 1, 4}, {20, 9, 1, 4}}},
  {"Zuby", true, 5, {{4, 0, 1, 5}, {10, 8, 1, 5}, {16, 0, 1, 5}, {22, 8, 1, 5}, {28, 0, 1, 5}}},
  {"Spirála", false, 5, {{4, 2, 22, 1}, {25, 3, 1, 7}, {8, 10, 18, 1}, {8, 6, 1, 4}, {8, 6, 12, 1}}},
  {"Klec", true, 14, {{10, 3, 11, 1}, {10, 9, 11, 1}, {10, 4, 1, 1}, {10, 8, 1, 1}, {20, 4, 1, 1}, {20, 8, 1, 1},
                      {1, 1, 4, 1}, {1, 2, 1, 2}, {26, 1, 4, 1}, {29, 2, 1, 2},
                      {1, 11, 4, 1}, {1, 9, 1, 2}, {26, 11, 4, 1}, {29, 9, 1, 2}}},
};
const int NLEVEL_DEFS = sizeof(LEVEL_DEFS) / sizeof(LEVEL_DEFS[0]);

// Úsporná paměť (statická RAM je na ESP32 vzácná): tělo hada = jen 2bitové směry
// kroků v kruhové paměti (pozice článků se dopočítají od hlavy), obsazená políčka
// a zdi jako bitové mapy. Celkem ~200 B.
uint8_t moveDirs[RING / 4];                 // směr, kterým hlava přišla v kroku k
uint8_t occBits[(MAX_LEN + 7) / 8];
uint8_t wallBits[(MAX_LEN + 7) / 8];

inline bool getBit(const uint8_t *b, int x, int y) { int i = y * GRID_W + x; return b[i >> 3] & (1 << (i & 7)); }
inline void setBit(uint8_t *b, int x, int y, bool v) {
  int i = y * GRID_W + x;
  if (v) b[i >> 3] |= 1 << (i & 7); else b[i >> 3] &= ~(1 << (i & 7));
}
inline bool isWall(int x, int y) { return getBit(wallBits, x, y); }
inline bool isOcc(int x, int y) { return getBit(occBits, x, y); }
inline int ringDir(uint32_t k) { k %= RING; return (moveDirs[k >> 2] >> ((k & 3) * 2)) & 3; }
inline void setRingDir(uint32_t k, int d) {
  k %= RING;
  int sh = (k & 3) * 2;
  moveDirs[k >> 2] = (moveDirs[k >> 2] & ~(3 << sh)) | (d << sh);
}

inline void px(int x, int y) { if ((unsigned)x < 128 && (unsigned)y < 64) u8g2.drawPixel(x, y); }
inline int cellX(int x) { return ORG_X + x * CELL; }
inline int cellY(int y) { return ORG_Y + y * CELL; }

// článek hada (3x3) s můstkem k sousedovi (dir = směr k sousedovi, -1 = žádný)
void drawSegAt(int x, int y, int toDir, bool dark) {
  fillRectS(x, y, 3, 3);
  if (toDir == 1) fillRectS(x + 3, y, 1, 3);
  else if (toDir == 2) fillRectS(x, y + 3, 3, 1);
  else if (toDir == 3) fillRectS(x - 1, y, 1, 3);
  else if (toDir == 0) fillRectS(x, y - 1, 3, 1);
  if (dark) { u8g2.setDrawColor(0); px(x + 1, y + 1); u8g2.setDrawColor(1); }
}
// hlava 3x3 + čumák, oči podle směru
void drawHeadAt(int x, int y, int dir, bool tongue) {
  fillRectS(x, y, 3, 3);
  int fx = x + 1 + DIR_X[dir] * 2, fy = y + 1 + DIR_Y[dir] * 2;     // čumák
  px(fx, fy);
  u8g2.setDrawColor(0);
  if (dir == 1 || dir == 3) { px(x + 1 + DIR_X[dir], y); px(x + 1 + DIR_X[dir], y + 2); }
  else { px(x, y + 1 + DIR_Y[dir]); px(x + 2, y + 1 + DIR_Y[dir]); }
  u8g2.setDrawColor(1);
  if (tongue) {
    int tx = fx + DIR_X[dir], ty = fy + DIR_Y[dir];
    px(tx, ty);
    px(tx + DIR_X[dir] + DIR_Y[dir], ty + DIR_Y[dir] + DIR_X[dir]);
    px(tx + DIR_X[dir] - DIR_Y[dir], ty + DIR_Y[dir] - DIR_X[dir]);
  }
}
void drawApple(int x, int y, bool pulse) {
  if (pulse) { fillRectS(x, y + 1, 3, 2); px(x + 1, y + 3); px(x + 1, y); }
  else { fillRectS(x, y + 1, 3, 2); px(x + 1, y); px(x + 2, y - 1); }
}

class GHad : public Game {
  enum : uint8_t { ST_START = 0, ST_RUN, ST_LEVELUP, ST_DYING };
  uint8_t opt = 0;
  uint8_t st = ST_START;
  float stT = 0;
  int level = 1, len = 1, growPending = 0, eatenLvl = 0;
  int headX = 0, headY = 0, tailX = 0, tailY = 0;
  uint32_t stepK = 0;
  uint32_t score = 0;
  int dir = 1, lastDir = 1, want = -1;
  int8_t turnQ[2];
  int nTurn = 0;
  float acc = 0;
  int foodX = 0, foodY = 0;
  int bonusX = 0, bonusY = 0;
  float bonusT = 0;
  bool boost = false;
  int8_t popX = 0, popY = 0;
  float popT = 0;
  int popVal = 0;
  int deathX = 0, deathY = 0;
  bool overCalled = false;

  bool buttons() const { return opt == 1 || !gHasImu(); }
  const LevelDef &def() const { return LEVEL_DEFS[(level - 1) % NLEVEL_DEFS]; }
  void wrapPos(int &x, int &y) const { x = (x + GRID_W) % GRID_W; y = (y + GRID_H) % GRID_H; }
  float stepInterval() const {
    float b = max(STEP_MIN, STEP_START * powf(0.93f, (float)(level - 1)));
    return max(STEP_MIN, b * powf(0.97f, (float)eatenLvl));
  }

  // ------------------------------------------------------------ úroveň
  void setupLevel(int carry) {
    memset(wallBits, 0, sizeof(wallBits));
    memset(occBits, 0, sizeof(occBits));
    const LevelDef &d = def();
    for (int i = 0; i < d.n; i++) {
      const WallRect &r = d.r[i];
      for (int y = r.y; y < r.y + r.h; y++)
        for (int x = r.x; x < r.x + r.w; x++)
          if (x >= 0 && y >= 0 && x < GRID_W && y < GRID_H) setBit(wallBits, x, y, true);
    }
    // start: volná řada, had vyleze z jednoho políčka a míří doprava
    static const int8_t ROW_ORDER[] = {6, 7, 5, 8, 4, 9, 3, 10, 2, 11, 1};
    int sx = 3, sy = 6;
    bool found = false;
    for (int8_t ry : ROW_ORDER) {
      for (int c = 5; c <= 14 && !found; c++) {
        bool ok = true;
        for (int k = -2; k <= 10 && ok; k++) if (c + k < 0 || c + k >= GRID_W || isWall(c + k, ry)) ok = false;
        if (ok) { sx = c; sy = ry; found = true; }
      }
      if (found) break;
    }
    len = 1;
    headX = tailX = sx; headY = tailY = sy;
    stepK = RING * 1000u;                    // dost velký základ, aby k - i nikdy nepodteklo
    setRingDir(stepK, 1);
    setBit(occBits, sx, sy, true);
    growPending = max(3, min(carry, CARRY_MAX)) - 1;
    dir = lastDir = 1; want = -1; nTurn = 0;
    acc = 0;
    eatenLvl = 0;
    bonusT = 0;
    placeFood();
    st = ST_START; stT = 0;
  }

  bool cellFree(int x, int y) const {
    if (isWall(x, y) || isOcc(x, y)) return false;
    if (bonusT > 0 && x == bonusX && y == bonusY) return false;
    if (x == foodX && y == foodY) return false;
    // ne těsně před hlavou
    for (int k = 1; k <= 3; k++) if (x == headX + DIR_X[dir] * k && y == headY + DIR_Y[dir] * k) return false;
    return true;
  }
  bool randomFree(int &ox, int &oy) {
    for (int i = 0; i < 300; i++) {
      int x = gRand(GRID_W), y = gRand(GRID_H);
      if (cellFree(x, y)) { ox = x; oy = y; return true; }
    }
    for (int y = 0; y < GRID_H; y++)
      for (int x = 0; x < GRID_W; x++) if (cellFree(x, y)) { ox = x; oy = y; return true; }
    return false;
  }
  void placeFood() {
    foodX = foodY = -1;
    int x, y;
    if (randomFree(x, y)) { foodX = x; foodY = y; }
  }

  // ------------------------------------------------------------ pohyb
  void readTilt() {
    float tx = gTiltX(TILT_DEG), ty = gTiltY(TILT_DEG);
    want = -1;
    if (fabsf(tx) >= fabsf(ty)) { if (fabsf(tx) > TILT_THR) want = tx > 0 ? 1 : 3; }
    else if (fabsf(ty) > TILT_THR) want = ty > 0 ? 2 : 0;
  }

  void die(int x, int y) {
    st = ST_DYING; stT = 0;
    deathX = x; deathY = y;
    static const Note DEATH[] = {{740, 70}, {622, 70}, {523, 80}, {392, 90}, {262, 200}};
    gMelody(DEATH, 5, 50);
    gVibe(300);
    gShake(300, 2);
    ledsFlash(0xFF0000, 450);
  }

  void step() {
    // směr
    int nd = dir;
    if (buttons()) {
      if (nTurn > 0) {
        nd = (dir + (turnQ[0] > 0 ? 1 : 3)) & 3;
        turnQ[0] = turnQ[1];
        nTurn--;
      }
    } else if (want >= 0 && want != ((dir + 2) & 3)) nd = want;
    if (nd != dir) gTone(1500, 8, 18);
    lastDir = dir;
    dir = nd;
    int nx = headX + DIR_X[dir], ny = headY + DIR_Y[dir];
    if (def().wrap) wrapPos(nx, ny);
    else if (nx < 0 || ny < 0 || nx >= GRID_W || ny >= GRID_H) { die(nx, ny); return; }
    if (isWall(nx, ny)) { die(nx, ny); return; }
    bool grow = growPending > 0;
    if (isOcc(nx, ny) && !(nx == tailX && ny == tailY && !grow)) { die(nx, ny); return; }
    uint32_t nk = stepK + 1;
    setRingDir(nk, dir);
    if (grow) { growPending--; len++; }
    else {                                   // ocas se posune o článek dál
      setBit(occBits, tailX, tailY, false);
      int td = ringDir(nk - len + 1);
      tailX += DIR_X[td]; tailY += DIR_Y[td];
      if (def().wrap) wrapPos(tailX, tailY);
    }
    stepK = nk;
    headX = nx; headY = ny;
    setBit(occBits, nx, ny, true);
    // jídlo
    if (nx == foodX && ny == foodY) {
      int pts = (10 + 2 * (level - 1)) * (boost ? 2 : 1);
      score += pts;
      growPending += GROW_FOOD;
      eatenLvl++;
      gTone(boost ? 1760 : 1320, 35, 40);
      pop(nx, ny, pts);
      if (eatenLvl >= FOODS_PER_LEVEL) { levelUp(); return; }
      placeFood();
      if (bonusT <= 0 && gRand(100) < 35) {
        int x, y;
        if (randomFree(x, y)) { bonusX = x; bonusY = y; bonusT = BONUS_TIME; gTone(2093, 30, 30); }
      }
    } else if (bonusT > 0 && nx == bonusX && ny == bonusY) {
      int pts = (25 + 5 * level + (int)(bonusT * 5)) * (boost ? 2 : 1);
      score += pts;
      growPending += GROW_BONUS;
      bonusT = 0;
      gSfxCoin();
      ledsFlash(0xFFFF00, 200);
      pop(nx, ny, pts);
    }
  }
  void pop(int x, int y, int v) { popX = x; popY = y; popVal = v; popT = 0.8f; }

  void levelUp() {
    st = ST_LEVELUP; stT = 0;
    bonusT = 0;
    gSfxLevel();
    gVibe(80);
  }

  void leds() {
    if (st == ST_LEVELUP) { for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 600.0f + i * 0.2f, 1, 0.55f); return; }
    uint32_t c = boost ? 0x40FFD0 : 0x60FF60;
    gLedsBar(eatenLvl / (float)FOODS_PER_LEVEL, c, 0.03f);
    if (bonusT > 0 && (millis() / 150) % 2) ledBase[LED_COUNT - 1] = 0x806000;
  }

  // ------------------------------------------------------------ kreslení
  void drawWalls(int ox, int oy) {
    // zeď = šedá (šachovnice) s plným obrysem, aby se nepletla s hadem
    for (int y = 0; y < GRID_H; y++)
      for (int x = 0; x < GRID_W; x++) {
        if (!isWall(x, y)) continue;
        int wx = cellX(x) + ox, wy = cellY(y) + oy;
        bool rt = x + 1 < GRID_W && isWall(x + 1, y), dn = y + 1 < GRID_H && isWall(x, y + 1);
        bool lf = x > 0 && isWall(x - 1, y), up = y > 0 && isWall(x, y - 1);
        int w = rt ? 4 : 3, h = dn ? 4 : 3;
        for (int j = 0; j < h; j++)
          for (int i = 0; i < w; i++) if (((wx + i + wy + j) & 1) == 0) px(wx + i, wy + j);
        if (!up) for (int i = 0; i < w; i++) px(wx + i, wy);
        if (!dn) for (int i = 0; i < w; i++) px(wx + i, wy + 2);
        if (!lf) for (int j = 0; j < h; j++) px(wx, wy + j);
        if (!rt) for (int j = 0; j < h; j++) px(wx + 2, wy + j);
      }
    // okraj: plný = zeď, čárkovaný = průchozí
    if (def().wrap) {
      for (int x = ox; x < 128 + ox; x += 4) { px(x, 8 + oy); px(x + 1, 8 + oy); px(x, 63 + oy); px(x + 1, 63 + oy); }
      for (int y = 8; y < 64; y += 4) { px(ox, y + oy); px(ox, y + oy + 1); px(127 + ox, y + oy); px(127 + ox, y + oy + 1); }
    } else frameRectS(ox, 8 + oy, 128, 56);
  }

  // projde tělo od hlavy: fn(i, x, y, toDir) pro každý článek (toDir = směr k článku blíž hlavě)
  template <typename Fn> void walkBody(Fn fn) const {
    int x = headX, y = headY;
    for (int i = 0; i < len; i++) {
      fn(i, x, y, i ? ringDir(stepK - i + 1) : -1);
      int d = ringDir(stepK - i);
      x -= DIR_X[d]; y -= DIR_Y[d];
      if (def().wrap) wrapPos(x, y);
    }
  }

  void drawSnake(int ox, int oy, uint32_t t) {
    walkBody([&](int i, int cx, int cy, int d) {
      if (i == 0) return;
      int x = cellX(cx) + ox, y = cellY(cy) + oy;
      if (i == len - 1 && len > 2 && growPending == 0) {     // ocas: tenká špička
        for (int k = 0; k <= 2; k++) px(x + 1 + DIR_X[d] * k, y + 1 + DIR_Y[d] * k);
        if (DIR_X[d]) { px(x + 1 + DIR_X[d] * 2, y); px(x + 1 + DIR_X[d] * 2, y + 2); }
        else { px(x, y + 1 + DIR_Y[d] * 2); px(x + 2, y + 1 + DIR_Y[d] * 2); }
        return;
      }
      drawSegAt(x, y, d, (i % 3) == 0);
    });
    int hx = cellX(headX) + ox, hy = cellY(headY) + oy;
    bool tongue = st == ST_RUN && (t / 120) % 6 == 0;
    drawHeadAt(hx, hy, dir, tongue);
    // šipka zamýšleného směru
    int q = -1;
    if (buttons()) { if (nTurn > 0) q = (dir + (turnQ[0] > 0 ? 1 : 3)) & 3; }
    else if (want >= 0 && want != dir && want != ((dir + 2) & 3)) q = want;
    if (q >= 0 && st == ST_RUN) {
      int dx = DIR_X[q], dy = DIR_Y[q];
      int ax = hx + 1 + dx * 5, ay = hy + 1 + dy * 5;          // hrot "stříšky"
      px(ax, ay);
      for (int k = 1; k <= 2; k++) { px(ax - dx * k + dy * k, ay - dy * k + dx * k); px(ax - dx * k - dy * k, ay - dy * k - dx * k); }
    }
    // čáry rychlosti za hlavou
    if (boost && st == ST_RUN && (t / 80) % 2) {
      for (int k = -1; k <= 1; k += 2) {
        int bx = hx + 1 - DIR_X[dir] * 5 + DIR_Y[dir] * k * 3, by = hy + 1 - DIR_Y[dir] * 5 + DIR_X[dir] * k * 3;
        px(bx, by); px(bx - DIR_X[dir], by - DIR_Y[dir]);
      }
    }
  }

  // rozpad hada: každý článek letí po vlastní parabole (náhoda z hashe indexu, bez paměti)
  void drawDebris(float te, int ox, int oy) {
    float hx = cellX(deathX) + 1.5f, hy = cellY(deathY) + 1.5f;
    walkBody([&](int i, int cx, int cy, int) {
      uint32_t h = (uint32_t)(i + 1) * 2654435761u;
      h ^= h >> 15;
      float r1 = (h & 0xFF) / 255.0f, r2 = ((h >> 8) & 0xFF) / 255.0f, r3 = ((h >> 16) & 0xFF) / 255.0f;
      float x0 = cellX(cx) + 0.5f, y0 = cellY(cy) + 0.5f;
      float dx = x0 - hx, dy = y0 - hy, dd = sqrtf(dx * dx + dy * dy) + 4;
      float sp = (20 + 35 * r1) * (1.0f + 6.0f / dd);
      float vx = dx / dd * sp + (r2 - 0.5f) * 24, vy = dy / dd * sp - (25 + 30 * r3);
      int x = (int)lroundf(x0 + vx * te) + ox, y = (int)lroundf(y0 + vy * te + 75 * te * te) + oy;
      if (y > 66) return;
      int sz = i == 0 ? 3 : (r3 > 0.33f ? 2 : 1);
      fillRectS(x, y, sz, sz);
    });
  }

  void drawHud(uint32_t t) {
    u8g2.setFont(FONT_TINY);
    char b[16];
    snprintf(b, sizeof(b), "U%d", level);            // FONT_TINY nemá čárku nad Ú -> dokreslit
    u8g2.drawUTF8(0, 7, b);
    u8g2.drawPixel(2, 1); u8g2.drawPixel(3, 0);
    for (int i = 0; i < FOODS_PER_LEVEL; i++) {      // postup úrovně: jablíčka
      int x = 15 + i * 5;
      if (i < eatenLvl) { u8g2.drawBox(x, 3, 3, 3); u8g2.drawPixel(x + 1, 2); }
      else u8g2.drawPixel(x + 1, 4);
    }
    if (bonusT > 0) {                                // bonus: hvězdička + ubývající proužek
      int x = 44;
      if (bonusT > 1.5f || (t / 100) % 2) { u8g2.drawPixel(x + 2, 1); u8g2.drawHLine(x, 3, 5); u8g2.drawPixel(x + 2, 5); u8g2.drawVLine(x + 2, 2, 3); }
      u8g2.drawHLine(x + 7, 3, (int)ceilf(16 * bonusT / BONUS_TIME));
    }
    if (boost && st == ST_RUN) {
      u8g2.drawUTF8(70, 7, "»×2");
    }
    snprintf(b, sizeof(b), "%lu", (unsigned long)score);
    textR(127, 7, b);
  }

public:
  const char *name() const override { return "Had"; }
  const char *tagline() const override { return "náklonem řiď hada"; }
  const char *ctl1() const override { return buttons() ? KU " zatoč vlevo   " KD " vpravo" : "náklon = směr hada"; }
  const char *ctl2() const override { return KO " držet = rychle, body ×2"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0x60FF60; }
  const char *option() const override { return buttons() ? "řízení: tlačítka" : "řízení: náklon"; }
  void nextOption() override { if (gHasImu()) opt ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    // had krouží po obvodu kolem jablka
    static const int8_t LOOP[][2] = {{1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 1}, {6, 2}, {6, 3}, {6, 4}, {6, 5}, {6, 6},
                                     {5, 6}, {4, 6}, {3, 6}, {2, 6}, {1, 6}, {1, 5}, {1, 4}, {1, 3}, {1, 2}};
    const int loopN = sizeof(LOOP) / sizeof(LOOP[0]), snakeN = 11;
    int hp = (int)((t / 160) % loopN);
    for (int i = snakeN - 1; i >= 1; i--) {
      int a = (hp - i + loopN) % loopN, b = (hp - i + 1 + loopN) % loopN;
      int d = -1;
      for (int k = 0; k < 4; k++) if (LOOP[a][0] + DIR_X[k] == LOOP[b][0] && LOOP[a][1] + DIR_Y[k] == LOOP[b][1]) d = k;
      int sx = x + LOOP[a][0] * 4, sy = y + LOOP[a][1] * 4;
      if (i == snakeN - 1) { fillRectS(sx + 1, sy + 1, 1, 1); fillRectS(sx + 1 + DIR_X[d], sy + 1 + DIR_Y[d], 1, 1); }
      else drawSegAt(sx, sy, d, i % 3 == 0);
    }
    int nh = (hp + 1) % loopN, hd = 1;
    for (int k = 0; k < 4; k++) if (LOOP[hp][0] + DIR_X[k] == LOOP[nh][0] && LOOP[hp][1] + DIR_Y[k] == LOOP[nh][1]) hd = k;
    drawHeadAt(x + LOOP[hp][0] * 4, y + LOOP[hp][1] * 4, hd, t && (t / 140) % 4 == 0);
    drawApple(x + 14, y + 14, t && (t / 300) % 2);
    if (t && (t / 250) % 2) { px(x + 20, y + 13); px(x + 11, y + 19); }
  }

  void start() override {
    level = 1; score = 0;
    popT = 0;
    overCalled = false;
    setupLevel(4);
  }

  void onEvent(const Event &e) override {
    if (gameIsOver() || !buttons()) return;
    if ((st == ST_RUN || st == ST_START) && e.type == EV_PRESS && (e.key == K_UP || e.key == K_DOWN) && nTurn < 2)
      turnQ[nTurn++] = e.key == K_UP ? -1 : 1;
  }

  void update(float dt) override {
    popT = max(0.0f, popT - dt);
    if (gameIsOver()) { stT += dt; gLedsFill(rgbScale(0xFF0000, 0.05f)); return; }
    stT += dt;
    if (!buttons()) readTilt();
    boost = gHeld(K_OK);
    switch (st) {
      case ST_START:
        if (stT > 1.3f) { st = ST_RUN; stT = 0; acc = 0; }
        break;
      case ST_RUN: {
        bonusT = max(0.0f, bonusT - dt);
        float iv = stepInterval();
        if (boost) iv = max(BOOST_MIN, iv * 0.5f);
        acc += dt;
        for (int k = 0; k < 3 && acc >= iv && st == ST_RUN; k++) { acc -= iv; step(); }
        if (acc > iv) acc = iv;
      } break;
      case ST_LEVELUP:
        if (stT > 1.1f) {
          int carry = len + growPending;
          level++;
          setupLevel(carry);
        }
        break;
      case ST_DYING:
        if (stT > 1.7f && !overCalled) { overCalled = true; gameOver(score, "Náraz!"); }
        break;
    }
    leds();
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    uint32_t t = millis();
    drawHud(t);
    drawWalls(ox, oy);
    if (foodX >= 0 && st != ST_LEVELUP) drawApple(cellX(foodX) + ox, cellY(foodY) + oy, (t / 300) % 2);
    if (bonusT > 0 && (bonusT > 2 || (t / 90) % 2)) {
      int x = cellX(bonusX) + 1 + ox, y = cellY(bonusY) + 1 + oy;
      px(x, y);
      if ((t / 180) % 2) { for (int k = 1; k <= 2; k++) { px(x - k, y); px(x + k, y); px(x, y - k); px(x, y + k); } }
      else { px(x - 1, y - 1); px(x + 1, y + 1); px(x - 1, y + 1); px(x + 1, y - 1); px(x, y - 1); px(x, y + 1); px(x - 1, y); px(x + 1, y); }
    }
    bool showSnake = true;
    if (st == ST_DYING) showSnake = stT < 0.6f && (int)(stT / 0.1f) % 2 == 0;
    if (st == ST_LEVELUP) showSnake = (int)(stT / 0.12f) % 2 == 0 || stT > 0.8f;
    if (showSnake) drawSnake(ox, oy, t);
    if (st == ST_DYING && stT < 0.6f && (t / 60) % 2) {            // záblesk v místě nárazu
      int x = cellX(deathX) + 1 + ox, y = cellY(deathY) + 1 + oy;
      for (int k = 0; k < 8; k++) {
        float a = k * PI / 4;
        px(x + (int)lroundf(cosf(a) * 4), y + (int)lroundf(sinf(a) * 4));
      }
    }
    if (st == ST_DYING && stT >= 0.6f) drawDebris(stT - 0.6f, ox, oy);
    if (popT > 0) {
      char b[16];
      snprintf(b, sizeof(b), "+%d", popVal);
      u8g2.setFont(FONT_TINY);
      int x = cellX(popX) + 1, y = cellY(popY) - 2 - (int)((0.8f - popT) * 10);
      int w = textW(b);
      x = max(1, min(127 - w, x - w / 2));
      y = max(14, y);
      u8g2.setDrawColor(0);
      u8g2.drawBox(x - 1, y - 6, w + 2, 7);
      u8g2.setDrawColor(1);
      u8g2.drawUTF8(x, y, b);
    }
    char b[40];
    if (st == ST_START && stT < 1.25f) {
      float k = easeOutBack(clampf(stT / 0.4f, 0, 1));
      int py = (int)lerpf(-26, 34, k);
      if (stT > 1.0f) py = (int)lerpf(34, 70, clampf((stT - 1.0f) / 0.25f, 0, 1));
      gPanel(20, py, 88, 23);
      u8g2.setFont(FONT_BOLD);
      snprintf(b, sizeof(b), "Úroveň %d", level);
      textC(64, py + 12, b);
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "%s%s", def().name, def().wrap ? " - okraj volný" : "");
      textC(64, py + 20, b);
    } else if (st == ST_LEVELUP && stT > 0.2f) {
      float k = easeOutBack(clampf((stT - 0.2f) / 0.4f, 0, 1));
      int py = (int)lerpf(-20, 24, k);
      gPanel(34, py, 60, 16);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 12, "Výborně!");
    }
  }
};

GHad inst;
}  // namespace

Game &G_HAD = inst;
