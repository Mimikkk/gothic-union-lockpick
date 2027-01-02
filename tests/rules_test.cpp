// Plays the rules outside the game: build\rules_test.exe, exit code 0 = everything as expected
#include <cstdio>
#include <cstdlib>
#include "../src/Rules.h"

static int g_bad = 0;
static void Check(bool ok, const char* what) {
  if (!ok) {
    if (g_bad < 20) printf("BAD: %s\n", what);
    g_bad++;
  }
}
static float Rand() { return rand() / (RAND_MAX + 1.0f); }
static const float kFrame = 1 / 60.0f;

struct Result {
  int broken = 0;
  float seconds = 0;
  bool open = false;
};

// Moves the pick to a place, quietly or fast, and remembers what clicked
struct Player {
  LockGame& g;
  Result r;
  float heard[8];
  int clicks = 0;
  // the angles of the rings that were done once
  float known[kMostStages] = {};
  bool knows[kMostStages] = {};
  LockGame::Event Step(float move, bool turning) {
    const int ring = g.done;
    const auto e = g.Step(kFrame, move, turning);
    if (e == LockGame::STAGE && g.setup.mode == RINGS) {
      known[ring] = g.pick + std::clamp(g.targets[ring] - g.pick, -1.5f, 1.5f);
      knows[ring] = true;
    }
    r.seconds += kFrame;
    if (e == LockGame::HINT && clicks < 8) heard[clicks++] = g.pick;
    if (e == LockGame::BROKEN) {
      r.broken++;
      g.NewPick();
      if (g.setup.moves) std::fill(knows, knows + kMostStages, false);
    }
    if (e == LockGame::OPEN) r.open = true;
    return e;
  }
  void Go(float place, float speed) {
    place = std::clamp(place, -90.0f, 90.0f);
    for (int i = 0; i < 3000 && (std::fabs(g.pick - place) > 0.01f || g.turn > 0); i++)
      Step(std::clamp(place - g.pick, -speed * kFrame, speed * kFrame), false);
  }
  // pushes until the lock is stuck, and needs a moment to notice that. Returns how far it went, 90 = the ring is done
  float Push() {
    LockGame::Event e = LockGame::NOTHING;
    float far = 0;
    for (int i = 0; i < 600 && e != LockGame::STUCK && e != LockGame::BROKEN && e != LockGame::STAGE && e != LockGame::OPEN; i++) {
      e = Step(0, true);
      far = std::max(far, g.turn);
    }
    if (e == LockGame::STAGE || e == LockGame::OPEN) {
      Step(0, false);
      return 90;
    }
    for (int i = 0; i < 13 && e == LockGame::STUCK; i++)
      if (Step(0, true) == LockGame::BROKEN) break;
    Step(0, false);
    return far;
  }
  // closer and closer around a place where the lock already turned a little
  bool Search(float place, float far) {
    float sign = Rand() < 0.5f ? 1.0f : -1.0f;
    const int ring = g.done;
    for (int i = 0; i < 40 && g.done == ring; i++) {
      // the turn says how far away the zone is, but not on which side. A person guesses that with an error
      const float off = (g.setup.reach * (1 - far / 78.0f) + g.setup.zone) * (0.8f + 0.4f * Rand());
      Go(place + sign * off, 60);
      const float now = Push();
      if (now >= 90) return true;
      if (now > far) {
        place += sign * off;
        far = now;
      }
      sign = -sign;
    }
    return false;
  }
};

