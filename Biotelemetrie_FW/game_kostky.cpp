// =====================================================================
//  game_kostky.cpp – Kostky: skládání padajících kostek do plných řad.
//  Studna 10x20 polí po 3 px, náhled další kostky, skóre, řady, úroveň.
//  Ovládání: BTN1 = vlevo, BTN2 = vpravo (držet = rychlý posun), dotyk = otočit,
//            dotyk dlouze = shodit dolů, náklon spodním okrajem dolů = rychlejší pád
//            (stejně jako kulička v Bludišti: co je níž, tam to padá).
// =====================================================================
#include "games.h"

namespace {

inline void P(int x, int y) { if ((unsigned)x < 128u && (unsigned)y < 64u) u8g2.drawPixel(x, y); }

const int W = 10, H = 20, CS = 3;               // studna a velikost pole [px]
const int WX = 47, WY = 2;                      // levý horní roh prvního pole
// 7 tvarů x 4 otočení jako maska 4x4 (bit 15 = řádek 0, sloupec 0)
const uint16_t SHAPES[7][4] = {
  {0x0F00, 0x2222, 0x00F0, 0x4444},   // I
  {0x8E00, 0x6440, 0x0E20, 0x44C0},   // J
  {0x2E00, 0x4460, 0x0E80, 0xC440},   // L
  {0x6600, 0x6600, 0x6600, 0x6600},   // O
  {0x6C00, 0x4620, 0x06C0, 0x8C40},   // S
  {0x4E00, 0x4640, 0x0E40, 0x4C40},   // T
  {0xC600, 0x2640, 0x0C60, 0x4C80},   // Z
};
inline bool cellBit(uint16_t m, int r, int c) { return m & (0x8000 >> (r * 4 + c)); }

// usazená kostka = plný čtvereček 2x2 s mezerou (čistá mřížka), padající = plné 3x3 (výrazná silueta)
void drawCell(int x, int y, bool active) {
  int n = active ? 3 : 2;
  for (int r = 0; r < n; r++) for (int c = 0; c < n; c++) P(x + c, y + r);
}


// =====================================================================
class GKostky : public Game {
  uint8_t board[H][W];
  uint8_t bag[7], bagN = 0;
  uint8_t cur = 0, nxt = 0, rot = 0;
  int px = 3, py = 0;
  float fallT = 0, lockT = 0;
  uint8_t lockResets = 0;
  bool landed = false;
  uint32_t score = 0, lines = 0, level = 1;
  // mazání řad
  uint32_t clearMask = 0;
  float clearT = 0;
  uint8_t clearN = 0;
  // ovládání
  float dasL = 0, arrL = 0, dasR = 0, arrR = 0;
  uint8_t savedRot = 0; int savedX = 0; bool rotatedOnPress = false;
  // efekty
  float fillT = 0, flashT = 0, msgT = 0, levelT = 0;
  const char *msg = nullptr;
  bool dead = false;
  struct Part { float x, y, vx, vy, life; } parts[24];

