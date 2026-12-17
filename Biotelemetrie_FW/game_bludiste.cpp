// =====================================================================
//  game_bludiste.cpp – Bludiště: nakláněním desky dovaluj kuličku do cíle.
//
//  Každá úroveň má nové bludiště (rekurzivní backtracking = "dokonalé"
//  bludiště, mezi každými dvěma místy vede právě jedna cesta). Úrovně rostou;
//  větší než displej se posouvají za kuličkou. Od 3. úrovně jsou ve slepých
//  odbočkách díry, v odbočkách se dají sbírat drahokamy, od 5. úrovně je na
//  půli cesty kontrolní bod. Kulička má setrvačnost, tření a odráží se od zdí.
// =====================================================================
#include "games.h"

namespace {

const int CS = 10;               // velikost buňky [px] (zeď 2 px + chodba 8 px)
const int MAXW = 20, MAXH = 12;
const float BALL_R = 2.7f;           // poloměr kuličky (fyzika)
const int VIEW_Y = 8, VIEW_H = 56;
enum : uint8_t { WN = 1, WE = 2, WS = 4, WW = 8 };
enum : uint8_t { M_NONE = 0, M_HOLE, M_GEM, M_CHECK };

uint8_t walls[MAXH][MAXW];
uint8_t mark[MAXH][MAXW];
uint8_t onPath[MAXH][MAXW];
uint8_t bdist[MAXH][MAXW];
int16_t parent[MAXH * MAXW];

struct Part { float x, y, vx, vy, life; };
Part parts[24];

int sgnf(float v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }

// kruh s ořezem (u8g2 kreslí jen kladné souřadnice)
void discS(int cx, int cy, int r, bool fill) {
  for (int y = -r; y <= r; y++)
    for (int x = -r; x <= r; x++) {
      int d = x * x + y * y;
      bool in = fill ? d <= r * r + r : (d <= r * r + r && d >= r * r - r);
      int px = cx + x, py = cy + y;
      if (in && px >= 0 && px < 128 && py >= VIEW_Y && py < 64) u8g2.drawPixel(px, py);
    }
}
void pixS(int x, int y) { if (x >= 0 && x < 128 && y >= VIEW_Y && y < 64) u8g2.drawPixel(x, y); }

class GBludiste : public Game {
  int W = 6, H = 4;
  int level = 1, lives = 3;
  uint32_t score = 0;
  float bx = 0, by = 0, vx = 0, vy = 0, roll = 0;
  float camX = 0, camY = 0;
  int startX = 0, startY = 0, goalX = 0, goalY = 0, respX = 0, respY = 0;
  int pathLen = 0, gemsTotal = 0, gems = 0;
  uint8_t st = 0;            // 0 úvod úrovně, 1 hra, 2 pád do díry, 3 úroveň hotová
  float stT = 0, lvlT = 0, par = 0;
  float holeX = 0, holeY = 0;
  float hitCd = 0;
  uint32_t lastBonus = 0;
  bool checkHit = false;

  static float cellC(int i) { return i * CS + 6.0f; }    // střed buňky [px světa]

