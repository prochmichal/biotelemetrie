// =====================================================================
//  game_bourac.cpp – Bourač: rozbij zeď z cihel míčkem a pálkou.
//
//  Pálka dole kopíruje náklon desky (poloha, ne rychlost: náklon 25° =
//  okraj hřiště), takže se dá rychle a přesně "přeskočit" na místo.
//  Dotyk odpálí míček. Úhel odrazu určuje místo dopadu na pálku, rychlost
//  míčku s každou cihlou roste až k maximu úrovně. 8 vlastních úrovní
//  (pyramida, srdce, nápis BIO, vlny, šachovnice, tep EKG, pevnost, oko),
//  cihly na 2 zásahy (obrys) a nerozbitné (šrafované). Z cihel padají
//  vylepšení: širší pálka, 3 míčky, pomalý míček, lepidlo, život navíc.
// =====================================================================
#include "games.h"

namespace {

const int COLS = 12, ROWS = 6;
const int CELL_W = 10, CELL_H = 5;          // buňka mřížky (cihla 9x4 + mezera)
const int GRID_X = 4, GRID_Y = 11;
const int FIELD_L = 2, FIELD_R = 125;       // vnitřek hřiště (první/poslední volný pixel)
const int FIELD_T = 9;
const int PADDLE_Y = 59;                    // horní hrana pálky
const int PAD_W = 18, PAD_W_WIDE = 28;
const float BALL_R = 1.5f;
const float TILT_DEG = 25.0f;               // náklon pro okraj hřiště
const float PU_DROP = 0.15f;                // šance na vylepšení z rozbité cihly
const float PU_TIME = 12.0f;                // trvání časových vylepšení [s]
const int NBALLS = 3, NCAPS = 4, NPARTS = 32, NLEVELS = 8;
const float PART_GRAV = 90.0f;

enum : uint8_t { BR_NONE = 0, BR_NORMAL = 1, BR_TOUGH = 2, BR_CRACKED = 3, BR_STEEL = 9 };
enum : uint8_t { PU_WIDE = 0, PU_MULTI, PU_SLOW, PU_STICKY, PU_LIFE, PU_COUNT };

// '.' prázdno, '1' cihla, '2' cihla na 2 zásahy, '#' nerozbitná
const char *const LEVELS[NLEVELS][ROWS] = {
  {"............", ".....11.....", "....1111....", "...111111...", "..11111111..", ".1111111111."},
  {"..22....22..", ".2112..2112.", "211112211112", ".1111111111.", "...111111...", ".....11....."},
  {".22..111.222", ".2.2..1..2.2", ".22...1..2.2", ".2.2..1..2.2", ".22..111.222", "............"},
  {".22....22...", "2..2..2..2..", "....22....22", ".11....11...", "1..1..1..1..", "....11....11"},
  {"2.2.2.2.2.2.", ".1.1.1.1.1.1", "2.2.2.2.2.2.", ".1.1.1.1.1.1", "2.2.2.2.2.2.", ".1.1.1.1.1.1"},
  {"#.....2....#", "......2.....", "......2.....", "...2..2..22.", "222.2.2.2..2", "#....2.2...#"},
  {"1.1.1..1.1.1", "111111111111", "2#11111111#2", "2#12222221#2", "2#11111111#2", "..##....##.."},
  {"....2222....", "..22111122..", ".2111##1112.", ".2111##1112.", "..22111122..", "....2222...."},
};
const char *const LEVEL_NAMES[NLEVELS] = {"Pyramida", "Srdce", "BIO", "Vlny", "Šachovnice", "Tep", "Pevnost", "Oko"};
const char *const PU_NAMES[PU_COUNT] = {"širší pálka", "3 míčky", "pomalý míček", "lepidlo", "+1 život"};
// značky vylepšení 5x3 (bit 4 = levý sloupec)
const uint8_t PU_GLYPH[PU_COUNT][3] = {
  {0b10001, 0b11111, 0b10001},     // širší: |<->|
  {0b10101, 0b00000, 0b10101},     // 3 míčky
  {0b11111, 0b01110, 0b11111},     // pomalu: přesýpací hodiny
  {0b11111, 0b01010, 0b01000},     // lepidlo: kapky
  {0b11011, 0b11111, 0b01110},     // život: srdce
};

struct Ball { float x, y, vx, vy; bool on, stuck; float off, stickT; };
struct Cap { float x, y; uint8_t type; bool on; };
// úlomek cihly: balistická dráha z místa vzniku (6 B místo 20 B – statická RAM je vzácná)
struct Part { uint8_t x0, y0; int8_t vx, vy; uint8_t age, life; };   // age, life v 1/100 s

uint8_t bricks[ROWS][COLS];
uint8_t flash[ROWS][COLS];
Ball balls[NBALLS];
Cap caps[NCAPS];
Part parts[NPARTS];

float follow(float cur, float tgt, float tau, float dt) { return cur + (tgt - cur) * (1.0f - expf(-dt / tau)); }
inline void px(int x, int y) { if ((unsigned)x < 128 && (unsigned)y < 64) u8g2.drawPixel(x, y); }

// cihla 9x4 na (x, y); k = 0..1 viditelnost při náběhu úrovně
void drawBrick(int x, int y, uint8_t b, bool fl, uint32_t t) {
  if (x < -9 || x > 127 || y < -4 || y > 63) return;
  if (fl) { frameRectS(x, y, 9, 4); return; }
  switch (b) {
    case BR_NORMAL: fillRectS(x, y, 9, 4); break;
    case BR_TOUGH:                                 // obrys + tečkovaná výplň
      frameRectS(x, y, 9, 4);
      for (int i = 1; i < 8; i += 2) { px(x + i, y + 1); px(x + i + 1, y + 2); }
      break;
    case BR_CRACKED:                               // jen obrys s prasklinou
      frameRectS(x, y, 9, 4);
      px(x + 3, y + 1); px(x + 4, y + 2); px(x + 5, y + 1);
      break;
    case BR_STEEL: {                               // šrafovaná ocel s odleskem
      int sh = (int)((t / 60) % 40) - 10;
      for (int j = 0; j < 4; j++)
        for (int i = 0; i < 9; i++) {
          bool on = ((i + j) & 3) != 3;
          if (i - j == sh || i - j == sh + 1) on = true;
          if (on) px(x + i, y + j);
        }
    } break;
    default: break;
  }
}

void drawCap(int x, int y, uint8_t type) {     // x, y = střed kapsle 11x5
  if (x < -6 || x > 133 || y < -3 || y > 66) return;
  if (x - 5 >= 0 && x + 5 <= 127 && y - 2 >= 0 && y + 2 <= 63) u8g2.drawRBox(x - 5, y - 2, 11, 5, 2);
  else fillRectS(x - 5, y - 2, 11, 5);
  u8g2.setDrawColor(0);
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 5; c++)
      if (PU_GLYPH[type][r] & (0x10 >> c)) px(x - 2 + c, y - 1 + r);
  u8g2.setDrawColor(1);
}

