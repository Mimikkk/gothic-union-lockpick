// The rules of the lock, without anything of the engine (tests/rules_test.cpp plays them outside the game).
//
// FEEL:    the pick points at an angle from -90 to 90 degrees. Somewhere in that range is a zone in which the lock turns all the way.
// RINGS:   the same several times, one ring after the other. The next zone lies to the left or to the right, as the combination of the chest says.
// TUMBLERS: the pick kicks tumblers upwards, and a second push at the top holds them there. Each of them repeats a rhythm of its own.
// PLATES:  plates with seven holes slide to the left and right, and pull others along. All of them have to be in the middle at the same time.
//          Which plate moves which belongs to the chest. Pushing against the end of a plate wears the pick.
//
// How hard a lock is depends on the lock. Skill and dexterity do not make it easier, they make a pick bear more mistakes.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
// Windows.h defines them as macros
#undef min
#undef max

enum Mode { FEEL, RINGS, TUMBLERS, PLATES, ORIGINAL };
enum Difficulty { EASY, MEDIUM, HARD };

// A lock that nobody should open with a pick just like that. Dagobert's chest has 65 moves, all other chests have 9 or less
inline constexpr int kLegendary = 15, kMostStages = 5, kMostDecoys = 5, kMostPlates = 7;

// How hard a lock is, by the length of its combination: 0 simple, 1 solid, 2 masterly, 3 legendary
inline int LockLevel(int moves) { return moves <= 4 ? 0 : moves <= 6 ? 1 : moves < kLegendary ? 2 : 3; }

struct Thief {
  // 0 = trained, 1 = better, 2 = master
  int tier = 0;
  // 0 to 1: how likely a wrong move does not break the pick in the original game
  float dexterity = 0;
  // equipment and spells that open a part of a lock: 0 to 2
  int help = 0;
};

struct LockSetup {
  Mode mode = FEEL;
  // rings or pins
  int stages = 1;
  // half of the width of the zone in degrees
  float zone = 10;
  // how far outside of the zone the lock still turns a little
  float reach = 25;
  // so many mistakes break a new pick
  float mistakes = 5;
  // places that click as well, but fainter than the right one
  int decoys = 1;
  // seconds that a pin stays at the top
  float hover = 0.3f;
  // what a pin costs that falls down by itself, in mistakes
  float missed = 0;
  // a mistake also lets the last pin go
  bool drops = false;
  // the right place is somewhere else after a pick broke
  bool moves = false;
  // plates: how many pull another one along, how many pushes it takes at least, and whether they jump back when a pick breaks
  int links = 0, away = 0;
  bool resets = false;
};

inline LockSetup MakeSetup(Mode mode, Difficulty d, int level, const Thief& thief) {
  static constexpr float kRings[4] = { 12, 10, 8, 6 }, kFeel[4] = { 12, 9, 5, 3 }, kHover[4] = { 0.12f, 0.11f, 0.085f, 0.065f },
                         kWide[3] = { 1.3f, 1.0f, 0.75f }, kReach[3] = { 28, 18, 12 };
  static constexpr int kRingsOf[4] = { 1, 2, 3, 5 }, kPinsOf[4] = { 2, 3, 4, 5 }, kMore[3] = { 1, 0, 0 };
  // a chest with several rings costs enough by itself
  static constexpr int kDecoys[3][4] = { { 1, 2, 2, 3 }, { 2, 3, 4, 5 }, { 2, 3, 4, 4 } },
                       kDecoysOfRings[3][4] = { { 1, 1, 1, 1 }, { 2, 2, 2, 2 }, { 3, 3, 3, 3 } };
  static constexpr float kMistakes[4][4] = { { 2, 2, 2, 2 }, { 2, 3, 3, 3 }, { 2, 2, 2, 2 }, { 2, 2, 2, 2 } };
  static constexpr int kPlatesOf[4] = { 4, 5, 6, 7 }, kLinks[3][4] = { { 2, 3, 4, 6 }, { 3, 5, 7, 9 }, { 5, 7, 9, 11 } },
                       kAway[3][4] = { { 5, 7, 9, 11 }, { 8, 11, 14, 17 }, { 11, 14, 18, 22 } };
  static constexpr float kMissed[3] = { 0.2f, 0.3f, 0.4f };
  LockSetup s;
  s.mode = mode;
  const int help = std::clamp(thief.help, 0, 2);
  s.stages = mode == FEEL ? 1 : std::max(1, (mode == RINGS ? kRingsOf : mode == PLATES ? kPlatesOf : kPinsOf)[level] - help);
  s.zone = (mode == RINGS ? kRings : kFeel)[level] * kWide[d] * 0.5f;
  // there is no ring to take away
  if (mode == FEEL) s.zone *= 1 + 0.3f * help;
  s.reach = kReach[d];
  s.mistakes = std::max(1.0f, kMistakes[mode == ORIGINAL ? FEEL : mode][level] + kMore[d]) + (float)std::clamp(thief.tier, 0, 2) +
               std::clamp(thief.dexterity, 0.0f, 1.0f);
  s.decoys = (mode == RINGS ? kDecoysOfRings : kDecoys)[d][level];
  s.hover = kHover[level] * kWide[d];
  s.missed = kMissed[d];
  s.drops = d != EASY;
  s.moves = d == HARD && mode == FEEL;
  // that makes every pick start again, so it has to last a little longer
  if (s.moves) s.mistakes++;
  if (mode == PLATES) {
    s.stages = std::max(2, s.stages);
    // a master finds one link less, and a mistake here is easy to make until the links are known
    s.links = std::max(1, kLinks[d][level] - (thief.tier >= 2));
    s.away = kAway[d][level];
    s.mistakes += (float)std::clamp(thief.tier, 0, 2);
    s.resets = d == HARD || (thief.tier <= 0 && d != EASY);
  }
  return s;
}

