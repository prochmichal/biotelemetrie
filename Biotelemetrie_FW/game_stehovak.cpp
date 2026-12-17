// =====================================================================
//  game_stehovak.cpp – Stěhovák: dotlač bedny na vyznačená místa
//
//  Logická hra na mřížce 8x8 px. Stěhovák tlačí bedny – vždy jen jednu,
//  nikdy netahá. Úroveň je hotová, když všechny bedny stojí na značkách.
//  20 vlastních úrovní (místnosti bytu), každá ověřená řešičem (BFS přes
//  stav stěhovák + bedny); "par" = nejmenší možný počet tahů.
//
//  Chůze: náklonem (krok při náklonu > 0,45, opakování po 230 ms) nebo
//  tlačítky (BTN1/BTN2 otočit, dotyk = krok vpřed). Zpět tah (historie
//  200 tahů), restart úrovně (i ten jde vrátit), hlídání zaseknutých beden.
//  Skóre = počet vyřešených úrovní, hra začíná první nevyřešenou.
// =====================================================================
#include "games.h"

namespace {

// ------------------------------------------------------------------ úrovně
// '#' zeď, ' ' podlaha, '.' značka, '$' bedna, '*' bedna na značce,
// '@' stěhovák, '+' stěhovák na značce; řádky oddělené '|'
struct LevelDef { const char *name; uint16_t par; const char *map; };
const LevelDef LEVELS[] = {
  {"Předsíň", 6, "########|#  @   #|# $  . #|########"},  // bedny 1, posuny 3 (min. 3)
  {"Chodba", 18, " #####| #   #|## $ #|#@ # #|#.   #|######"},  // bedny 1, posuny 4 (min. 4)
  {"Spíž", 15, "######|#    #|#$#  #|#+$  #|## .##| ####"},  // bedny 2, posuny 5 (min. 5)
  {"Koupelna", 21, "#######|#.  $ #|# ##  #|#   # #|#   $+#|#######"},  // bedny 2, posuny 8 (min. 8)
  {"Kuchyň", 31, " ######|##    #|#@ #$ #|# . $.#|#  ####|####"},  // bedny 2, posuny 6 (min. 6)
  {"Ložnice", 34, "########|# . .$ #|#@##$#.#|# $    #|### #  #|  #    #|  ######"},  // bedny 3, posuny 9 (min. 9)
  {"Obývák", 41, " #######|##    .#|#+$# # #|#$$ .  #|# #  ###|#    #|######"},  // bedny 3, posuny 12 (min. 12)
  {"Knihovna", 38, "##########|#  @.   .#|#.## ##$ #|#      $$#|#  ## ## #|#        #|##########"},  // bedny 3, posuny 15 (min. 15)
  {"Pracovna", 45, "#########|#   #   #|#  . $ @#|##$# # .#|# .   $ #|#########"},  // bedny 3, posuny 15 (min. 15)
  {"Dětský pokoj", 49, " #######| #     #|##$ # .##|#      .#|# $# #  #|##+$   ##| #######"},  // bedny 3, posuny 17 (min. 17)
  {"Sklep", 49, "#########|#   #   #|#   $ $@#|# #$  # #|# $ #.  #|##  ...##| #######"},  // bedny 4, posuny 21 (min. 19)
  {"Půda", 46, "  ######| ##. $ ##|##@$    ##|#   ##$  #|#  $   . #|# .#  #. #|##########"},  // bedny 4, posuny 23 (min. 23)
  {"Garáž", 72, "##########|#    #   #|# $  ... #|# $## .# #|# $ $ # @#|#        #|##########"},  // bedny 4, posuny 22 (min. 20)
  {"Dílna", 64, "###########|#    #   @#|# # $.  #.#|#  $#$#.  #|#     $  .#|##  ###  ##| #### ####"},  // bedny 4, posuny 27 (min. 27)
  {"Kůlna", 89, "##########|#  # .. .#|#  .  #$ #|# ##   $ #|#    ##$$#|#  #  .$@#|##########"},  // bedny 5, posuny 24 (min. 24)
  {"Sklad", 79, "###########|# $  .... #|# # #+# # #|# $ $     #|# #$#$# # #|#         #|###########"},  // bedny 5, posuny 26 (min. 24)
  {"Zahrada", 79, "############|#    ##    #|#  # ...#  #|#    ..    #|## $#  #  ##|# $$ $ $   #|# @  ##    #|############"},  // bedny 5, posuny 37 (min. 33)
  {"Schodiště", 82, "######|#. . ##|# . . ##|#  #$$ ##|##      ##| ##  #$$@#|  ##   $.#|   #######"},  // bedny 5, posuny 31 (min. 31)
  {"Atrium", 76, " #########|##. .#   ##|# $#  .# .#|#  $ # $$ #|#.$#.$ #  #|##   #@  ##| #########"},  // bedny 6, posuny 20 (min. 20)
  {"Nový byt", 146, "############|#    #     #|#  #$$ .#. #|#  $ .##   #|##  #      #|#@$ $$ #   #|# .##  .  .#|############"},  // bedny 6, posuny 46 (min. 44)
};
const int LEVEL_COUNT = sizeof(LEVELS) / sizeof(LEVELS[0]);

const int TILE = 8;
const int GRID_W = 12, GRID_H = 8;
const int VIEW_W = 96;                  // herní plocha, vpravo 32 px HUD
const int UNDO_MAX = 200;
const uint32_t ACCENT = 0xFFB000;
const float SLIDE_S = 0.12f;            // posun o jedno políčko [s]
const float TILT_ON = 0.45f, TILT_OFF = 0.25f;
const float REP_FIRST = 0.33f, REP_NEXT = 0.23f, RUNAWAY_S = 2.0f;
const float INTRO_S = 1.3f, SOLVED_S = 2.5f;

enum : uint8_t { C_WALL = 1, C_FLOOR = 2, C_TGT = 4, C_CRATE = 8, C_DEAD = 16 };
const int8_t kDx[4] = {0, 1, 0, -1};    // 0 nahoru, 1 vpravo, 2 dolů, 3 vlevo
const int8_t kDy[4] = {-1, 0, 1, 0};

// ------------------------------------------------------------------ grafika 8x8
// řádky sprite, bit 7 = levý pixel; bedny a postava mají 7x7 (mezera 1 px)
const uint8_t SPR_CRATE[7] = {0xFE, 0xC6, 0xAA, 0x92, 0xAA, 0xC6, 0xFE};
const uint8_t SPR_CRATE_ON[7] = {0x7C, 0xFA, 0xF6, 0xAE, 0xDE, 0xFE, 0x7C};
const uint8_t SPR_TARGET[7] = {0x00, 0x10, 0x28, 0x44, 0x28, 0x10, 0x00};
const uint8_t SPR_STUCK[7] = {0xFE, 0x92, 0x92, 0x92, 0x82, 0x92, 0xFE};   // bedna s vykřičníkem
// stěhovák: [směr][fáze chůze][řádek] – čepice, obličej, montérky
const uint8_t SPR_WORKER[4][2][7] = {
  {{0x38, 0x7C, 0x7C, 0x7C, 0xBA, 0x38, 0x6C},    // nahoru (záda)
   {0x38, 0x7C, 0x7C, 0x7C, 0xBA, 0x38, 0x28}},
  {{0x70, 0x7E, 0x68, 0x78, 0x3C, 0x38, 0x6C},    // vpravo
   {0x70, 0x7E, 0x68, 0x78, 0x3C, 0x38, 0x30}},
  {{0x38, 0x7C, 0x54, 0x7C, 0xBA, 0x38, 0x6C},    // dolů (obličej)
   {0x38, 0x7C, 0x54, 0x7C, 0xBA, 0x38, 0x28}},
  {{0x1C, 0xFC, 0x2C, 0x3C, 0x78, 0x38, 0x6C},    // vlevo
   {0x1C, 0xFC, 0x2C, 0x3C, 0x78, 0x38, 0x18}},
};
const uint8_t SPR_CHEER[2][7] = {      // radost po vyřešení (mávání rukama)
  {0xBA, 0xFE, 0x54, 0x7C, 0x38, 0x38, 0x6C},
  {0x38, 0x7C, 0x54, 0x7C, 0xBA, 0x38, 0x6C}};

void blit7(const uint8_t *rows, int x, int y, int h = 7) {
  for (int r = 0; r < h; r++) {
    uint8_t b = rows[r];
    int yy = y + r;
    if (!b || yy < 0 || yy > 63) continue;
    for (int c = 0; c < 8; c++)
      if (b & (0x80 >> c)) {
        int xx = x + c;
        if (xx >= 0 && xx < 128) u8g2.drawPixel(xx, yy);
      }
  }
}

// kresby 10x10 pro ikonu v seznamu her ('#' svítí, '.' maže, ' ' průhledné)
const char *const ICON_CRATE[] = {
  "##########", "##......##", "#.#....#.#", "#..#..#..#", "#...##...#",
  "#...##...#", "#..#..#..#", "#.#....#.#", "##......##", "##########"};
const char *const ICON_CRATE_ON[] = {
  ".########.", "##########", "#######.##", "######..##", "#.###..###",
  "#..#..####", "##...#####", "###.######", "##########", ".########."};
const char *const ICON_WORKER_A[] = {
  "  ####    ", " ######   ", " ######## ", " ###.##   ", "  #####   ",
  "   ###    ", "  ########", "  #####   ", "  ##.##   ", " ###  ### "};
const char *const ICON_WORKER_B[] = {
  "  ####    ", " ######   ", " ######## ", " ###.##   ", "  #####   ",
  "   ###    ", "  ########", "  #####   ", " ##   ##  ", "##     ## "};
const char *const ICON_CHEER_A[] = {
  "#  ####  #", "# ###### #", " ######## ", "  #.##.#  ", "  ######  ",
  "   ####   ", "  ######  ", "  ######  ", "  ##..##  ", " ###  ### "};
const char *const ICON_CHEER_B[] = {
  "   ####   ", "# ###### #", "##########", "  #.##.#  ", "  ######  ",
  "   ####   ", "  ######  ", "  ######  ", "   #..#   ", "  ##  ##  "};
const char *const ICON_TARGET[] = {
  "    #    ", "   # #   ", "  #   #  ", " #     # ", "#       #",
  " #     # ", "  #   #  ", "   # #   ", "    #    "};

// cihlová zeď: dvě řady cihel na dlaždici, spáry navazují mezi dlaždicemi
void drawWall(int x, int y) {
  u8g2.drawBox(x, y, 8, 3);
  u8g2.drawBox(x, y + 4, 8, 3);
  u8g2.setDrawColor(0);
  u8g2.drawVLine(x + 3, y, 3);
  u8g2.drawVLine(x + 7, y + 4, 3);
  u8g2.setDrawColor(1);
}

const char *pluralTahu(int n) { return n == 1 ? "tah" : (n >= 2 && n <= 4) ? "tahy" : "tahů"; }

// ------------------------------------------------------------------ hra
struct Board {                          // vše, co se mění tahem (kopie = snímek pro vrácení restartu)
  uint8_t cell[GRID_H][GRID_W];
  int8_t px, py;
  uint8_t face;
  uint16_t moves, pushes;
  uint8_t placed;
  uint8_t hist[UNDO_MAX];               // bit 0-1 směr, bit 2 = posun bedny
  uint16_t hHead, hCount;
};

struct Part { float x, y, vx, vy, life; };

class GStehovak : public Game {
  enum : uint8_t { ST_INTRO = 0, ST_PLAY, ST_SOLVED };
  uint8_t opt = 0;                      // 0 chůze náklonem, 1 tlačítky
  uint8_t st = ST_INTRO;
  float stT = 0;
  int level = 0;                        // index 0..LEVEL_COUNT-1
  int lw = 0, lh = 0, ox = 0, oy = 0, crates = 0;
  Board bd, snap;
  bool snapValid = false;
  bool stuck[GRID_H][GRID_W];
  bool anyStuck = false;
  float stuckT = 0;
  // animace posunu
  float animT = SLIDE_S;
  int8_t fromX = 0, fromY = 0, cFromX = -1, cFromY = 0, cToX = -1, cToY = 0;
  float bumpT = 0;
  int8_t bumpDir = 0;
  // náklon
  int8_t holdDir = -1, lastDir = -1, tiltShow = -1;
  bool tiltFull = false;
  float repT = 0, walkT = 0;
  bool needNeutral = false;
  float lockT = 0;                      // jak dlouho čeká na vyrovnání
  // tlačítka
  uint8_t faceAtPress = 0;
  int8_t undoKey = -1;                  // držená klávesa opakovaného "zpět"
  uint32_t undoMs = 0;                  // čas posledního opakovaného "zpět"
  // zprávy a efekty
  const char *msg = nullptr;
  float msgT = 0;
  bool burstDone = false;
  Part parts[28];

