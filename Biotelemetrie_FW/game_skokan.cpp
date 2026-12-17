// =====================================================================
//  game_skokan.cpp – Skokan: robůtek běží po plošinách, skáče přes propasti,
//  sbírá mince, skáče nepřátelům na hlavu a podkluzuje pod trámy.
//  Ovládání: dotyk (nebo BTN1) = skok, držet = výš, ve vzduchu znovu = dvojskok,
//            BTN2 = skluz (ve vzduchu dupnutí dolů). Varianta: skok zatnutím svalu (EMG).
// =====================================================================
#include "games.h"

namespace {

// ------------------------------------------------ bezpečné kreslení (záporné souřadnice)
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
void HL(int x0, int x1, int y) {
  if (y < 0 || y > 63) return;
  if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
  if (x0 < 0) x0 = 0;
  if (x1 > 127) x1 = 127;
  if (x0 <= x1) u8g2.drawHLine(x0, y, x1 - x0 + 1);
}
void VL(int x, int y0, int y1) {
  if (x < 0 || x > 127) return;
  if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
  if (y0 < 0) y0 = 0;
  if (y1 > 63) y1 = 63;
  if (y0 <= y1) u8g2.drawVLine(x, y0, y1 - y0 + 1);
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

// ------------------------------------------------ konstanty a typy
const int   HERO_SX = 26;                 // pozice robůtka na displeji
const float GRAV = 640, JUMP_V = 182, DJUMP_V = 160, BOUNCE_V = 150;
const int   NPLAT = 10, NOBJ = 40, NPART = 30;

enum : uint8_t { O_NONE = 0, O_COIN, O_SPIKE, O_ENEMY, O_BEAM, O_SHIELD };

struct Plat { float x; int w; float y, baseY, amp, ph; bool moving; };
struct Obj  { float x, y, vx, t; uint8_t type, state; int8_t plat; };
struct Part { float x, y, vx, vy, life; };

uint8_t ctlMode = 0;                       // 0 dotyk, 1 sval (EMG)

// robůtek (x = levý okraj, fy = chodidla), 7 px široký, 10 vysoký (ve skluzu 5)
void drawRobot(int x, int fy, uint8_t pose, float phase, float squash, bool upside) {
  // pose: 0 běh, 1 skok, 2 skluz, 3 pád/smrt
  if (pose == 2) {                         // skluz: placaté tělo
    for (int yy = fy - 5; yy <= fy - 1; yy++) HL(x - 1, x + 8, yy);
    u8g2.setDrawColor(0);
    HL(x + 4, x + 7, fy - 4);
    u8g2.setDrawColor(1);
    P(x + 6, fy - 4);
    P(x + 2, fy - 6); P(x + 1, fy - 7);      // anténa ve větru
    return;
  }
  int bh = squash > 0 ? 6 : 7;             // výška těla (při dopadu se zplacatí)
  int bw = squash > 0 ? 8 : 7;
  int legH = pose == 1 ? 2 : 3;
  int top = fy - legH - bh;
  if (upside) {
    // vzhůru nohama (smrt): nohy nahoře, oči X
    int t2 = fy - 10;
    for (int yy = t2 + 3; yy < t2 + 10; yy++) HL(x, x + 6, yy);
    u8g2.setDrawColor(0);
    P(x + 2, t2 + 6); P(x + 4, t2 + 8); P(x + 4, t2 + 6); P(x + 2, t2 + 8);
    u8g2.setDrawColor(1);
    L(x + 1, t2 + 2, x, t2); L(x + 5, t2 + 2, x + 6, t2);
    P(x + 3, t2 + 11); P(x + 3, t2 + 12);
    return;
  }
  // anténa
  P(x + 3, top - 1); P(x + 3, top - 2);
  P(x + 2, top - 3); P(x + 3, top - 3); P(x + 4, top - 3);
  // tělo
  for (int yy = top; yy < top + bh; yy++) HL(x - (bw - 7), x + 6, yy);
  P(x - (bw - 7), top); P(x + 6, top);          // zaoblené rohy
  u8g2.setDrawColor(0);
  P(x - (bw - 7), top); P(x + 6, top);
  HL(x + 2, x + 6, top + 2);                    // průzor
  u8g2.setDrawColor(1);
  P(x + 5, top + 2);                            // oko
  // nohy
  int leg = top + bh;
  if (pose == 1) {                              // skok: nohy přikrčené
    L(x + 1, leg, x, leg + 1); L(x + 5, leg, x + 6, leg + 1);
  } else {
    int f = ((int)(phase * 4)) & 3;
    static const int8_t LB[4] = {-1, 1, 3, 1}, LF[4] = {7, 5, 3, 5};
    L(x + 1, leg, x + LB[f], fy - 1); L(x + 5, leg, x + LF[f], fy - 1);
    // ruka se kývá
    int ay = top + 4 + ((f & 1) ? 1 : 0);
    P(x - 1 - (bw - 7), ay); P(x - 2 - (bw - 7), ay + ((f < 2) ? 1 : -1));
  }
}

void drawCoin(int cx, int cy, float ph) {
  float w = fabsf(cosf(ph));
  if (w > 0.66f) { CIRC(cx, cy, 2); P(cx, cy); }
  else if (w > 0.25f) { VL(cx - 1, cy - 1, cy + 1); VL(cx + 1, cy - 1, cy + 1); P(cx, cy - 2); P(cx, cy + 2); }
  else VL(cx, cy - 2, cy + 2);
}

void drawBeetle(int x, int fy, float t, bool squashed) {
  if (squashed) { HL(x, x + 8, fy - 1); HL(x + 1, x + 7, fy - 2); return; }
  // krovky (horní půlkruh), oči, nožičky
  for (int dy = 0; dy < 5; dy++) {
    int half = (int)sqrtf(20.25f - (dy - 4.5f) * (dy - 4.5f) * 0.9f);
    HL(x + 4 - half, x + 4 + half, fy - 6 + dy);
  }
  u8g2.setDrawColor(0);
  VL(x + 4, fy - 5, fy - 3);
  P(x + 1, fy - 3); P(x + 7, fy - 3);
  u8g2.setDrawColor(1);
  bool f = ((int)(t * 8)) & 1;
  P(x + 1 + f, fy - 1); P(x + 4, fy - 1 + 0); P(x + 7 - f, fy - 1);
  P(x - 1, fy - 4); P(x - 2, fy - 5);           // tykadla
}

void drawSpikes(int x, int fy) {
  for (int k = 0; k < 3; k++) u8g2.drawTriangle(x + k * 3, fy, x + k * 3 + 3, fy, x + k * 3 + 1, fy - 5);
}

uint32_t hash32(int32_t v) {
  uint32_t h = (uint32_t)v * 2654435761u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  return h;
}


// =====================================================================
class GSkokan : public Game {
  Plat plats[NPLAT];
  Obj objs[NOBJ];
  Part parts[NPART];
  int pn = 0;                    // počet vytvořených plošin (index další)
  float lastEnd = 0, lastY = 50;
  float hx = 0, hf = 50, vy = 0, camX = 0, startX = 0;
  bool onGround = true, alive = true, sliding = false, shield = false, jumpHeld = false, emgUp = false;
  bool fellInPit = false;
  int groundIdx = 0, airJumps = 1;
  float coyote = 0, jumpBuf = 0, squashT = 0, stretchT = 0, spinT = 0, invuln = 0, runPh = 0, dustT = 0, t = 0;
  float deadVx = 0, deadVy = 0;
  uint32_t coins = 0, bonus = 0;
  uint32_t lastMilestone = 0;

  float speed() const { return 48 + min(62.0f, t * 1.1f); }
  int heroH() const { return sliding ? 5 : 10; }
  uint32_t score() const { return (uint32_t)max(0.0f, (hx - startX) / 8.0f) + coins * 10 + bonus; }

  // ------------------------------------------------ částice
  void puff(float x, float y, int n, float spread, float up) {
    for (auto &p : parts) {
      if (p.life > 0) continue;
      p.x = x; p.y = y; p.vx = gRandf(-spread, spread); p.vy = gRandf(-up, -up * 0.2f); p.life = gRandf(0.25f, 0.5f);
      if (--n <= 0) break;
    }
  }

  // ------------------------------------------------ generování světa
  Obj *newObj(uint8_t type, float x, float y, int plat) {
    for (auto &o : objs) if (o.type == O_NONE) { o.type = type; o.x = x; o.y = y; o.vx = 0; o.t = gRandf(0, 6); o.state = 0; o.plat = plat; return &o; }
    return nullptr;
  }
  int addPlat(float x, int w, float y, bool moving) {
    int i = pn % NPLAT;
    pn++;
    Plat &p = plats[i];
    p.x = x; p.w = w; p.y = p.baseY = y; p.moving = moving;
    p.amp = moving ? gRandf(5, 9) : 0; p.ph = gRandf(0, 6.28f);
    lastEnd = x + w; lastY = y;
    return i;
  }
  void genNext() {
    float sp = speed();
    float reach = sp * (2 * JUMP_V / GRAV) * 0.8f;      // vodorovný dosah jednoho skoku
    bool gap = gRand(100) < 62;
    float g = gap ? gRandf(12, max(14.0f, reach - 6)) : 0;
    float y;
    if (gap) {
      y = clampf(lastY + (float)((int)gRand(29) - 12), 30, 54);
      if (y < lastY - 6) g = min(g, reach * 0.7f);
    } else {
      y = clampf(lastY + (gRand(2) ? (float)gRand(11) : -(float)(4 + gRand(6))), 30, 54);
    }
    bool moving = gap && t > 14 && gRand(100) < 22;
    if (moving) y = clampf(lastY + (float)((int)gRand(12) - 3), 34, 50);
    int w = moving ? 22 + gRand(12) : 34 + gRand(62);
    float gapStart = lastEnd, prevY = lastY;
    int idx = addPlat(lastEnd + g, w, y, moving);
    Plat &p = plats[idx];
    // mince v oblouku nad propastí
    if (gap && g > 20 && gRand(100) < 55) {
      float top = min(prevY, y) - 15;
      for (int k = 0; k < 3; k++) newObj(O_COIN, gapStart + g * (0.25f + 0.25f * k), top - (k == 1 ? 5 : 0), -1);
    }
    if (moving) return;
    // překážky a nepřátelé
    float diff = clampf(t / 90.0f, 0, 1);
    float hazX = -1000;
    if (w >= 40 && t > 3.5f) {
      int r = gRand(100);
      float ox = p.x + 14 + gRandf(0, w - 32);
      if (r < 22 + 15 * diff) { newObj(O_SPIKE, ox, y, idx); hazX = ox; }
      else if (r < 45 + 15 * diff) {
        Obj *o = newObj(O_ENEMY, ox, y, idx);
        if (o) o->vx = gRand(2) ? 14 : -14;
        hazX = ox;
      } else if (r < 56 + 10 * diff && w >= 50) { newObj(O_BEAM, ox, y - 6, idx); hazX = ox; }
    }
    // řada mincí na plošině
    if (gRand(100) < 55) {
      int n = 3 + gRand(3);
      float cx = p.x + 8 + gRandf(0, max(1.0f, (float)w - 8 - n * 9));
      for (int k = 0; k < n; k++) {
        float xx = cx + k * 9;
        if (xx > p.x + w - 4) break;
        if (fabsf(xx - hazX) < 12) continue;
        newObj(O_COIN, xx, y - 8, idx);
      }
    }
    if (!shield && t > 10 && gRand(1000) < 45) newObj(O_SHIELD, p.x + w * 0.5f, y - 20, idx);
  }

  // ------------------------------------------------ akce robůtka
  void pressJump() {
    if (!alive) return;
    jumpHeld = true;
    if (onGround || coyote > 0) {
      vy = -JUMP_V; onGround = false; coyote = 0; airJumps = 1; sliding = false;
      stretchT = 0.12f;
      gSfxJump();
      puff(hx + 3, hf, 3, 20, 25);
    } else if (airJumps > 0) {
      vy = -DJUMP_V; airJumps = 0; spinT = 0.35f;
      gTone(1568, 40, 25);
      puff(hx + 3, hf, 5, 35, 10);
    } else jumpBuf = 0.12f;
  }
  void releaseJump() {
    jumpHeld = false;
    if (vy < -70) vy *= 0.5f;
  }
  void land(int idx) {
    Plat &p = plats[idx];
    float fallV = vy;
    hf = p.y; vy = 0; onGround = true; groundIdx = idx; airJumps = 1; coyote = 0;
    squashT = 0.09f;
    if (fallV > 120) { puff(hx + 3, hf, 4, 22, 18); gTone(180, 18, 25); }
    if (jumpBuf > 0) { jumpBuf = 0; pressJump(); }
    else if (gHeld(K_DOWN)) sliding = true;
  }
  void die(bool pit) {
    if (!alive) return;
    alive = false;
    fellInPit = pit;
    deadVy = pit ? -40 : -170;
    deadVx = -25;
    gShake(320, 3);
    gVibe(pit ? 200 : 320);
    gSfxBoom();
    ledsFlash(0xFF0000, 450);
    puff(hx + 3, hf - 5, 10, 60, 60);
    gameOver(score(), pit ? "Spadl jsi!" : "Náraz!");
  }
  void hurt(Obj *o) {
    if (invuln > 0) return;
    if (shield) {
      shield = false; invuln = 1.2f;
      gSfxHit(); gShake(150, 2); gVibe(90);
      ledsFlash(0x0080FF, 250);
      puff(hx + 3, hf - 5, 8, 50, 40);
      if (o && o->type == O_ENEMY) o->state = 1;
      if (o && o->type == O_SPIKE) o->type = O_NONE;
      return;
    }
    die(false);
  }

  bool overlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) const {
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
  }

public:
  const char *name() const override { return "Skokan"; }
  const char *tagline() const override { return "běž, skákej, sbírej mince"; }
  const char *ctl1() const override { return ctlMode ? "sval = skok, 2x = dvojskok" : KO " skok, drž = výš, 2x = dvojskok"; }
  const char *ctl2() const override { return KD " skluz pod trámem, " KU " skok"; }
  const char *unit() const override { return "b."; }
  uint32_t accent() const override { return 0x30FF30; }
  uint8_t needs() const override { return ctlMode ? NEED_EMG : 0; }
  const char *option() const override { return ctlMode ? "skok: sval (EMG)" : "skok: dotyk"; }
  void nextOption() override { ctlMode ^= 1; }

  void icon(int x, int y, uint32_t tm) override {
    // robůtek skáče přes bodáky, nahoře se točí mince
    float ph = (tm % 1100) / 1100.0f;
    int jy = tm ? lroundf(11 * sinf(ph * PI)) : 0;
    HL(x + 1, x + 30, y + 27);
    for (int k = 0; k < 30; k += 3) if (((k + tm / 60) % 6) == 0) P(x + 1 + k, y + 28);
    int sx = x + 20 - (int)((tm / 30) % 30);
    if (sx > x - 8 && sx < x + 30) { pushClip(x, y, x + 32, y + 32); drawSpikes(sx, y + 27); popClip(); }
    drawRobot(x + 9, y + 27 - jy, jy > 1 ? 1 : 0, tm / 160.0f, 0, false);
    drawCoin(x + 25, y + 7, tm / 140.0f);
    if (tm && jy > 3) { P(x + 7, y + 27); P(x + 5, y + 26); }
  }

  void start() override {
    for (auto &o : objs) o.type = O_NONE;
    for (auto &p : parts) p.life = 0;
    pn = 0; t = 0;
    addPlat(-40, 200, 50, false);
    lastEnd = 160; lastY = 50;
    while (lastEnd < 400) genNext();
    hx = 0; startX = 0; hf = 50; vy = 0; camX = hx - HERO_SX;
    onGround = true; groundIdx = 0; alive = true; sliding = false; shield = false; jumpHeld = false; emgUp = false;
    airJumps = 1; coyote = jumpBuf = squashT = stretchT = spinT = invuln = runPh = dustT = 0;
    coins = 0; bonus = 0; lastMilestone = 0;
    deadVx = deadVy = 0;
  }

  void onEvent(const Event &e) override {
    if (!alive) return;
    if ((e.key == K_OK && ctlMode == 0) || e.key == K_UP) {
      if (e.type == EV_PRESS) pressJump();
      else if (e.type == EV_RELEASE) releaseJump();
    }
    if (e.key == K_DOWN && e.type == EV_PRESS) {
      if (onGround) { if (!sliding) { sliding = true; puff(hx, hf, 3, 30, 8); gTone(700, 15, 15); } }
      else vy = max(vy, 230.0f);          // dupnutí ve vzduchu
    }
  }

  void update(float dt) override {
    t += dt;
    for (auto &p : parts) if (p.life > 0) { p.x += p.vx * dt; p.y += p.vy * dt; p.vy += 160 * dt; p.life -= dt; }
    for (auto &p : plats) if (p.moving) p.y = p.baseY + p.amp * sinf(t * 2.2f + p.ph);
    if (squashT > 0) squashT -= dt;
    if (stretchT > 0) stretchT -= dt;
    if (spinT > 0) spinT -= dt;
    if (invuln > 0) invuln -= dt;
    if (jumpBuf > 0) jumpBuf -= dt;

    if (!alive) {                         // smrt: robůtek odletí a spadne z obrazovky
      deadVy += GRAV * dt;
      hf += deadVy * dt;
      hx += deadVx * dt;
      return;
    }

    // EMG: zatnutí = stisk skoku, povolení = puštění
    if (ctlMode == 1) {
      float e = gEmg();
      if (!emgUp && e > 0.5f) { emgUp = true; pressJump(); }
      else if (emgUp && e < 0.3f) { emgUp = false; releaseJump(); }
    }

    float sp = speed();
    float prevBottom = hf;
    hx += sp * dt;
    runPh += dt * sp / 22.0f;

    // skluz: drž BTN2; pod trámem zůstane skrčený
    if (sliding && !gHeld(K_DOWN)) {
      bool under = false;
      for (auto &o : objs) if (o.type == O_BEAM && overlap(hx, hf - 10, 7, 10, o.x, 0, 10, o.y)) under = true;
      if (!under || !onGround) sliding = false;
    }
    if (!onGround) sliding = false;

    if (onGround) {
      Plat &p = plats[groundIdx];
      if (hx + 6 <= p.x || hx + 1 >= p.x + p.w) { onGround = false; coyote = 0.09f; }
      else hf = p.y;
    }
    if (!onGround) {
      vy += GRAV * dt * ((vy < 0 && (jumpHeld || emgUp)) ? 0.82f : 1.0f);
      if (vy > 270) vy = 270;
      hf += vy * dt;
      if (coyote > 0) coyote -= dt;
      if (vy >= 0) {
        for (int i = 0; i < NPLAT; i++) {
          Plat &p = plats[i];
          if (i >= pn) break;
          if (hx + 6 > p.x && hx + 1 < p.x + p.w && prevBottom <= p.y + 2.5f && hf >= p.y) { land(i); break; }
        }
      }
    }
    // čelní stěna plošiny = náraz
    for (int i = 0; i < NPLAT && i < pn; i++) {
      Plat &p = plats[i];
      if (p.moving) continue;
      if (hx + 7 > p.x && hx + 7 < p.x + 6 && hf > p.y + 3) {
        if (hf <= p.y + 6 && vy >= -40) { land(i); continue; }      // chytí se hrany a vyšplhá
        die(false); return;
      }
    }
    if (hf > 76) { die(true); return; }

    // prach při běhu
    if (onGround) {
      dustT -= dt;
      if (dustT <= 0) { dustT = sliding ? 0.05f : 0.16f; puff(hx, hf - 1, 1, 8, 10); }
    }

    // objekty
    int hh = heroH();
    for (auto &o : objs) {
      if (o.type == O_NONE) continue;
      o.t += dt;
      if (o.x < camX - 30) { o.type = O_NONE; continue; }
      switch (o.type) {
        case O_COIN:
          if (fabsf(o.x - (hx + 3)) < 6 && fabsf(o.y - (hf - hh * 0.5f)) < 8) {
            o.type = O_NONE; coins++;
            gSfxCoin();
            ledsFlash(0xFFC000, 90);
            puff(o.x, o.y, 4, 30, 30);
          }
          break;
        case O_SHIELD:
          o.y += sinf(o.t * 3) * 6 * dt;
          if (fabsf(o.x - (hx + 3)) < 8 && fabsf(o.y - (hf - 5)) < 9) {
            o.type = O_NONE; shield = true;
            gSfxLevel(); gVibe(40);
            ledsFlash(0x0080FF, 300);
            puff(o.x, o.y, 8, 40, 30);
          }
          break;
        case O_SPIKE:
          if (overlap(hx + 1, hf - hh, 5, hh, o.x + 1, o.y - 4, 7, 4)) hurt(&o);
          break;
        case O_BEAM:
          if (overlap(hx, hf - hh, 7, hh, o.x, 0, 10, o.y)) hurt(nullptr);
          break;
        case O_ENEMY: {
          if (o.state == 1) { if (o.t > 0.6f) o.type = O_NONE; break; }
          if (o.plat >= 0) {
            Plat &p = plats[o.plat];
            o.x += o.vx * dt;
            o.y = p.y;
            if (o.x < p.x + 1) { o.x = p.x + 1; o.vx = fabsf(o.vx); }
            if (o.x + 9 > p.x + p.w - 1) { o.x = p.x + p.w - 10; o.vx = -fabsf(o.vx); }
          }
          if (overlap(hx, hf - hh, 7, hh, o.x, o.y - 6, 9, 6)) {
            if (vy > 10 && prevBottom <= o.y - 6 + 4) {          // dupnutí na hlavu
              o.state = 1; o.t = 0;
              vy = -BOUNCE_V; airJumps = 1;
              bonus += 25;
              gTone(1200, 30, 40); gVibe(30);
              puff(o.x + 4, o.y - 3, 6, 45, 30);
              ledsFlash(0x40FF40, 120);
            } else hurt(&o);
          }
        } break;
      }
      if (!alive) return;
    }

    camX = hx - HERO_SX;
    while (lastEnd < camX + 280) {
      // starou plošinu přepíšeme jen tehdy, když už je za levým okrajem
      Plat &old = plats[pn % NPLAT];
      if (pn >= NPLAT && old.x + old.w > camX - 40) break;
      genNext();
    }

    uint32_t sc = score();
    if (sc / 250 > lastMilestone) { lastMilestone = sc / 250; gTone(2093, 60, 30); ledsFlash(0x00FFFF, 150); }
    gLedsBar((sp - 48) / 62.0f, shield ? 0x0060FF : 0x20FF20, 0.04f);
  }

  void draw() override {
    int ox, oy;
    gShakeOff(ox, oy);
    int icx = (int)camX;
    // -------- pozadí: hvězdy, měsíc, mraky, kopce, město
    for (int i = 0; i < 12; i++) {
      uint32_t h = hash32(i * 7 + 3);
      int sx = ((int)(h % 160) - (int)(camX * 0.04f)) % 160;
      if (sx < 0) sx += 160;
      P(sx - 16 + ox, (int)(h >> 9) % 18 + 9 + oy);
    }
    CIRC(108 + ox, 13 + oy, 5);
    P(106 + ox, 12 + oy); P(110 + ox, 15 + oy);
    for (int c = 0; c < 3; c++) {
      int cx = (int)(c * 60 + 150 - fmodf(camX * 0.12f + c * 23, 200)) - 30;
      int cy = 14 + c * 5;
      for (int k = -6; k <= 6; k += 2) P(cx + k + ox, cy + oy + (abs(k) > 3 ? 1 : 0));
      for (int k = -3; k <= 3; k += 2) P(cx + k + ox, cy - 1 + oy);
    }
    // vzdálené město (paralaxa 0,35): jen tečkované obrysy a pár rozsvícených oken
    float s2 = camX * 0.35f;
    int b0 = (int)floorf(s2 / 13.0f);
    for (int b = b0; b < b0 + 12; b++) {
      uint32_t h = hash32(b);
      if ((h & 3) == 0) continue;
      int bx = (int)(b * 13 - s2) + ox, bh = 6 + (h >> 4) % 14, by = 46 - bh + oy;
      for (int xx = bx + 1; xx <= bx + 10; xx += 2) P(xx, by);
      for (int yy = by + 2; yy < 60; yy += 3) { P(bx + 1, yy); P(bx + 10, yy); }
      for (int wy = by + 3; wy < 58; wy += 4)
        for (int wx = bx + 4; wx < bx + 9; wx += 3) if ((hash32(b * 131 + (wx - bx) * 7 + (wy - by) * 17) & 7) == 0) P(wx, wy);
    }

    // -------- plošiny
    for (int i = 0; i < NPLAT && i < pn; i++) {
      Plat &p = plats[i];
      int sx = lroundf(p.x - camX) + ox, sy = lroundf(p.y) + oy;
      if (sx > 128 || sx + p.w < 0) continue;
      int x0 = max(0, sx), x1 = min(127, sx + p.w - 1);
      if (!p.moving) {
        u8g2.setDrawColor(0);
        for (int yy = max(0, sy); yy < 64; yy++) HL(x0, x1, yy);       // zakryje pozadí
        u8g2.setDrawColor(1);
        HL(sx, sx + p.w - 1, sy); HL(sx, sx + p.w - 1, sy + 1);
        for (int k = 3; k < p.w - 2; k += 7) P(sx + k, sy - 1);        // tráva
        for (int yy = sy + 4; yy < 64; yy++)
          for (int xx = x0; xx <= x1; xx++) if (gDither(xx + icx, yy, 0.16f)) P(xx, yy);
        VL(sx, sy, 63); VL(sx + p.w - 1, sy, 63);
      } else {
        u8g2.setDrawColor(0);
        for (int yy = sy; yy < sy + 4; yy++) HL(x0, x1, yy);
        u8g2.setDrawColor(1);
        HL(sx, sx + p.w - 1, sy);
        HL(sx, sx + p.w - 1, sy + 3);
        VL(sx, sy, sy + 3); VL(sx + p.w - 1, sy, sy + 3);
        for (int k = 3; k < p.w - 2; k += 4) P(sx + k, sy + 1 + ((k / 4) & 1));
        bool fl = (millis() / 70) & 1;                                  // trysky
        P(sx + 3, sy + 5 + fl); P(sx + p.w - 4, sy + 5 + !fl); P(sx + 3, sy + 7); P(sx + p.w - 4, sy + 7);
      }
    }

    // -------- objekty
    for (auto &o : objs) {
      if (o.type == O_NONE) continue;
      int sx = lroundf(o.x - camX) + ox, sy = lroundf(o.y) + oy;
      if (sx < -14 || sx > 140) continue;
      switch (o.type) {
        case O_COIN: drawCoin(sx, sy, o.t * 5 + o.x * 0.1f); break;
        case O_SPIKE: drawSpikes(sx, sy); break;
        case O_ENEMY: drawBeetle(sx, sy, o.t, o.state == 1); break;
        case O_BEAM:
          for (int yy = 0; yy < sy - 8; yy += 3) { P(sx + 4, yy); P(sx + 5, yy + 1); }   // řetěz
          u8g2.setDrawColor(0);
          fillRectS(sx, sy - 8, 10, 8);
          u8g2.setDrawColor(1);
          frameRectS(sx, sy - 8, 10, 8);
          for (int k = 0; k < 10; k += 3) L(sx + k, sy - 2, sx + k + 2, sy - 7);   // výstražné pruhy
          break;
        case O_SHIELD: {
          int r = 4 + ((millis() / 200) & 1);
          CIRC(sx, sy, r);
          P(sx, sy - 1); P(sx - 1, sy); P(sx + 1, sy); P(sx, sy + 1); P(sx, sy);
        } break;
      }
    }

    // -------- robůtek
    int rx = lroundf(hx - camX) + ox, ry = lroundf(hf) + oy;
    bool blink = invuln > 0 && ((millis() / 80) & 1);
    if (!alive) drawRobot(rx, ry, 3, 0, 0, !fellInPit);
    else if (!blink) {
      uint8_t pose = sliding ? 2 : (onGround ? 0 : 1);
      drawRobot(rx, ry - (stretchT > 0 ? 1 : 0), pose, runPh, squashT > 0 ? 1 : 0, false);
      if (spinT > 0) {                    // dvojskok: víření
        float a = (0.35f - spinT) * 18;
        for (int k = 0; k < 3; k++) P(rx + 3 + lroundf(7 * cosf(a + k * 2.1f)), ry - 5 + lroundf(6 * sinf(a + k * 2.1f)));
      }
    }
    if (shield && alive) {
      int r = 8 + ((millis() / 150) & 1);
      for (int k = 0; k < 16; k++) {
        float a = k * 0.3927f + millis() * 0.004f;
        P(rx + 3 + lroundf(r * cosf(a)), ry - 5 + lroundf(r * sinf(a)));
      }
    }

    // -------- částice
    for (auto &p : parts) if (p.life > 0) P(lroundf(p.x - camX) + ox, lroundf(p.y) + oy);

    // -------- HUD
    char b[16];
    snprintf(b, sizeof(b), "%lu", (unsigned long)score());
    u8g2.setFont(FONT_TINY);
    u8g2.setDrawColor(0);
    fillRectS(0, 0, textW(b) + 3, 8);
    u8g2.setDrawColor(1);
    u8g2.drawUTF8(1, 6, b);
    snprintf(b, sizeof(b), "%lu", (unsigned long)coins);
    int w = textW(b);
    u8g2.setDrawColor(0);
    fillRectS(127 - w - 9, 0, w + 10, 8);
    u8g2.setDrawColor(1);
    textR(127, 6, b);
    drawCoin(127 - w - 5, 3, 0);
    if (shield) { CIRC(127 - w - 14, 3, 3); P(127 - w - 14, 3); }
    if (t < 1.4f && ((int)(t * 6) & 1) == 0) { u8g2.setFont(FONT_BOLD); textC(64, 26, "BĚŽ!"); }
  }
};

GSkokan inst;

}  // namespace

Game &G_SKOKAN = inst;