struct LockGame {
  // HINT: something clicked below the pick. KICK: a pin flies up. STAGE: one ring or pin is done
  enum Event { NOTHING, HINT, KICK, STUCK, STAGE, BROKEN, OPEN };
  enum PinState { DOWN, RISING, TOP, FALLING, SET };
  struct Pin {
    PinState state = DOWN;
    float time = 0;
    int beat = 0;
    int rhythm[3] = {};
  };

  static constexpr float kFullTurn = 90.0f, kTurnSpeed = 170.0f, kReturnSpeed = 420.0f, kLeastTurn = 4.0f;
  // faster than this (degrees in a second) nothing is heard
  static constexpr float kQuiet = 45.0f;
  // so long a push may last until it costs more than the one mistake
  static constexpr float kPatience = 0.25f;
  // seconds of a pin that is kicked slowly, normally, fast
  static constexpr float kRise[3] = { 0.44f, 0.30f, 0.20f }, kStay[3] = { 1.0f, 0.75f, 0.55f }, kFall = 0.22f;

  LockSetup setup{};
  float targets[kMostStages] = {}, decoys[kMostStages][kMostDecoys] = {};
  // the next target lies on this side: -1 left, 1 right
  int side[kMostStages] = {};
  Pin pins[kMostStages];
  int order[kMostStages] = {};
  int done = 0;
  float pick = 0, turn = 0;
  // 0 = new, 1 = broken
  float wear = 0;
  bool stuck = false;
  // the last click was a false one
  bool faint = false;
  // 0 to 1: how much the pick trembles because something clicked
  float tremble = 0;

  // plates: where they are, -3 to 3, 0 = the middle hole. pulls[a][b]: how b moves when a is pushed to the right, -1, 0 or 1
  static constexpr int kEnd = 3;
  int plate[kMostPlates] = {}, first[kMostPlates] = {}, pulls[kMostPlates][kMostPlates] = {}, at = 0;
  // the last push, for the eye
  int way = 0;
  bool InPlace(int i) const { return plate[i] == 0; }

  float Target() const { return targets[std::min(done, setup.stages - 1)]; }

  // letters: the combination of the chest, l and r
  void NewLock(const LockSetup& s, const char* letters, unsigned seed) {
    setup = s;
    random = seed * 2654435761u + 12345;
    int n = 0;
    while (letters && letters[n]) n++;
    for (int i = 0; i < kMostStages; i++) side[i] = n ? ((letters[i % n] | 32) == 'l' ? -1 : 1) : Random() < 0.5f ? -1 : 1;
    Places(0);
    for (Pin& p : pins) {
      p = Pin();
      for (int& r : p.rhythm) r = (int)(Random() * 2.999f);
      // one of three can be caught by everybody
      p.rhythm[(int)(Random() * 2.999f)] = 0;
    }
    done = 0;
    heard = -1;
    tremble = pick = 0;
    if (s.mode == PLATES) NewPlates();
    NewPick();
  }
  void NewPick() {
    // the next pick goes below the same pin
    if (setup.mode != TUMBLERS) pick = 0;
    if (setup.resets) Restart();
    turn = wear = 0;
    stuck = held = false;
  }

