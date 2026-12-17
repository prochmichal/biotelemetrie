// =====================================================================
//  game_trpelivka.cpp – Trpělivka: nakláněním desky dostaň všechny
//  kuličky do jamek najednou (jako klasická trpělivka do dlaně).
//
//  Kuličky se kutálí podle náklonu (valivý odpor, odrazy od okraje tácu,
//  pružné srážky mezi sebou, kolíky, lišty a pohyblivé překážky). Jamka je
//  mělká prohlubeň: kulička se do ní stáčí a zapadne, když jede dost pomalu.
//  Usazenou kuličku vyhodí prudký náklon, škubnutí deskou, otřes (změna |a|)
//  nebo rychlý náraz jiné kuličky. Do jedné jamky se vejde jen jedna.
//  Úroveň je hotová, když jsou všechny kuličky v jamkách aspoň 1 s.
//
//  Režimy (BTN2 na úvodní kartě): 10 navržených úrovní (konec "Hotovo!"),
//  nebo "3 minuty" – co nejvíc úrovní za 3 min (po 10. se úrovně generují).
// =====================================================================
#include "games.h"

namespace {

// ------------------------------------------------ hřiště
const int VIEW_Y = 8;                  // pod řádkem HUD
const float TCX = 64, TCY = 36;        // střed tácu [px]

// ------------------------------------------------ fyzika (ladit na desce)
const float BALL_R = 2.5f;             // poloměr kuličky [px]
const float PIN_R = 1.5f;              // pevný kolík
const float BAR_R = 1.0f;              // lišta (polovina tloušťky)
const float MPIN_R = 2.0f;             // pohyblivý kolík
const float TILT_DEG = 20;             // plná výchylka = 20° (+2° mrtvá zóna)
const float TILT_ACC = 210;            // zrychlení při plné výchylce [px/s²]
const float ROLL_DEC = 8;              // valivý odpor [px/s²]
const float DRAG = 0.5f;               // útlum rychlosti [1/s]
const float VMAX = 170;                // [px/s]
const float RIM_E = 0.45f;             // odrazivost okraje tácu
const float BALL_E = 0.85f;            // kulička o kuličku
const float PIN_E = 0.55f;             // kolíky a lišty
const float WELL_R = 6.0f;             // dosah prohlubně jamky [px]
const float WELL_A = 95;               // max. přitažení prohlubně [px/s²]
const float WELL_DAMP = 3.5f;          // útlum v prohlubni [1/s]
const float SETTLE_D = 1.8f;           // zapadne blíž ke středu jamky než [px]
const float SETTLE_V = 30;             // ... a pomaleji než [px/s]
const float POP_TILT = 0.62f;          // vyskočí při náklonu nad 62 % plné výchylky (~14°) v 1. úrovni ...
const float POP_TILT_MIN = 0.44f;      // ... a nad 44 % (~11°) od 10. úrovně
const float POP_HOLD = 0.12f;          // ... trvajícím aspoň [s]
const float POP_V = 38;                // rychlost vyskočení [px/s]
const float POP_CD = 0.35f;            // po vyskočení chvíli nezapadne [s]
const float JOLT_G = 0.45f;            // otřes |a| mimo klid [g], který vyhodí kuličky
const float JOLT_KICK_G = 0.22f;       // slabší otřes jen rozkutálí volné kuličky
const float FLICK_DPS = 240;           // škubnutí = změna náklonu rychlejší než [°/s]
const float HIT_POP = 70;              // náraz kuličky, který vyrazí usazenou [px/s]
const float WIN_HOLD = 1.0f;           // všechny v jamkách aspoň [s]
const float TIME_LIMIT = 180;          // režim na čas [s]
const int LEVELS = 10;
const int MAXB = 5, MAXP = 8, MAXW = 3;
const uint32_t ACCENT = 0x40C0FF;

// ------------------------------------------------ úrovně
// relativně ke středu tácu: 'S' hx hy r = tvar (poloviční rozměry, zaoblení rohů),
// 'H' x y = jamka (počet jamek = počet kuliček), 'P' x y = kolík,
// 'W' x0 y0 x1 y1 = lišta, 'M' typ a b = pohyblivá překážka
// (1 = kolík kyvadlo: amplituda a, výška b; 2 = otočná lišta: půldélka a, rychlost b/10 rad/s),
// 'T' s = limit pro časový bonus
const int8_t LV1[] = {'S', 56, 24, 8, 'H', -14, 0, 'H', 14, 0, 'T', 30, 0};
const int8_t LV2[] = {'S', 56, 24, 24, 'H', -18, -8, 'H', 18, -8, 'H', 0, 10, 'T', 40, 0};
const int8_t LV3[] = {'S', 58, 25, 6, 'H', -30, 0, 'H', 0, 0, 'H', 30, 0,
                      'P', -15, -7, 'P', -15, 7, 'P', 15, -7, 'P', 15, 7, 'T', 50, 0};
const int8_t LV4[] = {'S', 25, 25, 25, 'H', 0, -15, 'H', -13, 8, 'H', 13, 8, 'P', 0, 0, 'T', 50, 0};
const int8_t LV5[] = {'S', 58, 25, 10, 'H', -50, -17, 'H', 50, -17, 'H', -50, 17, 'H', 50, 17, 'T', 70, 0};
const int8_t LV6[] = {'S', 58, 25, 25, 'H', -26, -5, 'H', -26, 5, 'H', 26, -5, 'H', 26, 5,
                      'P', 0, -12, 'P', 0, 12, 'T', 70, 0};
const int8_t LV7[] = {'S', 58, 25, 6, 'W', 0, -12, 0, 12, 'H', -32, -11, 'H', -32, 11, 'H', 32, -11, 'H', 32, 11,
                      'P', -46, 0, 'P', 46, 0, 'T', 75, 0};
const int8_t LV8[] = {'S', 58, 25, 8, 'M', 1, 44, 0, 'H', -22, -14, 'H', 22, -14, 'H', -22, 14, 'H', 22, 14,
                      'P', -48, -16, 'P', 48, 16, 'T', 80, 0};
const int8_t LV9[] = {'S', 25, 25, 25, 'H', 0, 0, 'H', -10, -10, 'H', 10, -10, 'H', -10, 10, 'H', 10, 10,
                      'P', 0, -17, 'P', 0, 17, 'P', -17, 0, 'P', 17, 0, 'T', 90, 0};
const int8_t LV10[] = {'S', 58, 25, 25, 'M', 2, 12, 9, 'H', -42, 0, 'H', 42, 0, 'H', -21, -15, 'H', 21, 15,
                       'H', 0, -18, 'P', -27, 11, 'P', 27, -11, 'T', 100, 0};
const int8_t *const LDATA[LEVELS] = {LV1, LV2, LV3, LV4, LV5, LV6, LV7, LV8, LV9, LV10};
const char *const LNAME[LEVELS] = {"Rozcvička", "Trojice", "Kolíky", "Miska", "Rohy",
                                   "Dvojčata", "Přepážka", "Kyvadlo", "Hvězda", "Mlýnek"};

// ------------------------------------------------ stav
struct Ball {
  float x, y, vx, vy;
  int8_t hole;            // -1 = volná, jinak index jamky
  float popCd;            // po vyskočení chvíli nezapadne
  float holdT;            // jak dlouho ji náklon tlačí ven
  float sinkT;            // animace zapadnutí 0..1
  float hitT;             // záblesk po nárazu
};
Ball balls[MAXB];
int nBalls = 0;
float holeX[MAXB], holeY[MAXB], holeFx[MAXB];   // holeFx = záblesk při zapadnutí
int8_t holeBall[MAXB];
float pinX[MAXP], pinY[MAXP];
int nPins = 0;
float wallP[MAXW][4];
int nWalls = 0;
float trayHx = 56, trayHy = 24, trayCr = 8;
uint8_t mvType = 0;       // 0 nic, 1 kyvadlový kolík, 2 otočná lišta
float mvA = 0, mvB = 0, mvT = 0;
float mvX = 0, mvY = 0, mvVX = 0, mvVY = 0, mvAng = 0, mvOm = 0;
float par = 30;
char lvName[20];
uint8_t bg[1024];         // předkreslené pozadí (tác, jamky, kolíky) ve formátu bufferu SH1106
uint8_t gMode = 0;        // 0 = 10 úrovní, 1 = na čas

struct Spark { float x, y, vx, vy, life; };
Spark sparks[20];

// ------------------------------------------------ geometrie
// vzdálenost od okraje tácu (záporná uvnitř) a vnější normála
float traySdf(float x, float y, float &nx, float &ny) {
  float px = x - TCX, py = y - TCY;
  float qx = fabsf(px) - (trayHx - trayCr), qy = fabsf(py) - (trayHy - trayCr);
  float d;
  if (qx > 0 && qy > 0) {
    float l = sqrtf(qx * qx + qy * qy);
    d = l - trayCr; nx = qx / l; ny = qy / l;
  } else if (qx > qy) { d = qx - trayCr; nx = 1; ny = 0; }
  else { d = qy - trayCr; nx = 0; ny = 1; }
  if (px < 0) nx = -nx;
  if (py < 0) ny = -ny;
  return d;
}
float traySdf(float x, float y) { float a, b; return traySdf(x, y, a, b); }

// nejbližší bod úsečky
void segClosest(float px, float py, float x0, float y0, float x1, float y1, float &qx, float &qy) {
  float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
  float t = l2 > 1e-6f ? clampf(((px - x0) * dx + (py - y0) * dy) / l2, 0, 1) : 0;
  qx = x0 + dx * t; qy = y0 + dy * t;
}

// ------------------------------------------------ kreslení
inline void px(int x, int y) { if ((unsigned)x < 128 && (unsigned)y < 64) u8g2.drawPixel(x, y); }
// plný kruh malého poloměru s ořezem (r=2 -> 5x5 bez rohů)
void discS(int cx, int cy, int r) {
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++)
      if (x * x + y * y <= r * r + r) px(cx + x, cy + y);
}
void bgSet(int x, int y, bool on) {
  if ((unsigned)x >= 128 || y < VIEW_Y || y >= 64) return;
  uint8_t &b = bg[(y >> 3) * 128 + x];
  if (on) b |= 1 << (y & 7); else b &= ~(1 << (y & 7));
}