  bool buttons() const { return opt == 1 || !gHasImu(); }
  bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < lw && y < lh; }
  uint8_t at(int x, int y) const { return inside(x, y) ? bd.cell[y][x] : (uint8_t)C_WALL; }
  bool blocked(int x, int y) const { uint8_t c = at(x, y); return (c & C_WALL) || !(c & C_FLOOR); }

  // ---------------------------------------------------------------- načtení úrovně
  void loadLevel(int idx) {
    level = idx;
    const char *m = LEVELS[idx].map;
    memset(&bd, 0, sizeof(bd));
    lw = 0; lh = 0;
    int x = 0, y = 0;
    for (const char *p = m;; p++) {
      if (*p == '|' || *p == 0) {
        if (x > lw) lw = x;
        y++; x = 0;
        if (!*p || y >= GRID_H) break;
        continue;
      }
      if (x < GRID_W) {
        uint8_t &c = bd.cell[y][x];
        switch (*p) {
          case '#': c = C_WALL; break;
          case '.': c = C_TGT; break;
          case '$': c = C_CRATE; break;
          case '*': c = C_CRATE | C_TGT; break;
          case '@': bd.px = x; bd.py = y; break;
          case '+': c = C_TGT; bd.px = x; bd.py = y; break;
          default: break;
        }
      }
      x++;
    }
    lh = y;
    // vnitřek = vše dosažitelné od stěhováka mimo zdi (zbytek je prázdno mimo dům)
    static uint8_t q[GRID_W * GRID_H];
    int qh = 0, qt = 0;
    bd.cell[bd.py][bd.px] |= C_FLOOR;
    q[qt++] = bd.py * GRID_W + bd.px;
    while (qh < qt) {
      int cx = q[qh] % GRID_W, cy = q[qh] / GRID_W;
      qh++;
      for (int d = 0; d < 4; d++) {
        int nx = cx + kDx[d], ny = cy + kDy[d];
        if (!inside(nx, ny)) continue;
        uint8_t &c = bd.cell[ny][nx];
        if ((c & (C_WALL | C_FLOOR))) continue;
        c |= C_FLOOR;
        q[qt++] = ny * GRID_W + nx;
      }
    }
    // mrtvá pole: odkud bednu nejde dotlačit na žádnou značku (zpětné "tahání" od značek)
    static bool live[GRID_H][GRID_W];
    memset(live, 0, sizeof(live));
    crates = 0;
    for (int ty = 0; ty < lh; ty++)
      for (int tx = 0; tx < lw; tx++) {
        if (bd.cell[ty][tx] & C_CRATE) crates++;
        if (!(bd.cell[ty][tx] & C_TGT) || live[ty][tx]) continue;
        qh = qt = 0;
        live[ty][tx] = true;
        q[qt++] = ty * GRID_W + tx;
        while (qh < qt) {
          int cx = q[qh] % GRID_W, cy = q[qh] / GRID_W;
          qh++;
          for (int d = 0; d < 4; d++) {
            int ax = cx + kDx[d], ay = cy + kDy[d], bx = ax + kDx[d], by = ay + kDy[d];
            if (blocked(ax, ay) || blocked(bx, by) || live[ay][ax]) continue;
            live[ay][ax] = true;
            q[qt++] = ay * GRID_W + ax;
          }
        }
      }
    for (int ty = 0; ty < lh; ty++)
      for (int tx = 0; tx < lw; tx++)
        if ((bd.cell[ty][tx] & C_FLOOR) && !live[ty][tx]) bd.cell[ty][tx] |= C_DEAD;
    bd.face = 2;
    countPlaced();
    ox = (VIEW_W - lw * TILE) / 2;
    oy = (64 - lh * TILE) / 2;
    snapValid = false;
    animT = SLIDE_S; cFromX = cToX = -1; bumpT = 0;
    holdDir = lastDir = -1; needNeutral = false; walkT = 0;
    undoKey = -1;
    msg = nullptr; msgT = 0;
    checkStuck();
    for (auto &p : parts) p.life = 0;
    st = ST_INTRO; stT = 0;
    burstDone = false;
  }