  uint8_t drawBag() {
    if (bagN == 0) {
      for (int i = 0; i < 7; i++) bag[i] = i;
      for (int i = 6; i > 0; i--) { int j = gRand(i + 1); uint8_t t = bag[i]; bag[i] = bag[j]; bag[j] = t; }
      bagN = 7;
    }
    return bag[--bagN];
  }
  bool fits(uint8_t type, uint8_t r, int x, int y) const {
    uint16_t m = SHAPES[type][r & 3];
    for (int rr = 0; rr < 4; rr++)
      for (int cc = 0; cc < 4; cc++) {
        if (!cellBit(m, rr, cc)) continue;
        int bx = x + cc, by = y + rr;
        if (bx < 0 || bx >= W || by >= H) return false;
        if (by >= 0 && board[by][bx]) return false;
      }
    return true;
  }
  float gravity() const { return max(0.05f, 0.75f * powf(0.83f, (float)(level - 1))); }
  void moved() { if (landed && lockResets < 15) { lockT = 0; lockResets++; } }
  bool tryMove(int dx) {
    if (clearT > 0 || dead) return false;
    if (fits(cur, rot, px + dx, py)) { px += dx; moved(); return true; }
    return false;
  }
  bool tryRotate() {
    if (clearT > 0 || dead) return false;
    static const int8_t KICK[6][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {-2, 0}, {2, 0}};
    uint8_t nr = (rot + 1) & 3;
    for (auto &k : KICK) {
      if (fits(cur, nr, px + k[0], py + k[1])) {
        px += k[0]; py += k[1]; rot = nr; moved();
        gTone(1500, 8, 18);
        return true;
      }
    }
    return false;
  }
  void spawn() {
    cur = nxt; nxt = drawBag(); rot = 0;
    px = 3; py = (cur == 0) ? -1 : 0;
    fallT = 0; lockT = 0; lockResets = 0; landed = false;
    if (!fits(cur, rot, px, py)) {
      dead = true; fillT = 0;
      gSfxBoom(); gVibe(300); gShake(300, 2);
      ledsFlash(0xFF0000, 500);
      gameOver(score);
    }
  }
  void burst(int row) {
    for (int k = 0; k < 4; k++)
      for (auto &p : parts) {
        if (p.life > 0) continue;
        p.x = WX + gRandf(0, W * CS); p.y = WY + row * CS + 1;
        p.vx = gRandf(-60, 60); p.vy = gRandf(-70, -20); p.life = gRandf(0.3f, 0.6f);
        break;
      }
  }
  void lockPiece() {
    uint16_t m = SHAPES[cur][rot];
    bool top = false;
    for (int rr = 0; rr < 4; rr++)
      for (int cc = 0; cc < 4; cc++) {
        if (!cellBit(m, rr, cc)) continue;
        int bx = px + cc, by = py + rr;
        if (by < 0) top = true;
        else board[by][bx] = cur + 1;
      }
    gTone(260, 25, 30);
    if (top) {
      dead = true; fillT = 0;
      gSfxBoom(); gVibe(300); gShake(300, 2);
      ledsFlash(0xFF0000, 500);
      gameOver(score);
      return;
    }
    // plné řady
    clearMask = 0; clearN = 0;
    for (int y = 0; y < H; y++) {
      bool full = true;
      for (int x = 0; x < W; x++) if (!board[y][x]) { full = false; break; }
      if (full) { clearMask |= 1u << y; clearN++; burst(y); }
    }
    if (clearN) {
      clearT = 0.32f;
      static const uint32_t C[5] = {0, 0x00FFFF, 0x00FF40, 0xFFC000, 0xFFFFFF};
      ledsFlash(C[clearN], clearN == 4 ? 400 : 200);
      if (clearN == 4) { gSfxLevel(); gShake(250, 2); gVibe(160); msg = "ČTYŘI ŘADY!"; msgT = 1.4f; }
      else { gSfxCoin(); gVibe(40 + 25 * clearN); }
    } else spawn();
  }
  void finishClear() {
    for (int y = H - 1, src = H - 1; y >= 0; y--) {
      while (src >= 0 && (clearMask & (1u << src))) src--;
      for (int x = 0; x < W; x++) board[y][x] = src >= 0 ? board[src][x] : 0;
      src--;
    }
    static const uint16_t PTS[5] = {0, 100, 300, 500, 800};
    score += PTS[clearN] * level;
    lines += clearN;
    uint32_t nl = 1 + lines / 10;
    if (nl > level) { level = nl; levelT = 1.5f; gTone(2093, 120, 40); }
    clearMask = 0; clearN = 0;
    spawn();
  }
  void hardDrop() {
    if (clearT > 0 || dead) return;
    int n = 0;
    while (fits(cur, rot, px, py + 1)) { py++; n++; }
    score += 2 * n;
    for (int k = 0; k < 4; k++)
      for (auto &p : parts) {
        if (p.life > 0) continue;
        p.x = WX + (px + 1.5f) * CS + gRandf(-6, 6); p.y = WY + (py + 3) * CS;
        p.vx = gRandf(-30, 30); p.vy = gRandf(-40, -10); p.life = 0.3f;
        break;
      }
    gShake(90, 1); gVibe(30);
    lockPiece();
  }
  int stackHeight() const {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (board[y][x]) return H - y;
    return 0;
  }

public:
  const char *name() const override { return "Kostky"; }
  const char *tagline() const override { return "skládej padající kostky"; }
  const char *ctl1() const override { return KU " vlevo  " KD " vpravo  " KO " otočit"; }
  const char *ctl2() const override { return KO " dlouze = shodit, náklon = rychle"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0xA000FF; }

  void icon(int x, int y, uint32_t tm) override {
    // malá studna, padající T a bliknutí hotové řady
    u8g2.drawFrame(x + 8, y + 2, 16, 29);
    static const uint8_t ST[4] = {0b1101111, 0b1111011, 0b0110110, 0b1111111};
    float ph = tm ? (tm % 2000) / 2000.0f : 0.3f;
    for (int r = 0; r < 4; r++) {
      bool flash = r == 3 && ph > 0.75f && ((tm / 90) & 1);
      for (int c = 0; c < 7; c++) {
        if (!((ST[r] >> (6 - c)) & 1)) continue;
        if (r == 3 && ph > 0.75f) { if (flash) u8g2.drawBox(x + 9 + c * 2, y + 22 + r * 2, 2, 2); continue; }
        u8g2.drawBox(x + 9 + c * 2, y + 22 + r * 2, 2, 2);
      }
    }
    int fy = y + 3 + (int)(min(ph, 0.72f) / 0.72f * 14);
    u8g2.drawBox(x + 13, fy, 6, 2);
    u8g2.drawBox(x + 15, fy + 2, 2, 2);
  }

