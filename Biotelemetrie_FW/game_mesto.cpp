// =====================================================================
//  game_mesto.cpp – Velkoměsto: noční 3D město (raycasting) z místa řidiče.
//  Rozvoz zásilek na čas, chodci, provoz, policejní honička.
//
//  Svět: mřížka 32x32 buněk (1 buňka ~ 6 m). Silnice jsou dvoupruhové
//  (řádky/sloupce s indexem 6k+1 a 6k+2), mezi nimi bloky 4x4 buněk
//  (budovy, parky, parkoviště). Okraj mapy tvoří souvislá řada budov.
//
//  Vykreslování jde přímo do bufferu U8g2 (stránky po 8 řádcích, LSB nahoře):
//   1) podlaha (floor casting): asfalt, přerušovaná čára, chodníky, přechody,
//   2) stěny: DDA paprsek pro každý sloupec, až 3 zásahy (vyšší budova za nižší),
//      okna podle výšky patra a hashe budovy, obrysy rohů a střech,
//   3) hvězdy a měsíc nad budovami, 4) sprity (chodci, auta, policie, stromy,
//      značka cíle) se z-bufferem po sloupcích, 5) kapota s tachometrem a HUD.
// =====================================================================
#include "games.h"

namespace {

// ------------------------------------------------------------ mapa
const int MW = 32, MH = 32;
enum : uint8_t { C_ROAD = 0, C_PARK, C_LOT, C_BLD };   // >= C_BLD = budova (pevná)
uint8_t cT[MH][MW];      // typ buňky
uint8_t cH[MH][MW];      // výška budovy [1/8 jednotky]
uint8_t cId[MH][MW];     // číslo budovy (vzor oken)
uint8_t cLit[MH][MW];    // rozsvícená okna [%]
uint8_t distF[MH][MW];   // BFS vzdálenost (v buňkách) od hráče, 255 = nedostupné

inline bool solid(int x, int y) { return x < 0 || y < 0 || x >= MW || y >= MH || cT[y][x] >= C_BLD; }
inline bool roadLine(int v) { int m = v % 6; return m == 1 || m == 2; }
inline uint32_t hsh(uint32_t a) {
  a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16;
  return a;
}
inline float wrapA(float a) {
  while (a > PI) a -= 2 * PI;
  while (a < -PI) a += 2 * PI;
  return a;
}

// ------------------------------------------------------------ vykreslování
int viewH = 54;                  // řádky 3D pohledu (z auta 0..53, pod tím kapota; za autem celý displej)
const int HOR0 = 25;             // horizont
const float PROJ = 97.0f;        // 64 / tan(FOV/2), FOV ~ 67°
const float PLANE = 64.0f / 97.0f;
const float CAMH_RIDIC = 0.22f;  // výška očí řidiče [jednotky]
const float CAMH_ZA = 0.62f;     // kamera za autem: nad střechou auta, pod okny domů
float camH = CAMH_RIDIC;         // výška kamery [jednotky]
float cpx = 0, cpy = 0;          // poloha kamery (z auta = poloha auta)
const float SW = 0.2f;           // šířka chodníku
float zbuf[128];
int8_t topY[128];
uint8_t *fb;
int hor = HOR0;
inline void pset(int x, int y) { fb[((y >> 3) << 7) + x] |= (uint8_t)(1u << (y & 7)); }
inline void pclr(int x, int y) { fb[((y >> 3) << 7) + x] &= (uint8_t)~(1u << (y & 7)); }

// ------------------------------------------------------------ sprity (' ' průhledné, '#' bílá, '.' černá)
const char *const PED_A[] = {
  "  ###  ",
  "  ###  ",
  "   #   ",
  " ##### ",
  "# ### #",
  "# ### #",
  "  ###  ",
  "  # #  ",
  " #   # ",
  " #   # ",
  "##   ##",
};
const char *const PED_B[] = {
  "  ###  ",
  "  ###  ",
  "   #   ",
  " ##### ",
  " ##### ",
  "# ### #",
  "  ###  ",
  "  # #  ",
  "  # #  ",
  "  # #  ",
  " ## ## ",
};
const char *const PED_DOWN[] = {
  "           ",
  "           ",
  "##  #####  ",
  "###########",
  "##  #   ## ",
};
const char *const CAR_R[] = {
  "   #########   ",
  "  #.........#  ",
  "  #.........#  ",
  " ############# ",
  "#.............#",
  "##..#######..##",
  "###############",
  " ##.........## ",
  " ##         ## ",
};
// vlastní auto zezadu (kamera za autem); B = brzdová světla
const char *const MOJE_A[] = {
  "     ###########     ",
  "    #...........#    ",
  "   #.............#   ",
  "   #.............#   ",
  "  #################  ",
  " #.................# ",
  "##.###.........###.##",
  "##.................##",
  "#####################",
  " ###.............### ",
  " ###             ### ",
};
const char *const MOJE_B[] = {
  "     ###########     ",
  "    #...........#    ",
  "   #.............#   ",
  "   #.............#   ",
  "  #################  ",
  " #.................# ",
  "######.........######",
  "######.........######",
  "#####################",
  " ###.............### ",
  " ###             ### ",
};
const char *const COP_A[] = {
  "    ###....    ",
  "   #########   ",
  "  #.........#  ",
  "  #.........#  ",
  " ############# ",
  "#.............#",
  "#.#########.#.#",
  "##..#######..##",
  "###############",
  " ##         ## ",
};
const char *const COP_B[] = {
  "    ....###    ",
  "   #########   ",
  "  #.........#  ",
  "  #.........#  ",
  " ############# ",
  "#.............#",
  "#.#########.#.#",
  "##..#######..##",
  "###############",
  " ##         ## ",
};
const char *const TREE[] = {
  "    ###    ",
  "  ##.#.##  ",
  " #.#.#.#.# ",
  "##.#.#.#.##",
  "#.#.#.#.#.#",
  "##.#.#.#.##",
  " #.#.#.#.# ",
  "  ##.#.##  ",
  "    ###    ",
  "     #     ",
  "     #     ",
  "     #     ",
  "    ###    ",
};

// ------------------------------------------------------------ objekty
struct Ped { uint8_t bx, by; float s, spd, down, x, y; };
struct Car { float x, y, spd, stop; int8_t dx, dy; };
struct Cop { bool on; float x, y, a; };
struct Tree { float x, y; };
struct Star { float az; uint8_t y; };
const int NPED = 14, NCAR = 6, NCOP = 2, MAXTREE = 30, NSTAR = 36;
Ped peds[NPED];
Car cars[NCAR];
Cop cops[NCOP];
Tree trees[MAXTREE];
int nTrees = 0;
Star stars[NSTAR];

struct Spr { float d, lat; uint8_t kind, frame; };   // kind: 0 chodec, 1 sražený, 2 auto, 3 policie, 4 strom
Spr spr[NPED + NCAR + NCOP + MAXTREE];

uint8_t ctlMode = 0;   // 0 náklon, 1 tlačítka (volba na úvodní kartě)
uint8_t viewMode = 0;  // 0 kamera za autem (zezadu shora), 1 z místa řidiče

void pedPos(Ped &p) {
  const float off = 0.11f, L = 4 + 2 * off;
  float X0 = p.bx - off, Y0 = p.by - off, X1 = p.bx + 4 + off, Y1 = p.by + 4 + off;
  float s = fmodf(p.s, 4 * L);
  if (s < 0) s += 4 * L;
  int side = (int)(s / L);
  float t = s - side * L;
  switch (side) {
    case 0: p.x = X0 + t; p.y = Y0; break;
    case 1: p.x = X1; p.y = Y0 + t; break;
    case 2: p.x = X1 - t; p.y = Y1; break;
    default: p.x = X0; p.y = Y1 - t; break;
  }
}

void bfs(int sx, int sy) {
  static int16_t q[MW * MH];
  memset(distF, 255, sizeof(distF));
  if (solid(sx, sy)) return;
  int h = 0, tl = 0;
  distF[sy][sx] = 0;
  q[tl++] = sy * MW + sx;
  static const int8_t DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
  while (h < tl) {
    int c = q[h++], x = c % MW, y = c / MW;
    uint8_t d = distF[y][x];
    if (d >= 250) continue;
    for (int k = 0; k < 4; k++) {
      int nx = x + DX[k], ny = y + DY[k];
      if (solid(nx, ny) || distF[ny][nx] != 255) continue;
      distF[ny][nx] = d + 1;
      q[tl++] = ny * MW + nx;
    }
  }
}

void genCity() {
  uint8_t nextId = 1;
  nTrees = 0;
  for (int y = 0; y < MH; y++)
    for (int x = 0; x < MW; x++) {
      cT[y][x] = C_ROAD; cH[y][x] = 0; cId[y][x] = 0; cLit[y][x] = 0;
      if (x == 0 || y == 0 || x == MW - 1 || y == MH - 1) {
        cT[y][x] = C_BLD;
        cH[y][x] = 24 + gRand(16);
        cId[y][x] = 200 + (x + y) % 40;
        cLit[y][x] = 30 + gRand(30);
      }
    }
  auto building = [&](int x0, int y0, int w, int h, float height) {
    uint8_t id = nextId++;
    uint8_t lit = 25 + gRand(40);
    for (int y = y0; y < y0 + h; y++)
      for (int x = x0; x < x0 + w; x++) {
        cT[y][x] = C_BLD; cH[y][x] = (uint8_t)(height * 8); cId[y][x] = id; cLit[y][x] = lit;
      }
  };
  int parks = 0, lots = 0;
  for (int by = 0; by < 5; by++)
    for (int bx = 0; bx < 5; bx++) {
      int x0 = 3 + bx * 6, y0 = 3 + by * 6;
      uint32_t r = gRand(100);
      bool startBlock = (by == 1 || by == 2) && bx == 1;   // výhled ze startu: budovy
      if (!startBlock && r < 14 && parks < 4) {
        parks++;
        for (int y = y0; y < y0 + 4; y++) for (int x = x0; x < x0 + 4; x++) cT[y][x] = C_PARK;
        int n = 4 + gRand(4);
        for (int i = 0; i < n && nTrees < MAXTREE; i++) {
          trees[nTrees].x = x0 + 0.5f + gRandf(0, 3);
          trees[nTrees].y = y0 + 0.5f + gRandf(0, 3);
          nTrees++;
        }
      } else if (!startBlock && r < 21 && lots < 2) {
        lots++;
        for (int y = y0; y < y0 + 4; y++) for (int x = x0; x < x0 + 4; x++) cT[y][x] = C_LOT;
      } else if (r < 40) {
        building(x0, y0, 4, 4, gRandf(3.5f, 6.0f));            // mrakodrap
      } else if (r < 72) {
        for (int k = 0; k < 4; k++)                             // čtyři domy 2x2
          building(x0 + (k & 1) * 2, y0 + (k >> 1) * 2, 2, 2, gRandf(1.1f, 3.0f));
      } else if (gRand(2)) {
        building(x0, y0, 4, 2, gRandf(1.4f, 3.6f));
        building(x0, y0 + 2, 4, 2, gRandf(1.4f, 3.6f));
      } else {
        building(x0, y0, 2, 4, gRandf(1.4f, 3.6f));
        building(x0 + 2, y0, 2, 4, gRandf(1.4f, 3.6f));
      }
    }
}

// ------------------------------------------------------------ kreslení spritu
void drawBmp(const char *const *rows, int bw, int bh, float depth, float lat, float wW, float wH, bool flip) {
  float sc = PROJ / depth;
  int cx = 64 + (int)lroundf(lat * sc);
  int sw = max(1, (int)(wW * sc)), sh = max(1, (int)(wH * sc));
  int yb = hor + (int)(camH * sc);
  int yt = yb - sh;
  int x0 = cx - sw / 2;
  int xa = max(0, x0), xb = min(127, x0 + sw - 1);
  int ya = max(0, yt), yc = min(viewH - 1, yb - 1);
  for (int sx = xa; sx <= xb; sx++) {
    if (depth >= zbuf[sx]) continue;
    int u = (sx - x0) * bw / sw;
    if (flip) u = bw - 1 - u;
    for (int sy = ya; sy <= yc; sy++) {
      int v = (sy - yt) * bh / sh;
      char c = rows[v][u];
      if (c == '#') pset(sx, sy);
      else if (c == '.') pclr(sx, sy);
    }
  }
}

void miniStar(int x, int y, bool fill) {
  static const uint8_t S[5] = {0b00100, 0b11111, 0b01110, 0b01110, 0b10001};
  static const uint8_t O[5] = {0b00100, 0b11011, 0b01010, 0b01010, 0b10001};
  const uint8_t *m = fill ? S : O;
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 5; i++)
      if (m[j] & (0x10 >> i)) u8g2.drawPixel(x + i, y + j);
}