  void genMaze() {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) { walls[y][x] = WN | WE | WS | WW; mark[y][x] = 0; onPath[y][x] = 0; bdist[y][x] = 255; }
    static int16_t stk[MAXW * MAXH];
    static uint8_t vis[MAXH][MAXW];
    memset(vis, 0, sizeof(vis));
    int sp = 0;
    stk[sp++] = 0;
    vis[0][0] = 1;
    static const int8_t DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};
    static const uint8_t WB[4] = {WN, WE, WS, WW}, WO[4] = {WS, WW, WN, WE};
    while (sp) {
      int c = stk[sp - 1], x = c % W, y = c / W;
      int opts[4], n = 0;
      for (int k = 0; k < 4; k++) {
        int nx = x + DX[k], ny = y + DY[k];
        if (nx >= 0 && ny >= 0 && nx < W && ny < H && !vis[ny][nx]) opts[n++] = k;
      }
      if (!n) { sp--; continue; }
      int k = opts[gRand(n)];
      int nx = x + DX[k], ny = y + DY[k];
      walls[y][x] &= ~WB[k];
      walls[ny][nx] &= ~WO[k];
      vis[ny][nx] = 1;
      stk[sp++] = ny * W + nx;
    }
    // BFS ze startu: cíl = nejvzdálenější buňka, cesta přes rodiče
    startX = 0; startY = 0;
    static int16_t q[MAXW * MAXH];
    int h = 0, tl = 0;
    bdist[0][0] = 0; parent[0] = -1; q[tl++] = 0;
    int far = 0;
    while (h < tl) {
      int c = q[h++], x = c % W, y = c / W;
      if (bdist[y][x] > bdist[far / W][far % W]) far = c;
      for (int k = 0; k < 4; k++) {
        if (walls[y][x] & WB[k]) continue;
        int nx = x + DX[k], ny = y + DY[k];
        if (bdist[ny][nx] != 255) continue;
        bdist[ny][nx] = bdist[y][x] + 1;
        parent[ny * W + nx] = c;
        q[tl++] = ny * W + nx;
      }
    }
    goalX = far % W; goalY = far / W;
    pathLen = 0;
    for (int c = far; c >= 0; c = parent[c]) { onPath[c / W][c % W] = 1; pathLen++; }
    // kontrolní bod v polovině cesty
    respX = startX; respY = startY;
    if (level >= 5) {
      int half = pathLen / 2, i = 0;
      for (int c = far; c >= 0; c = parent[c], i++)
        if (i == pathLen - 1 - half) { mark[c / W][c % W] = M_CHECK; break; }
    }
    // díry na vstupech do odboček hned vedle hlavní cesty: kdo projede křižovatku
    // moc rychle, spadne. Drahokamy ve slepých uličkách, ke kterým nevede přes díru.
    int nGem = min(2 + level / 2, 6), nHole = level >= 3 ? min(2 + (level - 3) * 2, 12) : 0;
    for (int tries = 0; tries < 300 && nHole > 0; tries++) {
      int x = gRand(W), y = gRand(H);
      if (onPath[y][x] || mark[y][x] || (x < 2 && y < 2)) continue;
      int pc = parent[y * W + x];
      if (pc >= 0 && onPath[pc / W][pc % W]) { mark[y][x] = M_HOLE; nHole--; }
    }
    gemsTotal = 0;
    for (int tries = 0; tries < 500 && gemsTotal < nGem; tries++) {
      int x = gRand(W), y = gRand(H);
      if (onPath[y][x] || mark[y][x] || (x < 2 && y < 2)) continue;
      int open = 4 - (((walls[y][x] & WN) ? 1 : 0) + ((walls[y][x] & WE) ? 1 : 0) + ((walls[y][x] & WS) ? 1 : 0) + ((walls[y][x] & WW) ? 1 : 0));
      if (open != 1 && tries < 300) continue;                  // přednostně slepé uličky
      bool ok = true;
      for (int c = parent[y * W + x]; c >= 0 && !onPath[c / W][c % W]; c = parent[c])
        if (mark[c / W][c % W] == M_HOLE) { ok = false; break; }
      if (ok) { mark[y][x] = M_GEM; gemsTotal++; }
    }
    gems = 0;
    par = pathLen * 1.1f + 4.0f;
  }

  void placeBall(int cx, int cy) { bx = cellC(cx); by = cellC(cy); vx = vy = 0; }

  void newLevel() {
    W = min(MAXW, 4 + level * 2);
    H = min(MAXH, 3 + level);
    if (level == 1) { W = 6; H = 4; }
    if (level == 2) { W = 8; H = 5; }
    if (level == 3) { W = 10; H = 5; }
    if (level == 4) { W = 12; H = 5; }
    genMaze();
    placeBall(startX, startY);
    st = 0; stT = 0; lvlT = 0;
    checkHit = false;
    camX = mazeWpx() <= 128 ? -(128 - mazeWpx()) / 2.0f : 0;
    camY = mazeHpx() <= VIEW_H ? -(VIEW_H - mazeHpx()) / 2.0f : 0;
    for (auto &p : parts) p.life = 0;
  }
  int mazeWpx() const { return W * CS + 2; }
  int mazeHpx() const { return H * CS + 2; }

  void burst(float x, float y, int n, float spd) {
    for (auto &p : parts) {
      if (p.life > 0) continue;
      float a = gRandf(0, 2 * PI), s = gRandf(0.3f, 1.0f) * spd;
      p.x = x; p.y = y; p.vx = cosf(a) * s; p.vy = sinf(a) * s; p.life = gRandf(0.4f, 0.9f);
      if (--n <= 0) break;
    }
  }

  // kolize kulička x obdélník zdi (x0..x1, y0..y1), vrací rychlost nárazu
  float collideRect(float x0, float y0, float x1, float y1) {
    float qx = clampf(bx, x0, x1), qy = clampf(by, y0, y1);
    float dx = bx - qx, dy = by - qy, d2 = dx * dx + dy * dy;
    if (d2 >= BALL_R * BALL_R) return 0;
    float d = sqrtf(d2), nx, ny;
    if (d < 1e-4f) { nx = -sgnf(vx); ny = -sgnf(vy); if (!nx && !ny) ny = -1; d = 0; }
    else { nx = dx / d; ny = dy / d; }
    bx += nx * (BALL_R - d);
    by += ny * (BALL_R - d);
    float vn = vx * nx + vy * ny;
    if (vn < 0) {
      vx -= 1.45f * vn * nx;      // odraz s restitucí 0,45
      vy -= 1.45f * vn * ny;
      return -vn;
    }
    return 0;
  }
  float collideWalls() {
    int cx = (int)(bx / CS), cy = (int)(by / CS);
    float imp = 0;
    for (int y = cy - 1; y <= cy + 1; y++)
      for (int x = cx - 1; x <= cx + 1; x++) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        uint8_t w = walls[y][x];
        float X0 = x * CS, Y0 = y * CS, X1 = (x + 1) * CS, Y1 = (y + 1) * CS;
        if (w & WN) imp = max(imp, collideRect(X0, Y0, X1 + 2, Y0 + 2));
        if (w & WS) imp = max(imp, collideRect(X0, Y1, X1 + 2, Y1 + 2));
        if (w & WW) imp = max(imp, collideRect(X0, Y0, X0 + 2, Y1 + 2));
        if (w & WE) imp = max(imp, collideRect(X1, Y0, X1 + 2, Y1 + 2));
      }
    return imp;
  }

  void levelDone() {
    st = 3; stT = 0;
    uint32_t tb = (uint32_t)(max(0.0f, par - lvlT) * 10);
    lastBonus = 100 * level + tb;
    score += lastBonus;
    burst(cellC(goalX), cellC(goalY), 24, 70);
    gSfxLevel();
    gVibe(120);
  }

  void fall(float hx, float hy) {
    st = 2; stT = 0;
    holeX = hx; holeY = hy;
    vx = vy = 0;
    static const Note FALL[] = {{880, 60}, {698, 60}, {523, 70}, {392, 80}, {262, 160}};
    gMelody(FALL, 5, 50);
    gVibe(260);
    gShake(250, 2);
    ledsFlash(0xFF0000, 400);
  }

  // ------------------------------------------------------------ kreslení
  void drawMaze(int ox, int oy, float reveal) {
    int lim = (int)(reveal * (W + H + 2));
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        if (x + y > lim) continue;
        uint8_t w = walls[y][x];
        int X0 = x * CS - ox, Y0 = y * CS - oy + VIEW_Y;
        if (w & WN) fillRectS(X0, max(VIEW_Y, Y0), CS + 2, Y0 < VIEW_Y ? 2 - (VIEW_Y - Y0) : 2);
        if (w & WW) { int yy = max(VIEW_Y, Y0); int hh = Y0 + CS + 2 - yy; if (hh > 0) fillRectS(X0, yy, 2, hh); }
        if (x == W - 1 && (w & WE)) { int yy = max(VIEW_Y, Y0); int hh = Y0 + CS + 2 - yy; if (hh > 0) fillRectS(X0 + CS, yy, 2, hh); }
        if (y == H - 1 && (w & WS)) if (Y0 + CS >= VIEW_Y) fillRectS(X0, Y0 + CS, CS + 2, 2);
      }
  }

  void drawMarks(int ox, int oy, uint32_t t) {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        uint8_t m = mark[y][x];
        int cx = (int)cellC(x) - ox, cy = (int)cellC(y) - oy + VIEW_Y;
        if (cx < -6 || cx > 133 || cy < 2 || cy > 70) continue;
        if (m == M_HOLE) {
          discS(cx, cy, 3, false);
          for (int k = 0; k < 4; k++) {          // vír v díře
            float a = t / 300.0f + k * PI / 2;
            pixS(cx + (int)lroundf(cosf(a) * 1.6f), cy + (int)lroundf(sinf(a) * 1.6f));
          }
        } else if (m == M_GEM) {
          int b = ((t / 140) + x + y) % 8 == 0;
          pixS(cx, cy - 2); pixS(cx - 1, cy - 1); pixS(cx + 1, cy - 1); pixS(cx - 2, cy); pixS(cx + 2, cy);
          pixS(cx - 1, cy + 1); pixS(cx + 1, cy + 1); pixS(cx, cy + 2); pixS(cx, cy);
          if (b) { pixS(cx + 3, cy - 3); pixS(cx - 3, cy - 3); }
        } else if (m == M_CHECK) {
          for (int k = -3; k <= 3; k++) pixS(cx - 2, cy + k);
          int wv = checkHit ? 0 : (int)((t / 200) % 2);
          for (int k = 0; k < 3; k++) { pixS(cx - 1 + k, cy - 3 + wv * (k == 2)); if (checkHit) pixS(cx - 1 + k, cy - 2); }
          pixS(cx + 2, cy - 2);
        }
      }
    // cíl: vlajka + pulzující kruh
    int gx = (int)cellC(goalX) - ox, gy = (int)cellC(goalY) - oy + VIEW_Y;
    int pr = 2 + (int)((t / 150) % 3);
    discS(gx, gy, pr, false);
    for (int k = -4; k <= 3; k++) pixS(gx - 1, gy + k);
    int wv = (int)((t / 180) % 2);
    for (int r = 0; r < 3; r++) for (int c = 0; c <= 3 - r; c++) pixS(gx + c, gy - 4 + r + (c == 3 - r ? wv : 0));
  }

  void drawBall(int ox, int oy, float scale) {
    int cx = (int)lroundf(bx) - ox, cy = (int)lroundf(by) - oy + VIEW_Y;
    if (scale >= 0.99f) {
      discS(cx, cy, 2, true);
      pixS(cx + 3, cy); pixS(cx - 3, cy); pixS(cx, cy + 3); pixS(cx, cy - 3);
      u8g2.setDrawColor(0);
      pixS(cx - 1, cy - 1);                          // odlesk
      // tečka, která se odvaluje (ukazuje rotaci)
      pixS(cx + (int)lroundf(cosf(roll) * 1.4f), cy + (int)lroundf(sinf(roll) * 1.4f));
      u8g2.setDrawColor(1);
    } else if (scale > 0.5f) discS(cx, cy, 2, true);
    else if (scale > 0.15f) discS(cx, cy, 1, true);
    else pixS(cx, cy);
  }

  void drawHud() {
    char b[20];
    u8g2.setFont(FONT_TINY);
    snprintf(b, sizeof(b), "Ú%d", level);
    u8g2.drawUTF8(0, 6, b);
    for (int i = 0; i < 3; i++) {                       // životy
      int x = 14 + i * 7;
      if (i < lives) { u8g2.drawBox(x, 2, 2, 2); u8g2.drawBox(x + 3, 2, 2, 2); u8g2.drawBox(x, 3, 5, 2); u8g2.drawBox(x + 1, 5, 3, 1); u8g2.drawPixel(x + 2, 6); }
      else { u8g2.drawPixel(x + 1, 2); u8g2.drawPixel(x + 3, 2); u8g2.drawPixel(x, 3); u8g2.drawPixel(x + 4, 3); u8g2.drawPixel(x + 2, 6); u8g2.drawPixel(x + 1, 5); u8g2.drawPixel(x + 3, 5); }
    }
    // drahokamy
    int gxp = 38;
    u8g2.drawPixel(gxp + 2, 1); u8g2.drawHLine(gxp + 1, 2, 3); u8g2.drawHLine(gxp, 3, 5); u8g2.drawHLine(gxp + 1, 4, 3); u8g2.drawPixel(gxp + 2, 5);
    snprintf(b, sizeof(b), "%d/%d", gems, gemsTotal);
    u8g2.drawUTF8(gxp + 7, 6, b);
    snprintf(b, sizeof(b), "%lu", (unsigned long)score);
    textC(84, 6, b);
    int s = (int)lvlT;
    snprintf(b, sizeof(b), "%d:%02d", s / 60, s % 60);
    textR(127, 6, b);
    drawDottedH(0, 127, 7);
  }