  // how far the lock can be turned with the pick where it is now
  float Limit() const {
    const float off = std::fabs(pick - Target()) - setup.zone;
    if (off <= 0) return kFullTurn;
    return std::max(kLeastTurn, (kFullTurn - 12.0f) * (1.0f - off / setup.reach));
  }
  // the pin above the pick
  int PinAt() const { return std::clamp((int)((pick + 90.0f) / 180.0f * setup.stages), 0, setup.stages - 1); }
  float PinHeight(int i) const {
    const Pin& p = pins[i];
    const float t = p.state == RISING ? p.time / kRise[p.rhythm[p.beat]] : p.state == FALLING ? 1 - p.time / kFall : p.state == DOWN ? 0.0f : 1.0f;
    return p.state == RISING ? 1 - (1 - t) * (1 - t) : p.state == FALLING ? 1 - (1 - t) * (1 - t) : t;
  }

  // The best next push: a plate and a direction. For tests and films
  void BestPush(int& which, int& to) const {
    int q[kMostPlates];
    const int now = pushes[Number(plate)];
    for (which = 0; which < setup.stages; which++)
      for (to = -1; to <= 1; to += 2) {
        std::copy(plate, plate + kMostPlates, q);
        if (Push(q, which, to) && pushes[Number(q)] < now) return;
      }
    which = 0;
  }

  // plates: how many pushes are left at least
  void Restart() {
    if (setup.mode == PLATES) {
      std::copy(first, first + kMostPlates, plate);
      done = InMiddle();
    }
  }
  int Left() const { return pushes.empty() ? 0 : pushes[Number(plate)]; }

  // move: degrees. For plates: -1 to 1, as the keys are held, choose is a step to the back or to the front
  Event Step(float seconds, float move, bool turning, int choose = 0) {
    tremble = std::max(0.0f, tremble - seconds * 3.5f);
    const bool pressed = turning && !held;
    held = turning;
    if (setup.mode == PLATES) return StepPlates(seconds, move, pressed, choose);
    return setup.mode == TUMBLERS ? StepPins(seconds, move, pressed) : StepAngle(seconds, move, turning, pressed);
  }

private:
  unsigned random = 1;
  // the push is still the one from before
  bool held = false;
  bool waiting = false;
  float pushed = 0;
  int heard = -1;
  bool pressing = false;
  // for every position of all plates: how many pushes the lock is away from open
  std::vector<unsigned char> pushes;