// =====================================================================
class GMesto : public Game {
  // hráč
  float px = 10.5f, py = 14.5f, pa = 0, pv = 0;
  float chaseA = 0, pvPrev = 0;   // úhel kamery za autem (plynule dotáčí), rychlost z minulého snímku
  uint32_t money = 0;
  float shiftLeft = 180, introT = 0, tAnim = 0;
  // mise
  uint8_t phase = 0;           // 0 vyzvednout, 1 doručit
  float tx = 0, ty = 0, left = 0, limit = 0;
  int done = 0, missionD = 0;
  bool hasTarget = false;
  // policie
  uint8_t wanted = 0;
  float escapeT = 0, catchT = 0, copHitCd = 0, bumpCd = 0, sirenT = 0, bfsT = 0, squealT = 0, carHitCd = 0;
  bool sirenHi = false;
  // zprávy
  char msg[40] = "";
  float msgT = 0;
  float rewardT = 0;

  static const int INTRO_MS = 2300;

  void showMsg(const char *s, float t = 1.8f) { strncpy(msg, s, sizeof(msg) - 1); msg[sizeof(msg) - 1] = 0; msgT = t; }
  bool tiltMode() const { return ctlMode == 0 && gHasImu(); }

  bool blocked(float x, float y) const {
    const float R = 0.16f;
    return solid((int)(x - R), (int)(y - R)) || solid((int)(x + R), (int)(y - R)) ||
           solid((int)(x - R), (int)(y + R)) || solid((int)(x + R), (int)(y + R));
  }