class GBourac : public Game {
  enum : uint8_t { ST_INTRO = 0, ST_PLAY, ST_CLEAR, ST_LOST };
  uint8_t opt = 0;
  uint8_t st = ST_INTRO;
  float stT = 0;
  int level = 0, lives = 3;
  uint32_t score = 0, clearBonus = 0;
  int total = 0, left = 0, combo = 0, noProgress = 0;
  float padX = 64, padV = 0, padW = PAD_W, lastPadX = 64;
  float speed = 55, speedMax = 90;
  float wideT = 0, slowT = 0, stickyT = 0;
  float msgT = 0;
  const char *msg = nullptr;
  bool lifeDropped = false;
  float tickCd = 0;

  bool buttons() const { return opt == 1 || !gHasImu(); }
  float baseSpeed() const { return 50.0f + 4.0f * level; }
  float curSpeed() const { return speed * (slowT > 0 ? 0.65f : 1.0f); }

  // ------------------------------------------------------------ úrovně
  void loadLevel() {
    total = 0;
    for (int r = 0; r < ROWS; r++)
      for (int c = 0; c < COLS; c++) {
        char ch = LEVELS[level][r][c];
        uint8_t b = ch == '1' ? BR_NORMAL : (ch == '2' ? BR_TOUGH : (ch == '#' ? BR_STEEL : BR_NONE));
        bricks[r][c] = b;
        flash[r][c] = 0;
        if (b == BR_NORMAL || b == BR_TOUGH) total++;
      }
    left = total;
    for (auto &k : caps) k.on = false;
    lifeDropped = false;
    speedMax = min(125.0f, 88.0f + 5.0f * level);
    resetBall();
    st = ST_INTRO; stT = 0;
  }
  void resetBall() {
    for (auto &b : balls) b.on = false;
    Ball &b = balls[0];
    b.on = true; b.stuck = true; b.off = gRandf(-3, 3); b.stickT = 0;
    b.x = padX + b.off; b.y = PADDLE_Y - BALL_R;
    b.vx = 0; b.vy = 0;
    speed = baseSpeed();
    wideT = slowT = stickyT = 0;
    combo = 0; noProgress = 0;
  }
  void launch(Ball &b) {
    float u = clampf(b.off / (padW * 0.5f), -1, 1);
    float a = u * 0.8f + (fabsf(u) < 0.15f ? gRandf(-0.3f, 0.3f) : 0);
    float sp = curSpeed();
    b.vx = sinf(a) * sp; b.vy = -cosf(a) * sp;
    b.stuck = false;
    b.y = PADDLE_Y - BALL_R - 0.5f;
    gTone(980, 20, 30);
  }

