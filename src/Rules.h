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
// A lock that nobody should open with a pick just like that. Dagobert's chest has 65 moves, all other chests have 9 or less
inline constexpr int kLegendary = 15;

inline LockSetup MakeSetup(Difficulty d, int steps, float breakChance) {
  if (steps <= 0) return { 180.0f, 1.0f, 0.0f };
  // Of 289 locks in Archolos, 286 have 3, 5 or 7 moves: 0 = three moves, 1 = seven. Skill makes it less than 0
  const float hard = (steps - 3) / 4.0f;
  LockSetup s;
  if (d == EASY) s = { std::max(5.0f, 18.0f - 12.0f * hard), 65.0f, 2.6f };
  else s = { std::max(2.5f, 11.0f - 7.5f * hard), 40.0f, 1.5f };
  if (steps >= kLegendary) s = d == EASY ? LockSetup{ 1.5f, 45.0f, 1.3f } : LockSetup{ 1.0f, 28.0f, 0.8f };
  s.endurance = breakChance <= 0 ? 0 : s.endurance * (2.0f - std::min(breakChance, 1.0f));
  return s;
}

// How a lock is called on the screen, by the length of its combination: 0 simple, 1 solid, 2 masterly, 3 legendary. This is the lock itself:
// a skilled thief finds a wider zone in it, but it keeps its name
inline int LockLevel(int moves) { return moves <= 4 ? 0 : moves <= 6 ? 1 : moves < kLegendary ? 2 : 3; }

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