  bool pickTarget(int minD, int maxD) {
    int n = 0, bx = -1, by = -1;
    for (int y = 1; y < MH - 1; y++)
      for (int x = 1; x < MW - 1; x++) {
        if (cT[y][x] != C_ROAD) continue;
        if (roadLine(x) && roadLine(y)) continue;          // ne na křižovatce
        uint8_t d = distF[y][x];
        if (d == 255 || d < minD || d > maxD) continue;
        n++;
        if (gRand(n) == 0) { bx = x; by = y; }
      }
    if (bx < 0) return false;
    tx = bx + 0.5f; ty = by + 0.5f;
    missionD = distF[by][bx];
    hasTarget = true;
    return true;
  }
  void newPickup() {
    phase = 0;
    if (!pickTarget(6, 16)) pickTarget(2, 40);
  }
  void onPickup() {
    phase = 1;
    bfs((int)px, (int)py);
    if (!pickTarget(11, 26)) pickTarget(4, 40);
    float k = max(0.68f, 1.0f - 0.035f * done);
    limit = left = (missionD / 2.2f + 7.0f) * k;
    gSfxCoin();
    gVibe(60);
    ledsFlash(0x00FF40, 300);
    showMsg("Zásilka naložena!", 1.6f);
  }
  void onDeliver() {
    uint32_t r = 60 + missionD * 8 + (uint32_t)(left * 7);
    r = (r + 5) / 10 * 10;
    money += r;
    done++;
    char b[40];
    snprintf(b, sizeof(b), "Doručeno! +%lu Kč", (unsigned long)r);
    showMsg(b, 2.0f);
    rewardT = 1.2f;
    gSfxLevel();
    gVibe(90);
    ledsFlash(0x00FF00, 500);
    newPickup();
  }
  void onLate() {
    showMsg("Pozdě! Zásilka propadla", 2.0f);
    gTone(330, 250, 50);
    gVibe(200);
    ledsFlash(0xFF2000, 400);
    newPickup();
  }

  void ensureCops() {
    int need = wanted >= 2 ? 2 : (wanted ? 1 : 0);
    for (int i = 0; i < NCOP; i++) {
      if (i >= need) { cops[i].on = false; continue; }
      if (cops[i].on) continue;
      // vyjede z místa 8-15 buněk daleko
      int n = 0, bx = -1, by = -1;
      for (int y = 1; y < MH - 1; y++)
        for (int x = 1; x < MW - 1; x++) {
          if (cT[y][x] != C_ROAD) continue;
          uint8_t d = distF[y][x];
          if (d == 255 || d < 10 || d > 18) continue;
          n++;
          if (gRand(n) == 0) { bx = x; by = y; }
        }
      if (bx < 0) { bx = 1; by = 1; }
      cops[i].on = true;
      cops[i].x = bx + 0.5f; cops[i].y = by + 0.5f; cops[i].a = 0;
    }
  }
  void addWanted(const char *why) {
    if (wanted < 3) wanted++;
    escapeT = 0;
    bfs((int)px, (int)py);
    ensureCops();
    char b[40];
    snprintf(b, sizeof(b), "%s Hledaný %d/3", why, wanted);
    if (textW(b) > 116) snprintf(b, sizeof(b), "Hledaný %d/3!", wanted);
    showMsg(b, 2.0f);
    gTone(1400, 90, 45);
  }

  void bump(float impact) {
    if (bumpCd > 0) return;
    bumpCd = 0.45f;
    if (impact > 2.6f) { gShake(260, 3); gVibe(140); gSfxHit(); ledsFlash(0xFF0000, 200); }
    else if (impact > 1.0f) { gShake(160, 1); gVibe(60); gTone(180, 50, 45); }
  }

  // ---------------------------------------------------------- NPC
  void updatePeds(float dt) {
    for (auto &p : peds) {
      if (p.down > 0) { p.down -= dt; continue; }
      p.s += p.spd * dt;
      pedPos(p);
      if (gameIsOver() || introT * 1000 < INTRO_MS) continue;
      float dx = p.x - px, dy = p.y - py;
      if (fabsf(pv) > 0.8f && dx * dx + dy * dy < 0.2f * 0.2f) {
        p.down = 4.0f;
        pv *= 0.6f;
        gSfxHit(); gVibe(150); gShake(300, 2);
        addWanted("Sražený chodec!");
      }
    }
  }
  void updateCars(float dt) {
    for (auto &c : cars) {
      if (c.stop > 0) { c.stop -= dt; continue; }
      // nenaráží zezadu do hráče
      float fx = px - c.x, fy = py - c.y;
      float fwd = fx * c.dx + fy * c.dy, lat = fabsf(-fx * c.dy + fy * c.dx);
      if (fwd > 0 && fwd < 0.9f && lat < 0.32f) continue;
      c.x += c.dx * c.spd * dt;
      c.y += c.dy * c.spd * dt;
      // otočka na konci silnice: přejede do protisměru
      if (c.dx > 0 && c.x > 29.5f) { c.dx = -1; c.y -= 1.0f; }
      else if (c.dx < 0 && c.x < 1.5f) { c.dx = 1; c.y += 1.0f; }
      else if (c.dy > 0 && c.y > 29.5f) { c.dy = -1; c.x += 1.0f; }
      else if (c.dy < 0 && c.y < 1.5f) { c.dy = 1; c.x -= 1.0f; }
    }
  }
  void spawnCar(Car &c) {
    int k = gRand(5);
    c.spd = gRandf(1.4f, 2.4f);
    c.stop = 0;
    if (gRand(2)) {          // vodorovná silnice
      bool east = gRand(2);
      c.dx = east ? 1 : -1; c.dy = 0;
      c.y = 6 * k + (east ? 2.5f : 1.5f);
      c.x = gRandf(2, 29);
    } else {
      bool south = gRand(2);
      c.dy = south ? 1 : -1; c.dx = 0;
      c.x = 6 * k + (south ? 1.5f : 2.5f);
      c.y = gRandf(2, 29);
    }
    // ne přímo u startu
    if (fabsf(c.x - px) < 3 && fabsf(c.y - py) < 3) c.x = fmodf(c.x + 12, 27) + 2;
  }