  void burst(float x, float y, int n, float spd) {
    for (auto &p : parts) {
      if (p.age < p.life) continue;
      float a = gRandf(0, 2 * PI), s = gRandf(0.3f, 1.0f) * spd;
      p.x0 = (uint8_t)clampf(x, 0, 127); p.y0 = (uint8_t)clampf(y, 0, 63);
      p.vx = (int8_t)clampf(cosf(a) * s, -127, 127); p.vy = (int8_t)clampf(sinf(a) * s - spd * 0.3f, -127, 127);
      p.age = 0; p.life = (uint8_t)gRandf(35, 70);
      if (--n <= 0) break;
    }
  }
  void showMsg(const char *m) { msg = m; msgT = 1.4f; }

  void dropCap(float x, float y) {
    if (gRandf() > PU_DROP) return;
    for (auto &k : caps) if (!k.on) {
      static const uint8_t weights[PU_COUNT] = {3, 3, 2, 2, 1};
      int sum = 0;
      for (int i = 0; i < PU_COUNT; i++) sum += (i == PU_LIFE && (lifeDropped || lives >= 5)) ? 0 : weights[i];
      int r = gRand(sum), tp = 0;
      for (int i = 0; i < PU_COUNT; i++) {
        int w = (i == PU_LIFE && (lifeDropped || lives >= 5)) ? 0 : weights[i];
        if (r < w) { tp = i; break; }
        r -= w;
      }
      if (tp == PU_LIFE) lifeDropped = true;
      k.on = true; k.x = x; k.y = y; k.type = tp;
      return;
    }
  }

