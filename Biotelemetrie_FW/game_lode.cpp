// =====================================================================
//  game_lode.cpp – Hvězdné lodě: 2D vesmírná střílečka (vesmír ubíhá zprava doleva)
//  Loď vlevo, nepřátelé přilétají ve vlnách, každá 5. vlna je mateřská loď.
//  Řízení: náklon (MPU6050) nebo tlačítka KU/KD; střelba = držet dotyk.
//  Bonusy: S = štít, 2 = dvojitá střela, + = život.
// =====================================================================
#include "games.h"

static const char *const OPT[2] = {"řízení: náklon", "řízení: tlačítka"};

static const char *const SP_PLAYER[] = {
  "###        ",
  " ####      ",
  "  ######## ",
  "###########",
  "  ######## ",
  " ####      ",
  "###        ",
};
static const char *const SP_FIGHTER[] = {
  "   #####",
  " ####   ",
  "########",
  " ####   ",
  "   #####",
};
static const char *const SP_WEAVER[] = {
  "   #   ",
  "  ###  ",
  " ## ## ",
  "### ###",
  " ## ## ",
  "  ###  ",
  "   #   ",
};
static const char *const SP_GUN[] = {
  "  ######## ",
  " ##      ##",
  "###########",
  "#### ## ###",
  "###########",
  " ##      ##",
  "  ######## ",
};

enum : uint8_t { E_FIGHTER = 0, E_WEAVER, E_GUN, E_ROCK, E_BOSS };
static const uint8_t EW[5] = {8, 7, 11, 11, 26}, EH[5] = {5, 7, 7, 11, 20};
static const uint16_t EPTS[5] = {10, 15, 30, 20, 250};
static const int PLAY_TOP = 8;                 // nad tím je HUD

class GLode : public Game {
  struct Star { float x; uint8_t y, layer; };
  struct Shot { float x, y; bool on; };
  struct EShot { float x, y, vx, vy; bool on; };
  struct Enemy { uint8_t type; bool on; int16_t hp; float x, y, y0, t, fire, flash; };
  struct Part { float x, y, vx, vy, life; };
  struct Bonus { float x, y; uint8_t kind; bool on; };   // 0 štít, 1 dvojitá střela, 2 život

  Star stars[30];
  Shot shots[12];
  EShot eshots[16];
  Enemy en[10];
  Part parts[48];
  Bonus bonus[3];
  uint8_t ctlMode = 0;
  float px = 8, py = 32, fireT = 0, invT = 0, shieldT = 0, dblT = 0, spawnT = 0, bannerT = 0, deadT = 0;
  int lives = 3, wave = 0, toSpawn = 0, bosses = 0;
  uint32_t score = 0;
  bool alive = true, bossAlive = false;
  int16_t bossHpMax = 1;

  bool tilt() const { return gHasImu() && ctlMode == 0; }
  float speedK() const { return 1 + 0.07f * wave; }