  void countPlaced() {
    bd.placed = 0;
    for (int y = 0; y < lh; y++)
      for (int x = 0; x < lw; x++)
        if ((bd.cell[y][x] & (C_CRATE | C_TGT)) == (C_CRATE | C_TGT)) bd.placed++;
  }

  // zaseknutí: bedna mimo značku na mrtvém poli nebo blok 2x2 ze zdí a beden
  void checkStuck() {
    bool was = anyStuck;
    memset(stuck, 0, sizeof(stuck));
    anyStuck = false;
    for (int y = 0; y < lh; y++)
      for (int x = 0; x < lw; x++) {
        uint8_t c = bd.cell[y][x];
        if ((c & C_CRATE) && !(c & C_TGT) && (c & C_DEAD)) { stuck[y][x] = true; anyStuck = true; }
      }
    for (int y = 0; y + 1 < lh; y++)
      for (int x = 0; x + 1 < lw; x++) {
        bool full = true, bad = false, any = false;
        for (int k = 0; k < 4; k++) {
          uint8_t c = bd.cell[y + k / 2][x + k % 2];
          if (c & C_WALL) continue;
          if (c & C_CRATE) { any = true; if (!(c & C_TGT)) bad = true; continue; }
          full = false;
        }
        if (!full || !any || !bad) continue;
        for (int k = 0; k < 4; k++) {
          int cx = x + k % 2, cy = y + k / 2;
          if ((bd.cell[cy][cx] & C_CRATE) && !(bd.cell[cy][cx] & C_TGT)) stuck[cy][cx] = true;
        }
        anyStuck = true;
      }
    if (anyStuck && !was) {
      stuckT = 0;
      gTone(330, 70, 35);
      gVibe(70);
    }
  }