class GTrpelivka : public Game {
  enum : uint8_t { ST_INTRO = 0, ST_PLAY, ST_WIN };
  uint8_t st = ST_INTRO;
  int level = 1;
  uint32_t score = 0, lastBonus = 0;
  float stT = 0, lvlT = 0, totalT = 0, winT = 0;
  float zeroT = 0;               // nápis "vyrovnáno"
  float tonCd = 0;               // omezení cvakání při srážkách
  float ptx = 0, pty = 0;        // náklon minulého snímku [°] (škubnutí)
  bool tiltInit = false;
  uint32_t lastHw = 0;
  float gBase = 1;               // klidová |a| [g]
  float joltShow = 0;

  // ---------------------------------------------------------- úrovně
  void loadLevel() {
    nBalls = 0; nPins = 0; nWalls = 0; mvType = 0; mvT = 0;
    if (level <= LEVELS) {
      const int8_t *p = LDATA[level - 1];
      while (*p) {
        int8_t op = *p++;
        if (op == 'S') { trayHx = p[0]; trayHy = p[1]; trayCr = p[2]; p += 3; }
        else if (op == 'H') { if (nBalls < MAXB) { holeX[nBalls] = TCX + p[0]; holeY[nBalls] = TCY + p[1]; nBalls++; } p += 2; }
        else if (op == 'P') { if (nPins < MAXP) { pinX[nPins] = TCX + p[0]; pinY[nPins] = TCY + p[1]; nPins++; } p += 2; }
        else if (op == 'W') {
          if (nWalls < MAXW) { for (int k = 0; k < 4; k++) wallP[nWalls][k] = (k & 1 ? TCY : TCX) + p[k]; nWalls++; }
          p += 4;
        } else if (op == 'M') { mvType = p[0]; mvA = p[1]; mvB = p[2]; p += 3; }
        else if (op == 'T') { par = p[0]; p += 1; }
        else break;
      }
      snprintf(lvName, sizeof(lvName), "%s", LNAME[level - 1]);
    } else genLevel();
    for (int h = 0; h < nBalls; h++) { holeBall[h] = -1; holeFx[h] = 0; }
    updateMover(0);
    scatter();
    buildBg();
    for (auto &s : sparks) s.life = 0;
    lvlT = 0; winT = 0;
  }