  void catchCap(uint8_t tp) {
    gSfxCoin();
    ledsFlash(0xFFFFFF, 150);
    score += 25;
    showMsg(PU_NAMES[tp]);
    switch (tp) {
      case PU_WIDE: wideT = PU_TIME; break;
      case PU_SLOW: slowT = PU_TIME * 0.8f; break;
      case PU_STICKY: stickyT = PU_TIME; break;
      case PU_LIFE: lives = min(5, lives + 1); gVibe(60); break;
      case PU_MULTI: {
        Ball *src = nullptr;
        for (auto &b : balls) if (b.on) { src = &b; break; }
        if (!src) break;
        for (int k = 0; k < 2; k++)
          for (auto &b : balls) if (!b.on) {
            b = *src;
            if (b.stuck) { b.stuck = false; b.vx = 0; b.vy = -curSpeed(); b.y = PADDLE_Y - BALL_R - 0.5f; }
            float a = atan2f(b.vx, -b.vy) + (k ? 0.45f : -0.45f), sp = curSpeed();
            b.vx = sinf(a) * sp; b.vy = -cosf(a) * sp;
            if (b.vy > -0.35f * sp) { b.vy = -0.35f * sp; }
            break;
          }
      } break;
      default: break;
    }
  }

  // zásah cihly (c, r); vrací true, pokud se má míček odrazit
  bool hitBrick(int c, int r) {
    uint8_t &b = bricks[r][c];
    if (b == BR_NONE) return false;
    float cx = GRID_X + c * CELL_W + 4.5f, cy = GRID_Y + r * CELL_H + 2;
    if (b == BR_STEEL) {
      flash[r][c] = 2;
      noProgress++;
      if (tickCd <= 0) { gTone(2600, 8, 22); tickCd = 0.05f; }
      return true;
    }
    noProgress = 0;
    combo++;
    if (b == BR_TOUGH) {
      b = BR_CRACKED;
      flash[r][c] = 2;
      score += 5;
      gTone(520, 25, 40);
      burst(cx, cy, 2, 20);
      return true;
    }
    b = BR_NONE;
    left--;
    score += 10 + 2 * min(combo, 10);
    speed = min(speedMax, speed + 0.9f);
    if (tickCd <= 0) { gTone(1300 + min(combo, 12) * 90, 22, 35); tickCd = 0.03f; }
    burst(cx, cy, 6, 35);
    dropCap(cx, cy);
    if (combo == 6 || combo == 12) showMsg(combo == 6 ? "série 6!" : "série 12!");
    return true;
  }

  // kolize míčku s cihlami: vrací true při nárazu
  bool collideBricks(const Ball &bl) {
    int c0 = (int)floorf((bl.x - BALL_R - GRID_X) / CELL_W), c1 = (int)floorf((bl.x + BALL_R - GRID_X) / CELL_W);
    int r0 = (int)floorf((bl.y - BALL_R - GRID_Y) / CELL_H), r1 = (int)floorf((bl.y + BALL_R - GRID_Y) / CELL_H);
    bool hit = false;
    for (int r = max(0, r0); r <= min(ROWS - 1, r1); r++)
      for (int c = max(0, c0); c <= min(COLS - 1, c1); c++)
        if (bricks[r][c] != BR_NONE && hitBrick(c, r)) hit = true;
    return hit;
  }

  void normalize(Ball &b) {
    float sp = curSpeed(), m = sqrtf(b.vx * b.vx + b.vy * b.vy);
    if (m < 1e-3f) { b.vx = 0; b.vy = -sp; return; }
    b.vx *= sp / m; b.vy *= sp / m;
    if (fabsf(b.vy) < 0.3f * sp) {                 // ne moc vodorovně
      b.vy = copysignf(0.3f * sp, b.vy == 0 ? -1.0f : b.vy);
      b.vx = copysignf(sqrtf(sp * sp - b.vy * b.vy), b.vx);
    }
  }