  void updateCops(float dt) {
    bool anyNear = false;
    for (auto &c : cops) {
      if (!c.on) continue;
      int cx = (int)c.x, cy = (int)c.y;
      float ddx = px - c.x, ddy = py - c.y;
      float d = sqrtf(ddx * ddx + ddy * ddy);
      uint8_t cd = (cx >= 0 && cy >= 0 && cx < MW && cy < MH) ? distF[cy][cx] : 255;
      float gx = px, gy = py;
      if (d > 1.4f && cd != 255 && cd > 1) {
        static const int8_t DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
        uint8_t best = cd;
        for (int k = 0; k < 4; k++) {
          int nx = cx + DX[k], ny = cy + DY[k];
          if (solid(nx, ny)) continue;
          if (distF[ny][nx] < best) { best = distF[ny][nx]; gx = nx + 0.5f; gy = ny + 0.5f; }
        }
      }
      float ang = atan2f(gy - c.y, gx - c.x);
      c.a += clampf(wrapA(ang - c.a), -7 * dt, 7 * dt);
      // policie je pomalejší než hráč (MAXV 4,2) – utéct se dá; když tě ztratí (daleko po silnici), hledá a zpomalí
      float spd = 2.4f + 0.2f * wanted + min(0.25f, done * 0.02f);
      if (cd != 255 && cd >= 9) spd *= 0.75f;
      if (d > 0.3f) { c.x += cosf(ang) * spd * dt; c.y += sinf(ang) * spd * dt; }
      // druhé policejní auto se nepřekrývá s prvním
      for (auto &o : cops) if (&o != &c && o.on) {
        float ox = c.x - o.x, oy = c.y - o.y, od = ox * ox + oy * oy;
        if (od < 0.3f * 0.3f && od > 1e-6f) { od = sqrtf(od); c.x += ox / od * (0.3f - od) * 0.5f; c.y += oy / od * (0.3f - od) * 0.5f; }
      }
      if (d < 0.34f && d > 1e-4f) {    // náraz – odstrčí hráče
        float nx = ddx / d, ny = ddy / d, push = 0.34f - d;
        if (!blocked(px + nx * push, py)) px += nx * push;
        if (!blocked(px, py + ny * push)) py += ny * push;
        if (fabsf(pv) > 1.6f && copHitCd <= 0) { copHitCd = 2.5f; bump(fabsf(pv)); addWanted("Náraz do policie!"); }
        pv *= 0.85f;
      }
      if (d < 0.55f && fabsf(pv) < 1.3f) anyNear = true;
    }
    if (anyNear) catchT += dt; else catchT = max(0.0f, catchT - 1.0f * dt);
    if (catchT > 2.0f) {
      pv = 0;
      gSfxBoom();
      gVibe(400);
      gShake(400, 2);
      gameOver(money, "Zatčen!");
      return;
    }
    // únik: všechna policejní auta daleko po silnici
    if (wanted) {
      bool far = true;
      for (auto &c : cops) {
        if (!c.on) continue;
        int cx = (int)c.x, cy = (int)c.y;
        uint8_t cd = (cx >= 0 && cy >= 0 && cx < MW && cy < MH) ? distF[cy][cx] : 255;
        if (cd < 8) far = false;
      }
      escapeT = far ? escapeT + dt : max(0.0f, escapeT - 0.5f * dt);   // přiblížení odpočet jen přibrzdí
      if (escapeT > 5.0f) {
        escapeT = 0;
        wanted--;
        ensureCops();
        showMsg(wanted ? "Hledanost klesla" : "Policie tě ztratila", 1.8f);
        if (!wanted) gSfxCoin();
      }
      // siréna
      float nearest = 99;
      for (auto &c : cops) if (c.on) nearest = min(nearest, sqrtf((c.x - px) * (c.x - px) + (c.y - py) * (c.y - py)));
      sirenT -= dt;
      if (sirenT <= 0 && nearest < 12) {
        sirenT = 0.38f;
        sirenHi = !sirenHi;
        gTone(sirenHi ? 980 : 740, 150, (uint8_t)(nearest < 5 ? 26 : 12));
      }
    }
  }

