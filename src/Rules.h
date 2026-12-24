// The rules of the lock, without anything of the engine (tests/rules_test.cpp plays them outside the game).
//
// The pick points at an angle from -90 to 90 degrees. Somewhere in that range is a zone in which the lock turns all the way.
// Outside of it the lock only turns a part of the way, further when the pick is closer. Pushing against a stuck lock wears
// the pick out until it breaks.
#pragma once
#include <algorithm>
#include <cmath>
// Windows.h defines them as macros
#undef min
#undef max

enum Difficulty { EASY, MEDIUM };

// what a lock and the thief make of the difficulty
struct LockSetup {
  // half of the width of the zone in degrees
  float zone;
  // how far outside of the zone the lock still turns a little
  float reach;
  // seconds of pushing until the pick breaks, 0 = it never breaks
  float endurance;
};

// steps: moves that the combination of this lock would still need, after skill, spells and equipment
// breakChance: how likely a wrong move breaks the pick in the original game, 0 to 1
inline LockSetup MakeSetup(Difficulty d, int steps, float breakChance) {
  if (steps <= 0) return { 180.0f, 1.0f, 0.0f };
  const float hard = (std::min(steps, 10) - 1) / 9.0f;
  LockSetup s;
  if (d == EASY) s = { 16.0f - 7.0f * hard, 65.0f, 2.6f };
  else s = { 9.0f - 5.0f * hard, 40.0f, 1.5f };
  s.endurance = breakChance <= 0 ? 0 : s.endurance * (2.0f - std::min(breakChance, 1.0f));
  return s;
}

struct LockGame {
  enum Event { NOTHING, STUCK, BROKEN, OPEN };

  static constexpr float kFullTurn = 90.0f, kTurnSpeed = 170.0f, kReturnSpeed = 420.0f, kLeastTurn = 4.0f;

  LockSetup setup{};
  float target = 0;
  float pick = 0;
  float turn = 0;
  // 0 = new, 1 = broken
  float wear = 0;
  bool stuck = false;

  // random: 0 to 1. The zone is always completely inside the range of the pick
  void NewLock(const LockSetup& s, float random) {
    setup = s;
    const float room = std::max(0.0f, 90.0f - s.zone);
    target = -room + 2 * room * random;
    pick = turn = wear = 0;
    stuck = false;
  }
  void NewPick() { pick = turn = wear = 0; stuck = false; }

  // how far the lock can be turned with the pick where it is now
  float Limit() const {
    const float off = std::fabs(pick - target) - setup.zone;
    if (off <= 0) return kFullTurn;
    return std::max(kLeastTurn, (kFullTurn - 12.0f) * (1.0f - off / setup.reach));
  }

  // move: degrees. STUCK is reported once for each push
  Event Step(float seconds, float move, bool turning) {
    if (!turning) {
      stuck = false;
      turn = std::max(0.0f, turn - kReturnSpeed * seconds);
      if (turn <= 0) pick = std::clamp(pick + move, -90.0f, 90.0f);
      return NOTHING;
    }
    const float limit = Limit();
    turn = std::min(limit, turn + kTurnSpeed * seconds);
    if (turn < limit) return NOTHING;
    if (limit >= kFullTurn) return OPEN;
    const bool first = !stuck;
    stuck = true;
    if (setup.endurance > 0 && (wear += seconds / setup.endurance) >= 1) return BROKEN;
    return first ? STUCK : NOTHING;
  }
};