  void moveBall(Ball &b, float dt) {
    if (b.stuck) {
      b.off = clampf(b.off, -padW * 0.5f, padW * 0.5f);
      b.x = clampf(padX + b.off, FIELD_L + BALL_R, FIELD_R - BALL_R);
      b.y = PADDLE_Y - BALL_R;
      if (st == ST_PLAY && b.stickT > 0) { b.stickT -= dt; if (b.stickT <= 0) launch(b); }
      return;
    }
    normalize(b);
    int steps = max(1, (int)ceilf(curSpeed() * dt / 1.2f));
    float sdt = dt / steps;
    for (int s = 0; s < steps && b.on; s++) {
      // osa X
      b.x += b.vx * sdt;
      if (b.x < FIELD_L + BALL_R) { b.x = FIELD_L + BALL_R; b.vx = fabsf(b.vx); wallTick(); }
      if (b.x > FIELD_R + 1 - BALL_R) { b.x = FIELD_R + 1 - BALL_R; b.vx = -fabsf(b.vx); wallTick(); }
      if (collideBricks(b)) { b.x -= b.vx * sdt; b.vx = -b.vx; }
      // osa Y
      float oy = b.y;
      b.y += b.vy * sdt;
      if (b.y < FIELD_T + BALL_R) { b.y = FIELD_T + BALL_R; b.vy = fabsf(b.vy); wallTick(); }
      if (collideBricks(b)) { b.y -= b.vy * sdt; b.vy = -b.vy; }
      // pálka
      float half = padW * 0.5f;
      if (b.vy > 0 && oy + BALL_R <= PADDLE_Y + 1.5f && b.y + BALL_R >= PADDLE_Y &&
          b.x >= padX - half - BALL_R && b.x <= padX + half + BALL_R) {
        float u = clampf((b.x - padX) / half, -1, 1);
        float a = u * 1.08f;                       // až ±62°
        float sp = curSpeed();
        float pv = clampf((padX - lastPadX) / max(dt, 0.001f), -150, 150);
        b.vx = sinf(a) * sp + pv * 0.12f; b.vy = -cosf(a) * sp;
        b.y = PADDLE_Y - BALL_R;
        combo = 0; noProgress = 0;
        normalize(b);
        if (stickyT > 0) { b.stuck = true; b.off = b.x - padX; b.stickT = 2.5f; gTone(400, 30, 30); }
        else gTone(660 + (int)(fabsf(u) * 300), 18, 35);
      }
      if (b.y > 66) {
        b.on = false;
        int others = 0;
        for (auto &o : balls) if (o.on) others++;
        if (others) { gTone(330, 60, 35); gShake(150, 1); }    // jeden z více míčků je pryč
      }
    }
    // míček uvízl mezi nerozbitnými cihlami a stěnami: drobné postrčení
    if (noProgress > 10) {
      noProgress = 0;
      float a = atan2f(b.vx, -b.vy) + gRandf(-0.35f, 0.35f);
      b.vx = sinf(a); b.vy = -cosf(a);
      normalize(b);
    }
  }
  void wallTick() { if (tickCd <= 0) { gTone(1800, 6, 15); tickCd = 0.04f; } }

  void loseBall() {
    lives--;
    gSfxHit();
    gShake(350, 2);
    gVibe(200);
    ledsFlash(0xFF0000, 300);
    st = ST_LOST; stT = 0;
    for (auto &k : caps) k.on = false;
  }

  void updatePaddle(float dt) {
    lastPadX = padX;
    float wt = wideT > 0 ? PAD_W_WIDE : PAD_W;
    padW = follow(padW, wt, 0.12f, dt);
    float half = padW * 0.5f;
    float lo = FIELD_L + half, hi = FIELD_R + 1 - half;
    if (buttons()) {
      int d = (gHeld(K_DOWN) ? 1 : 0) - (gHeld(K_UP) ? 1 : 0);
      if (d) padV = clampf(padV + d * 900 * dt, -160, 160);
      else padV = follow(padV, 0, 0.03f, dt);
      if (d && padV * d < 40) padV = 40.0f * d;
      padX += padV * dt;
      if (padX < lo) { padX = lo; padV = 0; }
      if (padX > hi) { padX = hi; padV = 0; }
    } else {
      float tgt = 64 + gTiltX(TILT_DEG) * (hi - lo) * 0.5f;
      padX = follow(padX, clampf(tgt, lo, hi), 0.045f, dt);
    }
    padX = clampf(padX, lo, hi);
  }