  // ---------------------------------------------------------- 3D scéna
  void renderScene(float camA) {
    fb = u8g2.getBufferPtr();
    float dx = cosf(camA), dy = sinf(camA);
    float plx = -dy * PLANE, ply = dx * PLANE;
    float rx0 = dx - plx, ry0 = dy - ply, rx1 = dx + plx, ry1 = dy + ply;

    // --- podlaha
    for (int y = hor + 1; y < viewH; y++) {
      float rowD = camH * PROJ / (y - hor);
      if (rowD > 15) continue;
      float stx = rowD * (rx1 - rx0) / 128.0f, sty = rowD * (ry1 - ry0) / 128.0f;
      float wx = cpx + rowD * rx0, wy = cpy + rowD * ry0;
      float lw = max(0.035f, rowD * 0.011f);
      bool nearRow = rowD < 7;
      for (int x = 0; x < 128; x++, wx += stx, wy += sty) {
        int cx = (int)wx, cy = (int)wy;
        if (wx < 0 || wy < 0 || cx >= MW || cy >= MH) continue;
        uint8_t t = cT[cy][cx];
        if (t >= C_BLD) continue;
        float fx = wx - cx, fy = wy - cy;
        bool on = false;
        if (t == C_PARK) {
          if (nearRow && (hsh((uint32_t)(int)(wx * 9) * 7919u + (uint32_t)(int)(wy * 9)) & 7) == 0) on = true;
        } else {
          float ed = 9;
          if (solid(cx - 1, cy)) ed = min(ed, fx);
          if (solid(cx + 1, cy)) ed = min(ed, 1 - fx);
          if (solid(cx, cy - 1)) ed = min(ed, fy);
          if (solid(cx, cy + 1)) ed = min(ed, 1 - fy);
          if (ed < SW) {
            if (SW - ed < lw) on = true;                      // obrubník
            else on = nearRow && gDither(x, y, 0.14f);        // chodník
          } else if (t == C_LOT) {
            if ((fx < lw || (fx > 0.5f && fx < 0.5f + lw)) && fy > 0.15f && fy < 0.85f) on = true;   // stání
          } else {
            bool hr = roadLine(cy), vr = roadLine(cx);
            if (hr && !vr) {
              float d = (cy % 6 == 1) ? 1 - fy : fy;
              if (d < lw * 0.8f && ((int)(wx * 2.0f) & 1)) on = true;      // přerušovaná čára
              int m = cx % 6;
              if ((m == 0 && fx > 0.6f && fx < 0.92f) || (m == 3 && fx > 0.08f && fx < 0.4f))
                if (((int)(wy * 7.0f)) & 1) on = true;                       // přechod
            } else if (vr && !hr) {
              float d = (cx % 6 == 1) ? 1 - fx : fx;
              if (d < lw * 0.8f && ((int)(wy * 2.0f) & 1)) on = true;
              int m = cy % 6;
              if ((m == 0 && fy > 0.6f && fy < 0.92f) || (m == 3 && fy > 0.08f && fy < 0.4f))
                if (((int)(wx * 7.0f)) & 1) on = true;
            }
          }
        }
        if (on) pset(x, y);
      }
    }

    // --- stěny
    struct Hit { float d, u; float h; int8_t mx, my; uint8_t side; };
    uint32_t tsec = millis() / 3000;
    for (int x = 0; x < 128; x++) {
      float camX = (x + 0.5f) / 64.0f - 1.0f;
      float rdx = dx + plx * camX, rdy = dy + ply * camX;
      int mx = (int)cpx, my = (int)cpy;
      float ddx = rdx == 0 ? 1e30f : fabsf(1.0f / rdx), ddy = rdy == 0 ? 1e30f : fabsf(1.0f / rdy);
      int stx, sty;
      float sdx, sdy;
      if (rdx < 0) { stx = -1; sdx = (cpx - mx) * ddx; } else { stx = 1; sdx = (mx + 1.0f - cpx) * ddx; }
      if (rdy < 0) { sty = -1; sdy = (cpy - my) * ddy; } else { sty = 1; sdy = (my + 1.0f - cpy) * ddy; }
      Hit hits[3];
      int nh = 0;
      float maxH = 0;
      for (int i = 0; i < 80; i++) {
        uint8_t side;
        float perp;
        if (sdx < sdy) { perp = sdx; sdx += ddx; mx += stx; side = 0; }
        else { perp = sdy; sdy += ddy; my += sty; side = 1; }
        if (mx < 0 || my < 0 || mx >= MW || my >= MH || perp > 22) break;
        if (cT[my][mx] < C_BLD) continue;
        float h = cH[my][mx] / 8.0f;
        if (h > maxH + 0.05f) {
          float u = side == 0 ? cpy + perp * rdy : cpx + perp * rdx;
          u -= floorf(u);
          hits[nh].d = max(0.05f, perp); hits[nh].u = u; hits[nh].h = h;
          hits[nh].mx = mx; hits[nh].my = my; hits[nh].side = side;
          nh++;
          maxH = h;
          if (nh == 3 || h >= 5.5f) break;
        }
      }
      zbuf[x] = nh ? hits[0].d : 99.0f;
      int top = hor;
      for (int k = nh - 1; k >= 0; k--) {
        const Hit &H = hits[k];
        float sc = PROJ / H.d;
        int yb = hor + (int)(camH * sc);
        int yt = hor - (int)((H.h - camH) * sc);
        if (yt < top) top = yt;
        int y0 = max(0, yt), y1 = min(viewH - 1, yb);
        for (int y = y0; y <= y1; y++) pclr(x, y);
        if (yt >= 0 && yt < viewH) pset(x, yt);                    // střecha
        if (yb >= 0 && yb < viewH && H.d < 9) pset(x, yb);         // pata domu
        // roh budovy: svislá hrana
        float ew = max(0.025f, H.d * 0.011f);
        bool edge = false;
        if (H.u < ew || H.u > 1 - ew) {
          int nx = H.mx, ny = H.my;
          if (H.side == 0) ny += H.u < 0.5f ? -1 : 1; else nx += H.u < 0.5f ? -1 : 1;
          edge = !solid(nx, ny) || cId[ny][nx] != cId[H.my][H.mx];
        }
        if (edge) { for (int y = y0; y <= y1; y++) pset(x, y); continue; }
        // okna: 3 na šířku buňky, patro = 0,3 jednotky. Rozsvícená okna plná, zhasnutá
        // zblízka jako rámečky; zblízka i tečkované čáry pater, ať stěna není jen černá
        float wu = H.u * 3.0f;
        int wi = (int)wu;
        float fu = wu - wi;
        bool near = H.d < 4.5f;
        bool winCol = fu >= 0.26f && fu <= 0.74f;
        if (!winCol && !near) continue;
        // (pokračuje i pro sloupce mimo okna kvůli čarám pater a omítce)
        float pxU = H.d * 3.0f / PROJ;                   // šířka pixelu v jednotkách okna
        float pxV = H.d / (PROJ * 0.3f);                 // výška pixelu v jednotkách patra
        bool frameCol = winCol && (fu - 0.26f < pxU || 0.74f - fu < pxU);
        uint8_t id = cId[H.my][H.mx], lit = cLit[H.my][H.mx];
        bool far = H.d > 8;
        int ya = max(y0, yt + 2), yz = min(y1, yb - 1);
        bool close = H.d < 1.3f;
        for (int y = ya; y <= yz; y++) {
          if (close && gDither(x + H.side, y, 0.07f)) pset(x, y);
          float v = camH + (hor - y) / sc;
          float fl = v / 0.3f;
          int fi = (int)fl;
          float fv = fl - fi;
          if (near && fi > 0 && fv < pxV && ((x + y) & 1)) { pset(x, y); continue; }   // čára patra
          if (!winCol) continue;
          if (fi == 0) {                                         // přízemí: výloha
            if ((id % 3) == 0 && fv > 0.25f && fv < 0.8f && gDither(x, y, 0.5f)) pset(x, y);
            continue;
          }
          if (fv < 0.32f || fv > 0.78f) continue;
          uint32_t hv = hsh((uint32_t)id * 7919u + (uint32_t)(H.mx * 31 + H.my) * 131u + fi * 17u + wi * 3u + H.side);
          if ((hv & 63) == 5) hv ^= hsh(tsec + id);                 // občas někdo rozsvítí / zhasne
          if ((hv % 100) < lit) { if (!far || gDither(x, y, 1.6f - H.d / 10.0f)) pset(x, y); }
          else if (near && (frameCol || fv - 0.32f < pxV || 0.78f - fv < pxV)) pset(x, y);   // rámeček zhasnutého okna
        }
      }
      topY[x] = (int8_t)max(-1, top);
    }

    // --- hvězdy a měsíc
    for (auto &s : stars) {
      float r = wrapA(s.az - camA);
      if (fabsf(r) > 0.62f) continue;
      int sx = 64 + (int)(tanf(r) * PROJ);
      if (sx < 0 || sx > 127 || s.y >= topY[sx] || s.y >= hor) continue;
      pset(sx, s.y);
    }
    {
      float r = wrapA(0.9f - camA);
      if (fabsf(r) < 0.6f) {
        int mxs = 64 + (int)(tanf(r) * PROJ);
        for (int yy = -3; yy <= 3; yy++)
          for (int xx = -3; xx <= 3; xx++) {
            int sx = mxs + xx, sy = 7 + yy;
            if (sx < 0 || sx > 127 || sy >= topY[sx]) continue;
            bool in = xx * xx + yy * yy <= 9, cut = (xx - 2) * (xx - 2) + (yy + 1) * (yy + 1) <= 6;
            if (in && !cut) pset(sx, sy);
          }
      }
    }

    // --- sprity
    int n = 0;
    auto add = [&](float x, float y, uint8_t kind, uint8_t frame) {
      float ox = x - cpx, oy = y - cpy;
      float d = ox * dx + oy * dy;
      if (d < 0.3f || d > 16) return;
      float lat = -ox * dy + oy * dx;
      if (fabsf(lat) > d * 0.9f) return;
      spr[n].d = d; spr[n].lat = lat; spr[n].kind = kind; spr[n].frame = frame;
      n++;
    };
    for (auto &p : peds) add(p.x, p.y, p.down > 0 ? 1 : 0, ((int)(p.s * 7)) & 1);
    for (auto &c : cars) add(c.x, c.y, 2, 0);
    for (auto &c : cops) if (c.on) add(c.x, c.y, 3, (millis() / 180) & 1);
    for (int i = 0; i < nTrees; i++) add(trees[i].x, trees[i].y, 4, 0);
    for (int i = 1; i < n; i++) {           // od nejvzdálenějšího
      Spr k = spr[i];
      int j = i - 1;
      while (j >= 0 && spr[j].d < k.d) { spr[j + 1] = spr[j]; j--; }
      spr[j + 1] = k;
    }
    for (int i = 0; i < n; i++) {
      const Spr &s = spr[i];
      switch (s.kind) {
        case 0: drawBmp(s.frame ? PED_B : PED_A, 7, 11, s.d, s.lat, 0.17f, 0.30f, false); break;
        case 1: drawBmp(PED_DOWN, 11, 5, s.d, s.lat, 0.30f, 0.12f, false); break;
        case 2: drawBmp(CAR_R, 15, 9, s.d, s.lat, 0.34f, 0.21f, false); break;
        case 3: drawBmp(s.frame ? COP_B : COP_A, 15, 10, s.d, s.lat, 0.34f, 0.25f, false); break;
        case 4: drawBmp(TREE, 11, 13, s.d, s.lat, 0.55f, 0.85f, false); break;
      }
    }

    // --- značka cíle (otáčející se kosočtverec nad zemí + světelný sloup)
    if (hasTarget) {
      float ox = tx - cpx, oy = ty - cpy;
      float d = ox * dx + oy * dy;
      float lat = -ox * dy + oy * dx;
      if (d > 0.2f && d < 20 && fabsf(lat) < d * 0.9f) {
        float sc = PROJ / d;
        int cx = 64 + (int)lroundf(lat * sc);
        float hgt = 0.17f + 0.04f * sinf(tAnim * 3.0f);
        int cy = hor + (int)((camH - hgt) * sc);
        float sz = clampf(0.07f * sc, 2, 14);
        float wv = max(1.0f, sz * fabsf(cosf(tAnim * 2.2f)));
        int hh = (int)(sz * 1.3f);
        for (int sx = cx - (int)wv; sx <= cx + (int)wv; sx++) {
          if (sx < 0 || sx > 127 || d >= zbuf[sx]) continue;
          float fxn = abs(sx - cx) / wv;
          int span = (int)((1 - fxn) * hh);
          for (int sy = cy - span; sy <= cy + span; sy++) {
            if (sy < 0 || sy >= viewH) continue;
            bool edgeP = abs(sy - cy) >= span - 1 || abs(sx - cx) >= (int)wv - 1;
            if (phase == 0 || edgeP) pset(sx, sy); else pclr(sx, sy);
          }
        }
        if (cx >= 0 && cx < 128 && d < zbuf[cx])
          for (int sy = 0; sy < cy - hh - 1; sy++) if (((sy + (int)(tAnim * 20)) % 3) == 0) pset(cx, sy);
      }
    }
  }