  void start() override {
    memset(board, 0, sizeof(board));
    bagN = 0;
    nxt = drawBag();
    score = 0; lines = 0; level = 1;
    clearMask = 0; clearT = 0; clearN = 0;
    dasL = arrL = dasR = arrR = 0;
    fillT = flashT = msgT = levelT = 0;
    msg = nullptr; dead = false; rotatedOnPress = false;
    for (auto &p : parts) p.life = 0;
    spawn();
  }

  void onEvent(const Event &e) override {
    if (dead) return;
    if (e.key == K_UP && e.type == EV_PRESS) { tryMove(-1); dasL = 0; arrL = 0; }
    if (e.key == K_DOWN && e.type == EV_PRESS) { tryMove(1); dasR = 0; arrR = 0; }
    if (e.key == K_OK && e.type == EV_PRESS) {
      savedRot = rot; savedX = px;
      rotatedOnPress = tryRotate();
    }
    if (e.key == K_OK && e.type == EV_LONG) {
      // dlouhý dotyk: vrátit otočení z prvního doteku a shodit kostku
      if (rotatedOnPress && fits(cur, savedRot, savedX, py)) { rot = savedRot; px = savedX; }
      rotatedOnPress = false;
      hardDrop();
    }
  }

  void update(float dt) override {
    for (auto &p : parts) if (p.life > 0) { p.x += p.vx * dt; p.y += p.vy * dt; p.vy += 200 * dt; p.life -= dt; }
    if (msgT > 0) msgT -= dt;
    if (levelT > 0) levelT -= dt;
    if (dead) { fillT += dt; return; }
    if (clearT > 0) {
      clearT -= dt;
      if (clearT <= 0) { clearT = 0; finishClear(); }
      return;
    }
    // automatický posun při držení tlačítka
    if (gHeld(K_UP)) {
      dasL += dt;
      if (dasL > 0.17f) { arrL += dt; while (arrL >= 0.05f) { arrL -= 0.05f; tryMove(-1); } }
    } else dasL = arrL = 0;
    if (gHeld(K_DOWN)) {
      dasR += dt;
      if (dasR > 0.17f) { arrR += dt; while (arrR >= 0.05f) { arrR -= 0.05f; tryMove(1); } }
    } else dasR = arrR = 0;

    // gravitace (spodní okraj dolů = horní nahoru = gTiltY > 0 -> rychlý pád, jako ve hrách s kuličkou)
    bool soft = gHasImu() && gTiltY() > 0.6f;
    float g = soft ? min(gravity(), 0.035f) : gravity();
    if (fits(cur, rot, px, py + 1)) {
      landed = false;
      fallT += dt;
      while (fallT >= g) {
        fallT -= g;
        if (fits(cur, rot, px, py + 1)) { py++; if (soft) score += 1; }
        else break;
      }
    } else {
      landed = true;
      fallT = 0;
      lockT += dt;
      if (lockT >= 0.45f || lockResets >= 15) lockPiece();
    }
    // LED: výška stavby, nebezpečí bliká červeně
    int h = stackHeight();
    if (h >= 15) gLedsFill((millis() / 200) & 1 ? 0xFF0000 : 0x200000);
    else gLedsBar(h / (float)H, 0xA000FF, 0.03f);
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    int wx = WX + ox, wy = WY + oy;
    int h = stackHeight();
    // rámeček studny (při nebezpečí bliká)
    bool danger = h >= 15 && !dead && ((millis() / 250) & 1);
    u8g2.drawFrame(wx - 1, wy - 1, W * CS + 2, H * CS + 2);
    if (danger) u8g2.drawFrame(wx - 2, wy - 2, W * CS + 4, H * CS + 4);
    for (int y = wy + 1; y < wy + H * CS; y += 6) { P(wx - 3, y); P(wx + W * CS + 2, y); }

    // usazené kostky
    for (int y = 0; y < H; y++) {
      bool clearing = clearMask & (1u << y);
      for (int x = 0; x < W; x++) {
        if (!board[y][x]) continue;
        if (clearing) {
          if (((int)(clearT * 25)) & 1) u8g2.drawBox(wx + x * CS, wy + y * CS, CS, CS);
          continue;
        }
        drawCell(wx + x * CS, wy + y * CS, false);
      }
    }
    if (!dead && clearT <= 0) {
      // stín dopadu (tečky)
      int gy = py;
      while (fits(cur, rot, px, gy + 1)) gy++;
      if (gy != py) {
        uint16_t m = SHAPES[cur][rot];
        for (int rr = 0; rr < 4; rr++)
          for (int cc = 0; cc < 4; cc++)
            if (cellBit(m, rr, cc) && gy + rr >= 0) P(wx + (px + cc) * CS + 1, wy + (gy + rr) * CS + 1);
      }
      // padající kostka
      uint16_t m = SHAPES[cur][rot];
      for (int rr = 0; rr < 4; rr++)
        for (int cc = 0; cc < 4; cc++)
          if (cellBit(m, rr, cc) && py + rr >= 0) drawCell(wx + (px + cc) * CS, wy + (py + rr) * CS, true);
    }
    // konec hry: studna se zaplní odspodu
    if (dead) {
      int rows = min(H, (int)(fillT / 0.05f));
      for (int r = 0; r < rows; r++) {
        int y = wy + (H - 1 - r) * CS;
        for (int x = 0; x < W * CS; x++)
          for (int k = 0; k < CS; k++) if (((x + k + r) & 1) == 0) P(wx + x, y + k);
      }
    }
    // částice
    for (auto &p : parts) if (p.life > 0) P(lroundf(p.x) + ox, lroundf(p.y) + oy);

    // levý panel: skóre, řady, úroveň
    char b[16];
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(1, 7, "SKÓRE");
    u8g2.drawUTF8(1, 28, "ŘADY");
    u8g2.drawUTF8(1, 49, "ÚROVEŇ");
    u8g2.setFont(FONT_BOLD);
    snprintf(b, sizeof(b), "%lu", (unsigned long)score);
    if (textW(b) > 43) u8g2.setFont(FONT_SMALL);
    u8g2.drawUTF8(1, 18, b);
    u8g2.setFont(FONT_BOLD);
    snprintf(b, sizeof(b), "%lu", (unsigned long)lines);
    u8g2.drawUTF8(1, 39, b);
    snprintf(b, sizeof(b), "%lu", (unsigned long)level);
    u8g2.drawUTF8(1, 60, b);
    if (levelT > 0 && ((int)(levelT * 8) & 1)) u8g2.drawFrame(0, 50, 30, 12);

    // pravý panel: další kostka, rekord
    u8g2.setFont(FONT_TINY);
    u8g2.drawUTF8(84, 7, "DALŠÍ");
    u8g2.drawRFrame(83, 10, 42, 24, 3);
    {
      uint16_t m = SHAPES[nxt][0];
      int minc = 4, maxc = -1, minr = 4, maxr = -1;
      for (int rr = 0; rr < 4; rr++) for (int cc = 0; cc < 4; cc++) if (cellBit(m, rr, cc)) {
        minc = min(minc, cc); maxc = max(maxc, cc); minr = min(minr, rr); maxr = max(maxr, rr);
      }
      int cs = 5;
      int pw = (maxc - minc + 1) * cs, ph = (maxr - minr + 1) * cs;
      int bx = 104 - pw / 2 - minc * cs, by = 22 - ph / 2 - minr * cs;
      for (int rr = 0; rr < 4; rr++)
        for (int cc = 0; cc < 4; cc++)
          if (cellBit(m, rr, cc)) {
            int x = bx + cc * cs, y = by + rr * cs;
            u8g2.drawFrame(x, y, cs - 1, cs - 1);
            if (nxt == 0 || nxt == 3) u8g2.drawPixel(x + 1, y + 1);
            else if (((nxt + rr + cc) & 1) == 0) u8g2.drawBox(x + 1, y + 1, 2, 2);
          }
    }
    u8g2.drawUTF8(84, 44, "REKORD");
    snprintf(b, sizeof(b), "%lu", (unsigned long)max(gameBest(), score));
    u8g2.setFont(FONT_SMALL);
    u8g2.drawUTF8(84, 56, b);

    if (msg && msgT > 0) {
      float k = easeOutBack(min(1.0f, (1.4f - msgT) / 0.3f));
      int y = lroundf(lerpf(-6, 30, k));
      u8g2.setFont(FONT_BOLD);
      int w = textW(msg) + 8;
      gPanel(64 - w / 2, y - 10, w, 14);
      textC(64, y, msg);
    }
    if (levelT > 0 && !(msg && msgT > 0)) {
      u8g2.setFont(FONT_BOLD);
      snprintf(b, sizeof(b), "ÚROVEŇ %lu", (unsigned long)level);
      int w = textW(b) + 8;
      gPanel(64 - w / 2, 22, w, 14);
      textC(64, 32, b);
    }
  }
};

GKostky inst;

}  // namespace

Game &G_KOSTKY = inst;