  void leds() {
    if (st == ST_CLEAR) { for (int i = 0; i < LED_COUNT; i++) ledBase[i] = hsv(millis() / 700.0f + i * 0.2f, 1, 0.5f); return; }
    uint32_t c = lives >= 3 ? 0xFF40A0 : (lives == 2 ? 0xFFA000 : 0xFF1000);
    float prog = total ? 1.0f - (float)left / total : 0;
    gLedsBar(prog, c, 0.03f);
  }

  // ------------------------------------------------------------ kreslení
  void drawHud() {
    u8g2.setFont(FONT_TINY);
    char b[16];
    for (int i = 0; i < min(lives, 5); i++) {      // životy: malá srdce
      int x = i * 6;
      u8g2.drawBox(x, 2, 2, 2); u8g2.drawBox(x + 3, 2, 2, 2); u8g2.drawBox(x, 3, 5, 1); u8g2.drawBox(x + 1, 4, 3, 1); u8g2.drawPixel(x + 2, 5);
    }
    snprintf(b, sizeof(b), "U%d", level + 1);        // FONT_TINY nemá čárku nad Ú -> dokreslit
    u8g2.drawUTF8(32, 7, b);
    u8g2.drawPixel(34, 1); u8g2.drawPixel(35, 0);
    // aktivní vylepšení s ubývajícím proužkem
    int x = 46;
    const float frac[3] = {wideT / PU_TIME, slowT / (PU_TIME * 0.8f), stickyT / PU_TIME};
    const uint8_t kinds[3] = {PU_WIDE, PU_SLOW, PU_STICKY};
    for (int i = 0; i < 3; i++) {
      if (frac[i] <= 0) continue;
      if (frac[i] < 0.2f && (millis() / 120) % 2) { x += 16; continue; }
      for (int r = 0; r < 3; r++)
        for (int c = 0; c < 5; c++) if (PU_GLYPH[kinds[i]][r] & (0x10 >> c)) u8g2.drawPixel(x + c, 1 + r);
      int w = (int)ceilf(8 * frac[i]);
      u8g2.drawHLine(x + 6, 3, w);
      x += 16;
    }
    snprintf(b, sizeof(b), "%lu", (unsigned long)score);
    textR(127, 7, b);
    // stěny
    u8g2.drawHLine(0, 8, 128);
    u8g2.drawVLine(0, 8, 56);
    u8g2.drawVLine(127, 8, 56);
  }

  void drawPaddle(int ox, int oy) {
    int w = (int)lroundf(padW), x = (int)lroundf(padX - padW * 0.5f) + ox, y = PADDLE_Y + oy;
    if (x >= 0 && x + w <= 128) u8g2.drawRBox(x, y, w, 3, 1);
    else fillRectS(x, y, w, 3);
    u8g2.setDrawColor(0);
    px(x + w / 2, y + 1);                          // středová značka
    u8g2.setDrawColor(1);
    if (stickyT > 0) for (int i = 2; i < w - 2; i += 4) px(x + i, y - 1);    // lepidlo
  }