  float Random() {
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    return (random >> 8) / 16777216.0f;
  }
  // where the zones and the false clicks are, from one ring on
  void Places(int first) {
    const LockSetup& s = setup;
    const float room = std::max(0.0f, 90.0f - s.zone), gap = std::min(24.0f, room * 2 / (s.stages + 1));
    float before = first ? targets[first - 1] : 0;
    for (int i = first; i < kMostStages; i++) {
      // the targets that follow on the same side need room as well
      int left = 0, right = 0;
      for (int k = i + 1; k < s.stages && side[k] == side[i]; k++) (side[i] < 0 ? left : right)++;
      float low = -room + gap * left, high = room - gap * right;
      if (s.mode == RINGS) {
        if (side[i] < 0) high = std::min(high, before - gap);
        else low = std::max(low, before + gap);
      }
      if (low > high) low = high = std::clamp((low + high) / 2, -room, room);
      before = targets[i] = low + (high - low) * Random();
      // a decoy next to the zone would point at it
      for (int q = 0; q < s.decoys; q++) {
        float best = -1;
        for (int k = 0; k < 40; k++) {
          const float place = -room + 2 * room * Random();
          // how far it is from the zone and from the others
          float alone = std::fabs(place - targets[i]);
          for (int o = 0; o < q; o++) alone = std::min(alone, std::fabs(place - decoys[i][o]));
          if (alone > best) {
            best = alone;
            decoys[i][q] = place;
          }
          if (alone > s.zone * 2 + 18) break;
        }
      }
    }
  }
  int InMiddle() const {
    int n = 0;
    for (int i = 0; i < setup.stages; i++) n += InPlace(i);
    return n;
  }
  int Number(const int* p) const {
    int n = 0;
    for (int i = setup.stages - 1; i >= 0; i--) n = n * (2 * kEnd + 1) + p[i] + kEnd;
    return n;
  }
  // false: one of the plates that would move is at its end, and nothing moves
  bool Push(int* p, int which, int to) const {
    for (int i = 0; i < setup.stages; i++)
      if (std::abs(p[i] + (i == which ? to : pulls[which][i] * to)) > kEnd) return false;
    for (int i = 0; i < setup.stages; i++) p[i] += i == which ? to : pulls[which][i] * to;
    return true;
  }
  void Link() {
    const int n = setup.stages;
    for (auto& row : pulls)
      for (int& v : row) v = 0;
    // every plate moves at most two others, and two never pull each other: that would only be confusing
    for (int k = 0, tries = 0; k < setup.links && tries < 300; tries++) {
      const int a = (int)(Random() * n) % n, b = (int)(Random() * n) % n;
      int from = 0;
      for (int i = 0; i < n; i++) from += pulls[a][i] != 0;
      if (a == b || pulls[a][b] || pulls[b][a] || from >= 2) continue;
      pulls[a][b] = Random() < 0.5f ? -1 : 1;
      k++;
    }
  }
  void NewPlates() {
    const int n = setup.stages;
    int all = 1, p[kMostPlates] = {};
    for (int i = 0; i < n; i++) all *= 2 * kEnd + 1;
    // Both numbers of a position change by the same amount with a push, wherever the plates are. In the second one every plate has four
    // bits with 1 to 7 in it, so that 0 and 8 stand out
    struct Place {
      int number;
      unsigned bits;
    };
    std::vector<Place> row;
    row.reserve(all);
    // some links only allow short ways
    for (int rolls = 0; rolls < 20; rolls++) {
      Link();
      Place start{ Number(p), 0 }, step[kMostPlates * 2];
      for (int i = 0; i < n; i++) start.bits |= 4u << i * 4;
      for (int w = 0; w < n; w++) {
        Place s{};
        for (int i = 0, seven = 1; i < n; i++, seven *= 2 * kEnd + 1) {
          const int d = i == w ? 1 : pulls[w][i];
          s.number += d * seven;
          s.bits += (unsigned)d << i * 4;
        }
        step[w * 2] = s;
        step[w * 2 + 1] = { -s.number, 0u - s.bits };
      }
      // Every push can be undone, so all that can be reached from the open lock can also be opened
      pushes.assign(all, 255);
      pushes[start.number] = 0;
      row.assign(1, start);
      for (size_t i = 0; i < row.size(); i++)
        for (int k = 0; k < n * 2; k++) {
          const Place next{ row[i].number + step[k].number, row[i].bits + step[k].bits };
          if ((next.bits | (next.bits - (0x11111111u >> (8 - n) * 4))) & 0x88888888u) continue;
          if (pushes[next.number] == 255) {
            pushes[next.number] = (unsigned char)(pushes[row[i].number] + 1);
            row.push_back(next);
          }
        }
      if (pushes[row.back().number] >= setup.away) break;
    }
    auto read = [&](int number) {
      for (int i = 0; i < n; i++) {
        p[i] = number % (2 * kEnd + 1) - kEnd;
        number /= 2 * kEnd + 1;
      }
    };
    // the list is sorted by the number of pushes. The start is one of those that are as far away as the lock wants, with few plates in the middle
    const int away = std::min(setup.away, (int)pushes[row.back().number]);
    const auto from = std::lower_bound(row.begin(), row.end(), away, [&](const Place& a, int d) { return pushes[a.number] < d; }),
               to = std::upper_bound(row.begin(), row.end(), away, [&](int d, const Place& a) { return d < pushes[a.number]; });
    int least = n + 1;
    for (int k = 0; k < 40 && least; k++) {
      read((from + (int)(Random() * (to - from)))->number);
      const int middle = (int)std::count(p, p + n, 0);
      if (middle < least) {
        least = middle;
        std::copy(p, p + kMostPlates, first);
      }
    }
    std::copy(first, first + kMostPlates, plate);
    done = InMiddle();
    // the one in front
    at = n - 1;
    way = 0;
  }
  Event StepPlates(float seconds, float move, bool pressed, int choose) {
    const int n = setup.stages;
    // the pick trembles for a moment after a mistake
    if (stuck && (pushed += seconds) > kPatience) stuck = false;
    at = std::clamp(at + choose, 0, n - 1);
    // the players of the tests only have this one
    if (pressed) at = (at + n - 1) % n;
    const bool key = std::fabs(move) > 0.5f, now = key && !pressing;
    // one press is one hole
    pressing = std::fabs(move) > (pressing ? 0.25f : 0.5f);
    if (!now) return NOTHING;
    way = move < 0 ? -1 : 1;
    if (!Push(plate, at, way)) {
      stuck = true;
      const Event e = Mistake();
      if (e == BROKEN) stuck = false;
      return e;
    }
    const int before = done;
    done = InMiddle();
    return done >= n ? OPEN : done > before ? STAGE : KICK;
  }
  Event Mistake() {
    pushed = 0;
    wear += 1 / setup.mistakes;
    // a little dexterity is not a whole mistake more
    return wear > 0.95f ? Break() : STUCK;
  }
  // the ring or the pin before springs back
  void Loosen() {
    if (done <= 0 || setup.mode == PLATES) return;
    done--;
    if (setup.mode == TUMBLERS) {
      Pin& p = pins[order[done]];
      p.state = FALLING;
      p.time = 0;
    }
  }
  Event Break() {
    Loosen();
    if (setup.moves && setup.mode != TUMBLERS) Places(done);
    heard = -1;
    waiting = true;
    return BROKEN;
  }