  // ---------------------------------------------------------- HUD
  void drawHood(float kmh, bool reverse) {
    // kapota: oblouk, pod ním černá plocha
    for (int x = 0; x < 128; x++) {
      float k = (x - 63.5f) / 64.0f;
      int yh = 51 + (int)(5 * k * k);
      u8g2.setDrawColor(0);
      u8g2.drawVLine(x, yh, 64 - yh);
      u8g2.setDrawColor(1);
      u8g2.drawPixel(x, yh);
    }
    u8g2.drawPixel(63, 52); u8g2.drawPixel(64, 52); u8g2.drawHLine(62, 53, 4);   // ozdoba kapoty
    char b[20];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%d km/h", (int)lroundf(kmh));
    textC(64, 62, b);
    int s = (int)ceilf(shiftLeft);
    snprintf(b, sizeof(b), "%d:%02d", s / 60, s % 60);
    if (shiftLeft > 15 || (millis() / 300) % 2) u8g2.drawUTF8(3, 63, b);
    textR(125, 63, reverse ? "R" : (fabsf(pv) < 0.05f ? "N" : "D"));
  }

  void drawHud() {
    char b[24];
    u8g2.setFont(FONT_TINY);
    // peníze
    snprintf(b, sizeof(b), "%lu Kč", (unsigned long)money);
    int w = textW(b);
    u8g2.setDrawColor(0); u8g2.drawBox(0, 0, w + 4, 9); u8g2.setDrawColor(1);
    u8g2.drawUTF8(2, 7, b);
    if (rewardT > 0) { u8g2.drawFrame(0, 0, w + 4, 9); }
    // hvězdy hledanosti
    u8g2.setDrawColor(0); u8g2.drawBox(107, 0, 21, 8); u8g2.setDrawColor(1);
    for (int i = 0; i < 3; i++) {
      bool f = i < wanted;
      if (f && catchT > 0.1f && (millis() / 120) % 2) continue;
      miniStar(108 + i * 7, 1, f);
    }
    if (!hasTarget) return;
    // kompas k cíli
    float rel = wrapA(atan2f(ty - py, tx - px) - pa);
    int cx = 64, cy = 7;
    u8g2.setDrawColor(0); u8g2.drawDisc(cx, cy, 7); u8g2.setDrawColor(1);
    u8g2.drawCircle(cx, cy, 7);
    float s = sinf(rel), c = cosf(rel);
    int x0 = cx + (int)lroundf(s * 5), y0 = cy - (int)lroundf(c * 5);
    int x1 = cx + (int)lroundf(sinf(rel + 2.4f) * 4), y1 = cy - (int)lroundf(cosf(rel + 2.4f) * 4);
    int x2 = cx + (int)lroundf(sinf(rel - 2.4f) * 4), y2 = cy - (int)lroundf(cosf(rel - 2.4f) * 4);
    u8g2.drawTriangle(x0, y0, x1, y1, x2, y2);
    float dist = sqrtf((tx - px) * (tx - px) + (ty - py) * (ty - py));
    snprintf(b, sizeof(b), "%d m", (int)(dist * 6));
    w = textW(b);
    u8g2.setDrawColor(0); u8g2.drawBox(72, 0, w + 3, 8); u8g2.setDrawColor(1);
    u8g2.drawUTF8(73, 6, b);
    const char *lab = phase == 0 ? "naložit" : "doručit";
    w = textW(lab);
    u8g2.setDrawColor(0); u8g2.drawBox(55 - w - 2, 0, w + 3, 8); u8g2.setDrawColor(1);
    u8g2.drawUTF8(55 - w, 6, lab);
    // čas na doručení
    if (phase == 1) {
      int sl = (int)ceilf(left);
      snprintf(b, sizeof(b), "%d:%02d", sl / 60, sl % 60);
      w = textW(b);
      u8g2.setDrawColor(0); u8g2.drawBox(127 - w - 3, 9, w + 4, 8); u8g2.setDrawColor(1);
      if (left > 6 || (millis() / 250) % 2) textR(126, 15, b);
      // ukazatel zbývajícího času
      int bw = (int)(30 * clampf(left / max(1.0f, limit), 0, 1));
      u8g2.drawHLine(127 - bw, 17, bw);
    }
    // zatýkání
    if (catchT > 0.05f) {
      gPanel(34, 30, 60, 14);
      u8g2.setFont(FONT_TINY);
      textC(64, 37, "ZATÝKÁNÍ! ujeď!");
      u8g2.drawFrame(38, 39, 52, 3);
      u8g2.drawHLine(38, 40, (int)(52 * clampf(catchT / 1.5f, 0, 1)));
    }
  }

public:
  const char *name() const override { return "Velkoměsto"; }
  const char *tagline() const override { return "3D město, zakázky, policie"; }
  const char *ctl1() const override {
    return tiltMode() ? "náklon = volant   " KO " plyn" : KU " vlevo  " KD " vpravo  " KO " plyn";
  }
  const char *ctl2() const override {
    return tiltMode() ? KD " brzda/couvat  " KU " ruční brzda" : KU "+" KD " naráz = brzda/couvat";
  }
  const char *unit() const override { return "Kč"; }
  uint32_t accent() const override { return 0xFF8000; }
  const char *option() const override {
    static const char *const O[4] = {"náklon, za autem", "náklon, z auta", "tlačítka, za autem", "tlačítka, z auta"};
    return O[(tiltMode() ? 0 : 2) + viewMode];
  }
  void nextOption() override {           // pohled za autem / z auta, pak druhé řízení
    if (viewMode == 0) viewMode = 1;
    else { viewMode = 0; if (gHasImu()) ctlMode ^= 1; }
  }