  void drawBall(const Ball &b, int ox, int oy) {
    int x = (int)lroundf(b.x) + ox, y = (int)lroundf(b.y) + oy;
    px(x, y); px(x - 1, y); px(x + 1, y); px(x, y - 1); px(x, y + 1);
  }

public:
  const char *name() const override { return "Bourač"; }
  const char *tagline() const override { return "rozbij zeď, pálku řídí náklon"; }
  const char *ctl1() const override { return buttons() ? KU " pálka vlevo   " KD " vpravo" : "náklon vlevo/vpravo = pálka"; }
  const char *ctl2() const override { return KO " odpal míček   chytej dárky"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0xFF40A0; }
  const char *option() const override { return buttons() ? "řízení: tlačítka" : "řízení: náklon"; }
  void nextOption() override { if (gHasImu()) opt ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    // 3 řady cihel, míček je postupně vyráží, pálka ho chytá
    const float per = 1.4f, perX = 2.3f;
    float ts = t ? t / 1000.0f : 0.5f;
    float cyc = fmodf(ts, 12 * per);
    auto ballX = [&](float tt) { float p = fmodf(tt / perX, 2.0f); return 4 + 24 * (p < 1 ? p : 2 - p); };
    uint8_t gone = 0;                                  // bitová maska 4x3 cihel
    int hits = (int)((cyc + per * 0.5f) / per);
    for (int k = 0; k < hits && k < 10; k++) {
      int col = (int)clampf((ballX(k * per) - 2) / 7.0f, 0, 3.99f);
      for (int r = 2; r >= 0; r--) if (!(gone & (1 << (r * 4 + col)))) { gone |= 1 << (r * 4 + col); break; }
    }
    for (int r = 0; r < 3; r++)
      for (int c = 0; c < 4; c++)
        if (!(gone & (1 << (r * 4 + c)))) {
          int bx = x + 2 + c * 7, by = y + 3 + r * 4;
          if (r == 1 && (c == 0 || c == 3)) frameRectS(bx, by, 6, 3);
          else fillRectS(bx, by, 6, 3);
        }
    float ph = fmodf(cyc / per, 1.0f);
    float byv = 16 + 9 * fabsf(cosf(ph * PI));         // dole u pálky při ph = 0
    float bxv = ballX(cyc);
    int bxi = x + (int)lroundf(bxv), byi = y + (int)lroundf(byv);
    px(bxi, byi); px(bxi - 1, byi); px(bxi + 1, byi); px(bxi, byi - 1); px(bxi, byi + 1);
    int pxl = x + (int)lroundf(clampf(bxv, 6, 26)) - 5;
    fillRectS(pxl, y + 27, 11, 2);
    for (int i = 0; i < 32; i += 2) px(x + i, y + 1);
  }

  void start() override {
    level = 0; lives = 3; score = 0;
    padX = 64; padV = 0; padW = PAD_W; lastPadX = 64;
    for (auto &p : parts) p.age = p.life = 0;
    msgT = 0;
    loadLevel();
  }

  void onEvent(const Event &e) override {
    if (gameIsOver()) return;
    if (e.key == K_OK && e.type == EV_PRESS && st == ST_PLAY)
      for (auto &b : balls) if (b.on && b.stuck) launch(b);
  }