  Event StepAngle(float seconds, float move, bool turning, bool pressed) {
    if (pressed) waiting = false;
    if (!turning || waiting) {
      stuck = false;
      turn = std::max(0.0f, turn - kReturnSpeed * seconds);
      if (turn > 0) return NOTHING;
      pick = std::clamp(pick + move, -90.0f, 90.0f);
      const float speed = seconds > 0 ? std::fabs(move) / seconds : 0;
      for (int i = 0; i <= setup.decoys; i++) {
        const float off = std::fabs(pick - (i ? decoys[done][i - 1] : Target()));
        if (heard == i && off > setup.zone * 1.3f + 1) heard = -1;
        if (heard != i && off < std::max(1.0f, setup.zone * 0.7f) && speed > 0 && speed < kQuiet) {
          heard = i;
          faint = i > 0;
          tremble = faint ? 0.5f : 1.0f;
          return HINT;
        }
      }
      return NOTHING;
    }
    const float limit = Limit();
    turn = std::min(limit, turn + kTurnSpeed * seconds);
    if (turn < limit) return NOTHING;
    if (limit >= kFullTurn) {
      if (++done >= setup.stages) return OPEN;
      turn = 0;
      heard = -1;
      // the next ring wants a push of its own
      waiting = true;
      return STAGE;
    }
    if (!stuck) {
      stuck = true;
      return Mistake();
    }
    if ((pushed += seconds) > kPatience && (wear += seconds / (0.6f * setup.mistakes)) >= 1) return Break();
    return NOTHING;
  }

  Event StepPins(float seconds, float move, bool pressed) {
    stuck = false;
    bool moving = false, missed = false;
    for (int i = 0; i < setup.stages; i++) {
      Pin& p = pins[i];
      p.time += seconds;
      const int speed = p.rhythm[p.beat];
      if (p.state == RISING && p.time >= kRise[speed]) {
        p.time -= kRise[speed];
        p.state = TOP;
      }
      if (p.state == TOP && p.time >= setup.hover * kStay[speed]) {
        p.time = 0;
        p.state = FALLING;
        missed = true;
      }
      if (p.state == FALLING && p.time >= kFall) {
        p.state = DOWN;
        p.beat = (p.beat + 1) % 3;
      }
      moving = moving || p.state == RISING || p.state == TOP;
    }
    // the pick stays below a pin that is in the air
    if (!moving) pick = std::clamp(pick + move, -90.0f, 90.0f);
    if (missed && (wear += setup.missed / setup.mistakes) > 0.95f) return Break();
    if (!pressed) return NOTHING;
    Pin& p = pins[PinAt()];
    if (p.state == DOWN) {
      p.state = RISING;
      p.time = 0;
      return KICK;
    }
    // nobody sees the last moment before the top
    if (p.state == TOP || (p.state == RISING && kRise[p.rhythm[p.beat]] - p.time < 0.045f)) {
      p.state = SET;
      order[done++] = PinAt();
      return done >= setup.stages ? OPEN : STAGE;
    }
    if (p.state != RISING) return NOTHING;
    p.state = FALLING;
    p.time = 0;
    stuck = true;
    const Event e = Mistake();
    if (e == STUCK && setup.drops) Loosen();
    return e;
  }
};