  void icon(int x, int y, uint32_t t) override {
    pushClip(x, y, x + 32, y + 32);
    // měsíc
    u8g2.drawDisc(x + 26, y + 5, 3);
    u8g2.setDrawColor(0); u8g2.drawDisc(x + 27, y + 4, 2); u8g2.setDrawColor(1);
    // budovy s okny
    static const int8_t BX[4] = {1, 8, 15, 23}, BW[4] = {6, 7, 7, 8}, BH[4] = {15, 22, 12, 18};
    uint32_t ph = t / 650;
    for (int i = 0; i < 4; i++) {
      int bx = x + BX[i], top = y + 23 - BH[i];
      u8g2.drawFrame(bx, top, BW[i], BH[i] + 1);
      for (int wy = top + 2; wy < y + 22; wy += 3)
        for (int wx = bx + 2; wx < bx + BW[i] - 1; wx += 2)
          if ((hsh(i * 97 + wy * 13 + wx + (t ? ph * ((wx + wy) % 5 == 0) : 0)) % 3) == 0) u8g2.drawPixel(wx, wy);
    }
    // silnice a auto
    u8g2.drawHLine(x, y + 24, 32);
    for (int k = 0; k < 32; k++) if (((k + (int)(t / 50)) % 6) < 3) u8g2.drawPixel(x + k, y + 28);
    int cx = t ? x - 10 + (int)((t / 30) % 52) : x + 12;
    u8g2.drawBox(cx, y + 28, 9, 3);
    u8g2.drawBox(cx + 2, y + 26, 5, 2);
    u8g2.setDrawColor(0); u8g2.drawPixel(cx + 1, y + 30); u8g2.drawPixel(cx + 7, y + 30); u8g2.setDrawColor(1);
    // policejní maják bliká
    if (t && (t / 200) % 2) { u8g2.drawPixel(cx + 3, y + 25); u8g2.drawPixel(cx + 4, y + 25); }
    popClip();
  }

  void start() override {
    genCity();
    px = 10.5f; py = 14.5f; pa = 0; pv = 0; chaseA = 0; pvPrev = 0;
    money = 0; shiftLeft = 180; introT = 0; tAnim = 0;
    phase = 0; done = 0; hasTarget = false; left = limit = 0;
    wanted = 0; escapeT = catchT = copHitCd = bumpCd = sirenT = bfsT = squealT = carHitCd = 0;
    msg[0] = 0; msgT = 0; rewardT = 0;
    for (auto &c : cops) c.on = false;
    for (auto &p : peds) {
      p.bx = 3 + 6 * gRand(5); p.by = 3 + 6 * gRand(5);
      p.s = gRandf(0, 17); p.spd = gRandf(0.18f, 0.32f) * (gRand(2) ? 1 : -1); p.down = 0;
      pedPos(p);
    }
    for (auto &c : cars) spawnCar(c);
    for (auto &s : stars) { s.az = gRandf(-PI, PI); s.y = (uint8_t)gRand(18); }
    bfs((int)px, (int)py);
  }