  // ---------------------------------------------------------------- tahy
  void finishAnim() { animT = SLIDE_S; }

  void dust(int cx, int cy, int d) {
    // obláček za bednou (u stěhováka), rozlétá se do stran
    float bx = ox + cx * TILE + 3.5f - kDx[d] * 4.0f, by = oy + cy * TILE + 3.5f - kDy[d] * 4.0f;
    int n = 0;
    for (auto &p : parts) {
      if (p.life > 0) continue;
      float side = (n & 1) ? 1.0f : -1.0f;
      p.x = bx + kDy[d] * side * 3.5f;
      p.y = by + kDx[d] * side * 3.5f;
      p.vx = kDy[d] * side * gRandf(10, 22) - kDx[d] * gRandf(2, 8);
      p.vy = kDx[d] * side * gRandf(10, 22) - kDy[d] * gRandf(2, 8);
      p.life = gRandf(0.18f, 0.32f);
      if (++n >= 4) break;
    }
  }

  void bump(int d) {
    if (bumpT <= 0 || bumpDir != d) { gTone(110, 25, 30); gVibe(12); }
    bumpT = 0.16f; bumpDir = d;
    bd.face = d;
  }

  bool step(int d) {
    if (st != ST_PLAY) return false;
    finishAnim();
    bd.face = d;
    int nx = bd.px + kDx[d], ny = bd.py + kDy[d];
    if (blocked(nx, ny)) { bump(d); return false; }
    bool push = false;
    if (bd.cell[ny][nx] & C_CRATE) {
      int bx = nx + kDx[d], by = ny + kDy[d];
      if (blocked(bx, by) || (bd.cell[by][bx] & C_CRATE)) { bump(d); return false; }
      bd.cell[ny][nx] &= ~C_CRATE;
      bd.cell[by][bx] |= C_CRATE;
      push = true;
      bd.pushes++;
      cFromX = nx; cFromY = ny; cToX = bx; cToY = by;
      bool wasOn = bd.cell[ny][nx] & C_TGT, isOn = bd.cell[by][bx] & C_TGT;
      countPlaced();
      dust(bx, by, d);
      if (isOn && !wasOn) { gTone(1319, 70, 35); gVibe(25); }
      else if (wasOn && !isOn) gTone(392, 40, 25);
      else gTone(170, 35, 30);
    } else {
      cFromX = cToX = -1;
      gTone(2400, 4, 8);
    }
    fromX = bd.px; fromY = bd.py;
    bd.px = nx; bd.py = ny;
    animT = 0;
    bumpT = 0;
    bd.moves++;
    bd.hist[bd.hHead] = d | (push ? 4 : 0);
    bd.hHead = (bd.hHead + 1) % UNDO_MAX;
    if (bd.hCount < UNDO_MAX) bd.hCount++;
    snapValid = false;
    if (push) {
      checkStuck();
      if (bd.placed == crates) solved();
    }
    return true;
  }