  // náhodná úroveň (režim na čas po 10. úrovni)
  void genLevel() {
    int k = gRand(3);
    if (k == 0) { trayHx = 58; trayHy = 25; trayCr = 6 + gRand(5); }
    else if (k == 1) { trayHx = 50 + gRand(9); trayHy = 22 + gRand(4); trayCr = trayHy; }
    else { trayHx = trayHy = trayCr = 25; }
    int extra = level - LEVELS;
    int nb = min(5, 3 + extra / 2);
    if (k == 2) nb = min(nb, 4);
    mvType = extra >= 3 && k != 2 ? 1 + gRand(2) : 0;
    if (mvType == 1) { mvA = trayHx - 12; mvB = 0; }
    if (mvType == 2) { mvA = 11; mvB = gRand(2) ? 9 : -9; }
    float minHole = extra >= 2 ? 9.5f : 12.0f;
    for (int tries = 0; tries < 400 && nBalls < nb; tries++) {
      float x = TCX + gRandf(-trayHx, trayHx), y = TCY + gRandf(-trayHy, trayHy);
      if (traySdf(x, y) > -(BALL_R + 1.2f)) continue;
      if (mvType == 1 && fabsf(y - TCY - mvB) < 8) continue;
      if (mvType == 2 && hypotf(x - TCX, y - TCY) < mvA + 6) continue;
      bool ok = true;
      for (int h = 0; h < nBalls; h++) if (hypotf(x - holeX[h], y - holeY[h]) < minHole) ok = false;
      if (!ok) continue;
      holeX[nBalls] = x; holeY[nBalls] = y; nBalls++;
    }
    if (nBalls < 2) {                       // pojistka, kdyby se jamky nevešly
      nBalls = 2; holeX[0] = TCX - 14; holeX[1] = TCX + 14; holeY[0] = holeY[1] = TCY + (mvType == 1 ? 12 : 0);
    }
    int np = min(MAXP, extra / 2 + (int)gRand(3));
    for (int tries = 0; tries < 300 && nPins < np; tries++) {
      float x = TCX + gRandf(-trayHx, trayHx), y = TCY + gRandf(-trayHy, trayHy);
      if (traySdf(x, y) > -7) continue;
      if (mvType == 1 && fabsf(y - TCY - mvB) < 6) continue;
      if (mvType == 2 && hypotf(x - TCX, y - TCY) < mvA + 5) continue;
      bool ok = true;
      for (int h = 0; h < nBalls; h++) if (hypotf(x - holeX[h], y - holeY[h]) < 8) ok = false;
      for (int i = 0; i < nPins; i++) if (hypotf(x - pinX[i], y - pinY[i]) < 9) ok = false;
      if (ok) { pinX[nPins] = x; pinY[nPins] = y; nPins++; }
    }
    par = 25 + 12 * nBalls + 5 * nPins;
    snprintf(lvName, sizeof(lvName), "Výzva %d", extra);
  }

  bool freeSpot(float x, float y, int upto) const {
    if (traySdf(x, y) > -(BALL_R + 1)) return false;
    for (int h = 0; h < nBalls; h++) if (hypotf(x - holeX[h], y - holeY[h]) < WELL_R + 3) return false;
    for (int i = 0; i < nPins; i++) if (hypotf(x - pinX[i], y - pinY[i]) < BALL_R + PIN_R + 2) return false;
    for (int w = 0; w < nWalls; w++) {
      float qx, qy;
      segClosest(x, y, wallP[w][0], wallP[w][1], wallP[w][2], wallP[w][3], qx, qy);
      if (hypotf(x - qx, y - qy) < BALL_R + BAR_R + 2) return false;
    }
    if (mvType == 1 && fabsf(y - mvY) < BALL_R + MPIN_R + 2) return false;
    if (mvType == 2 && hypotf(x - TCX, y - TCY) < mvA + 5) return false;
    for (int i = 0; i < upto; i++) if (hypotf(x - balls[i].x, y - balls[i].y) < 2 * BALL_R + 1.5f) return false;
    return true;
  }

  // rozházet kuličky po tácu
  void scatter() {
    for (int h = 0; h < nBalls; h++) holeBall[h] = -1;
    for (int i = 0; i < nBalls; i++) {
      Ball &b = balls[i];
      b = Ball{TCX, TCY, 0, 0, -1, 0, 0, 0, 0};
      for (int tries = 0; tries < 300; tries++) {
        float x = TCX + gRandf(-trayHx + 3, trayHx - 3), y = TCY + gRandf(-trayHy + 3, trayHy - 3);
        if (freeSpot(x, y, i)) { b.x = x; b.y = y; break; }
      }
    }
  }