  void update(float dt) override {
    tAnim += dt;
    // kamera za autem se za směrem jízdy dotáčí plynule (jako u her z pohledu zezadu)
    pvPrev = pv;
    chaseA = wrapA(chaseA + wrapA(pa - chaseA) * min(1.0f, dt * 4.0f));
    msgT = max(0.0f, msgT - dt);
    rewardT = max(0.0f, rewardT - dt);
    if (gameIsOver()) {
      // dohra: policejní majáky / tma
      for (int i = 0; i < LED_COUNT; i++)
        ledBase[i] = wanted ? (((millis() / 150) + i) % 2 ? 0x0000FF : 0xFF0000) : rgbScale(0xFF8000, 0.05f);
      return;
    }
    updatePeds(dt);
    updateCars(dt);
    if (introT * 1000 < INTRO_MS) {
      introT += dt;
      if (introT * 1000 >= INTRO_MS) {
        bfs((int)px, (int)py);
        newPickup();
        showMsg("Vyzvedni první zásilku!", 2.2f);
        gSfxLevel();
      }
      gLedsFill(rgbScale(0xFF8000, 0.06f + 0.06f * wave01(1.0f)));
      return;
    }

    shiftLeft -= dt;
    if (shiftLeft <= 0) { shiftLeft = 0; pv = 0; gSfxLevel(); gameOver(money, "Konec směny"); return; }
    bumpCd = max(0.0f, bumpCd - dt);
    copHitCd = max(0.0f, copHitCd - dt);
    carHitCd = max(0.0f, carHitCd - dt);

    // ---- ovládání
    bool tilt = tiltMode();
    float steer = 0;
    bool gas, brake, hand = false;
    if (tilt) {
      steer = gTiltX(22);
      gas = gHeld(K_OK);
      brake = gHeld(K_DOWN);
      hand = gHeld(K_UP);
    } else {
      bool l = gHeld(K_UP), r = gHeld(K_DOWN);
      gas = gHeld(K_OK);
      brake = l && r;
      steer = brake ? 0 : (r ? 1.0f : 0) - (l ? 1.0f : 0);
    }
    const float MAXV = 4.2f;
    if (gas && !brake) pv += (pv < 0 ? 6.0f : 2.6f * (1.0f - 0.55f * pv / MAXV)) * dt;
    else if (brake) {
      if (pv > 0.05f) pv -= 6.5f * dt;
      else pv = max(-1.6f, pv - 2.2f * dt);
    } else {
      float f = (tilt ? 0.9f : 1.6f) * dt;
      pv = fabsf(pv) <= f ? 0 : pv - copysignf(f, pv);
    }
    if (hand) { float f = 2.2f * dt; pv = fabsf(pv) <= f ? 0 : pv - copysignf(f, pv); }
    pv = clampf(pv, -1.6f, MAXV);
    float sp = fabsf(pv);
    float grip = clampf(sp / 1.4f, (gas || brake) ? 0.35f : 0.0f, 1.0f);
    float turn = steer * 2.3f * grip * (1.0f - 0.3f * sp / MAXV) * (pv >= 0 ? 1 : -1) * (hand ? 1.7f : 1.0f);
    pa = wrapA(pa + turn * dt);
    // smyk při ruční brzdě
    squealT -= dt;
    if (hand && sp > 1.8f && fabsf(steer) > 0.3f && squealT <= 0) { squealT = 0.16f; gTone(1700 + gRand(300), 60, 12); }

    // ---- pohyb s klouzáním po stěnách
    float nx = px + cosf(pa) * pv * dt, ny = py + sinf(pa) * pv * dt;
    bool hx = blocked(nx, py), hy = blocked(px, ny);
    if (!hx) px = nx;
    if (!hy) py = ny;
    if (hx || hy) {
      bump(sp);
      pv *= (hx && hy) ? -0.25f : 0.55f;
    }
    for (int i = 0; i < nTrees; i++) {
      float ox = px - trees[i].x, oy = py - trees[i].y, d2 = ox * ox + oy * oy;
      if (d2 < 0.3f * 0.3f && d2 > 1e-6f) {
        float d = sqrtf(d2);
        float qx = px + ox / d * (0.3f - d), qy = py + oy / d * (0.3f - d);
        if (!blocked(qx, qy)) { px = qx; py = qy; }
        bump(sp);
        pv *= 0.5f;
      }
    }
    // ---- auta v provozu
    for (auto &c : cars) {
      float ox = px - c.x, oy = py - c.y, d2 = ox * ox + oy * oy;
      if (d2 < 0.3f * 0.3f && d2 > 1e-6f) {
        float d = sqrtf(d2);
        float qx = px + ox / d * (0.3f - d), qy = py + oy / d * (0.3f - d);
        if (!blocked(qx, qy)) { px = qx; py = qy; }
        if (carHitCd <= 0 && sp > 0.6f) {
          carHitCd = 1.2f;
          bump(sp + 1.0f);
          c.stop = 1.5f;
          uint32_t fine = min<uint32_t>(money, 20);
          money -= fine;
          showMsg(fine ? "Bouračka! -20 Kč" : "Bouračka!", 1.4f);
        }
        pv *= 0.4f;
      }
    }

    // ---- mise
    bfsT -= dt;
    if (bfsT <= 0) { bfsT = 0.3f; bfs((int)px, (int)py); }
    if (hasTarget) {
      float ddx = tx - px, ddy = ty - py;
      if (ddx * ddx + ddy * ddy < 0.6f * 0.6f) { if (phase == 0) onPickup(); else onDeliver(); }
      else if (phase == 1) {
        left -= dt;
        if (left <= 0) onLate();
      }
    }
    // ---- policie
    updateCops(dt);
    if (gameIsOver()) return;

    // ---- LED: tachometr, při honičce majáky
    if (wanted) {
      bool ph = (millis() / 160) % 2;
      for (int i = 0; i < LED_COUNT; i++) ledBase[i] = i < 2 ? (ph ? 0xFF0000 : 0) : (i > 2 ? (ph ? 0 : 0x0020FF) : 0);
    } else gLedsBar(sp / MAXV, 0xFF6000, 0.03f);
  }

  // jak daleko za autem může kamera být, aby nevjela do domu
  float camDist(float a) {
    const float DMAX = 1.25f;
    float ux = cosf(a), uy = sinf(a), d = 0;
    while (d < DMAX) {
      float t = d + 0.05f;
      if (solid((int)(px - ux * t), (int)(py - uy * t))) break;
      d = t;
    }
    return max(0.45f, d - 0.12f);
  }

  // kamera za autem: rychlost a čas v dolních rozích (místo kapoty)
  void drawChaseHud(float kmh, bool reverse) {
    char b[20];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%d km/h %s", (int)lroundf(kmh), reverse ? "R" : "");
    int w = textW(b);
    u8g2.setDrawColor(0); u8g2.drawBox(0, 56, w + 4, 8); u8g2.setDrawColor(1);
    u8g2.drawUTF8(2, 63, b);
    int s = (int)ceilf(shiftLeft);
    snprintf(b, sizeof(b), "%d:%02d", s / 60, s % 60);
    w = textW(b);
    u8g2.setDrawColor(0); u8g2.drawBox(124 - w, 56, w + 4, 8); u8g2.setDrawColor(1);
    if (shiftLeft > 15 || (millis() / 300) % 2) textR(126, 63, b);
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    bool za = viewMode == 0;
    float camA = za ? chaseA : pa;
    if (introT * 1000 < INTRO_MS) camA = pa - 1.6f * (1.0f - easeInOutCubic(clampf(introT * 1000 / INTRO_MS, 0, 1)));
    float dCam = 0;
    if (za) {                    // kamera kousek za autem a nad ním, sklopená dolů (horizont výš)
      camH = CAMH_ZA; viewH = 64; hor = 15 + oy;
      dCam = camDist(camA);
      cpx = px - cosf(camA) * dCam; cpy = py - sinf(camA) * dCam;
    } else {
      camH = CAMH_RIDIC; viewH = 54; hor = HOR0 + oy;
      cpx = px; cpy = py;
    }
    renderScene(camA);
    if (za) {
      // vlastní auto: přímo před kamerou, při zatáčení se mírně vychýlí na stranu
      bool brzdi = (pv > 0.05f && pv < pvPrev - 0.001f) || pv < -0.05f;
      float lat = clampf(wrapA(pa - camA), -0.5f, 0.5f) * dCam * 0.35f;
      drawBmp(brzdi ? MOJE_B : MOJE_A, 21, 11, dCam, lat, 0.36f, 0.20f, false);
      drawChaseHud(fabsf(pv) * 21.6f, pv < -0.05f);
    } else {
      drawHood(fabsf(pv) * 21.6f, pv < -0.05f);
    }
    if (introT * 1000 < INTRO_MS) {
      float k = easeOutBack(clampf(introT / 0.6f, 0, 1));
      int py0 = (int)lerpf(-30, 12, k);
      gPanel(8, py0, 112, 28);
      u8g2.setFont(FONT_BOLD);
      textC(64, py0 + 11, "VELKOMĚSTO");
      u8g2.setFont(FONT_TINY);
      textC(64, py0 + 19, "rozvážej zásilky včas");
      textC(64, py0 + 25, "pozor na chodce a policii");
      return;
    }
    drawHud();
    if (msgT > 0 && catchT <= 0.05f) {
      u8g2.setFont(FONT_TINY);
      int w = min(122, textW(msg) + 10);
      gPanel(64 - w / 2, 19, w, 11);
      textC(64, 27, msg);
    }
  }

  void stop() override { toneHold(0); }
};

GMesto inst;
}  // namespace

Game &G_MESTO = inst;