  void undo() {
    if (st != ST_PLAY) return;
    finishAnim();
    if (bd.hCount == 0) {
      if (snapValid) {                     // vrácení restartu
        bd = snap; snapValid = false;
        msg = "vráceno"; msgT = 1.0f;
        gTone(988, 40, 25);
        checkStuck();
      } else gTone(147, 40, 20);
      return;
    }
    bd.hHead = (bd.hHead + UNDO_MAX - 1) % UNDO_MAX;
    bd.hCount--;
    uint8_t h = bd.hist[bd.hHead];
    int d = h & 3;
    bool push = h & 4;
    int px = bd.px, py = bd.py;
    int bx = px - kDx[d], by = py - kDy[d];       // kam se stěhovák vrátí
    if (push) {
      int cx = px + kDx[d], cy = py + kDy[d];
      bd.cell[cy][cx] &= ~C_CRATE;
      bd.cell[py][px] |= C_CRATE;
      cFromX = cx; cFromY = cy; cToX = px; cToY = py;
      bd.pushes--;
      countPlaced();
    } else cFromX = cToX = -1;
    fromX = px; fromY = py;
    bd.px = bx; bd.py = by;
    bd.face = d;
    bd.moves--;
    animT = 0;
    gTone(740, 25, 20);
    if (push) checkStuck();
  }

  void restart() {
    if (st != ST_PLAY) return;
    if (bd.moves == 0) return;
    Board keep = bd;
    loadLevel(level);
    snap = keep; snapValid = true;
    st = ST_PLAY;                          // bez úvodního banneru
    msg = "znovu od začátku"; msgT = 1.6f;
    static const Note RS[] = {{784, 50}, {523, 50}, {392, 90}};
    if (cfg.sound) sfxPlay(RS, 3, 35);
    gVibe(40);
    softRezero();
  }

  void solved() {
    st = ST_SOLVED; stT = 0;
    burstDone = false;
    msg = nullptr;
    gameSaveProgress(level + 1);
  }

  void burst() {
    burstDone = true;
    gSfxLevel();
    gVibe(120);
    int n = 0;
    for (int y = 0; y < lh; y++)
      for (int x = 0; x < lw; x++) {
        if (!(bd.cell[y][x] & C_CRATE)) continue;
        float cx = ox + x * TILE + 3.5f, cy = oy + y * TILE + 3.5f;
        for (int k = 0; k < 6; k++) {
          for (auto &p : parts) {
            if (p.life > 0) continue;
            float a = k * (2 * PI / 6) + n * 0.5f + gRandf(-0.2f, 0.2f), s = gRandf(28, 46);
            p.x = cx; p.y = cy; p.vx = cosf(a) * s; p.vy = sinf(a) * s; p.life = gRandf(0.45f, 0.8f);
            break;
          }
        }
        n++;
      }
  }

  // novou nulu náklonu převezme jen při desce držené zhruba v klidu (dorovná pomalý posun držení)
  void softRezero() {
    if (fabsf(gTiltX(25)) < 0.3f && fabsf(gTiltY(25)) < 0.3f) gTiltZero();
  }

  void nextLevel() {
    if (level + 1 >= LEVEL_COUNT) { gameOver(LEVEL_COUNT, "Všechny úrovně!"); return; }
    loadLevel(level + 1);
    softRezero();
  }

  // ---------------------------------------------------------------- chůze náklonem
  float comp(int d, float tx, float ty) const { return d == 0 ? -ty : d == 1 ? tx : d == 2 ? ty : -tx; }

  void tiltWalk(float dt) {
    float tx = gTiltX(25), ty = gTiltY(25);
    int d = 0;
    float mag = -1;
    for (int k = 0; k < 4; k++) { float v = comp(k, tx, ty); if (v > mag) { mag = v; d = k; } }
    // hystereze osy: při šikmém náklonu se směr nepřeklápí sem a tam
    if (holdDir >= 0) {
      float h = comp(holdDir, tx, ty);
      if (h > TILT_ON - 0.08f && mag < h + 0.15f) { d = holdDir; mag = h; }
    }
    tiltShow = mag > 0.3f ? d : -1;
    tiltFull = mag >= TILT_ON;
    if (mag < TILT_OFF) { holdDir = lastDir = -1; walkT = 0; needNeutral = false; return; }
    walkT += dt;
    if (mag < TILT_ON) { holdDir = -1; return; }
    if (needNeutral) return;
    if (holdDir == d) {
      repT -= dt;
      if (repT <= 0) { step(d); repT += REP_NEXT; }
      return;
    }
    // nový směr: po 2 s nepřetržité chůze nejdřív vyrovnat (proti ujíždění)
    if (lastDir >= 0 && d != lastDir && walkT > RUNAWAY_S) { needNeutral = true; holdDir = -1; return; }
    holdDir = d; lastDir = d;
    repT = REP_FIRST;
    step(d);
  }