  void update(float dt) override {
    uint8_t da = (uint8_t)clampf(dt * 100 + 0.5f, 1, 10);
    for (auto &p : parts) if (p.age < p.life) p.age = (uint8_t)min(255, p.age + da);
    for (auto &f : flash) for (auto &v : f) if (v) v--;
    if (gameIsOver()) { gLedsFill(rgbScale(0xFF40A0, 0.05f)); return; }
    stT += dt;
    msgT = max(0.0f, msgT - dt);
    tickCd = max(0.0f, tickCd - dt);
    updatePaddle(dt);
    switch (st) {
      case ST_INTRO:
        moveBall(balls[0], dt);
        if (stT > 1.6f) { st = ST_PLAY; stT = 0; }
        break;
      case ST_PLAY: {
        wideT = max(0.0f, wideT - dt);
        slowT = max(0.0f, slowT - dt);
        stickyT = max(0.0f, stickyT - dt);
        int alive = 0;
        for (auto &b : balls) if (b.on) { moveBall(b, dt); if (b.on) alive++; }
        for (auto &k : caps) if (k.on) {
          k.y += 24 * dt;
          if (k.y + 2 >= PADDLE_Y && k.y - 2 <= PADDLE_Y + 2 && fabsf(k.x - padX) <= padW * 0.5f + 5) { k.on = false; catchCap(k.type); }
          else if (k.y > 68) k.on = false;
        }
        if (left <= 0) {
          st = ST_CLEAR; stT = 0;
          clearBonus = 50 * (level + 1) + 30 * lives;
          score += clearBonus;
          gSfxLevel();
          gVibe(80);
          for (auto &b : balls) if (b.on && !b.stuck) burst(b.x, b.y, 10, 50);
          for (auto &b : balls) b.on = false;
          for (auto &k : caps) k.on = false;
        } else if (!alive) loseBall();
      } break;
      case ST_CLEAR:
        if (stT > 2.4f) {
          if (level + 1 >= NLEVELS) { gameOver(score, "Vyhrál jsi!"); return; }
          level++;
          loadLevel();
        }
        break;
      case ST_LOST:
        if (stT > 0.9f) {
          if (lives <= 0) { gameOver(score, "Konec hry"); return; }
          resetBall();
          st = ST_PLAY; stT = 0;
        }
        break;
    }
    leds();
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    uint32_t t = millis();
    drawHud();
    pushClip(1, 9, 127, 64);
    for (int r = 0; r < ROWS; r++) {
      int dy = 0;
      if (st == ST_INTRO) {
        float k = clampf((stT - (ROWS - 1 - r) * 0.07f) / 0.35f, 0, 1);
        dy = (int)lroundf((1 - easeOutCubic(k)) * -50);
      }
      for (int c = 0; c < COLS; c++)
        if (bricks[r][c]) drawBrick(GRID_X + c * CELL_W + ox, GRID_Y + r * CELL_H + dy + oy, bricks[r][c], flash[r][c] > 0, t);
    }
    for (auto &p : parts) if (p.age < p.life) {
      float te = p.age / 100.0f;
      px(p.x0 + (int)lroundf(p.vx * te) + ox, p.y0 + (int)lroundf(p.vy * te + 0.5f * PART_GRAV * te * te) + oy);
    }
    for (auto &k : caps) if (k.on) drawCap((int)lroundf(k.x) + ox, (int)lroundf(k.y) + oy, k.type);
    for (auto &b : balls) if (b.on) drawBall(b, ox, oy);
    if (st != ST_LOST || (t / 100) % 2) drawPaddle(ox, oy);
    popClip();

    u8g2.setFont(FONT_TINY);
    bool stuck = false;
    for (auto &b : balls) if (b.on && b.stuck) stuck = true;
    if (msgT > 0) {
      int w = textW(msg);
      u8g2.setDrawColor(0);
      u8g2.drawBox(64 - w / 2 - 2, 45, w + 4, 8);
      u8g2.setDrawColor(1);
      textC(64, 51, msg);
    } else if (st == ST_PLAY && stuck && (t / 400) % 2) {
      int tw = textW("odpal") + 9;
      hintText(64 - tw / 2, 53, KO "odpal");
    }

    char b[28];
    if (st == ST_INTRO && stT < 1.5f) {
      float k = easeOutBack(clampf(stT / 0.4f, 0, 1));
      int py = (int)lerpf(-26, 22, k);
      if (stT > 1.2f) py = (int)lerpf(22, 70, clampf((stT - 1.2f) / 0.3f, 0, 1));
      gPanel(24, py, 80, 22);
      u8g2.setFont(FONT_BOLD);
      snprintf(b, sizeof(b), "Úroveň %d", level + 1);
      textC(64, py + 12, b);
      u8g2.setFont(FONT_TINY);
      textC(64, py + 20, LEVEL_NAMES[level]);
    } else if (st == ST_CLEAR && stT > 0.3f) {
      float k = easeOutBack(clampf((stT - 0.3f) / 0.45f, 0, 1));
      int py = (int)lerpf(-30, 20, k);
      gPanel(22, py, 84, 25);
      u8g2.setFont(FONT_BOLD);
      textC(64, py + 12, level + 1 >= NLEVELS ? "Zeď je dole!" : "Hotovo!");
      u8g2.setFont(FONT_TINY);
      snprintf(b, sizeof(b), "+%lu bodů", (unsigned long)clearBonus);
      textC(64, py + 21, b);
    }
  }
};

GBourac inst;
}  // namespace

Game &G_BOURAC = inst;