public:
  const char *name() const override { return "Bludiště"; }
  const char *tagline() const override { return "nakláněj a doval kuličku"; }
  const char *ctl1() const override { return "nakláněj desku = kutálení"; }
  const char *ctl2() const override { return "vyhni se dírám, sbírej drahokamy"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0x00E0FF; }
  uint8_t needs() const override { return NEED_IMU; }

  void icon(int x, int y, uint32_t t) override {
    // pevné bludiště 4x4 (buňka 7 px) a kulička, která jím projíždí k vlajce
    static const int8_t PATH[][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}, {2, 0}, {3, 0}, {3, 1}, {2, 1}, {2, 2}, {3, 2}, {3, 3}};
    static const int8_t EXTRA[][4] = {{2, 2, 1, 2}, {1, 2, 0, 2}, {0, 2, 0, 3}, {0, 3, 1, 3}, {1, 3, 2, 3}};
    const int NP = 11;
    uint8_t wl[4][4];
    for (auto &r : wl) for (auto &c : r) c = WN | WE | WS | WW;
    auto open = [&](int ax, int ay, int bx2, int by2) {
      if (bx2 == ax + 1) { wl[ay][ax] &= ~WE; wl[by2][bx2] &= ~WW; }
      if (bx2 == ax - 1) { wl[ay][ax] &= ~WW; wl[by2][bx2] &= ~WE; }
      if (by2 == ay + 1) { wl[ay][ax] &= ~WS; wl[by2][bx2] &= ~WN; }
      if (by2 == ay - 1) { wl[ay][ax] &= ~WN; wl[by2][bx2] &= ~WS; }
    };
    for (int i = 0; i + 1 < NP; i++) open(PATH[i][0], PATH[i][1], PATH[i + 1][0], PATH[i + 1][1]);
    for (auto &e : EXTRA) open(e[0], e[1], e[2], e[3]);
    const int C = 7, X0 = x + 2, Y0 = y + 2;
    for (int cy = 0; cy < 4; cy++)
      for (int cx = 0; cx < 4; cx++) {
        uint8_t w = wl[cy][cx];
        int px = X0 + cx * C, py = Y0 + cy * C;
        if (w & WN) u8g2.drawHLine(px, py, C + 1);
        if (w & WW) u8g2.drawVLine(px, py, C + 1);
        if (cx == 3 && (w & WE)) u8g2.drawVLine(px + C, py, C + 1);
        if (cy == 3 && (w & WS)) u8g2.drawHLine(px, py + C, C + 1);
      }
    // vlajka v cíli
    int fx = X0 + 3 * C + 3, fy = Y0 + 3 * C + 2;
    u8g2.drawVLine(fx - 1, fy - 1, 5);
    u8g2.drawHLine(fx, fy - 1, 2); u8g2.drawPixel(fx, fy);
    // kulička
    float p = t ? fmodf(t / 1000.0f * 2.2f, NP + 2.0f) : 0;
    if (p > NP - 1) p = NP - 1;
    int i0 = (int)p, i1 = min(NP - 1, i0 + 1);
    float f = p - i0;
    float bxp = lerpf(PATH[i0][0], PATH[i1][0], f), byp = lerpf(PATH[i0][1], PATH[i1][1], f);
    int cxp = X0 + (int)lroundf(bxp * C) + 4, cyp = Y0 + (int)lroundf(byp * C) + 4;
    u8g2.drawDisc(cxp, cyp, 2);
    u8g2.setDrawColor(0); u8g2.drawPixel(cxp - 1, cyp - 1); u8g2.setDrawColor(1);
  }

  void start() override {
    level = 1; lives = 3; score = 0;
    newLevel();
  }

  void update(float dt) override {
    for (auto &p : parts) if (p.life > 0) { p.x += p.vx * dt; p.y += p.vy * dt; p.vx *= 0.94f; p.vy *= 0.94f; p.life -= dt; }
    if (gameIsOver()) { gLedsFill(rgbScale(0x00E0FF, 0.04f)); return; }
    stT += dt;
    hitCd = max(0.0f, hitCd - dt);
    // kamera za kuličkou (u velkých bludišť)
    if (mazeWpx() > 128) camX = approach(camX, clampf(bx - 64, -1, mazeWpx() - 127), 0.12f);
    if (mazeHpx() > VIEW_H) camY = approach(camY, clampf(by - VIEW_H / 2, -1, mazeHpx() - VIEW_H + 1), 0.12f);

    if (st == 0) {                                      // úvod úrovně
      if (stT > 1.1f) { st = 1; stT = 0; gTone(1568, 60, 30); }
    } else if (st == 1) {
      lvlT += dt;
      float ax = gTiltX(25) * 250.0f, ay = gTiltY(25) * 250.0f;
      vx += ax * dt; vy += ay * dt;
      float fr = expf(-1.1f * dt);
      vx *= fr; vy *= fr;
      float sp = sqrtf(vx * vx + vy * vy);
      if (sp > 150) { vx *= 150 / sp; vy *= 150 / sp; sp = 150; }
      // díra ve slepé uličce: okraj díry kuličku přitahuje
      int cx = (int)(bx / CS), cy = (int)(by / CS);
      if (cx >= 0 && cy >= 0 && cx < W && cy < H && mark[cy][cx] == M_HOLE) {
        float hx = cellC(cx), hy = cellC(cy), dx = hx - bx, dy = hy - by, d = sqrtf(dx * dx + dy * dy);
        if (d < 2.3f) { fall(hx, hy); return; }
        if (d < 5.0f) { vx += dx / d * 90 * dt; vy += dy / d * 90 * dt; }
      }
      int steps = min(14, max(1, (int)ceilf(max(fabsf(vx), fabsf(vy)) * dt / 1.0f)));
      float impact = 0;
      for (int s = 0; s < steps; s++) {
        bx += vx * dt / steps;
        by += vy * dt / steps;
        impact = max(impact, collideWalls());
      }
      roll += sp * dt / BALL_R;
      if (impact > 35 && hitCd <= 0) {
        hitCd = 0.08f;
        gTone(2400 + (int)min(1600.0f, impact * 6), 8, (uint8_t)min(40.0f, 8 + impact * 0.2f));
        if (impact > 70) { gVibe(18); if (impact > 110) gShake(90, 1); }
      }
      cx = (int)(bx / CS); cy = (int)(by / CS);
      if (cx >= 0 && cy >= 0 && cx < W && cy < H) {
        uint8_t &m = mark[cy][cx];
        float dx = cellC(cx) - bx, dy = cellC(cy) - by;
        if (m == M_GEM && dx * dx + dy * dy < 16) {
          m = M_NONE; gems++; score += 50;
          gSfxCoin(); ledsFlash(0x00FFFF, 200);
          burst(cellC(cx), cellC(cy), 8, 40);
        } else if (m == M_CHECK && !checkHit && dx * dx + dy * dy < 20) {
          checkHit = true; respX = cx; respY = cy;
          gTone(1760, 80, 35); ledsFlash(0xFFFF00, 250);
        }
        if (cx == goalX && cy == goalY && dx * dx + dy * dy < 14) levelDone();
      }
    } else if (st == 2) {                               // pád do díry
      bx = lerpf(bx, holeX, min(1.0f, dt * 10));
      by = lerpf(by, holeY, min(1.0f, dt * 10));
      if (stT > 0.75f) {
        lives--;
        if (lives <= 0) { gameOver(score, "Došly životy"); return; }
        placeBall(respX, respY);
        st = 0; stT = 0.5f;
      }
    } else if (st == 3) {                               // úroveň hotová
      bx = lerpf(bx, cellC(goalX), min(1.0f, dt * 8));
      by = lerpf(by, cellC(goalY), min(1.0f, dt * 8));
      if (stT > 2.0f) { level++; newLevel(); }
    }

    // LED: "bublina" náklonu (barva podle životů), při dokončení duha
    if (st == 3) for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 600.0f + i * 0.2f, 1, 0.6f);
    else {
      uint32_t c = lives >= 3 ? 0x00FF40 : (lives == 2 ? 0xFFB000 : 0xFF0000);
      float pos = 2 + gTiltX(25) * 2;
      for (int i = 0; i < LED_COUNT; i++) {
        float k = clampf(1 - fabsf(i - pos), 0, 1);
        ledBase[i] = rgbScale(c, 0.03f + 0.45f * k);
      }
    }
  }

  void draw() override {
    uint32_t t = millis();
    int sx, sy;
    gShakeOff(sx, sy);
    int ox = (int)lroundf(camX) - sx, oy = (int)lroundf(camY) - sy;
    float reveal = st == 0 && stT < 1.0f && lvlT == 0 ? easeOutCubic(stT / 0.9f) : 1.0f;
    pushClip(0, VIEW_Y, 128, 64);
    drawMaze(ox, oy, reveal);
    if (reveal >= 1.0f) drawMarks(ox, oy, t);
    float scale = 1;
    if (st == 2) scale = 1 - clampf(stT / 0.7f, 0, 1);
    else if (st == 3) scale = 1 - clampf(stT / 0.6f, 0, 1);
    else if (st == 0 && lvlT == 0) scale = clampf((stT - 0.6f) / 0.4f, 0, 1);
    if (scale > 0.02f) drawBall(ox, oy, scale);
    for (auto &p : parts) if (p.life > 0) {
      int px = (int)p.x - ox, py = (int)p.y - oy + VIEW_Y;
      pixS(px, py);
      if (p.life > 0.5f) pixS(px + 1, py);
    }
    popClip();
    drawHud();

    if (st == 0 && lvlT == 0) {
      float k = easeOutBack(clampf(stT / 0.45f, 0, 1));
      int py = (int)lerpf(-20, 24, k);
      if (stT > 0.85f) py = (int)lerpf(24, 70, clampf((stT - 0.85f) / 0.25f, 0, 1));
      gPanel(30, py, 68, 16);
      char b[20];
      snprintf(b, sizeof(b), "Úroveň %d", level);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 12, b);
    } else if (st == 3 && stT > 0.4f) {
      float k = easeOutBack(clampf((stT - 0.4f) / 0.45f, 0, 1));
      int py = (int)lerpf(-26, 20, k);
      gPanel(20, py, 88, 24);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 11, "Hotovo!");
      char b[24];
      snprintf(b, sizeof(b), "+%lu bodů", (unsigned long)lastBonus);
      u8g2.setFont(FONT_TINY);
      textC(64, py + 19, b);
    }
  }
};

GBludiste inst;
}  // namespace

Game &G_BLUDISTE = inst;