  // ---------------------------------------------------------------- kreslení
  void tileXY(float gx, float gy, int &x, int &y) const {
    x = ox + lroundf(gx * TILE);
    y = oy + lroundf(gy * TILE);
  }

  void drawBoard(int sx, int sy, uint32_t t) {
    float k = animT / SLIDE_S;                       // lineárně: při 25 fps nejplynulejší
    bool sliding = animT < SLIDE_S;
    bool flash = st == ST_SOLVED && stT < 0.9f && ((int)(stT * 10) & 1);
    for (int y = 0; y < lh; y++)
      for (int x = 0; x < lw; x++) {
        uint8_t c = bd.cell[y][x];
        int X = ox + x * TILE + sx, Y = oy + y * TILE + sy;
        if (c & C_WALL) { drawWall(X, Y); continue; }
        if (!(c & C_FLOOR)) continue;
        u8g2.drawPixel(X + 7, Y + 7);                 // řídké tečky podlahy
        if (c & C_CRATE) {
          if (sliding && x == cToX && y == cToY) continue;   // kreslí se v pohybu níž
          if ((c & C_TGT) && !flash) blit7(SPR_CRATE_ON, X, Y);
          else if (stuck[y][x] && ((t / 300) & 1)) blit7(SPR_STUCK, X, Y);   // zaseknutá bedna bliká "!"
          else blit7(SPR_CRATE, X, Y);
        } else if (c & C_TGT) blit7(SPR_TARGET, X, Y);
      }
    // bedna v pohybu
    if (sliding && cToX >= 0) {
      int X, Y;
      tileXY(lerpf(cFromX, cToX, k), lerpf(cFromY, cToY, k), X, Y);
      u8g2.setDrawColor(0); u8g2.drawBox(X + sx, Y + sy, 7, 7); u8g2.setDrawColor(1);
      blit7(SPR_CRATE, X + sx, Y + sy);
    }
    // stěhovák
    int X, Y;
    if (sliding) tileXY(lerpf(fromX, bd.px, k), lerpf(fromY, bd.py, k), X, Y);
    else tileXY(bd.px, bd.py, X, Y);
    if (bumpT > 0) {
      int b = lroundf(sinf((0.16f - bumpT) / 0.16f * PI) * 2);
      X += kDx[bumpDir] * b; Y += kDy[bumpDir] * b;
    }
    X += sx; Y += sy;
    // vymazat podklad (značku) pod postavou
    u8g2.setDrawColor(0); u8g2.drawBox(X, Y, 7, 7); u8g2.setDrawColor(1);
    if (st == ST_SOLVED && stT > 0.15f) blit7(SPR_CHEER[(t / 220) & 1], X, Y);
    else {
      int fr = (sliding && animT < SLIDE_S * 0.7f) ? 1 : 0;   // krok: nohy u sebe, pak rozkročeno
      blit7(SPR_WORKER[bd.face][fr], X, Y);
    }
    // ukazatel směru: tlačítka = kam vede krok, náklon = kam se nakláníš
    // (slabý náklon = tečka, dost na krok = šipka, čeká na vyrovnání = bliká)
    if (st == ST_PLAY && !sliding) {
      int d = buttons() ? bd.face : tiltShow;
      bool full = buttons() || tiltFull;
      int fx = bd.px + kDx[d < 0 ? 0 : d], fy = bd.py + kDy[d < 0 ? 0 : d];
      bool freeAhead = !blocked(fx, fy) && !(bd.cell[fy][fx] & C_CRATE);
      if (d >= 0 && freeAhead && !(needNeutral && ((t / 180) & 1))) {
        // čárka v 1px mezeře mezi dlaždicemi (jen před volným políčkem, ať nesplývá s bednou)
        int cx = X + 3 + kDx[d] * 4, cy = Y + 3 + kDy[d] * 4;
        u8g2.drawPixel(cx, cy);
        if (full) {
          u8g2.drawPixel(cx - kDy[d], cy - kDx[d]);
          u8g2.drawPixel(cx + kDy[d], cy + kDx[d]);
        }
      }
    }
  }