  // ---------------------------------------------------------- pozadí
  void buildBg() {
    memset(bg, 0, sizeof(bg));
    for (int y = VIEW_Y; y < 64; y++)
      for (int x = 0; x < 128; x++) {
        float nx, ny, d = traySdf(x, y, nx, ny);
        bool on;
        if (d <= 0.5f) {
          // dno tácu: řídký rastr, u okraje hustší (žlábek)
          on = d > -2.0f ? gDither(x, y, 0.32f) : gDither(x, y, 0.13f);
        } else if (d <= 2.5f) on = true;                                // okraj
        else if (d <= 3.6f) on = (nx + ny > 0.2f) && ((x + y) & 1);    // stín pod okrajem
        else on = (y % 4 == 1) && ((x * 5 + (y / 4) * 11) % 13 < 3);      // dřevěný stůl kolem tácu
        if (on) bgSet(x, y, true);
      }
    // jamky: tmavý kruh, osvětlený spodní okraj (prohlubeň svítí zprava dole)
    for (int h = 0; h < nBalls; h++) {
      int cx = (int)lroundf(holeX[h]), cy = (int)lroundf(holeY[h]);
      for (int y = -6; y <= 6; y++)
        for (int x = -6; x <= 6; x++) {
          float r = sqrtf((float)(x * x + y * y));
          if (r <= 3.7f) bgSet(cx + x, cy + y, false);
          else if (r <= 4.6f) bgSet(cx + x, cy + y, x + y >= 0 || ((x + y) & 1) == 0);
          else if (r <= 5.6f) bgSet(cx + x, cy + y, false);
        }
    }
    // kolíky
    for (int i = 0; i < nPins; i++) {
      int cx = (int)lroundf(pinX[i]), cy = (int)lroundf(pinY[i]);
      for (int y = -3; y <= 3; y++)
        for (int x = -3; x <= 3; x++) {
          int d2 = x * x + y * y;
          if (d2 <= 2) bgSet(cx + x, cy + y, true);
          else if (d2 <= 8) bgSet(cx + x, cy + y, x == 1 && y == 2);   // stín
        }
    }
    // lišty
    for (int w = 0; w < nWalls; w++) {
      float x0 = wallP[w][0], y0 = wallP[w][1], x1 = wallP[w][2], y1 = wallP[w][3];
      int xa = (int)min(x0, x1) - 3, xb = (int)max(x0, x1) + 3, ya = (int)min(y0, y1) - 3, yb = (int)max(y0, y1) + 3;
      for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
          float qx, qy;
          segClosest(x, y, x0, y0, x1, y1, qx, qy);
          float d = hypotf(x - qx, y - qy);
          if (d <= BAR_R + 0.3f) bgSet(x, y, true);
          else if (d <= BAR_R + 1.5f) bgSet(x, y, false);
        }
    }
  }

  // ---------------------------------------------------------- pohyblivá překážka
  void updateMover(float dt) {
    mvT += dt;
    if (mvType == 1) {
      float w = 1.1f;
      float nx = TCX + mvA * sinf(mvT * w), ny = TCY + mvB;
      mvVX = mvA * w * cosf(mvT * w); mvVY = 0;
      mvX = nx; mvY = ny;
    } else if (mvType == 2) {
      mvOm = mvB / 10.0f;
      mvAng = mvT * mvOm;
    }
  }

  // ---------------------------------------------------------- srážky
  // kulička x kruh (ox, oy, r) pohybující se rychlostí (ovx, ovy); vrací rychlost nárazu
  static float hitCircle(Ball &b, float ox, float oy, float r, float ovx, float ovy, float e) {
    float dx = b.x - ox, dy = b.y - oy, md = BALL_R + r, d2 = dx * dx + dy * dy;
    if (d2 >= md * md) return 0;
    float d = sqrtf(d2), nx, ny;
    if (d < 1e-4f) { nx = 0; ny = -1; } else { nx = dx / d; ny = dy / d; }
    b.x = ox + nx * md; b.y = oy + ny * md;
    float vn = (b.vx - ovx) * nx + (b.vy - ovy) * ny;
    if (vn < 0) { b.vx -= (1 + e) * vn * nx; b.vy -= (1 + e) * vn * ny; return -vn; }
    return 0;
  }
  static float hitRim(Ball &b) {
    float nx, ny, d = traySdf(b.x, b.y, nx, ny);
    if (d <= -BALL_R) return 0;
    b.x -= nx * (d + BALL_R); b.y -= ny * (d + BALL_R);
    float vn = b.vx * nx + b.vy * ny;
    if (vn > 0) { b.vx -= (1 + RIM_E) * vn * nx; b.vy -= (1 + RIM_E) * vn * ny; return vn; }
    return 0;
  }
  float hitObstacles(Ball &b) {
    float imp = 0;
    for (int i = 0; i < nPins; i++) imp = max(imp, hitCircle(b, pinX[i], pinY[i], PIN_R, 0, 0, PIN_E));
    for (int w = 0; w < nWalls; w++) {
      float qx, qy;
      segClosest(b.x, b.y, wallP[w][0], wallP[w][1], wallP[w][2], wallP[w][3], qx, qy);
      imp = max(imp, hitCircle(b, qx, qy, BAR_R, 0, 0, PIN_E));
    }
    if (mvType == 1) imp = max(imp, hitCircle(b, mvX, mvY, MPIN_R, mvVX, mvVY, PIN_E));
    else if (mvType == 2) {
      float ca = cosf(mvAng) * mvA, sa = sinf(mvAng) * mvA, qx, qy;
      segClosest(b.x, b.y, TCX - ca, TCY - sa, TCX + ca, TCY + sa, qx, qy);
      imp = max(imp, hitCircle(b, qx, qy, BAR_R + 0.3f, -mvOm * (qy - TCY), mvOm * (qx - TCX), PIN_E));
    }
    return imp;
  }

  // ---------------------------------------------------------- jamky
  void settle(int i, int h) {
    Ball &b = balls[i];
    b.hole = h; holeBall[h] = i;
    b.x = holeX[h]; b.y = holeY[h]; b.vx = b.vy = 0;
    b.sinkT = 0; b.holdT = 0;
    holeFx[h] = 1;
    gTone(2400, 9, 35);
    gVibe(22);
  }
  void popOut(int i, float dx, float dy, float spd) {
    Ball &b = balls[i];
    if (b.hole < 0) return;
    holeBall[b.hole] = -1;
    b.hole = -1;
    float l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-3f) { float a = gRandf(0, 2 * PI); dx = cosf(a); dy = sinf(a); l = 1; }
    b.vx = dx / l * spd; b.vy = dy / l * spd;
    b.popCd = POP_CD; b.holdT = 0;
    gTone(700, 18, 30);
  }

  // max. odchylka |a| od klidu ze vzorků 100 Hz od minulého snímku [g]
  float readJolt() {
    if (!gHasImu()) return 0;
    uint32_t w = imu.hw, n = w - lastHw;
    lastHw = w;
    if (n > 40) n = 40;
    float mx = 0;
    for (uint32_t i = w - n; i != w; i++) {
      float a = imu.hm[i & (IMU_HIST - 1)] / 1000.0f;
      mx = max(mx, fabsf(a - gBase));
      gBase += (a - gBase) * 0.01f;
    }
    return mx;
  }

  float popTilt() const { return max(POP_TILT_MIN, POP_TILT - (POP_TILT - POP_TILT_MIN) * (level - 1) / (LEVELS - 1)); }

  void physics(float dt) {
    float tx = gTiltX(TILT_DEG), ty = gTiltY(TILT_DEG);
    float ax = tx * TILT_ACC, ay = ty * TILT_ACC;
    float tmag = sqrtf(tx * tx + ty * ty);
    // škubnutí (rychlá změna náklonu) a otřes
    float dX = gTiltX(90) * 90, dY = gTiltY(90) * 90;
    if (!tiltInit) { ptx = dX; pty = dY; tiltInit = true; }
    float rate = sqrtf((dX - ptx) * (dX - ptx) + (dY - pty) * (dY - pty)) / max(dt, 0.005f);
    float fdx = dX - ptx, fdy = dY - pty;
    ptx = dX; pty = dY;
    float jolt = readJolt();
    joltShow = max(joltShow - dt * 3, jolt > JOLT_KICK_G ? min(1.0f, jolt) : 0.0f);

    for (int i = 0; i < nBalls; i++) {
      Ball &b = balls[i];
      b.hitT = max(0.0f, b.hitT - dt);
      if (b.hole >= 0) {
        b.sinkT = min(1.0f, b.sinkT + dt * 8);
        if (tmag > popTilt()) {
          b.holdT += dt;
          if (b.holdT > POP_HOLD) { popOut(i, tx, ty, POP_V); continue; }
        } else b.holdT = 0;
        if (jolt > JOLT_G) { popOut(i, gRandf(-1, 1), gRandf(-1, 1), POP_V + 70 * (jolt - JOLT_G)); continue; }
        if (rate > FLICK_DPS) popOut(i, fdx + gRandf(-0.3f, 0.3f) * fabsf(fdy), fdy + gRandf(-0.3f, 0.3f) * fabsf(fdx), POP_V);
      } else {
        b.popCd = max(0.0f, b.popCd - dt);
        if (jolt > JOLT_KICK_G) {             // otřes rozkutálí i volné kuličky
          float a = gRandf(0, 2 * PI), k = 25 * min(2.0f, jolt / JOLT_KICK_G);
          b.vx += cosf(a) * k; b.vy += sinf(a) * k;
        }
      }
    }
    if (jolt > JOLT_G) gVibe(40);

    // podkroky, aby rychlá kulička nepřeskočila překážku
    float vmax = 0;
    for (int i = 0; i < nBalls; i++) vmax = max(vmax, fabsf(balls[i].vx) + fabsf(balls[i].vy));
    if (mvType) vmax += mvA * 1.2f;
    int steps = min(10, max(2, (int)ceilf(vmax * dt / 0.8f)));
    float h = dt / steps;
    float impRim = 0, impBall = 0;
    for (int s = 0; s < steps; s++) {
      updateMover(h);
      for (int i = 0; i < nBalls; i++) {
        Ball &b = balls[i];
        if (b.hole >= 0) continue;
        float fx = ax, fy = ay;
        // prohlubně volných jamek
        float damp = DRAG;
        if (b.popCd <= 0)
          for (int k = 0; k < nBalls; k++) {
            if (holeBall[k] >= 0) continue;
            float dx = holeX[k] - b.x, dy = holeY[k] - b.y, d = sqrtf(dx * dx + dy * dy);
            if (d >= WELL_R || d < 1e-3f) continue;
            float u = d / WELL_R;
            float a = WELL_A * sinf(PI * u);
            fx += dx / d * a; fy += dy / d * a;
            damp += WELL_DAMP * (1 - u);
          }
        b.vx += fx * h; b.vy += fy * h;
        float sp = sqrtf(b.vx * b.vx + b.vy * b.vy);
        if (sp > 1e-4f) {
          float ns = max(0.0f, sp - ROLL_DEC * h) * expf(-damp * h);
          if (ns > VMAX) ns = VMAX;
          b.vx *= ns / sp; b.vy *= ns / sp;
        }
        b.x += b.vx * h; b.y += b.vy * h;
        float imp = hitObstacles(b);
        if (imp > 25) b.hitT = 0.1f;
        impRim = max(impRim, max(imp, hitRim(b)));
      }
      // kulička o kuličku
      for (int i = 0; i < nBalls; i++)
        for (int j = i + 1; j < nBalls; j++) {
          Ball &a = balls[i], &c = balls[j];
          float dx = c.x - a.x, dy = c.y - a.y, d2 = dx * dx + dy * dy, md = 2 * BALL_R;
          if (d2 >= md * md) continue;
          float d = sqrtf(d2), nx, ny;
          if (d < 1e-4f) { nx = 1; ny = 0; } else { nx = dx / d; ny = dy / d; }
          bool ai = a.hole >= 0, ci = c.hole >= 0;
          if (ai && ci) continue;
          float vn = (c.vx - a.vx) * nx + (c.vy - a.vy) * ny;   // < 0 = blíží se
          if ((ai || ci) && -vn > HIT_POP) {                   // prudký náraz vyrazí usazenou
            if (ai) popOut(i, -nx, -ny, 1); else popOut(j, nx, ny, 1);
            a.vx = ai ? 0 : a.vx; a.vy = ai ? 0 : a.vy;
            c.vx = ci ? 0 : c.vx; c.vy = ci ? 0 : c.vy;
            ai = ci = false;
            vn = (c.vx - a.vx) * nx + (c.vy - a.vy) * ny;
          }
          if (ai || ci) {                                      // usazená = pevná překážka
            Ball &m = ai ? c : a;
            float sgn = ai ? 1.0f : -1.0f;
            m.x = (ai ? a.x : c.x) + sgn * nx * md; m.y = (ai ? a.y : c.y) + sgn * ny * md;
            float v = (m.vx * nx + m.vy * ny) * sgn;
            if (v < 0) { m.vx -= sgn * (1 + BALL_E * 0.6f) * v * nx; m.vy -= sgn * (1 + BALL_E * 0.6f) * v * ny; impBall = max(impBall, -v); }
            continue;
          }
          float push = (md - d) * 0.5f;
          a.x -= nx * push; a.y -= ny * push; c.x += nx * push; c.y += ny * push;
          if (vn < 0) {
            float j2 = -(1 + BALL_E) * vn * 0.5f;
            a.vx -= j2 * nx; a.vy -= j2 * ny; c.vx += j2 * nx; c.vy += j2 * ny;
            impBall = max(impBall, -vn);
            if (-vn > 25) { a.hitT = c.hitT = 0.1f; }
          }
        }
      // zapadnutí do jamky
      for (int i = 0; i < nBalls; i++) {
        Ball &b = balls[i];
        if (b.hole >= 0 || b.popCd > 0) continue;
        float sp = sqrtf(b.vx * b.vx + b.vy * b.vy);
        if (sp > SETTLE_V) continue;
        for (int k = 0; k < nBalls; k++) {
          if (holeBall[k] >= 0) continue;
          float dx = holeX[k] - b.x, dy = holeY[k] - b.y;
          if (dx * dx + dy * dy < SETTLE_D * SETTLE_D) { settle(i, k); break; }
        }
      }
    }
    // zvuky nárazů
    tonCd = max(0.0f, tonCd - dt);
    if (tonCd <= 0) {
      if (impBall > 18) { gTone(3200 + (int)min(1200.0f, impBall * 10), 6, (uint8_t)min(40.0f, 10 + impBall * 0.3f)); tonCd = 0.06f; }
      else if (impRim > 30) { gTone(1600 + (int)min(800.0f, impRim * 6), 5, (uint8_t)min(30.0f, 6 + impRim * 0.2f)); tonCd = 0.06f; }
    }
  }

  int inCount() const {
    int n = 0;
    for (int i = 0; i < nBalls; i++) if (balls[i].hole >= 0) n++;
    return n;
  }

  void burst(float x, float y, int n, float spd) {
    for (auto &p : sparks) {
      if (p.life > 0) continue;
      float a = gRandf(0, 2 * PI), s = gRandf(0.4f, 1.0f) * spd;
      p.x = x; p.y = y; p.vx = cosf(a) * s; p.vy = sinf(a) * s; p.life = gRandf(0.4f, 0.9f);
      if (--n <= 0) break;
    }
  }

  void levelDone() {
    st = ST_WIN; stT = 0;
    uint32_t tb = (uint32_t)(max(0.0f, par - lvlT) * 5);
    lastBonus = 50 + 50 * level + tb;
    score += lastBonus;
    gameSaveProgress(score);
    for (int h = 0; h < nBalls; h++) burst(holeX[h], holeY[h], 4, 45);
    gSfxLevel();
    gVibe(120);
  }

  void nextLevel(bool skip) {
    if (gMode == 0 && level >= LEVELS) { gameOver(score, skip ? "Konec" : "Hotovo!"); return; }
    level++;
    loadLevel();
    st = ST_INTRO; stT = 0;
  }

  // ---------------------------------------------------------- kreslení
  void drawBall(const Ball &b, int i, uint32_t t) {
    int cx = (int)lroundf(b.x), cy = (int)lroundf(b.y);
    if (b.hole >= 0) {
      // usazená: menší odlesk, při tlaku náklonu se třese
      int ox = 0, oy = 0;
      float tx = gTiltX(TILT_DEG), ty = gTiltY(TILT_DEG);
      if (st == ST_PLAY && sqrtf(tx * tx + ty * ty) > popTilt() * 0.75f && ((t / 60 + i) & 1)) {
        ox = tx > 0.3f ? 1 : (tx < -0.3f ? -1 : 0);
        oy = ty > 0.3f ? 1 : (ty < -0.3f ? -1 : 0);
      }
      if (b.sinkT < 1) discS(cx + ox, cy + oy, 2);
      else {
        discS(cx + ox, cy + oy, 2);
        u8g2.setDrawColor(0);
        px(cx + ox - 1, cy + oy - 1);
        u8g2.setDrawColor(1);
      }
      return;
    }
    discS(cx, cy, 2);
    if (b.hitT > 0) { px(cx - 3, cy); px(cx + 3, cy); px(cx, cy - 3); px(cx, cy + 3); }
    u8g2.setDrawColor(0);
    px(cx - 1, cy - 1);                     // odlesk
    u8g2.setDrawColor(1);
  }
  void drawShadow(const Ball &b) {
    if (b.hole >= 0) return;
    int cx = (int)lroundf(b.x), cy = (int)lroundf(b.y);
    u8g2.setDrawColor(0);
    for (int y = -1; y <= 3; y++)
      for (int x = -1; x <= 3; x++) {
        int dx = x - 1, dy = y - 1;
        if (dx * dx + dy * dy <= 6 && !(x * x + y * y <= 6)) px(cx + x, cy + y);
      }
    // tmavý lem kolem kuličky, aby byla vidět i na rastru
    for (int y = -3; y <= 3; y++)
      for (int x = -3; x <= 3; x++) {
        int d2 = x * x + y * y;
        if (d2 > 6 && d2 <= 10) px(cx + x, cy + y);
      }
    u8g2.setDrawColor(1);
  }

  void drawMover() {
    if (mvType == 1) {                    // kyvadlový kolík: kroužek s čepem
      int cx = (int)lroundf(mvX), cy = (int)lroundf(mvY);
      u8g2.setDrawColor(0); discS(cx, cy, 3); u8g2.setDrawColor(1);
      for (int y = -2; y <= 2; y++)
        for (int x = -2; x <= 2; x++) {
          int d = x * x + y * y;
          if ((d <= 6 && d >= 3) || d == 0) px(cx + x, cy + y);
        }
    } else if (mvType == 2) {             // otočná lišta s osou uprostřed
      float ca = cosf(mvAng), sa = sinf(mvAng);
      u8g2.setDrawColor(0);
      for (float s = -mvA - 1; s <= mvA + 1; s += 0.5f) {
        int x = (int)lroundf(TCX + ca * s), y = (int)lroundf(TCY + sa * s);
        for (int k = -2; k <= 2; k++) { px(x + k, y); px(x, y + k); }
      }
      discS((int)TCX, (int)TCY, 3);
      u8g2.setDrawColor(1);
      for (float s = -mvA; s <= mvA; s += 0.5f) {
        int x = (int)lroundf(TCX + ca * s), y = (int)lroundf(TCY + sa * s);
        px(x, y);
        if (fabsf(sa) > fabsf(ca)) px(x + 1, y); else px(x, y + 1);
      }
      discS((int)TCX, (int)TCY, 2);
      u8g2.setDrawColor(0); px((int)TCX, (int)TCY); u8g2.setDrawColor(1);
    }
  }

  void drawHud() {
    char b[20];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "Ú%d", level);
    u8g2.drawUTF8(0, 6, b);
    int in = inCount(), x0 = textW(b) + 5;
    bool allIn = in == nBalls && st == ST_PLAY;
    for (int i = 0; i < nBalls; i++) {
      int cx = x0 + i * 6;
      bool f = i < in;
      if (allIn && ((millis() / 120) & 1)) f = false;
      if (f) { u8g2.drawBox(cx - 1, 1, 3, 5); u8g2.drawBox(cx - 2, 2, 5, 3); }
      else { u8g2.drawPixel(cx, 1); u8g2.drawPixel(cx, 5); u8g2.drawPixel(cx - 2, 3); u8g2.drawPixel(cx + 2, 3);
             u8g2.drawPixel(cx - 1, 2); u8g2.drawPixel(cx + 1, 2); u8g2.drawPixel(cx - 1, 4); u8g2.drawPixel(cx + 1, 4); }
    }
    int s;
    if (gMode == 1) {
      s = (int)ceilf(max(0.0f, TIME_LIMIT - totalT));
      bool warn = s <= 15 && ((millis() / 250) & 1);
      snprintf(b, sizeof(b), "%d:%02d", s / 60, s % 60);
      if (!warn) textC(80, 6, b);
    } else {
      s = (int)lvlT;
      snprintf(b, sizeof(b), "%d:%02d", s / 60, s % 60);
      textC(80, 6, b);
      if (lvlT < par) {                    // zbývající bonus jako tenká lišta pod časem
        int w = (int)(16 * (1 - lvlT / par));
        if (w > 0) u8g2.drawHLine(72, 7, w);
      }
    }
    snprintf(b, sizeof(b), "%lu", (unsigned long)score);
    textR(127, 6, b);
  }

