#pragma once
// The orders. An enemy in reach: no list, the sight is on an enemy at once, dots on the others, the arrows jump, B attacks, A opens the list.
constexpr uint8_t NoOrder = 254;
static uint8_t placeTarget;   // ATTACK: the enemy
static void onTop(const AWUnit &u, uint8_t side) {   // a unit over what was drawn on its tile
  int x = unitX(u) - camX, y = unitY(u) - camY;
  drawPiece(((side * KindCount + u.kind()) * 2 + (u.facing >> 1)) * 8 + (pictureCount >> 3 & 7), x, y - planeLift(u.kind()), u.facing == 1 || u.facing == 2 ? DrawMirror : 0);
  if (u.health < 10) drawBadge(x + 18, y + 17, u.health);
}
static void sight(int x, int y, bool on, int tick) {    // x odd or even: a picture for each
  if (on) stamp(SightStamp + ((tick >> 3 & 1) * 2 + (x & 1)) * 5, (x & ~1) - 20, y - 20, 41);
  else stamp(DotStamp + (x & 1) * 3, (x & ~1) - 20, y - 11, 23);
}
static void glideCam(int toX, int toY) {
  while (camX != toX || camY != toY) {
    const int x = camX, y = camY;
    mapPicture();
    glideAxis(camX, toX);
    glideAxis(camY, toY);
    updateMapView();
    if (camX == x && camY == y) return;   // as far as the camera goes
  }
}
static __attribute__((noinline)) uint8_t aimFirst() {
  AWUnit &u = selected();
  int8_t foes[MaxUnits];
  int count = 0, chosen = 0;
  for (int i = 0; i < enemyCount(); i++) if (isTarget(i)) { if (i == placeTarget) chosen = count; foes[count++] = i; }
  auto fx = [&](int i) { return unitX(enemy(foes[i])) + 12; };
  auto fy = [&](int i) { return unitY(enemy(foes[i])) + 12 - planeLift(enemy(foes[i]).kind()); };
  uint8_t result;
  int was = -1;   // the enemy in the last picture
  for (int tick = 0; ; tick++) {
    const int x = camX, y = camY;
    glideAxis(camX, min(max(camX, fx(chosen) - WIDTH + 28), fx(chosen) - 28));   // only as far as the enemy needs
    glideAxis(camY, min(max(camY, fy(chosen) - HEIGHT + 44), fy(chosen) - BarH - 24));
    updateMapView();
    drawScene();
    AWUnit &e = enemy(foes[chosen]);
    if (was != chosen || camX != x || camY != y) viewAgain();
    else {   // still: a clean map only under the sight with the cursor, and under the unit. All of it is too slow
      redrawPart({ fx(chosen) - 24, fy(chosen) - 21, fx(chosen) + 25, tileY(e.c, e.r) + 41, 0 });
      redrawPart({ unitX(u) - 1, unitY(u) - planeLift(u.kind()) - 1, unitX(u) + 28, unitY(u) + 28, 0 });
    }
    was = chosen;
    setClip(0, 0, WIDTH, HEIGHT);
    drawPicture(PicCursor, tileX(e.c, e.r) - camX, tileY(e.c, e.r) + 16 - camY, tick >> 4 & 1 ? DrawSwap : 0);
    onTop(e, selSide ^ 1);
    onTop(u, selSide);
    for (int i = 0; i < count; i++) if (i != chosen) sight(fx(i) - camX, fy(i) - camY, false, tick);
    sight(fx(chosen) - camX, fy(chosen) - camY, true, tick);
    stamp(HintStamp, 0, HintTop, 16);
    hint(HintStamp + 2, army());
    noClip();
    over = { 0, HEIGHT, 0, HEIGHT };   // no box: the map moves on under it
    nextPicture();
    if (confirmed()) { result = OAttack; break; }
    if (justPressed(A_BUTTON)) { result = NoOrder; break; }
    const int dx = justPressed(RIGHT_BUTTON) ? 1 : justPressed(LEFT_BUTTON) ? -1 : 0, dy = dx ? 0 : justPressed(DOWN_BUTTON) ? 1 : justPressed(UP_BUTTON) ? -1 : 0;
    if (!dx && !dy) continue;
    playSound(SoundCursor);
    int best = -1, least = 9999;
    for (int i = 0; i < count; i++) {
      const int x = fx(i) - fx(chosen), y = fy(i) - fy(chosen), along = x * dx + y * dy, across = abs(dx ? y : x);
      if (i != chosen && along > 0 && along + 2 * across < least) { least = along + 2 * across; best = i; }
    }
    chosen = best >= 0 ? best : (chosen + dx + dy + count) % count;   // nothing there: the next one
  }
  placeTarget = foes[chosen];
  drawAll = true;
  return result;
}
// The list: B or A, it is gone at once. The unit stands left of it, also at the right end of the map.
static uint8_t orderList(int shown, int backX, int backY) {
  AWUnit &u = selected();
  const int ux = unitX(u) + 12, uy = unitY(u) + 12 - planeLift(u.kind()), span = (mapW + mapH) * 12;
  uint8_t list[8];
  AWStrips s = {};
  for (int o = 0; o <= OReturn; o++) if (shown >> o & 1) { list[s.count] = o; s.add(o == OSignal ? SignalLabel + army() * LabelSize : label(orders[o])); }
  if (list[0] == OAttack) s.chosen = 1;   // that is where it comes from
  glideCam(min(max(ux - 38, -48), 2 * span - WIDTH + 48), min(max(uy - 66, -24), span + 48 - HEIGHT));
  s.x = min(max(57, ux - camX + 14) | 1, shown >> OSkip & 1 ? 63 : 69);   // clear of the unit, SKIP TURN and CAPTURE still fit
  if (s.x > 57) for (int i = 0; i < s.count; i++) {   // smaller words
    if (list[i] == OSignal) s.text[i] += 2 * LabelSize;
    else s.text[i] = LabelStamp + army() * LabelLook + TightLabel + (list[i] - (list[i] == OReturn)) * LabelSize;   // SIGNAL is not among them
  }
  const int y = min(max(uy - camY - s.height() / 2, (leads.who[0] ? BarH + 1 : BarDay + 2)), HEIGHT - 4 - s.height());   // under the strips on the right
  openCard(true);
  uint8_t result;
  while (true) {
    drawScene();
    if (cardHit) { viewAgain(); cardHit = false; }   // the map under it hits it
    s.draw(y);
    over = { 0, 0, WIDTH, HEIGHT, 0 };
    nextPicture();
    if (confirmed()) { result = list[s.chosen]; break; }
    if (shown >> OReturn & 1 && backed()) { result = OReturn; break; }
    if (list[0] == OAttack && backed()) { result = OAttack; break; }   // no RETURN: back to the attack
    const int was = s.chosen;
    s.chosen = stepChoice(was, s.count);
    if (s.chosen != was) cardHit = true;
  }
  closeCard(WholeView);
  if (result != OAttack) glideCam(backX, backY);   // ATTACK: the camera stays for the target
  return result;
}
static uint8_t orderCard(int shown) {
  const int backX = camX, backY = camY;
  if (!(shown >> OAttack & 1)) return orderList(shown, backX, backY);
  placeTarget = 255;
  while (true) {
    if (aimFirst() == OAttack) { centerOnUnit(selected()); updateMapView(); return OAttack; }   // behind the battle scene
    uint8_t o = orderList(shown, backX, backY);
    if (o != OAttack) return o;   // ATTACK: choose the enemy
  }
}