  void drawHud() {
    const int HX = 97, HC = 112;
    char b[16];
    for (int y = 0; y < 64; y += 2) u8g2.drawPixel(VIEW_W, y);
    u8g2.setFont(FONT_TINY);
    textC(HC, 6, "úroveň");
    u8g2.setFont(FONT_BOLD);
    snprintf(b, sizeof(b), "%d", level + 1);
    textC(HC, 16, b);
    u8g2.setFont(FONT_TINY);
    auto row = [&](int y, const char *label, int v) {
      u8g2.drawUTF8(HX, y, label);
      gHudNum(128, y, v, true);
    };
    row(26, "tahy", bd.moves);
    row(33, bd.pushes > 999 ? "pos." : "posun", bd.pushes);
    row(40, "par", LEVELS[level].par);
    drawDottedH(HX, 127, 19);
    drawDottedH(HX, 127, 43);
    // bedny na místě
    blit7(SPR_CRATE_ON, HX, 47);
    u8g2.setFont(FONT_BOLD);
    snprintf(b, sizeof(b), "%d/%d", bd.placed, crates);
    u8g2.drawUTF8(HX + 10, 55, b);
    // dílky postupu
    int w = crates * 4 - 1, x0 = HC - w / 2;
    for (int i = 0; i < crates; i++) {
      if (i < bd.placed) u8g2.drawBox(x0 + i * 4, 59, 3, 3);
      else u8g2.drawFrame(x0 + i * 4, 59, 3, 3);
    }
  }

  void drawBanner() {
    float k = easeOutBack(clampf(stT / 0.4f, 0, 1));
    int py = lroundf(lerpf(-26, 19, k));
    if (stT > INTRO_S - 0.3f) py = lroundf(lerpf(19, 70, clampf((stT - (INTRO_S - 0.3f)) / 0.3f, 0, 1)));
    gPanel(10, py, 76, 24);
    char b[24];
    snprintf(b, sizeof(b), "Úroveň %d", level + 1);
    u8g2.setFont(FONT_BOLD);
    textC(48, py + 11, b);
    u8g2.setFont(FONT_TINY);
    textC(48, py + 19, LEVELS[level].name);
  }

  void drawSolved() {
    if (stT < 0.55f) return;
    float k = easeOutBack(clampf((stT - 0.55f) / 0.4f, 0, 1));
    int py = lroundf(lerpf(-34, 15, k));
    gPanel(6, py, 84, 34);
    u8g2.setFont(FONT_BOLD);
    textC(48, py + 11, "Hotovo!");
    char b[40];
    int par = LEVELS[level].par;
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "%d %s \xC2\xB7 par %d", bd.moves, pluralTahu(bd.moves), par);
    textC(48, py + 20, b);
    if (bd.moves <= par) textC(48, py + 27, "perfektní - na par!");
    else { snprintf(b, sizeof(b), "o %d nad par", bd.moves - par); textC(48, py + 27, b); }
    // odpočet do další úrovně (nebo dotyk)
    int w = lroundf(64 * clampf(1 - (stT - 0.55f) / SOLVED_S, 0, 1));
    if (w > 0) u8g2.drawHLine(48 - w / 2, py + 30, w);
  }

  void drawMessage(const char *s, uint32_t t, bool blink) {
    if (blink && ((t / 450) % 3) == 2) return;
    u8g2.setFont(FONT_TINY);
    int w = textW(s) + 8;
    // nahoře nebo dole podle toho, kde stojí stěhovák (ať ho nezakryje)
    int y = (oy + bd.py * TILE) > 30 ? 2 : 51;
    gPanel(48 - w / 2, y, w, 11);
    textC(48, y + 8, s);
  }