public:
  const char *name() const override { return "Trpělivka"; }
  const char *tagline() const override { return "dostaň kuličky do jamek"; }
  const char *ctl1() const override { return "nakláněj, " KO " vyrovnat náklon"; }
  const char *ctl2() const override { return KU " rozházet, podržet = přeskočit"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return ACCENT; }
  uint8_t needs() const override { return NEED_IMU; }
  const char *option() const override { return gMode ? "na čas 3 min" : "10 úrovní"; }
  void nextOption() override { gMode ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    // tác se třemi jamkami, kuličky se postupně skutálejí dovnitř
    u8g2.drawRFrame(x + 1, y + 5, 30, 22, 5);
    u8g2.drawRFrame(x + 2, y + 6, 28, 20, 4);
    static const int8_t HX[3] = {9, 22, 16}, HY[3] = {12, 12, 20};
    static const int8_t SX[3] = {24, 6, 25}, SY[3] = {21, 21, 9};
    for (int k = 0; k < 3; k++) u8g2.drawCircle(x + HX[k], y + HY[k], 3);
    float ph = t ? fmodf(t / 1000.0f, 4.5f) : 3.0f;
    for (int k = 0; k < 3; k++) {
      float a = clampf((ph - 0.3f - k * 0.9f) / 0.8f, 0, 1);
      if (ph > 4.1f) a = 1 - clampf((ph - 4.1f) / 0.3f, 0, 1);   // vysypat a znovu
      float e = easeInOutCubic(a);
      int bx = x + (int)lroundf(lerpf(SX[k], HX[k], e));
      int by = y + (int)lroundf(lerpf(SY[k], HY[k], e) - sinf(e * PI) * 2);
      u8g2.drawDisc(bx, by, 2);
      u8g2.setDrawColor(0); u8g2.drawPixel(bx - 1, by - 1); u8g2.setDrawColor(1);
    }
  }

  void start() override {
    level = 1; score = 0; totalT = 0;
    tiltInit = false; zeroT = 0; joltShow = 0;
    lastHw = imu.hw; gBase = imu.amag > 0.5f ? imu.amag : 1.0f;
    loadLevel();
    st = ST_INTRO; stT = 0;
  }

  void onEvent(const Event &e) override {
    if (gameIsOver()) return;
    if (e.key == K_OK && e.type == EV_PRESS) {
      gTiltZero(); tiltInit = false; zeroT = 0.9f;
      gTone(1319, 25, 25);
    } else if (e.key == K_UP && e.type == EV_SHORT && st == ST_PLAY) {
      scatter(); winT = 0;
      gTone(523, 40, 30);
    } else if (e.key == K_UP && e.type == EV_LONG && st == ST_PLAY) {
      gTone(330, 80, 30);
      nextLevel(true);
    }
  }

  void update(float dt) override {
    for (auto &p : sparks) if (p.life > 0) { p.x += p.vx * dt; p.y += p.vy * dt; p.vx *= 0.93f; p.vy *= 0.93f; p.life -= dt; }
    for (int h = 0; h < nBalls; h++) holeFx[h] = max(0.0f, holeFx[h] - dt * 4);
    zeroT = max(0.0f, zeroT - dt);
    if (gameIsOver()) { gLedsFill(rgbScale(ACCENT, 0.04f)); return; }
    stT += dt;
    if (st == ST_INTRO) {
      readJolt();                                   // zahodit otřesy z úvodu
      tiltInit = false;
      if (stT > 1.3f) { st = ST_PLAY; stT = 0; gTone(1568, 50, 30); }
    } else if (st == ST_PLAY) {
      lvlT += dt;
      if (gMode == 1) {
        totalT += dt;
        if (totalT >= TIME_LIMIT) { gameOver(score, "Čas vypršel!"); return; }
      }
      physics(dt);
      if (inCount() == nBalls) {
        float w0 = winT;
        winT += dt;
        if ((int)(w0 * 3) != (int)(winT * 3)) gTone(1760 + (int)(winT * 3) * 300, 25, 30);
        if (winT >= WIN_HOLD) levelDone();
      } else winT = 0;
    } else if (st == ST_WIN) {
      updateMover(dt);
      if (stT > 2.2f) nextLevel(false);
    }

    // LED: počet kuliček v jamkách, při dokončení duha
    if (st == ST_WIN) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 600.0f + i * 0.2f, 1, 0.6f);
    else {
      int in = inCount();
      if (in == nBalls && st == ST_PLAY) gLedsFill(rgbScale(0x00FF40, 0.15f + 0.6f * winT));
      else gLedsBar(nBalls ? (float)in / nBalls : 0, ACCENT, 0.03f);
      if (joltShow > 0.5f) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = rgbMax(ledBase[i], rgbScale(0xFF8000, joltShow * 0.5f));
    }
  }

  void draw() override {
    uint32_t t = millis();
    // pozadí: předkreslený tác (při úvodu se odkrývá zleva)
    uint8_t *buf = u8g2.getBufferPtr();
    int reveal = 128;
    if (st == ST_INTRO && stT < 0.5f) reveal = (int)(128 * easeOutCubic(stT / 0.5f));
    for (int pg = 1; pg < 8; pg++) memcpy(buf + pg * 128, bg + pg * 128, reveal);
    // záblesk zapadnutí
    for (int h = 0; h < nBalls; h++)
      if (holeFx[h] > 0) {
        int r = 5 + (int)((1 - holeFx[h]) * 4);
        for (int k = 0; k < 16; k++) {
          float a = k * PI / 8;
          px((int)lroundf(holeX[h] + cosf(a) * r), (int)lroundf(holeY[h] + sinf(a) * r));
        }
      }
    if (reveal >= 128) {
      drawMover();
      for (int i = 0; i < nBalls; i++) drawShadow(balls[i]);
      float sc = st == ST_INTRO ? clampf((stT - 0.5f) / 0.5f, 0, 1) : 1;
      for (int i = 0; i < nBalls; i++) {
        if (sc >= 1) drawBall(balls[i], i, t);
        else if (sc > 0.3f) discS((int)lroundf(balls[i].x), (int)lroundf(balls[i].y), sc > 0.65f ? 1 : 0);
      }
    }
    for (auto &p : sparks) if (p.life > 0) { px((int)p.x, (int)p.y); if (p.life > 0.5f) px((int)p.x + 1, (int)p.y); }
    drawHud();

    if (zeroT > 0) {
      gPanel(40, 26, 48, 12);
      u8g2.setFont(FONT_TINY);
      textC(64, 34, "vyrovnáno");
    }
    if (st == ST_INTRO) {
      float k = easeOutBack(clampf(stT / 0.45f, 0, 1));
      int py = (int)lerpf(-26, 22, k);
      if (stT > 1.05f) py = (int)lerpf(22, 70, clampf((stT - 1.05f) / 0.25f, 0, 1));
      gPanel(30, py, 68, 22);
      char b[24];
      snprintf(b, sizeof(b), "Úroveň %d", level);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 11, b);
      u8g2.setFont(FONT_TINY);
      textC(64, py + 19, lvName);
    } else if (st == ST_WIN && stT > 0.4f) {
      float k = easeOutBack(clampf((stT - 0.4f) / 0.45f, 0, 1));
      int py = (int)lerpf(-26, 20, k);
      gPanel(22, py, 84, 24);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 11, gMode == 0 && level >= LEVELS ? "Všechny!" : "Výborně!");
      char b[24];
      snprintf(b, sizeof(b), "+%lu bodů", (unsigned long)lastBonus);
      u8g2.setFont(FONT_TINY);
      textC(64, py + 19, b);
    }
  }
};

GTrpelivka inst;
}  // namespace

Game &G_TRPELIVKA = inst;
