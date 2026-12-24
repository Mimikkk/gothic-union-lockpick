// Plays the rules outside the game: build\rules_test.exe, exit code 0 = everything as expected
#include <cstdio>
#include <cstdlib>
#include "../src/Rules.h"

static int g_bad = 0;
static void Check(bool ok, const char* what) { if (!ok) { printf("BAD: %s\n", what); g_bad++; } }

// pushes until something is decided
static LockGame::Event Push(LockGame& g) {
  for (int i = 0; i < 6000; i++) {
    const auto e = g.Step(0.016f, 0, true);
    if (e == LockGame::OPEN || e == LockGame::BROKEN) return e;
  }
  return LockGame::NOTHING;
}

// a careful player: first tries places all over the range, then closer and closer around the one where the lock turned furthest
static int PicksNeeded(Difficulty d, int steps, float breakChance) {
  LockGame g;
  g.NewLock(MakeSetup(d, steps, breakChance), rand() / (float)RAND_MAX);
  int picks = 1;
  float best = 0, furthest = -1;
  // true = open
  auto attempt = [&](float place) {
    place = std::clamp(place, -90.0f, 90.0f);
    while (std::fabs(g.pick - place) > 0.01f || g.turn > 0) g.Step(0.016f, std::clamp(place - g.pick, -5.0f, 5.0f), false);
    LockGame::Event e = LockGame::NOTHING;
    do e = g.Step(0.016f, 0, true); while (e == LockGame::NOTHING);
    // it takes a moment to notice that the lock is stuck
    for (int i = 0; i < 19 && e == LockGame::STUCK; i++) if (g.Step(0.016f, 0, true) == LockGame::BROKEN) e = LockGame::BROKEN;
    if (e == LockGame::OPEN) return true;
    if (g.Limit() > furthest) { furthest = g.Limit(); best = place; }
    if (e == LockGame::BROKEN) { picks++; g.NewPick(); }
    return false;
  };
  for (float place = -75; place <= 75; place += 25) if (attempt(place)) return picks;
  for (float width = 12; width > 0.2f; width /= 1.8f) {
    const float middle = best;
    if (attempt(middle - width) || attempt(middle + width)) return picks;
  }
  return 999;
}

int main() {
  for (int steps = -3; steps <= 20; steps++) for (int d = 0; d < 2; d++) for (int r = 0; r <= 20; r++) {
    LockGame g;
    g.NewLock(MakeSetup((Difficulty)d, steps, 0.9f), r / 20.0f);
    g.pick = std::clamp(g.target, -90.0f, 90.0f);
    Check(Push(g) == LockGame::OPEN, "a pick in the zone opens the lock");
    if (steps <= 0) continue;
    g.NewPick();
    g.pick = g.target > 0 ? -90.0f : 90.0f;
    Check(Push(g) == LockGame::BROKEN, "a pick at the wrong end breaks");
    g.NewPick();
    g.pick = g.target + (g.target > 0 ? -1 : 1) * (g.setup.zone + 1);
    Check(Push(g) == LockGame::BROKEN, "just outside of the zone is not enough");
  }
  LockGame g;
  g.NewLock(MakeSetup(MEDIUM, 5, 0), 0.1f);
  g.pick = 90;
  Check(Push(g) == LockGame::NOTHING, "a master never breaks a pick");
  Check(MakeSetup(EASY, 5, 0.5f).zone > MakeSetup(MEDIUM, 5, 0.5f).zone, "easy is easier");
  Check(MakeSetup(EASY, 2, 0.5f).zone > MakeSetup(EASY, 8, 0.5f).zone, "a long combination is harder");
  Check(MakeSetup(EASY, 9, 0.5f).zone > MakeSetup(MEDIUM, 9, 0.5f).zone, "easy is easier for the hardest lock too");
  Check(MakeSetup(EASY, 65, 0.5f).zone < MakeSetup(MEDIUM, 9, 0.5f).zone, "legendary is harder than everything else");
  for (int moves = 1; moves < 70; moves++) Check(LockLevel(moves) <= LockLevel(moves + 1) && LockLevel(moves) >= 0 && LockLevel(moves) <= 3, "a longer combination is never called easier");
  for (int d = 0; d < 2; d++) for (int steps : { 1, 3, 5, 7, 9, 65 }) {
    int sum = 0, worst = 0;
    for (int i = 0; i < 2000; i++) { const int p = PicksNeeded((Difficulty)d, steps, 0.8f); sum += p; worst = std::max(worst, p); }
    printf("%s, %d steps: %.2f picks on average, at most %d\n", d ? "medium" : "easy", steps, sum / 2000.0, worst);
    Check(worst < 999, "the careful player always gets in");
  }
  puts(g_bad ? "FAILED" : "all good");
  return g_bad != 0;
}
