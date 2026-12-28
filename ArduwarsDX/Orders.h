#pragma once
// The orders. An enemy in reach: no list, the sight is on an enemy at once, dots on the others, the arrows jump, B attacks, A opens the list.
constexpr uint8_t NoOrder = 254;
static uint8_t placeTarget;   // ATTACK: the enemy, or WallTarget + a cracked wall
constexpr uint8_t WallTarget = 64;
static void sight(int x, int y, bool on, int tick) {    // x odd or even: a picture for each
  if (y < BarH + 20) barDrawn = false;   // over the top bar: it is painted again
  if (on) stamp(SightStamp + ((tick >> 3 & 1) * 2 + (x & 1)) * 5, (x & ~1) - 20, y - 20, 41);
  else stamp(DotStamp + (x & 1) * 3, (x & ~1) - 20, y - 11, 23);
}
// The health unit u will lose, on a white card above or below it (look picked by the user, 2026-12-28). Luck still changes the real hit.
static __attribute__((noinline)) void lossCard(const AWUnit &u, int hit, bool above) {
  hit = min(hit, u.health);
  if (!hit) return;
  textBold = true;
  const int w = 14 + numberWidth(hit), x = unitX(u) + 12 - camX - w / 2, y = within(unitTop(u) - camY + (above ? -13 : 26), BarH + 1, HintTop - 13);
  cardRect(x - 1, y - 1, w + 2, 13, 0x112, Black);
  cardRect(x, y, w, 11, 0x11, White);
  printCharAt(x + 4, y + 2, '-');
  printNumber(printX, printY, hit);
  textBold = false;
}
static __attribute__((noinline)) uint8_t aimFirst() {
  InRoom<Room_map> in;   // for all the pictures
  int8_t foes[MaxUnits + 16];
  int count = 0, chosen = 0;
  for (int i = 0; i < enemyCount(); i++) if (isTarget(i)) foes[count++] = i;
  for (int i = 0; i < mapHdr.cracks; i++) if (canBreak(i)) foes[count++] = WallTarget + i;
  for (int i = 0; i < count; i++) if (foes[i] == placeTarget) chosen = i;
  auto wall = [&](int i) { return foes[i] >= WallTarget ? crackAt(foes[i] - WallTarget) : nullptr; };
  auto fx = [&](int i) { const uint8_t *p = wall(i); return p ? tileX(p[0], p[1] & 31) + 24 : unitX(enemy(foes[i])) + 12; };
  auto fy = [&](int i) { const uint8_t *p = wall(i); return p ? tileY(p[0], p[1] & 31) + 20 : unitTop(enemy(foes[i])) + 12; };
  uint8_t result;
  aimOn = cursorOn = cursorShown = true;   // the map draws its cursor on the enemy's tile, in its place among the units
  for (int tick = 0; ; tick++) {
    const uint8_t *const w = wall(chosen);
    AWUnit &e = enemy(w ? 0 : foes[chosen]);
    cursorC = w ? w[0] : e.c;
    cursorR = w ? w[1] & 31 : e.r;
    face(selected(), cursorC, cursorR);   // the unit looks at the enemy under the sight
    const int cx = fx(chosen), cy = fy(chosen);
    glideTo(within(camX, cx - WIDTH + 28, cx - 28), within(camY, cy - HEIGHT + 50, cy - BarH - 38));   // only as far as the enemy and the cards need
    drawScene();
    for (int i = 0; i < count; i++) if (i != chosen) sight(fx(i) - camX, fy(i) - camY, false, tick);
    sight(cx - camX, cy - camY, true, tick);
    if (!w) {   // a wall falls at the first hit and does not hit back
      const AWUnit &u = selected();
      const int hit = damage(u, e);
      const bool above = unitTop(e) <= unitTop(u);   // the cards stand on the far sides, never between the two
      AWUnit left = e;
      hurt(left, hit);
      lossCard(e, hit, above);
      lossCard(u, hitBack(left, u), !above);
    }
    stamp(HintStamp, 0, HintTop, 16);
    hint(HintStamp + 2, army());
    noClip();
    nextPicture();
    if (confirmed()) { result = OAttack; break; }
    if (justPressed(A_BUTTON)) { result = NoOrder; break; }
    const int dx = justPressed(RIGHT_BUTTON) ? 1 : justPressed(LEFT_BUTTON) ? -1 : 0, dy = dx ? 0 : justPressed(DOWN_BUTTON) ? 1 : justPressed(UP_BUTTON) ? -1 : 0;
    if (!dx && !dy) continue;
    playSound(SoundCursor);
    int best = -1, least = 9999;
    for (int i = 0; i < count; i++) {
      const int x = fx(i) - cx, y = fy(i) - cy, along = x * dx + y * dy, across = abs(dx ? y : x);
      if (i != chosen && along > 0 && along + 2 * across < least) { least = along + 2 * across; best = i; }
    }
    chosen = best >= 0 ? best : (chosen + dx + dy + count) % count;   // nothing there: the next one
  }
  placeTarget = foes[chosen];
  aimOn = cursorShown = false;
  drawAll = true;
  return result;
}
// The list: B or A, it is gone at once. The unit stands left of it, also at the right end of the map.
static uint8_t orderList(int shown, int backX, int backY) {
  InRoom<Room_map> in;   // for all the pictures
  AWUnit &u = selected();
  const int ux = unitX(u) + 12, uy = unitTop(u) + 12, span = (mapW + mapH) * 12;
  uint8_t list[8];
  AWStrips s = {};
  for (int o = 0; o <= OReturn; o++) if (shown >> o & 1) { list[s.count] = o; s.add(OrderLabel + (army() * 18 + o) * LabelSize); }
  if (list[0] == OAttack) s.chosen = 1;   // that is where it comes from
  glideCam(within(ux - 38, -48, 2 * span - WIDTH + 48), within(uy - 66, -24, span + 48 - HEIGHT));
  s.x = within(ux - camX + 14, 57, shown >> OSkip & 1 ? 63 : 69) | 1;   // clear of the unit, SKIP TURN and CAPTURE still fit
  if (s.x > 57) for (int i = 0; i < s.count; i++) s.text[i] += 9 * LabelSize;   // smaller words
  const int y = within(uy - camY - s.height() / 2, leads.who[0] ? BarH + 1 : BarDay + 2, HEIGHT - 4 - s.height());   // under the strips on the right
  openCard(true);
  uint8_t result;
  while (true) {
    drawScene();
    cardHit = false;
    s.draw(y);
    nextPicture();
    if (confirmed()) { result = list[s.chosen]; break; }
    if (shown >> OReturn & 1 && backed()) { result = OReturn; break; }
    if (list[0] == OAttack && backed()) { result = OAttack; break; }   // no RETURN: back to the attack
    const int was = s.chosen;
    s.chosen = stepChoice(was, s.count);
    if (s.chosen != was) cardHit = true;
  }
  spot = 0;
  if (result != OAttack) glideCam(backX, backY);   // ATTACK: the camera stays for the target
  return result;
}
static uint8_t orderCard(int shown) {
  const int backX = camX, backY = camY;
  if (!(shown >> OAttack & 1)) return orderList(shown, backX, backY);
  placeTarget = 255;
  for (bool aim = hasTarget() == 1; ; aim = true) {   // only a cracked wall in reach: the list first
    if (aim && aimFirst() == OAttack) { centerOnUnit(selected()); updateMapView(); return OAttack; }   // behind the battle scene
    uint8_t o = orderList(shown, backX, backY);
    if (o != OAttack) return o;   // ATTACK: choose the enemy
  }
}