  void burst(float x, float y, int n, float sp) {
    for (auto &p : parts) {
      if (p.life > 0) continue;
      float a = gRandf(0, 2 * PI), v = gRandf(0.3f, 1) * sp;
      p.x = x; p.y = y; p.vx = cosf(a) * v - 15; p.vy = sinf(a) * v; p.life = gRandf(0.25f, 0.6f);
      if (--n <= 0) break;
    }
  }
  void eFire(float x, float y, float vx, float vy) {
    for (auto &s : eshots) if (!s.on) { s = {x, y, vx, vy, true}; return; }
  }
  void spawn(uint8_t type) {
    for (auto &e : en) if (!e.on) {
      e.type = type; e.on = true; e.t = 0; e.flash = 0;
      e.x = 130; e.y = e.y0 = gRandf(PLAY_TOP + 2, 62 - EH[type]);
      e.hp = type == E_GUN ? 3 : type == E_ROCK ? 3 : 1;
      e.fire = gRandf(0.8f, 1.6f);
      if (type == E_WEAVER) e.y0 = gRandf(PLAY_TOP + 12, 50);
      if (type == E_BOSS) { e.y = e.y0 = 24; e.hp = bossHpMax = 30 + 12 * bosses; e.fire = 1.5f; }
      return;
    }
  }
  void nextWave() {
    wave++;
    bannerT = 1.6f;
    if (wave % 5 == 0) { toSpawn = 0; bossAlive = true; spawn(E_BOSS); gSfxLevel(); }
    else { toSpawn = min(18, 5 + wave * 2); spawnT = 1.2f; if (wave > 1) gSfxLevel(); }
  }
  void hitPlayer() {
    if (invT > 0 || !alive) return;
    if (shieldT > 0) { shieldT = 0; invT = 0.8f; gTone(600, 60, 40); burst(px + 5, py + 3, 6, 40); return; }
    lives--;
    burst(px + 5, py + 3, 14, 60);
    gSfxHit(); gVibe(lives > 0 ? 200 : 450); gShake(lives > 0 ? 250 : 500, lives > 0 ? 2 : 3);
    ledsFlash(0xFF0000, 300);
    if (lives <= 0) { alive = false; deadT = 0; gSfxBoom(); burst(px + 5, py + 3, 24, 90); }
    else invT = 2.0f;
    dblT = 0;
  }
  void kill(Enemy &e) {
    e.on = false;
    score += EPTS[e.type] + (e.type == E_BOSS ? 50 * bosses : 0);
    float cx = e.x + EW[e.type] / 2.0f, cy = e.y + EH[e.type] / 2.0f;
    if (e.type == E_BOSS) {
      bossAlive = false; bosses++;
      for (int k = 0; k < 4; k++) burst(cx + gRandf(-8, 8), cy + gRandf(-6, 6), 12, 80);
      gSfxBoom(); gVibe(300); gShake(400, 3); ledsFlash(0xFFFFFF, 400);
    } else {
      burst(cx, cy, 8, 45);
      gTone(220 + gRand(120), 40, 35);
      if (gRand(100) < 12) for (auto &b : bonus) if (!b.on) {
        uint8_t r = gRand(10);
        b = {cx, cy, (uint8_t)(r < 4 ? 0 : r < 8 ? 1 : 2), true};
        break;
      }
    }
  }
  static bool overlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
  }

  void drawRock(int x, int y, float a) {
    const int N = 8;
    int vx[N], vy[N];
    for (int i = 0; i < N; i++) {
      float ang = a + i * 2 * PI / N, r = (i % 3 == 0) ? 4.2f : 5.4f;
      vx[i] = x + 5 + lroundf(cosf(ang) * r); vy[i] = y + 5 + lroundf(sinf(ang) * r);
    }
    for (int i = 0; i < N; i++) u8g2.drawLine(vx[i], vy[i], vx[(i + 1) % N], vy[(i + 1) % N]);
    u8g2.drawPixel(x + 4, y + 4); u8g2.drawPixel(x + 6, y + 7);
  }
  void drawBoss(int x, int y, uint32_t t) {
    u8g2.drawTriangle(x, y + 10, x + 10, y + 3, x + 10, y + 17);      // příď
    u8g2.drawFrame(x + 10, y + 2, 14, 16);                            // trup
    u8g2.drawBox(x + 13, y, 6, 3); u8g2.drawBox(x + 13, y + 17, 6, 3);  // věže
    u8g2.drawVLine(x + 24, y + 5, 10); u8g2.drawVLine(x + 25, y + 7, 6); // motory
    for (int i = 0; i < 3; i++) u8g2.drawPixel(x + 12 + i * 4, y + 5);
    if ((t / 150) % 2) u8g2.drawDisc(x + 17, y + 10, 3); else u8g2.drawCircle(x + 17, y + 10, 3);   // jádro
  }