// Plates. Tries every plate once to see what it moves, and then knows the way. hasty: goes for the middle of one plate after the other,
// without looking at the others, until that has gone on for too long
static Result Pusher(LockGame& g, bool hasty) {
  Player p{ g };
  int tries = 0;
  auto push = [&](int which, int to) {
    while (g.at != which) {
      p.Step(0, true);
      for (int i = 0; i < 6; i++) p.Step(0, false);
    }
    const auto e = p.Step((float)to, false);
    for (int i = 0; i < (hasty ? 20 : 45); i++) p.Step(0, false);
    return e;
  };
  if (!hasty)
    for (int i = 0; i < g.setup.stages && !p.r.open; i++) push(i, g.plate[i] > 0 ? -1 : 1);
  while (!p.r.open && p.r.seconds < 900) {
    int which, to;
    if (hasty && tries++ < 12 * g.setup.stages) {
      do which = (int)(Rand() * g.setup.stages);
      while (!g.plate[which]);
      to = g.plate[which] > 0 ? -1 : 1;
    }
    // everybody errs now and then
    else if (Rand() < 0.12f) {
      which = (int)(Rand() * g.setup.stages);
      to = Rand() < 0.5f ? -1 : 1;
    } else g.BestPush(which, to);
    push(which, to);
  }
  return p.r;
}
// listens first, then tries what clicked, the nearest to the middle first
static Result Listener(LockGame& g) {
  Player p{ g };
  while (!p.r.open && p.r.seconds < 600) {
    const int ring = g.done;
    if (p.knows[ring]) {
      p.Go(p.known[ring], 90);
      p.Push();
      continue;
    }
    p.clicks = 0;
    p.Go(-90, 200);
    p.Go(90, 38);
    const int n = p.clicks;
    for (int i = 0, first = (int)(Rand() * n); i < n && !p.r.open && g.done == ring; i++) {
      const float place = p.heard[(first + i) % n] + g.setup.zone * 0.5f + (Rand() + Rand() - 1) * 7;
      p.Go(place, 90);
      const float far = p.Push();
      if (far < 90 && far > LockGame::kLeastTurn + 1) p.Search(place, far);
    }
  }
  return p.r;
}
// the player of version 1.3: does not listen, tries every 25 degrees
static Result Hasty(LockGame& g) {
  Player p{ g };
  while (!p.r.open && p.r.seconds < 600) {
    const int ring = g.done;
    if (p.knows[ring]) {
      p.Go(p.known[ring], 90);
      p.Push();
      continue;
    }
    // from left to right, or from somewhere in the middle and around
    const float start = 180 * Rand();
    for (float way = 0; way < 180 && !p.r.open && g.done == ring; way += 25) {
      const float place = std::fmod(start + way, 180.0f) - 90;
      p.Go(place, 200);
      const float far = p.Push();
      if (far < 90 && far > LockGame::kLeastTurn + 1) p.Search(place, far);
    }
  }
  return p.r;
}
// watches the pin and presses when it arrives. error: seconds
static Result Watcher(LockGame& g, float error) {
  Player p{ g };
  for (int pin = 0; !p.r.open && p.r.seconds < 600; pin = (pin + 1) % g.setup.stages) {
    if (g.pins[pin].state == LockGame::SET) continue;
    p.Go(-90 + (pin + 0.5f) * 180.0f / g.setup.stages, 200);
    while (g.pins[pin].state != LockGame::SET && !p.r.open && p.r.seconds < 600) {
      const float went = p.r.seconds;
      if (g.pins[pin].state == LockGame::DOWN) {
        p.Step(0, true);
        p.Step(0, false);
      }
      const auto& q = g.pins[pin];
      if (q.state != LockGame::RISING) {
        p.Step(0, false);
        continue;
      }
      // the fast ones are let go most of the time
      const int speed = q.rhythm[q.beat];
      const bool tries = speed == 0 || Rand() < (speed == 1 ? 0.6f : 0.15f);
      const float normal = (Rand() + Rand() + Rand() + Rand() - 2) * 1.73f,
                  at = LockGame::kRise[speed] + g.setup.hover * LockGame::kStay[speed] * 0.45f + error * normal;
      while (p.r.seconds - went < at) p.Step(0, false);
      if (tries) p.Step(0, true);
      p.Step(0, false);
      const int broken = p.r.broken;
      while (g.pins[pin].state != LockGame::DOWN && g.pins[pin].state != LockGame::SET) p.Step(0, false);
      if (broken != p.r.broken) break;
    }
  }
  return p.r;
}

