// =====================================================================
//  game_vesmir.cpp – Vesmír: 3D bitva vesmírných lodí (drátové modely)
//
//  Pohled z kokpitu do hvězdného pole. Nepřátelé (stíhači, bombardéry,
//  asteroidy, každá 5. vlna mateřská loď) jsou drátové 3D modely: vrcholy
//  se otočí, posunou, ořežou blízkou rovinou a promítnou perspektivou.
//  Laser zasahuje okamžitě to, co je pod zaměřovačem (nejbližší cíl).
// =====================================================================
#include "games.h"

namespace {

const float F = 72.0f;          // ohnisková vzdálenost [px]
const int   CX = 64, CY = 29;   // střed promítání
const float NEAR = 0.6f;
const int   NOBJ = 14, NSHOT = 20, NDEB = 56, NSTAR = 44;

enum : uint8_t { T_NONE = 0, T_FIGHTER, T_BOMBER, T_ROCK, T_BOSS };

struct V3 { float x, y, z; };
struct Obj {
  uint8_t type, shape;
  int16_t hp;
  bool alive;
  int8_t mode;
  float x, y, z, vx, vy, vz, rx, ry, rz, wx, wy, wz, size, t, phase, fireT, flash;
};
struct Shot { bool on; float x, y, z, vx, vy, vz; };
struct Deb { float x, y, vx, vy, a, va, len, life; };
struct Star { float x, y, z; };

Obj  obj[NOBJ];
Shot shot[NSHOT];
Deb  deb[NDEB];
Star star[NSTAR];

// ------------------------------------------------------------ modely
const float FIGHTER_V[][3] = {
  {0, 0, 1.6f}, {-1.6f, 0, -0.8f}, {1.6f, 0, -0.8f}, {0, 0.6f, -0.6f}, {0, -0.3f, -0.6f}, {0, 0, -0.8f},
  {-0.5f, 0.1f, 0.2f}, {0.5f, 0.1f, 0.2f},
};
const uint8_t FIGHTER_E[][2] = {
  {0, 1}, {0, 2}, {1, 5}, {2, 5}, {0, 3}, {3, 5}, {0, 4}, {4, 5}, {1, 3}, {2, 3}, {6, 7}, {0, 6}, {0, 7},
};
const float BOMBER_V[][3] = {
  {-0.6f, -0.4f, -1.0f}, {0.6f, -0.4f, -1.0f}, {0.6f, 0.4f, -1.0f}, {-0.6f, 0.4f, -1.0f},
  {-0.6f, -0.4f, 1.0f}, {0.6f, -0.4f, 1.0f}, {0.6f, 0.4f, 1.0f}, {-0.6f, 0.4f, 1.0f},
  {-2.0f, 0, -0.6f}, {-2.0f, 0, 0.4f}, {2.0f, 0, -0.6f}, {2.0f, 0, 0.4f}, {0, 0, 1.6f},
  {-2.0f, 0.5f, -0.6f}, {2.0f, 0.5f, -0.6f},
};
const uint8_t BOMBER_E[][2] = {
  {0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6}, {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7},
  {0, 8}, {4, 9}, {8, 9}, {1, 10}, {5, 11}, {10, 11}, {4, 12}, {5, 12}, {6, 12}, {7, 12}, {8, 13}, {10, 14},
};
float bossV[22][3];
uint8_t bossE[39][2];
float rockV[3][12][3];
uint8_t rockE[30][2];
float rockLV[3][6][3];                       // vzdálený asteroid: osmistěn (méně čar = čitelnější)
const uint8_t ROCKL_E[12][2] = {{0, 2}, {0, 3}, {0, 4}, {0, 5}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {2, 4}, {4, 3}, {3, 5}, {5, 2}};
bool modelsReady = false;

void buildModels() {
  if (modelsReady) return;
  // mateřská loď: šestiúhelníkový prstenec, kopule nahoře, spodní část, tři hroty
  int ne = 0;
  for (int k = 0; k < 6; k++) {
    float a = k * PI / 3;
    bossV[k][0] = 3.0f * cosf(a);      bossV[k][1] = 0;     bossV[k][2] = 3.0f * sinf(a);
    bossV[6 + k][0] = 1.4f * cosf(a);  bossV[6 + k][1] = 0.8f;  bossV[6 + k][2] = 1.4f * sinf(a);
    bossV[12 + k][0] = 1.2f * cosf(a); bossV[12 + k][1] = -0.6f; bossV[12 + k][2] = 1.2f * sinf(a);
  }
  for (int k = 0; k < 3; k++) { float a = k * 2 * PI / 3; bossV[18 + k][0] = 4.1f * cosf(a); bossV[18 + k][1] = 0; bossV[18 + k][2] = 4.1f * sinf(a); }
  bossV[21][0] = 0; bossV[21][1] = 1.4f; bossV[21][2] = 0;
  for (int k = 0; k < 6; k++) {
    int n = (k + 1) % 6;
    bossE[ne][0] = k; bossE[ne++][1] = n;
    bossE[ne][0] = 6 + k; bossE[ne++][1] = 6 + n;
    bossE[ne][0] = 12 + k; bossE[ne++][1] = 12 + n;
    bossE[ne][0] = k; bossE[ne++][1] = 6 + k;
    bossE[ne][0] = k; bossE[ne++][1] = 12 + k;
    bossE[ne][0] = 6 + k; bossE[ne++][1] = 21;
  }
  for (int k = 0; k < 3; k++) { bossE[ne][0] = 2 * k; bossE[ne++][1] = 18 + k; }
  // asteroidy: ikosaedr s náhodně posunutými vrcholy (3 tvary)
  const float P = 1.618034f;
  const float IV[12][3] = {{-1, P, 0}, {1, P, 0}, {-1, -P, 0}, {1, -P, 0}, {0, -1, P}, {0, 1, P},
                           {0, -1, -P}, {0, 1, -P}, {P, 0, -1}, {P, 0, 1}, {-P, 0, -1}, {-P, 0, 1}};
  int e = 0;
  for (int i = 0; i < 12; i++)
    for (int j = i + 1; j < 12; j++) {
      float dx = IV[i][0] - IV[j][0], dy = IV[i][1] - IV[j][1], dz = IV[i][2] - IV[j][2];
      if (fabsf(dx * dx + dy * dy + dz * dz - 4.0f) < 0.1f && e < 30) { rockE[e][0] = i; rockE[e][1] = j; e++; }
    }
  for (int s = 0; s < 3; s++)
    for (int i = 0; i < 12; i++) {
      float k = gRandf(0.72f, 1.15f) / 1.902f;
      for (int c = 0; c < 3; c++) rockV[s][i][c] = IV[i][c] * k;
    }
  const float OV[6][3] = {{0, 1, 0}, {0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
  for (int s = 0; s < 3; s++)
    for (int i = 0; i < 6; i++) {
      float k = gRandf(0.75f, 1.15f);
      for (int c = 0; c < 3; c++) rockLV[s][i][c] = OV[i][c] * k;
    }
  modelsReady = true;
}

// ------------------------------------------------------------ bezpečné kreslení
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
int clampi(float v) { return (int)clampf(v, -4000, 4000); }

// promítnutí bodu; false = za blízkou rovinou
bool project(float x, float y, float z, int &sx, int &sy) {
  if (z < NEAR) return false;
  sx = clampi(CX + x / z * F);
  sy = clampi(CY - y / z * F);
  return true;
}
void edge3(V3 a, V3 b, int dx, int dy) {
  if (a.z < NEAR && b.z < NEAR) return;
  if (a.z < NEAR) { float t = (NEAR - a.z) / (b.z - a.z); a.x += (b.x - a.x) * t; a.y += (b.y - a.y) * t; a.z = NEAR; }
  else if (b.z < NEAR) { float t = (NEAR - b.z) / (a.z - b.z); b.x += (a.x - b.x) * t; b.y += (a.y - b.y) * t; b.z = NEAR; }
  lineS(clampi(CX + a.x / a.z * F) + dx, clampi(CY - a.y / a.z * F) + dy, clampi(CX + b.x / b.z * F) + dx, clampi(CY - b.y / b.z * F) + dy);
}

// rotace: yaw (Y), pak pitch (X), pak roll (Z)
void rotMatrix(float rx, float ry, float rz, float *m) {
  float cx = cosf(rx), sx = sinf(rx), cy = cosf(ry), sy = sinf(ry), cz = cosf(rz), sz = sinf(rz);
  // M = Rz * Rx * Ry
  float a[9] = {cy, 0, sy, sx * sy, cx, -sx * cy, -cx * sy, sx, cx * cy};   // Rx * Ry
  m[0] = cz * a[0] - sz * a[3]; m[1] = cz * a[1] - sz * a[4]; m[2] = cz * a[2] - sz * a[5];
  m[3] = sz * a[0] + cz * a[3]; m[4] = sz * a[1] + cz * a[4]; m[5] = sz * a[2] + cz * a[5];
  m[6] = a[6];                  m[7] = a[7];                  m[8] = a[8];
}

void modelOf(const Obj &o, const float (*&v)[3], int &nv, const uint8_t (*&e)[2], int &ne) {
  if (o.type == T_ROCK && o.z > 14 * o.size) { v = rockLV[o.shape % 3]; nv = 6; e = ROCKL_E; ne = 12; return; }
  switch (o.type) {
    case T_FIGHTER: v = FIGHTER_V; nv = 8; e = FIGHTER_E; ne = 13; break;
    case T_BOMBER:  v = BOMBER_V;  nv = 15; e = BOMBER_E; ne = 24; break;
    case T_BOSS:    v = bossV;     nv = 22; e = bossE;    ne = 39; break;
    default:        v = rockV[o.shape % 3]; nv = 12; e = rockE; ne = 30; break;
  }
}
float radiusOf(const Obj &o) {
  switch (o.type) {
    case T_FIGHTER: return 1.6f * o.size;
    case T_BOMBER: return 2.0f * o.size;
    case T_BOSS: return 3.4f * o.size;
    default: return 1.05f * o.size;
  }
}

// transformované vrcholy objektu (pro kreslení i trosky)
int transform(const Obj &o, V3 *out) {
  const float (*v)[3]; const uint8_t (*e)[2]; int nv, ne;
  modelOf(o, v, nv, e, ne);
  float m[9];
  rotMatrix(o.rx, o.ry, o.rz, m);
  for (int i = 0; i < nv; i++) {
    float x = v[i][0] * o.size, y = v[i][1] * o.size, z = v[i][2] * o.size;
    out[i].x = m[0] * x + m[1] * y + m[2] * z + o.x;
    out[i].y = m[3] * x + m[4] * y + m[5] * z + o.y;
    out[i].z = m[6] * x + m[7] * y + m[8] * z + o.z;
  }
  return nv;
}

const Note S_LASER[] = {{2400, 12}, {1700, 14}, {1100, 16}};
const Note S_SHIELD[] = {{660, 50}, {990, 50}, {1320, 90}};
const Note S_WARP[] = {{392, 70}, {523, 70}, {659, 70}, {784, 70}, {1047, 140}};
const Note S_TINK[] = {{3000, 20}, {2400, 30}};
void sfx(const Note *n, uint16_t c, uint8_t vol) { if (cfg.sound) sfxPlay(n, c, vol); }

const char *const OPT[2] = {"míření: náklon", "míření: asistent"};
uint8_t aimMode = 0;

class GVesmir : public Game {
  float ax = 64, ay = 30, bank = 0, energy = 100, heat = 0, fireCd = 0, laserT = 0, overheatT = 0;
  float shieldT = 0, shieldCd = 0, bombFlash = 0, hitFlash = 0, bannerT = 0, spawnT = 0, nextWaveT = 0, warpT = 0;
  float bossAddT = 0;
  int wave = 0, toSpawn = 0, spawned = 0, bombs = 2;
  uint32_t score = 0;
  bool bossWave = false, bossAlive = false, dead = false, locked = false, waveDone = false;
  int bossIdx = -1;

  bool tilt() const { return gHasImu() && aimMode == 0; }
  float sf() const { return min(2.0f, 1.0f + (wave - 1) * 0.07f); }

  // ---------------------------------------------------------- trosky a jiskry
  void addDeb(float x, float y, float vx, float vy, float len, float life) {
    for (auto &d : deb) if (d.life <= 0) {
      d.x = x; d.y = y; d.vx = vx; d.vy = vy; d.a = gRandf(0, PI); d.va = gRandf(-9, 9); d.len = len; d.life = life;
      return;
    }
  }
  void sparks(int sx, int sy, int n) {
    for (int k = 0; k < n; k++) { float a = gRandf(0, 2 * PI), v = gRandf(20, 60); addDeb(sx, sy, cosf(a) * v, sinf(a) * v, 1, gRandf(0.15f, 0.3f)); }
  }
  void explode(const Obj &o) {
    V3 tv[22];
    int nv = transform(o, tv);
    const float (*v)[3]; const uint8_t (*e)[2]; int mv, ne;
    modelOf(o, v, mv, e, ne);
    (void)nv;
    int cx, cy;
    if (!project(o.x, o.y, o.z, cx, cy)) return;
    for (int k = 0; k < ne; k++) {
      int x0, y0, x1, y1;
      if (!project(tv[e[k][0]].x, tv[e[k][0]].y, tv[e[k][0]].z, x0, y0) || !project(tv[e[k][1]].x, tv[e[k][1]].y, tv[e[k][1]].z, x1, y1)) continue;
      float mx = (x0 + x1) * 0.5f, my = (y0 + y1) * 0.5f;
      float len = sqrtf((float)((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0))) * 0.5f;
      if (len > 30) len = 30;
      float vx = (mx - cx) * 2.5f + gRandf(-25, 25), vy = (my - cy) * 2.5f + gRandf(-25, 25);
      for (auto &d : deb) if (d.life <= 0) {
        d.x = mx; d.y = my; d.vx = vx; d.vy = vy; d.a = atan2f((float)(y1 - y0), (float)(x1 - x0)); d.va = gRandf(-7, 7);
        d.len = max(1.0f, len); d.life = gRandf(0.6f, 1.1f);
        break;
      }
    }
    sparks(cx, cy, 6);
  }

  // ---------------------------------------------------------- nepřátelé
  Obj *newObj() { for (auto &o : obj) if (!o.alive) { memset(&o, 0, sizeof(o)); o.alive = true; return &o; } return nullptr; }
  int aliveCount() const { int n = 0; for (auto &o : obj) if (o.alive) n++; return n; }

  void spawnFighters(int n, float x0, float y0, float z0) {
    for (int k = 0; k < n; k++) {
      Obj *o = newObj();
      if (!o) return;
      float off = k - (n - 1) / 2.0f;
      o->type = T_FIGHTER; o->hp = 1; o->size = 1.0f;
      o->x = x0 + off * 3.2f; o->y = y0; o->z = z0 + fabsf(off) * 3;
      o->vz = -(10 + wave * 0.6f) * sf() * 0.85f;
      o->ry = PI; o->phase = gRandf(0, 6); o->fireT = gRandf(1.0f, 2.5f);
    }
  }
  void spawnRock(bool big, float x, float y, float z) {
    Obj *o = newObj();
    if (!o) return;
    o->type = T_ROCK; o->shape = gRand(3); o->size = big ? 2.0f : 1.0f; o->hp = big ? 3 : 1;
    o->x = x; o->y = y; o->z = z;
    float tx = gRandf(-2, 2), ty = gRandf(-1.5f, 1.5f), spd = gRandf(7, 10) * sf();
    float dx = tx - x, dy = ty - y, dz = -z, l = sqrtf(dx * dx + dy * dy + dz * dz);
    o->vx = dx / l * spd; o->vy = dy / l * spd; o->vz = dz / l * spd;
    o->wx = gRandf(-1.5f, 1.5f); o->wy = gRandf(-1.5f, 1.5f); o->wz = gRandf(-1, 1);
  }
  void spawnBomber() {
    Obj *o = newObj();
    if (!o) return;
    o->type = T_BOMBER; o->size = 1.3f; o->hp = 3 + wave / 3;
    o->x = gRandf(-6, 6); o->y = gRandf(-2, 3); o->z = 62;
    o->vz = -(5 + wave * 0.3f) * sf();
    o->ry = PI; o->phase = gRandf(0, 6); o->fireT = 2.0f;
  }
  void spawnBoss() {
    Obj *o = newObj();
    if (!o) return;
    o->type = T_BOSS; o->size = 2.6f; o->hp = 40 + wave * 6;
    o->x = 0; o->y = 3; o->z = 70; o->vz = -12; o->mode = 0;
    o->fireT = 2.5f; o->rx = 0.25f;
    bossAlive = true;
    bossAddT = 6;
  }
  void spawnGroup() {
    uint32_t r = gRand(100);
    if (wave == 1) r = r < 50 ? 60 : 0;                   // 1. vlna: asteroidy a stíhači
    if (r < 45) {
      int n = wave >= 4 ? 3 + gRand(3) : 3;
      spawnFighters(n, gRandf(-8, 8), gRandf(-3, 4), 60);
      spawned += n;
    } else if (r < 75) {
      int n = 2 + gRand(2);
      for (int k = 0; k < n; k++) spawnRock(gRand(3) == 0, gRandf(-7, 7), gRandf(-4, 4), gRandf(54, 66));
      spawned += n;
    } else {
      spawnBomber();
      spawned += 1;
    }
  }
  void fire(const Obj &o, float spread) {
    for (auto &s : shot) if (!s.on) {
      float tx = gRandf(-1.6f, 1.6f) + spread, ty = gRandf(-1.0f, 1.0f);
      float dx = tx - o.x, dy = ty - o.y, dz = -o.z, l = sqrtf(dx * dx + dy * dy + dz * dz);
      float spd = (16 + wave * 0.7f);
      s.on = true; s.x = o.x; s.y = o.y; s.z = o.z - 1;
      s.vx = dx / l * spd; s.vy = dy / l * spd; s.vz = dz / l * spd;
      return;
    }
  }
  void startWave(int n) {
    wave = n;
    bossWave = (n % 5 == 0);
    toSpawn = bossWave ? 0 : 5 + n * 2;
    spawned = 0;
    spawnT = 1.6f;
    bannerT = 2.2f;
    warpT = n == 1 ? 1.8f : 1.0f;
    sfx(S_WARP, 5, 35);
    if (bossWave) spawnBoss();
  }

  // ---------------------------------------------------------- zásahy
  void killObj(Obj &o) {
    o.alive = false;
    explode(o);
    gSfxBoom();
    switch (o.type) {
      case T_FIGHTER: score += 100; ledsFlash(0xFFFFFF, 90); break;
      case T_BOMBER: score += 300; gVibe(60); ledsFlash(0xFFA000, 150); break;
      case T_ROCK:
        score += o.size > 1.5f ? 60 : 30;
        if (o.size > 1.5f) for (int k = 0; k < 2; k++) spawnRock(false, o.x + (k ? 1 : -1), o.y, o.z);
        break;
      case T_BOSS:
        score += 2000 + wave * 200;
        bossAlive = false;
        bombs = min(5, bombs + 1);
        gVibe(350); gShake(600, 4); bombFlash = 0.35f; ledsFlash(0xFFFFFF, 500);
        for (int k = 0; k < 3; k++) { Obj b = o; b.x += gRandf(-5, 5); b.y += gRandf(-2, 2); explode(b); }
        break;
    }
  }
  void damage(Obj &o, int n) {
    o.hp -= n;
    o.flash = 0.1f;
    if (o.hp <= 0) killObj(o);
    else { int sx, sy; if (project(o.x, o.y, o.z, sx, sy)) sparks(sx, sy, 3); gTone(420, 25, 30); }
  }
  void hitPlayer(int dmg) {
    if (dead) return;
    if (shieldT > 0) { sfx(S_TINK, 2, 30); sparks(CX + gRand(40) - 20, CY + gRand(20) - 10, 4); return; }
    energy -= dmg;
    hitFlash = 0.12f;
    gSfxHit();
    gShake(240, 3);
    gVibe(160);
    ledsFlash(0xFF0000, 200);
    if (energy <= 0) {
      energy = 0;
      dead = true;
      for (int k = 0; k < 40; k++) { float a = gRandf(0, 2 * PI), v = gRandf(20, 110); addDeb(CX, CY, cosf(a) * v, sinf(a) * v, gRandf(2, 8), gRandf(0.6f, 1.4f)); }
      gSfxBoom();
      gVibe(450);
      gShake(700, 4);
      bombFlash = 0.4f;
      gameOver(score, "Loď zničena");
    }
  }
  void useBomb() {
    if (dead || gameIsOver()) return;
    if (bombs <= 0) { sfxError(); return; }
    bombs--;
    bombFlash = 0.35f;
    gSfxBoom(); gVibe(300); gShake(400, 3); ledsFlash(0xFFFFFF, 300);
    for (auto &s : shot) s.on = false;
    for (auto &o : obj) {
      if (!o.alive || o.z > 62) continue;
      if (o.type == T_BOSS) damage(o, 10); else killObj(o);
    }
  }
  void useShield() {
    if (dead || gameIsOver()) return;
    if (shieldCd > 0) { sfxError(); return; }
    shieldT = 2.5f;
    shieldCd = 9.0f;
    sfx(S_SHIELD, 3, 40);
    gVibe(40);
  }
  void shoot() {
    laserT = 0.07f;
    fireCd = 0.16f;
    heat += 0.075f;
    if (heat >= 1) { heat = 1; overheatT = 1.2f; gTone(200, 120, 40); }
    sfx(S_LASER, 3, 18);
    // zásah okamžitě: nejbližší objekt nebo střela pod zaměřovačem
    Obj *best = nullptr; Shot *bestS = nullptr;
    float bestZ = 1e9f;
    for (auto &o : obj) {
      if (!o.alive) continue;
      int sx, sy;
      if (!project(o.x, o.y, o.z, sx, sy)) continue;
      float r = radiusOf(o) / o.z * F * 0.8f + 2.5f;
      float dx = sx - ax, dy = sy - ay;
      if (dx * dx + dy * dy < r * r && o.z < bestZ) { bestZ = o.z; best = &o; }
    }
    for (auto &s : shot) {
      if (!s.on) continue;
      int sx, sy;
      if (!project(s.x, s.y, s.z, sx, sy)) continue;
      float r = 0.5f / s.z * F + 3.0f;
      float dx = sx - ax, dy = sy - ay;
      if (dx * dx + dy * dy < r * r && s.z < bestZ) { bestZ = s.z; bestS = &s; best = nullptr; }
    }
    if (bestS) { bestS->on = false; score += 10; sparks((int)ax, (int)ay, 4); gTone(1800, 20, 25); }
    else if (best) damage(*best, 1);
  }

public:
  const char *name() const override { return "Vesmír"; }
  const char *tagline() const override { return "3D bitva vesmírných lodí"; }
  const char *ctl1() const override { return tilt() ? "náklon = míření   " KO " laser" : "míří se samo   " KO " laser"; }
  const char *ctl2() const override { return KD " štít   " KU " bomba"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0x00E0FF; }
  const char *option() const override { return gHasImu() ? OPT[aimMode] : OPT[1]; }
  void nextOption() override { if (gHasImu()) aimMode ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    buildModels();
    for (int k = 0; k < 7; k++) {                       // hvězdy letí k nám
      float a = k * 0.9f + 0.4f;
      float r = fmodf(t / 700.0f + k / 7.0f, 1.0f) * 17;
      int sx = x + 16 + lroundf(cosf(a) * r), sy = y + 16 + lroundf(sinf(a) * r * 0.8f);
      if (sx > x && sx < x + 31 && sy > y && sy < y + 31) { px(sx, sy); if (r > 10) px(sx + (cosf(a) > 0 ? 1 : -1), sy); }
    }
    float m[9];
    rotMatrix(0.35f, PI + 0.6f * sinf(t / 900.0f), 0.3f * sinf(t / 700.0f), m);
    int pxs[8], pys[8];
    for (int i = 0; i < 8; i++) {
      float vx = FIGHTER_V[i][0], vy = FIGHTER_V[i][1], vz = FIGHTER_V[i][2];
      float X = m[0] * vx + m[1] * vy + m[2] * vz, Y = m[3] * vx + m[4] * vy + m[5] * vz, Z = m[6] * vx + m[7] * vy + m[8] * vz + 6;
      pxs[i] = x + 16 + lroundf(X / Z * 52);
      pys[i] = y + 17 - lroundf(Y / Z * 52);
    }
    for (int k = 0; k < 13; k++) lineS(pxs[FIGHTER_E[k][0]], pys[FIGHTER_E[k][0]], pxs[FIGHTER_E[k][1]], pys[FIGHTER_E[k][1]]);
  }

  void start() override {
    buildModels();
    for (auto &o : obj) o.alive = false;
    for (auto &s : shot) s.on = false;
    for (auto &d : deb) d.life = 0;
    for (auto &s : star) { s.x = gRandf(-30, 30); s.y = gRandf(-20, 20); s.z = gRandf(2, 60); }
    ax = 64; ay = CY; bank = 0; energy = 100; heat = 0; fireCd = 0; laserT = 0; overheatT = 0;
    shieldT = 0; shieldCd = 0; bombFlash = 0; hitFlash = 0; nextWaveT = 0; bossAddT = 0;
    bombs = 2; score = 0; dead = false; bossAlive = false; locked = false; waveDone = false;
    startWave(1);
  }
  void stop() override { gLedsFill(0); }

  void onEvent(const Event &e) override {
    if (e.type != EV_PRESS) return;
    if (e.key == K_UP) useBomb();
    else if (e.key == K_DOWN) useShield();
  }

  void update(float dt) override {
    uint32_t now = millis();
    bool over = gameIsOver();
    // ---- hvězdy (při warpu rychle)
    float sspd = warpT > 0 ? 70 : 14;
    warpT -= dt;
    for (auto &s : star) {
      s.z -= sspd * dt;
      if (s.z < 1 || fabsf(s.x / s.z) > 1.0f || fabsf(s.y / s.z) > 0.55f) { s.x = gRandf(-30, 30); s.y = gRandf(-20, 20); s.z = gRandf(40, 60); }
    }
    for (auto &d : deb) if (d.life > 0) { d.x += d.vx * dt; d.y += d.vy * dt; d.vx *= 0.97f; d.vy *= 0.97f; d.a += d.va * dt; d.life -= dt; }
    bombFlash -= dt; hitFlash -= dt; laserT -= dt;
    if (over || dead) return;

    // ---- míření
    float pax = ax;
    if (tilt()) {
      float tx = 64 + gTiltX(18) * 60, ty = CY + gTiltY(16) * 26;
      ax = approach(ax, tx, 0.04f);
      ay = approach(ay, ty, 0.04f);
    } else {
      // asistent: zaměřovač pomalu plyne k nejbližší lodi/asteroidu (střely musí vykrýt štít)
      float tx = 64, ty = CY, bz = 1e9f;
      for (auto &o : obj) if (o.alive && o.z < bz) { int sx, sy; if (project(o.x, o.y, o.z, sx, sy) && sx > 0 && sx < 128 && sy > 0 && sy < 56) { bz = o.z; tx = sx; ty = sy; } }
      float dx = tx - ax, dy = ty - ay, l = sqrtf(dx * dx + dy * dy), mv = 60 * dt;
      if (l > mv) { ax += dx / l * mv; ay += dy / l * mv; } else { ax = tx; ay = ty; }
    }
    ax = clampf(ax, 5, 122);
    ay = clampf(ay, 4, 50);
    bank = approach(bank, tilt() ? -(ax - 64) / 64.0f * 0.35f : clampf(-(ax - pax) / dt / 300.0f, -0.3f, 0.3f), 0.15f);

    // ---- laser
    fireCd -= dt;
    if (overheatT > 0) { overheatT -= dt; if (overheatT <= 0) heat = 0.6f; }
    else heat = max(0.0f, heat - 0.42f * dt);
    if (gHeld(K_OK) && fireCd <= 0 && overheatT <= 0 && warpT < 0.6f) shoot();
    // zaměřeno?
    locked = false;
    for (auto &o : obj) {
      if (!o.alive) continue;
      int sx, sy;
      if (!project(o.x, o.y, o.z, sx, sy)) continue;
      float r = radiusOf(o) / o.z * F * 0.8f + 2.5f, dx = sx - ax, dy = sy - ay;
      if (dx * dx + dy * dy < r * r) { locked = true; break; }
    }

    // ---- štít, energie
    if (shieldT > 0) shieldT -= dt;
    if (shieldCd > 0) shieldCd -= dt;
    energy = min(100.0f, energy + 1.5f * dt);

    // ---- vlny
    bannerT -= dt;
    if (bannerT <= 0 && !bossWave) {
      spawnT -= dt;
      if (spawnT <= 0 && spawned < toSpawn && aliveCount() < 11) { spawnGroup(); spawnT = max(1.0f, 3.0f - wave * 0.15f); }
    }
    bool clear = (bossWave ? !bossAlive : spawned >= toSpawn) && aliveCount() == 0;
    if (clear && !waveDone) { waveDone = true; nextWaveT = 1.6f; score += 250 * wave; energy = min(100.0f, energy + 20); gSfxLevel(); }
    if (waveDone) { nextWaveT -= dt; if (nextWaveT <= 0) { nextWaveT = 0; waveDone = false; startWave(wave + 1); } }

    // ---- objekty
    for (auto &o : obj) {
      if (!o.alive) continue;
      o.t += dt;
      if (o.flash > 0) o.flash -= dt;
      switch (o.type) {
        case T_FIGHTER:
          if (o.mode == 0) {
            o.vx = cosf(o.t * 1.7f + o.phase) * 3.0f;
            if (o.z < 14) { o.mode = 1; o.vx = (o.x >= 0 ? 1 : -1) * gRandf(14, 18); o.vy = 6; o.vz = 4; }
            if (o.z > 14 && o.z < 48) { o.fireT -= dt; if (o.fireT <= 0) { fire(o, 0); o.fireT = gRandf(1.6f, 3.2f) / sf(); } }
          }
          o.rz = approach(o.rz, -o.vx * 0.06f, 0.2f);
          o.rx = o.mode ? -0.4f : 0.1f * sinf(o.t * 2);
          if (o.mode == 1 && (fabsf(o.x) > o.z * 1.2f + 4 || o.z > 70)) o.alive = false;   // odletěl
          break;
        case T_BOMBER:
          if (o.mode == 0 && o.z < 18) { o.mode = 1; o.vz = 0; o.t = 0; }
          if (o.mode == 1) {
            o.vx = cosf(o.t * 0.6f + o.phase) * 4.0f;
            o.fireT -= dt;
            if (o.fireT <= 0) { for (int k = -1; k <= 1; k++) fire(o, k * 1.2f); o.fireT = 2.4f / sf(); }
            if (o.t > 14) { o.mode = 2; o.vz = 6; o.vy = 3; }
          }
          if (o.mode == 2 && o.z > 70) o.alive = false;
          o.rz = approach(o.rz, -o.vx * 0.05f, 0.3f);
          break;
        case T_ROCK:
          o.rx += o.wx * dt; o.ry += o.wy * dt; o.rz += o.wz * dt;
          if (o.z < 1.4f) {
            if (fabsf(o.x) < 1.2f + o.size && fabsf(o.y) < 1.0f + o.size * 0.6f) hitPlayer(o.size > 1.5f ? 22 : 12);
            o.alive = false;
          }
          break;
        case T_BOSS:
          if (o.mode == 0 && o.z <= 30) { o.mode = 1; o.vz = 0; o.t = 0; }
          if (o.mode == 1) {
            o.x = 11 * sinf(o.t * 0.45f);
            o.y = 3 * sinf(o.t * 0.7f) + 2;
            o.fireT -= dt;
            if (o.fireT <= 0) { for (int k = -2; k <= 2; k++) fire(o, k * 1.0f); o.fireT = 1.7f / sf(); }
            bossAddT -= dt;
            if (bossAddT <= 0) { spawnFighters(2, o.x, o.y - 2, o.z - 2); bossAddT = 6; }
          }
          o.ry += 0.5f * dt;
          break;
      }
      o.x += o.vx * dt; o.y += o.vy * dt; o.z += o.vz * dt;
      if (o.z < 0.3f) o.alive = false;
    }

    // ---- nepřátelské střely
    for (auto &s : shot) {
      if (!s.on) continue;
      s.x += s.vx * dt; s.y += s.vy * dt; s.z += s.vz * dt;
      if (s.z < 1.0f) {
        if (fabsf(s.x) < 1.3f && fabsf(s.y) < 1.0f) hitPlayer(10);
        s.on = false;
      }
    }

    // ---- LED: energie (azurová -> oranžová -> červená), štít = pulzující azurová
    float ef = energy / 100.0f;
    uint32_t col = ef > 0.5f ? 0x00C0FF : (ef > 0.25f ? 0xFF8000 : 0xFF0000);
    if (shieldT > 0) gLedsFill(rgbScale(0x00FFFF, 0.25f + 0.25f * wave01(0.3f)));
    else gLedsBar(ef, col, 0.03f);
    if (ef < 0.25f && (now / 250) % 2) ledBase[0] = 0xFF0000;
  }

  // ---------------------------------------------------------- kreslení
  void drawObj(const Obj &o, int ox, int oy) {
    V3 tv[22];
    transform(o, tv);
    const float (*v)[3]; const uint8_t (*e)[2]; int nv, ne;
    modelOf(o, v, nv, e, ne);
    for (int k = 0; k < ne; k++) edge3(tv[e[k][0]], tv[e[k][1]], ox, oy);
    if (o.flash > 0) for (int k = 0; k < ne; k++) edge3(tv[e[k][0]], tv[e[k][1]], ox + 1, oy);   // zásah = tučně
    // motory stíhačů a bombardérů blikají
    if ((o.type == T_FIGHTER || o.type == T_BOMBER) && (millis() / 80) % 2) {
      int sx, sy;
      if (project(tv[o.type == T_FIGHTER ? 5 : 0].x, tv[o.type == T_FIGHTER ? 5 : 0].y, tv[o.type == T_FIGHTER ? 5 : 0].z, sx, sy)) px(sx + ox, sy + oy);
    }
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    uint32_t now = millis();
    // ---- hvězdy (náklon lodi pootočí hvězdné pole)
    float cb = cosf(bank), sb = sinf(bank);
    float sspd = warpT > 0 ? 70 : 14;
    for (auto &s : star) {
      float x0 = s.x / s.z * F, y0 = s.y / s.z * F;
      int sx = CX + lroundf(x0 * cb - y0 * sb) + ox, sy = CY - lroundf(x0 * sb + y0 * cb) + oy;
      if (warpT > 0 || s.z < 9) {
        float z2 = s.z + sspd * (warpT > 0 ? 0.08f : 0.05f);
        float x1 = s.x / z2 * F, y1 = s.y / z2 * F;
        lineS(sx, sy, CX + lroundf(x1 * cb - y1 * sb) + ox, CY - lroundf(x1 * sb + y1 * cb) + oy);
      } else px(sx, sy);
    }
    // ---- objekty odzadu dopředu
    int order[NOBJ], n = 0;
    for (int i = 0; i < NOBJ; i++) if (obj[i].alive) order[n++] = i;
    for (int i = 1; i < n; i++) { int k = order[i], j = i - 1; while (j >= 0 && obj[order[j]].z < obj[k].z) { order[j + 1] = order[j]; j--; } order[j + 1] = k; }
    for (int i = 0; i < n; i++) drawObj(obj[order[i]], ox, oy);
    // ---- nepřátelské střely (zvětšují se, jak se blíží)
    for (auto &s : shot) {
      if (!s.on) continue;
      int sx, sy;
      if (!project(s.x, s.y, s.z, sx, sy)) continue;
      int r = (int)clampf(0.45f / s.z * F, 1, 7);
      sx += ox; sy += oy;
      if (r <= 1) { px(sx, sy); px(sx + 1, sy); px(sx, sy + 1); continue; }
      discS(sx, sy, r - 1, (now / 60) % 2 ? 1.0f : 0.5f);
      circleS(sx, sy, r);
    }
    // ---- trosky
    for (auto &d : deb) {
      if (d.life <= 0) continue;
      float c = cosf(d.a) * d.len, s = sinf(d.a) * d.len;
      lineS(lroundf(d.x - c) + ox, lroundf(d.y - s) + oy, lroundf(d.x + c) + ox, lroundf(d.y + s) + oy);
    }
    // ---- laser
    int ix = lroundf(ax), iy = lroundf(ay);
    if (laserT > 0) {
      lineS(12, 57, ix, iy); lineS(13, 57, ix, iy);
      lineS(115, 57, ix, iy); lineS(114, 57, ix, iy);
      discS(ix, iy, 2, 1);
    }
    // ---- zaměřovač
    if (!dead) {
      circleS(ix, iy, 5);
      lineS(ix - 9, iy, ix - 7, iy); lineS(ix + 7, iy, ix + 9, iy);
      lineS(ix, iy - 9, ix, iy - 7); lineS(ix, iy + 7, ix, iy + 9);
      px(ix, iy);
      if (locked) {
        int r = 8 + (int)((now / 100) % 2);
        lineS(ix - r, iy - r, ix - r + 3, iy - r); lineS(ix - r, iy - r, ix - r, iy - r + 3);
        lineS(ix + r, iy - r, ix + r - 3, iy - r); lineS(ix + r, iy - r, ix + r, iy - r + 3);
        lineS(ix - r, iy + r, ix - r + 3, iy + r); lineS(ix - r, iy + r, ix - r, iy + r - 3);
        lineS(ix + r, iy + r, ix + r - 3, iy + r); lineS(ix + r, iy + r, ix + r, iy + r - 3);
      }
    }
    // ---- štít kolem výhledu
    if (shieldT > 0 && (shieldT > 0.6f || (now / 80) % 2)) {
      for (int x = 4; x < 124; x += 3) { px(x, 1); px(x, 54); }
      for (int y = 4; y < 52; y += 3) { px(1, y); px(126, y); }
      lineS(1, 4, 4, 1); lineS(123, 1, 126, 4); lineS(1, 51, 4, 54); lineS(123, 54, 126, 51);
    }
    // ---- palubní deska
    u8g2.setDrawColor(0);
    u8g2.drawTriangle(0, 53, 17, 56, 0, 64);
    u8g2.drawTriangle(17, 56, 17, 64, 0, 64);
    u8g2.drawTriangle(127, 53, 110, 56, 127, 64);
    u8g2.drawTriangle(110, 56, 110, 64, 127, 64);
    fillRectS(17, 56, 93, 8);
    u8g2.setDrawColor(1);
    lineS(0, 53, 17, 56); hl(17, 110, 56); lineS(110, 56, 127, 53);
    char b[16];
    snprintf(b, sizeof(b), "%lu", (unsigned long)score);
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(2, 63, b);
    // energie
    frameRectS(42, 58, 44, 5);
    int ew = lroundf(energy / 100.0f * 42);
    if (energy > 25 || (now / 200) % 2) fillRectS(43, 59, ew, 3);
    // přehřátí laseru
    int hw = lroundf(heat * 44);
    if (overheatT <= 0 || (now / 120) % 2) hl(42, 42 + hw, 57);
    // bomby a štít
    for (int k = 0; k < bombs && k < 5; k++) { int bx = 91 + k * 5; u8g2.drawTriangle(bx, 60, bx + 2, 58, bx + 4, 60); u8g2.drawTriangle(bx, 60, bx + 2, 62, bx + 4, 60); }
    if (shieldCd <= 0) { u8g2.drawRBox(117, 57, 10, 7, 1); u8g2.setDrawColor(0); u8g2.drawUTF8(119, 63, "Š"); u8g2.setDrawColor(1); }
    else { frameRectS(117, 57, 10, 7); fillRectS(118, 58 + 5 - lroundf((1 - shieldCd / 9.0f) * 5), 8, lroundf((1 - shieldCd / 9.0f) * 5)); }
    // horní řádek
    snprintf(b, sizeof(b), "VLNA %d", wave);
    u8g2.drawUTF8(1, 6, b);
    for (auto &o : obj) if (o.alive && o.type == T_BOSS) {
      int maxHp = 40 + wave * 6;
      frameRectS(40, 1, 50, 5);
      fillRectS(41, 2, lroundf(clampf((float)o.hp / maxHp, 0, 1) * 48), 3);
      u8g2.drawUTF8(93, 6, "LOĎ");
    }
    if (overheatT > 0 && (now / 200) % 2) textC(64, 52, "PŘEHŘÁTÍ!");
    // ---- oznámení vlny
    if (bannerT > 0 && !dead) {
      if (bossWave) {
        gPanel(18, 14, 92, 18);
        u8g2.setFont(FONT_BOLD);
        if ((now / 200) % 2) textC(64, 27, "MATEŘSKÁ LOĎ!");
      } else {
        gPanel(36, 14, 56, 18);
        u8g2.setFont(FONT_BOLD);
        snprintf(b, sizeof(b), "VLNA %d", wave);
        textC(64, 27, b);
      }
    }
    if (nextWaveT > 0 && !dead) {
      gPanel(26, 14, 76, 18);
      u8g2.setFont(FONT_BOLD);
      textC(64, 27, "VLNA ZNIČENA");
    }
    // ---- záblesky (bomba, výbuch lodi, zásah)
    if (bombFlash > 0.2f) { u8g2.setDrawColor(2); u8g2.drawBox(0, 0, 128, 64); u8g2.setDrawColor(1); }
    else if (bombFlash > 0) { for (int y = 0; y < 56; y += 2) for (int x = (y / 2) % 2; x < 128; x += 2) if (gDither(x, y, bombFlash * 3)) px(x, y); }
    if (hitFlash > 0) { frameRectS(0, 0, 128, 64); frameRectS(1, 1, 126, 62); }
  }
};

GVesmir inst;

}  // namespace

Game &G_VESMIR = inst;