public:
  const char *name() const override { return "Hvězdné lodě"; }
  const char *tagline() const override { return "2D vesmírná střílečka"; }
  const char *ctl1() const override { return tilt() ? "náklon = let lodi" : KU " nahoru   " KD " dolů"; }
  const char *ctl2() const override { return KO " držet = střelba   5. vlna = boss"; }
  const char *unit() const override { return "bodů"; }
  uint32_t accent() const override { return 0x60C0FF; }
  uint8_t needs() const override { return tilt() ? NEED_IMU : 0; }
  const char *option() const override { return gHasImu() ? OPT[ctlMode] : OPT[1]; }
  void nextOption() override { if (gHasImu()) ctlMode ^= 1; }

  void icon(int x, int y, uint32_t t) override {
    for (int i = 0; i < 7; i++) {                                     // hvězdy ubíhají
      int sx = (int)(i * 37 + 31 - (t / (i % 2 ? 40 : 70))) % 32;
      if (sx < 0) sx += 32;
      u8g2.drawPixel(x + sx, y + 2 + (i * 11) % 28);
    }
    drawSprite(SP_PLAYER, 7, x + 1, y + 16);
    if (!t || (t / 200) % 2) u8g2.drawHLine(x + 14, y + 19, 4);       // střela
    drawSprite(SP_FIGHTER, 5, x + 23, y + 6);
    drawSprite(SP_FIGHTER, 5, x + 22, y + 24);
  }

  void start() override {
    for (auto &s : stars) { s.x = gRandf(0, 128); s.y = PLAY_TOP + gRand(56); s.layer = gRand(3); }
    for (auto &s : shots) s.on = false;
    for (auto &s : eshots) s.on = false;
    for (auto &e : en) e.on = false;
    for (auto &p : parts) p.life = 0;
    for (auto &b : bonus) b.on = false;
    px = 8; py = 32; fireT = 0; invT = 1.0f; shieldT = 0; dblT = 0; deadT = 0;
    lives = 3; wave = 0; bosses = 0; score = 0; alive = true; bossAlive = false;
    nextWave();
  }

  void onEvent(const Event &e) override {
    if (e.key == K_OK && e.type == EV_PRESS) fireT = 0;     // první výstřel hned po dotyku
  }

  void update(float dt) override {
    // hvězdy a částice běží i po konci hry
    static const float SSP[3] = {8, 20, 45};
    for (auto &s : stars) { s.x -= SSP[s.layer] * dt; if (s.x < 0) { s.x += 128; s.y = PLAY_TOP + gRand(56); } }
    for (auto &p : parts) if (p.life > 0) { p.x += p.vx * dt; p.y += p.vy * dt; p.life -= dt; }
    bannerT = max(0.0f, bannerT - dt);
    if (!alive) {
      deadT += dt;
      if (deadT > 1.4f && !gameIsOver()) gameOver(score);
      return;
    }
    float k = speedK();
    invT = max(0.0f, invT - dt); shieldT = max(0.0f, shieldT - dt); dblT = max(0.0f, dblT - dt);

    // pohyb lodi
    if (tilt()) { px += gTiltX(20) * 60 * dt; py += gTiltY(18) * 70 * dt; }
    else { if (gHeld(K_UP)) py -= 58 * dt; if (gHeld(K_DOWN)) py += 58 * dt; }
    px = clampf(px, 1, 60); py = clampf(py, PLAY_TOP, 64 - 7);

    // střelba (držet dotyk)
    fireT -= dt;
    if (gHeld(K_OK) && fireT <= 0) {
      fireT = 0.17f;
      int n = 0;
      for (auto &s : shots) if (!s.on) {
        s = {px + 11, py + 3 + (dblT > 0 ? (n ? 2.0f : -2.0f) : 0.0f), true};
        if (++n >= (dblT > 0 ? 2 : 1)) break;
      }
      gTone(2600, 8, 10);
    }
    for (auto &s : shots) if (s.on) { s.x += 150 * dt; if (s.x > 128) s.on = false; }

    // vlny
    if (toSpawn > 0) {
      spawnT -= dt;
      if (spawnT <= 0) {
        spawnT = max(0.45f, 1.3f - wave * 0.08f) * gRandf(0.7f, 1.2f);
        uint8_t r = gRand(100), type = E_FIGHTER;
        if (wave >= 3 && r < 15) type = E_GUN;
        else if (wave >= 2 && r < 30) type = E_ROCK;
        else if (wave >= 2 && r < 60) type = E_WEAVER;
        spawn(type);
        toSpawn--;
      }
    }
    bool any = false;
    for (auto &e : en) {
      if (!e.on) continue;
      any = true;
      e.t += dt; e.flash = max(0.0f, e.flash - dt);
      switch (e.type) {
        case E_FIGHTER:
          e.x -= 38 * k * dt;
          if (wave >= 4) e.y += clampf(py - e.y, -1, 1) * 10 * dt;     // od 4. vlny míří po lodi
          break;
        case E_WEAVER: e.x -= 30 * k * dt; e.y = e.y0 + 10 * sinf(e.t * 3); break;
        case E_ROCK: e.x -= 18 * k * dt; break;
        case E_GUN:
          if (e.x > 100) e.x -= 35 * dt; else e.y = e.y0 + 12 * sinf(e.t * 1.3f);
          e.fire -= dt;
          if (e.fire <= 0 && e.x < 124) {
            e.fire = 1.6f / k;
            float dx = (px + 5) - e.x, dy = (py + 3) - (e.y + 3), d = sqrtf(dx * dx + dy * dy) + 0.01f;
            eFire(e.x, e.y + 3, dx / d * 55, dy / d * 55);
          }
          if (e.t > 14) e.x -= 30 * dt;                                  // po čase odletí
          break;
        case E_BOSS:
          if (e.x > 98) e.x -= 20 * dt;
          else e.y = 24 + 14 * sinf(e.t * 0.9f);
          e.fire -= dt;
          if (e.fire <= 0 && e.x < 110) {
            e.fire = max(0.6f, 1.2f - bosses * 0.1f);
            for (int a = -1; a <= 1; a++) eFire(e.x, e.y + 10, -55, a * 22);
            if (gRand(2)) { float dy = (py + 3) - (e.y + 10); eFire(e.x, e.y + 10, -60, clampf(dy, -30, 30)); }
          }
          break;
      }
      e.y = clampf(e.y, PLAY_TOP, 64 - EH[e.type]);
      if (e.x < -EW[e.type] - 2) { e.on = false; continue; }
      // zásahy střelami
      for (auto &s : shots) if (s.on && overlap(s.x, s.y, 4, 1, e.x, e.y, EW[e.type], EH[e.type])) {
        s.on = false; e.hp--; e.flash = 0.08f;
        burst(s.x + 3, s.y, 2, 20);
        if (e.hp <= 0) { kill(e); break; }
        gTone(900, 12, 20);
      }
      if (!e.on) continue;
      // srážka s lodí
      if (overlap(px + 1, py + 1, 9, 5, e.x, e.y, EW[e.type], EH[e.type])) {
        hitPlayer();
        if (e.type != E_BOSS) kill(e);
      }
    }
    for (auto &s : eshots) if (s.on) {
      s.x += s.vx * dt; s.y += s.vy * dt;
      if (s.x < -2 || s.x > 130 || s.y < PLAY_TOP - 2 || s.y > 66) { s.on = false; continue; }
      if (overlap(px + 1, py + 1, 9, 5, s.x, s.y, 2, 2)) { s.on = false; hitPlayer(); }
    }
    for (auto &b : bonus) if (b.on) {
      b.x -= 20 * dt;
      if (b.x < -8) { b.on = false; continue; }
      if (overlap(px, py, 11, 7, b.x - 3, b.y - 3, 7, 7)) {
        b.on = false;
        if (b.kind == 0) shieldT = 8;
        else if (b.kind == 1) dblT = 10;
        else lives = min(5, lives + 1);
        gSfxCoin(); ledsFlash(0x00C0FF, 200);
      }
    }
    if (alive && toSpawn == 0 && !any && !bossAlive) nextWave();
    // LED: životy, se štítem modře
    gLedsBar(lives / 5.0f, shieldT > 0 ? 0x0060FF : 0x00FF40);
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    uint32_t t = millis();
    for (auto &s : stars) {
      int x = (int)s.x + ox, y = s.y + oy;
      if (s.layer == 2) u8g2.drawHLine(x, y, 2); else if (s.layer == 1 || (t / 400 + s.y) % 3) u8g2.drawPixel(x, y);
    }
    for (auto &b : bonus) if (b.on) {
      int x = lroundf(b.x) - 3 + ox, y = lroundf(b.y) - 3 + oy;
      u8g2.drawFrame(x, y, 7, 7);
      u8g2.setFont(FONT_TINY);
      static const char *const L[3] = {"S", "2", "+"};
      u8g2.drawStr(x + 2, y + 6, L[b.kind]);
    }
    for (auto &e : en) if (e.on) {
      int x = lroundf(e.x) + ox, y = lroundf(e.y) + oy;
      if (e.flash > 0 && e.type != E_BOSS) { u8g2.drawFrame(x, y, EW[e.type], EH[e.type]); continue; }   // zásah = blik
      switch (e.type) {
        case E_FIGHTER: drawSprite(SP_FIGHTER, 5, x, y); break;
        case E_WEAVER: drawSprite(SP_WEAVER, 7, x, y); break;
        case E_GUN: drawSprite(SP_GUN, 7, x, y); break;
        case E_ROCK: drawRock(x, y, e.t * 1.5f); break;
        case E_BOSS: drawBoss(x, y, t); break;
      }
    }
    for (auto &s : shots) if (s.on) u8g2.drawHLine(lroundf(s.x) + ox, lroundf(s.y) + oy, 4);
    for (auto &s : eshots) if (s.on) u8g2.drawBox(lroundf(s.x) + ox, lroundf(s.y) + oy, 2, 2);
    for (auto &p : parts) if (p.life > 0) u8g2.drawPixel(lroundf(p.x) + ox, lroundf(p.y) + oy);
    if (alive && (invT <= 0 || (t / 80) % 2)) {
      int x = lroundf(px) + ox, y = lroundf(py) + oy;
      drawSprite(SP_PLAYER, 7, x, y);
      if ((t / 60) % 2) u8g2.drawHLine(x - 3, y + 3, 2);             // plamen motoru
      if (shieldT > 0 && (shieldT > 2 || (t / 100) % 2)) u8g2.drawCircle(x + 5, y + 3, 8);
    }
    // HUD
    u8g2.setDrawColor(0); u8g2.drawBox(0, 0, 128, PLAY_TOP - 1); u8g2.setDrawColor(1);
    gHudNum(1, 6, score);
    for (int i = 0; i < lives; i++) { int x = 124 - i * 6; u8g2.drawTriangle(x, 1, x, 5, x + 4, 3); }
    if (dblT > 0) { u8g2.setFont(FONT_TINY); u8g2.drawStr(84, 6, "2x"); }
    if (bossAlive) for (auto &e : en) if (e.on && e.type == E_BOSS) {
      u8g2.drawFrame(40, 1, 40, 5);
      u8g2.drawBox(41, 2, (int)(38.0f * max<int>(0, e.hp) / bossHpMax), 3);
    }
    if (!bossAlive && !(bannerT > 0)) { char b[12]; snprintf(b, sizeof(b), "vlna %d", wave); u8g2.setFont(FONT_TINY); textC(60, 6, b); }
    if (bannerT > 0) {
      gPanel(16, 24, 96, 16);                 // "MATEŘSKÁ LOĎ!" má 87 px
      u8g2.setFont(FONT_BOLD);
      char b[20];
      if (wave % 5 == 0) strcpy(b, "MATEŘSKÁ LOĎ!"); else snprintf(b, sizeof(b), "VLNA %d", wave);
      textC(64, 36, b);
    }
  }
};
static GLode inst;
Game &G_LODE = inst;