int main() {
  static const char* const letters[4] = { "LRL", "RRLLR", "LLLLRRL", "RLLLLRLRLRLLLRL" };
  const Thief none{ 0, 0.1f, 0 }, master{ 2, 1, 0 };
  for (int m = 0; m < 3; m++)
    for (int d = 0; d < 3; d++)
      for (int l = 0; l < 4; l++)
        for (unsigned seed = 1; seed < 300; seed++) {
          LockGame g;
          const LockSetup s = MakeSetup((Mode)m, (Difficulty)d, l, none);
          g.NewLock(s, letters[l], seed);
          if (m == TUMBLERS) {
            for (int i = 0; i < s.stages; i++) Check(!g.pins[i].rhythm[0] || !g.pins[i].rhythm[1] || !g.pins[i].rhythm[2], "every pin is slow once");
            continue;
          }
          float before = 0;
          for (int i = 0; i < s.stages; i++) {
            Check(std::fabs(g.targets[i]) <= 90 - s.zone + 0.01f, "the zone is inside the range of the pick");
            if (m == RINGS) Check((g.targets[i] - before) * g.side[i] > 10, "the next zone lies where the combination says");
            for (int k = 0; k < s.decoys; k++) Check(std::fabs(g.decoys[i][k] - g.targets[i]) > s.zone + 6, "a decoy is not at the zone");
            before = g.targets[i];
          }
          // straight through with the right angles
          Player p{ g };
          for (int i = 0; i < s.stages; i++) {
            p.Go(g.targets[i], 300);
            Check(p.Push() >= 90, "a pick in the zone turns the ring");
          }
          Check(p.r.open && !p.r.broken, "the right angles open the lock without a mistake");
          // holding against the lock breaks the pick, and costs a ring
          g.NewLock(s, letters[l], seed);
          if (s.stages > 1) {
            p.Go(g.targets[0], 300);
            p.Push();
          }
          const int before2 = g.done;
          p.Go(g.Target() > 0 ? -90.0f : 90.0f, 300);
          LockGame::Event e = LockGame::NOTHING;
          for (int i = 0; i < 1200 && e != LockGame::BROKEN; i++) e = g.Step(kFrame, 0, true);
          Check(e == LockGame::BROKEN && g.done == std::max(0, before2 - 1), "holding against the lock breaks the pick and gives a ring back");
          // the push that broke the pick does nothing to the next one
          g.NewPick();
          for (int i = 0; i < 5; i++) g.Step(kFrame, 0, true);
        }
  // each mistake counts, also a short one
  {
    LockGame g;
    g.NewLock(MakeSetup(FEEL, MEDIUM, 0, Thief{}), "LRL", 7);
    Player p{ g };
    p.Go(g.Target() > 0 ? -90.0f : 90.0f, 300);
    int taps = 0;
    while (!p.r.broken && taps < 100) {
      for (int i = 0; i < 3; i++) p.Step(0, true);
      for (int i = 0; i < 3; i++) p.Step(0, false);
      taps++;
    }
    Check(taps == 2, "two short taps break a pick at a simple lock");
    // fast: nothing is heard. slow: the zone clicks
    p.clicks = 0;
    p.Go(-90, 300);
    p.Go(90, 300);
    Check(p.clicks == 0, "nothing is heard when the pick moves fast");
    p.Go(-90, 300);
    p.Go(90, 38);
    Check(p.clicks == 3, "the zone and two decoys click");
  }
  // plates: always to be opened, the same again for the same chest, and nothing moves when one of them is at its end
  for (int seed = 0; seed < 200; seed++)
    for (int l = 0; l < 4; l++)
      for (int d = 0; d < 3; d++) {
        // seven plates have 823543 positions
        if (l == 3 && seed >= 24) continue;
        LockGame g, h;
        Thief t;
        t.tier = seed % 3;
        t.help = seed / 3 % 3;
        const LockSetup s = MakeSetup(PLATES, (Difficulty)d, l, t);
        g.NewLock(s, letters[l], seed);
        h.NewLock(s, letters[l], seed);
        Check(std::equal(g.plate, g.plate + kMostPlates, h.plate) && std::equal(&g.pulls[0][0], &g.pulls[0][0] + kMostPlates * kMostPlates, &h.pulls[0][0]),
              "a chest has the same plates every time");
        int count = 0;
        LockGame::Event e = LockGame::NOTHING;
        while (e != LockGame::OPEN && count < 60) {
          int which, to;
          g.BestPush(which, to);
          while (g.at != which) g.Step(kFrame, 0, false, g.at < which ? 1 : -1);
          e = g.Step(kFrame, (float)to, false);
          g.Step(kFrame, 0, false);
          Check(e != LockGame::STUCK && e != LockGame::BROKEN, "the best push is no mistake");
          count++;
        }
        Check(e == LockGame::OPEN && count <= s.away && (t.help || count >= s.away * 0.55f), "the lock opens after as many pushes as planned");
        // against the end until the pick breaks
        int mistakes = 0, old[kMostPlates];
        for (int i = 0; i < 60 && e != LockGame::BROKEN; i++) {
          std::copy(h.plate, h.plate + kMostPlates, old);
          e = h.Step(kFrame, 1, false);
          h.Step(kFrame, 0, false);
          if (e == LockGame::STUCK) Check(std::equal(old, old + kMostPlates, h.plate), "nothing moves against the end");
          mistakes += e == LockGame::STUCK || e == LockGame::BROKEN;
        }
        Check(e == LockGame::BROKEN && mistakes >= 2, "pushing against the end breaks the pick, but not at once");
        std::copy(h.plate, h.plate + kMostPlates, old);
        h.NewPick();
        Check(s.resets ? std::equal(h.first, h.first + kMostPlates, h.plate) : std::equal(old, old + kMostPlates, h.plate),
              "only beginners and hard locks start again");
      }
  for (int m = 0; m < 4; m++)
    for (int l = 0; l < 4; l++) {
      const Mode mode = (Mode)m;
      Check(MakeSetup(mode, EASY, l, none).mistakes > MakeSetup(mode, MEDIUM, l, none).mistakes, "easy forgives more");
      Check(MakeSetup(mode, EASY, l, none).zone > MakeSetup(mode, HARD, l, none).zone, "hard is narrower");
      Check(MakeSetup(mode, MEDIUM, l, master).zone == MakeSetup(mode, MEDIUM, l, none).zone &&
                MakeSetup(mode, MEDIUM, l, master).mistakes > MakeSetup(mode, MEDIUM, l, none).mistakes,
            "skill is for the pick, not for the lock");
      Check(MakeSetup(mode, HARD, l, master).mistakes < 50, "every pick can break");
    }
  for (int moves = 1; moves < 70; moves++)
    Check(LockLevel(moves) <= LockLevel(moves + 1) && LockLevel(moves) >= 0 && LockLevel(moves) <= 3, "a longer combination is never called easier");

  static const char *const modes[] = { "feel", "rings", "tumblers", "plates" }, *const hard[] = { "easy", "medium", "hard" },
                           *const locks[] = { "simple", "solid", "masterly", "legendary" };
  printf("picks lost for one lock (seconds)       beginner, careful       beginner, hasty         master, careful\n");
  for (int m = 0; m < 4; m++)
    for (int d = 0; d < 3; d++)
      for (int l = 0; l < 4; l++) {
        printf("%-8s %-7s %-10s", modes[m], hard[d], locks[l]);
        for (int who = 0; who < 3; who++) {
          double broken = 0, seconds = 0;
          const int n = m != PLATES ? 400 : l == 3 ? 40 : 200;
          for (int i = 0; i < n; i++) {
            LockGame g;
            g.NewLock(MakeSetup((Mode)m, (Difficulty)d, l, who == 2 ? master : none), letters[l], i * 31 + 5);
            const Result r = m == PLATES ? Pusher(g, who == 1) : m == TUMBLERS ? Watcher(g, who == 1 ? 0.10f : 0.07f) : who == 1 ? Hasty(g) : Listener(g);
            Check(r.open || (d == HARD && l == 3), "the player gets in");
            broken += r.broken;
            seconds += r.seconds;
          }
          printf("        %6.2f (%4.0f s)", broken / n, seconds / n);
        }
        puts("");
      }
  puts(g_bad ? "FAILED" : "all good");
  return g_bad != 0;
}