public:
  const char *name() const override { return "Stěhovák"; }
  const char *tagline() const override { return "dotlač bedny na místa"; }
  const char *ctl1() const override {
    return buttons() ? KU KD " otočit  " KO " krok vpřed" : "nakláněj = chůze  " KO " zpět tah";
  }
  const char *ctl2() const override {
    return buttons() ? "držet " KU " zpět tah, " KD " znovu" : KU " vyrovnat  držet " KD " = znovu";
  }
  const char *unit() const override { return "úrovní"; }
  uint32_t accent() const override { return ACCENT; }
  const char *option() const override {
    return buttons() ? "chůze: tlačítka" : "chůze: náklon";
  }
  void nextOption() override { if (gHasImu()) opt = (opt + 1) % 2; }

  void icon(int x, int y, uint32_t t) override {
    // stěhovák dotlačí bednu na značku (větší kresba 10x10 než ve hře)
    for (int j = 0; j < 7; j++)                      // cihly nahoře a dole (mimo zaoblené rohy)
      for (int i = 3; i < 29; i++) {
        bool lit = j != 3 && ((j < 3) ? (i % 8 != 3) : (i % 8 != 7));
        if (lit) { u8g2.drawPixel(x + i, y + 1 + j); u8g2.drawPixel(x + i, y + 24 + j); }
      }
    float ph = t ? fmodf(t / 1000.0f, 3.0f) : 1.0f;
    float push = clampf((ph - 0.5f) / 0.9f, 0, 1);
    int off = lroundf(easeInOutCubic(push) * 10);
    bool done = ph >= 1.4f;
    const int RY = y + 11;
    drawSprite(ICON_TARGET, 9, x + 21, RY);
    int cx = x + 11 + off, wx = x + 1 + off;
    drawSprite(done ? ICON_CRATE_ON : ICON_CRATE, 10, cx, RY);
    if (done) drawSprite(((int)(ph * 4)) & 1 ? ICON_CHEER_B : ICON_CHEER_A, 10, wx, RY);
    else drawSprite((push > 0 && push < 1 && ((int)(ph * 8) & 1)) ? ICON_WORKER_B : ICON_WORKER_A, 10, wx, RY);
    if (done && ph < 2.1f) {                          // jiskry kolem usazené bedny
      float k = (ph - 1.4f) / 0.7f;
      int r = 7 + lroundf(k * 5);
      for (int a = 0; a < 8; a++) {
        float an = a * PI / 4 + 0.39f;
        int px = cx + 5 + lroundf(cosf(an) * r), py = RY + 5 + lroundf(sinf(an) * r * 0.6f);
        if (px >= x + 1 && px < x + 31 && py >= y + 8 && py < y + 24) u8g2.drawPixel(px, py);
      }
    }
  }

  void start() override {
    int best = (int)gameBest();
    int lv = best >= LEVEL_COUNT ? 0 : best;       // vše vyřešeno -> znovu od první
    loadLevel(lv);
  }

  void onEvent(const Event &e) override {
    if (gameIsOver()) return;
    if (st == ST_INTRO) {
      if (e.key == K_OK && e.type == EV_PRESS && stT > 0.3f) { st = ST_PLAY; stT = 0; }
      return;
    }
    if (st == ST_SOLVED) {
      if (e.key == K_OK && e.type == EV_PRESS && stT > 0.9f) nextLevel();
      return;
    }
    // opakované "zpět" při držení
    if (e.type == EV_RELEASE && undoKey == (int)e.key) undoKey = -1;
    if (e.type == EV_REPEAT && undoKey == (int)e.key) {
      if (e.t - undoMs >= 220) { undo(); undoMs = e.t; }
      return;
    }
    bool bm = buttons();
    switch (e.key) {
      case K_UP:
        if (bm && e.type == EV_PRESS) { faceAtPress = bd.face; bd.face = (bd.face + 3) % 4; gTone(1500, 6, 12); }
        if (!bm && e.type == EV_SHORT) { gTiltZero(); needNeutral = false; msg = "náklon vyrovnán"; msgT = 1.0f; gTone(1200, 30, 20); }
        if (e.type == EV_LONG) {
          if (bm) bd.face = faceAtPress;
          undo(); undoKey = K_UP; undoMs = e.t;
        }
        break;
      case K_DOWN:
        if (bm && e.type == EV_PRESS) { faceAtPress = bd.face; bd.face = (bd.face + 1) % 4; gTone(1500, 6, 12); }
        if (e.type == EV_LONG) {
          if (bm) bd.face = faceAtPress;
          restart();
        }
        break;
      case K_OK:
        if (bm) {
          if (e.type == EV_SHORT) step(bd.face);
          if (e.type == EV_LONG) { undo(); undoKey = K_OK; undoMs = e.t; }
        } else {
          if (e.type == EV_PRESS) undo();
          if (e.type == EV_LONG) { undo(); undoKey = K_OK; undoMs = e.t; }
        }
        break;
      default: break;
    }
  }

  void update(float dt) override {
    for (auto &p : parts)
      if (p.life > 0) {
        p.x += p.vx * dt; p.y += p.vy * dt;
        p.vx *= 0.9f; p.vy *= 0.9f;
        p.life -= dt;
      }
    if (animT < SLIDE_S) animT = min(SLIDE_S, animT + dt);
    if (bumpT > 0) bumpT = max(0.0f, bumpT - dt);
    if (msgT > 0) msgT = max(0.0f, msgT - dt);
    if (anyStuck) stuckT += dt;
    if (gameIsOver()) {
      for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 700.0f + i * 0.2f, 1, 0.5f);
      return;
    }
    stT += dt;
    switch (st) {
      case ST_INTRO:
        if (stT > INTRO_S) { st = ST_PLAY; stT = 0; }
        gLedsBar(crates ? (float)bd.placed / crates : 0, ACCENT, 0.04f);
        break;
      case ST_PLAY:
        if (!buttons()) tiltWalk(dt);
        else { tiltShow = -1; needNeutral = false; }
        lockT = needNeutral ? lockT + dt : 0;
        if (anyStuck) gLedsFill(rgbScale(0xFF2000, 0.05f + 0.3f * wave01(0.8f)));
        else gLedsBar(crates ? (float)bd.placed / crates : 0, ACCENT, 0.04f);
        break;
      case ST_SOLVED:
        if (!burstDone && animT >= SLIDE_S) burst();
        for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 600.0f + i * 0.2f, 1, 0.6f);
        if (stT > SOLVED_S + 0.55f) nextLevel();
        break;
    }
  }

  void draw() override {
    uint32_t t = millis();
    int sx, sy;
    gShakeOff(sx, sy);
    pushClip(0, 0, VIEW_W, 64);
    drawBoard(sx, sy, t);
    for (auto &p : parts)
      if (p.life > 0) {
        int px = lroundf(p.x), py = lroundf(p.y);
        if (px >= 0 && px < VIEW_W && py >= 0 && py < 64) u8g2.drawPixel(px, py);
      }
    popClip();
    drawHud();
    if (st == ST_INTRO) drawBanner();
    else if (st == ST_SOLVED && !gameIsOver()) drawSolved();
    else if (msgT > 0 && msg) drawMessage(msg, t, false);
    else if (lockT > 0.6f) drawMessage("vyrovnej desku", t, false);
    else if (anyStuck && stuckT > 0.3f) drawMessage("zaseknuto - vrať tah", t, true);
  }
};

GStehovak inst;
}  // namespace

Game &G_STEHOVAK = inst;
