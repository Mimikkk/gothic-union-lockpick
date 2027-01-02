// A player for tests inside the real game, switched on by the environment variable ZLOCKPICK_TEST (tools\test.ps1).
// It walks to locked chests and doors, breaks a pick, opens the lock and checks what the game made of it.
#include <Windows.h>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>
#include "Engine.h"
#include <map>
#include <string>
#include <vector>
#include "Lockpick.h"

namespace ENGINE {

static const zSTRING kPick(At(1, 0) ? "ITKELOCKPICK" : "ITKE_LOCKPICK");
static bool g_keys = false;
// the player only has the one pick of the save
static bool g_last = false;
// only the lock with this name
static std::string g_only;
// opens half of a lock and rests there, to look at it
static bool g_show = false;
// plays a lock like a person, for a film: tools\film.ps1
static bool g_film = false;
// brings the player to a chest in an empty hut and leaves the lock to them
static bool g_demo = false;
// the keys of the standing plates
static bool g_plates = false;
static void LeftPlates(oCMobLockable* m);
static bool On() {
  static const bool on = [] {
    char v[80] = {};
    const bool found = GetEnvironmentVariableA("ZLOCKPICK_TEST", v, sizeof(v)) > 0;
    g_keys = !strcmp(v, "keys");
    g_last = !strcmp(v, "last");
    if (!strncmp(v, "lock=", 5)) g_only = v + 5;
    g_demo = !strcmp(v, "demo");
    g_show = !strcmp(v, "show");
    g_film = !strcmp(v, "film");
    g_plates = !strcmp(v, "plates");
    return found;
  }();
  return on;
}

// The same with the real mouse and keyboard: leave with S, come back, aim with the mouse, then with A and D, turn with W
static void Key(WORD scan, bool down) {
  INPUT i{};
  i.type = INPUT_KEYBOARD;
  i.ki.wScan = scan;
  i.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
  SendInput(1, &i, sizeof(i));
}
static void Mouse(int dx) {
  INPUT i{};
  i.type = INPUT_MOUSE;
  i.mi.dx = dx;
  i.mi.dwFlags = MOUSEEVENTF_MOVE;
  SendInput(1, &i, sizeof(i));
}
static int g_leaving = 0;
static bool g_left = false;
static const WORD kW = 0x11, kA = 0x1E, kS = 0x1F, kD = 0x20;

static std::vector<oCMobLockable*> g_locks;
static size_t g_at = 0;
static std::string g_world;
// one lock for each load, so that every one starts with a player who does nothing else
static int g_load = 0;
static int g_frames = 0, g_picksBefore = 0;
// a number from the environment, for tests that want something certain
static int Wish(const char* name, int missing) {
  char v[8] = {};
  return On() && GetEnvironmentVariableA(name, v, sizeof(v)) > 0 ? atoi(v) : missing;
}
static enum { T_FIND, T_START, T_LOOK, T_BREAK, T_AIM, T_TURN, T_AFTER, T_END } g_do = T_FIND;
static bool IsLocked(oCMobLockable* m) { return m->locked != 0; }
static int Picks() {
  oCItem* i = oCNpc::player->IsInInv(kPick, 1);
  return i ? i->amount : 0;
}
static void Next(decltype(g_do) d) {
  g_do = d;
  g_frames = 0;
}

void __fastcall LoadSavegame_h(void*, void*, int, int);
static auto Hook_LoadSavegame = Union::CreateHook((void*)At(0x0063C2A0, 0x006C67D0), &LoadSavegame_h, Union::HookType::Hook_Detours);
void __fastcall LoadSavegame_h(void* self, void* edx, int slot, int world) {
  Hook_LoadSavegame(self, edx, slot, world);
  g_load++;
  g_left = false;
  g_leaving = 0;
  // the demo leaves the player alone after the first load
  Next(g_demo && g_load > 1 ? T_END : T_FIND);
}

void Test_OnFrame() {
  oCNpc* p = oCNpc::player;
  if (!On() || !p || !ogame || !ogame->GetGameWorld()) return;
#if !defined(__G1)
  // pictures that the game calculates after a load without showing them
  if (ogame->m_bWorldEntered) return;
#endif
  g_frames++;
  const char* name = ogame->GetGameWorld()->worldFilename.ToChar();
  if (g_do != T_FIND && g_do != T_END && g_world != (name ? name : "")) {
    Log("TEST left out: the way to this lock leads to %s", name ? name : "");
    Next(T_END);
    return;
  }
  if (g_do == T_FIND) {
    if (g_frames < 100) return;
    zCArray<zCVob*> found;
    ogame->GetGameWorld()->SearchVobListByBaseClass(oCMobLockable::classDef, found, nullptr);
    zCArray<zCVob*> gates;
    ogame->GetGameWorld()->SearchVobListByBaseClass(oCTriggerChangeLevel::classDef, gates, nullptr);
    auto nearGate = [&](zCVob* v) {
      for (int i = 0; i < gates.GetNum(); i++)
        if ((gates[i]->GetPositionWorld() - v->GetPositionWorld()).Length() < 3000) return true;
      return false;
    };
    std::vector<oCMobLockable*> all;
    for (int i = 0; i < found.GetNum(); i++) {
      auto* m = (oCMobLockable*)found[i];
      if (IsLocked(m) && m->pickLockStr.Length() > 0 && !nearGate(m)) all.push_back(m);
    }
    const int locked = (int)all.size();
    std::map<int, int> lengths;
    for (oCMobLockable* m : all) lengths[m->pickLockStr.Length()]++;
    std::string list;
    for (auto& e : lengths) list += std::to_string(e.first) + ": " + std::to_string(e.second) + "  ";
    Log("TEST lengths of combinations: %s", list.c_str());
    // the nearest ones: far away the player could fall into another world
    const zVEC3 here = p->GetPositionWorld();
    std::sort(all.begin(), all.end(),
              [&](oCMobLockable* a, oCMobLockable* b) { return (a->GetPositionWorld() - here).Length() < (b->GetPositionWorld() - here).Length(); });
    if (!g_only.empty())
      std::erase_if(all, [](oCMobLockable* m) {
        const char* n = m->GetObjectName().ToChar();
        return !n || g_only != n;
      });
    if (g_demo) {
      const zVEC3 hut(-54714, -172, -116309);
      std::sort(all.begin(), all.end(),
                [&](oCMobLockable* a, oCMobLockable* b) { return (a->GetPositionWorld() - hut).Length() < (b->GetPositionWorld() - hut).Length(); });
      ogame->SetTime(ogame->GetWorldTimer()->GetDay(), 12, 0);
    }
    int doors = 0, chests = 0;
    std::vector<oCMobLockable*> few;
    for (oCMobLockable* m : all) {
      int& n = m->_GetClassDef() == oCMobDoor::classDef ? doors : chests;
      if (n++ < 8) few.push_back(m);
    }
    g_locks.clear();
    g_at = 0;
    if (g_film) ogame->SetTime(ogame->GetWorldTimer()->GetDay(), 12, 0);
    if (g_load - 1 < (int)few.size() || (!g_only.empty() && !few.empty())) g_locks.push_back(few[Wish("ZLOCKPICK_LOCK", (g_load - 1) * 7) % few.size()]);
    g_world = name ? name : "";
    Log("TEST %d objects with locks, %d locked with a combination, %u to try", found.GetNum(), locked, (unsigned)g_locks.size());
    p->SetTalentSkill(5, 1);
    if (!g_last) p->PutInInv(kPick, 20);
    Next(T_START);
  } else if (g_do == T_START) {
    if (g_at >= g_locks.size()) {
      Log("TEST done");
      Next(T_END);
      return;
    }
    if (g_frames < 60) return;
    oCMobLockable* m = g_locks[g_at];
    if (!g_only.empty() && g_frames > 100) {
      // like a person: turn with the mouse until the chest is in focus, then the action key
      static float sign = 1, last = 0;
      static int still = 0, pressed = 0;
      if (Playing()) {
        Key(0x1D, false);
        g_picksBefore = Picks();
        Next(T_LOOK);
        return;
      }
      if (g_frames > 2200) {
        Log("TEST !!! the lock was not reached");
        Next(T_END);
        return;
      }
      if (pressed) {
        if (--pressed == 100) Key(0x1D, false);
        return;
      }
      if (g_frames < 200 || g_frames % 2) return;
      const zVEC3 to = m->GetPositionWorld() - p->GetPositionWorld(), at = p->GetAtVectorWorld();
      const float off = atan2f(at[2] * to[0] - at[0] * to[2], at[0] * to[0] + at[2] * to[2]) * 57.3f;
      if (g_frames % 60 == 0) {
        if (last && fabsf(off) > fabsf(last) + 8) sign = -sign;
        last = off;
      }
      if (fabsf(off) > 5) {
        still = 0;
        Mouse((int)(sign * (std::clamp(off * 0.6f, -14.0f, 14.0f) + (off > 0 ? 1 : -1))));
        return;
      }
      if (++still > 25) {
        still = 0;
        pressed = 112;
        Log("TEST action key, in focus: %s", p->GetFocusVob() == m ? "the lock" : "something else");
        Key(0x1D, true);
      }
      return;
    }
    zVEC3 place;
    p->SetCollDet(FALSE);
    // oCMobInter::ScanIdealPositions
    ((void(__thiscall*)(void*))At(0x0067C9C0, 0x0071DC30))(m);
    if (!m->GetFreePosition(p, place)) place = m->GetPositionWorld() + m->GetAtVectorWorld() * 120.0f;
    p->SetPositionWorld(place);
    p->SetCollDet(TRUE);
    if (g_frames < 100 || !g_only.empty()) return;
    p->SetHeadingAtWorld(m->GetPositionWorld());
    p->SetFocusVob(m);
    if (g_demo) {
      Log("DEMO ready, the lock has %d moves", m->pickLockStr.Length());
      Next(T_END);
      return;
    }
    Log("TEST lock %d: %s, combination %s, key '%s', can open: %d", g_load, m->_GetClassDef()->className.ToChar(), m->pickLockStr.ToChar(),
        m->keyInstance.ToChar() ? m->keyInstance.ToChar() : "", m->CanInteractWith(p));
    zVEC3 there, here = p->GetPositionWorld();
    const int free = m->GetFreePosition(p, there);
    Log("TEST   without the lock: %d, lock alone: %d, talent %d, picks %d, body state %d, weapon %d, free place %d at %.0f cm, state %d of %d",
        ((int(__thiscall*)(void*, oCNpc*))At(0x0067F5F0, 0x00720F40))(m, p), m->CanOpen(p), p->HasTalent(5, 1), Picks(), p->GetBodyState(), p->GetWeaponMode(),
        free, (there - here).Length(), m->state, m->state_num);
    g_picksBefore = Picks();
    // a new game begins with a talk, and in a talk the player cannot do anything
    if (p->IsMovLock() || p->state.CanPlayerUseAIState()) {
      Log("TEST   the player was busy: %d %d", p->IsMovLock(), p->state.CanPlayerUseAIState());
      p->state.ClearAIState();
      p->SetMovLock(FALSE);
    }
    m->StartInteraction(p);
    Next(T_LOOK);
  } else if (g_plates && g_do == T_BREAK) LeftPlates(g_locks[g_at]);
  else if (g_leaving && ++g_leaving == 25) Key(kS, false);
  else if (g_leaving > 160) {
    // the player has left the lock: start again
    oCMobLockable* m = g_locks[g_at];
    const bool gone = !m->IsInteractingWith(p) && !Playing();
    Log("TEST keys: %s, locked %d", gone ? "left with S" : "!!! S does not leave the lock", IsLocked(m));
    g_leaving = 0;
    g_left = true;
    Next(T_START);
    g_frames = 60;
  } else if (g_last && g_do == T_BREAK && !Picks()) {
    static int since = 0;
    if (++since < 200) return;
    since = 0;
    oCMobLockable* m = g_locks[g_at];
    const bool fine = IsLocked(m) && !Playing() && !m->IsInteractingWith(p) && !m->CanInteractWith(p);
    Log("TEST %s after the last pick broke: locked %d, still there %d", fine ? "ok" : "!!! BAD", IsLocked(m), m->IsInteractingWith(p));
    Log("TEST done");
    Next(T_END);
  }
  // with several rings or pins the lock says itself when it is open
  else if ((g_do == T_AIM || g_do == T_TURN) && !g_keys && !IsLocked(g_locks[g_at]))
    Next(T_AFTER);
  else if (g_do == T_AIM && g_frames > 2400 && !g_show && !g_film) {
    Log("TEST !!! BAD: lock %d is still closed", g_load);
    g_at++;
    Next(T_START);
  } else if (g_do == T_LOOK && g_frames > 600 && !g_film) {
    Log("TEST !!! the interaction with lock %d did not start", g_load);
    g_at++;
    Next(T_START);
  } else if (g_do == T_AFTER && g_frames == 40 && g_keys) Key(kW, false);
  else if (g_do == T_AFTER && g_frames == 200) {
    oCMobLockable* m = g_locks[g_at];
    Log("TEST %s lock %d: locked %d, state %d, picks %d -> %d", !IsLocked(m) && Picks() == g_picksBefore - (g_keys ? 0 : 1) ? "ok" : "!!! BAD", g_load,
        IsLocked(m), m->state, g_picksBefore, Picks());
  } else if (g_do == T_AFTER && g_frames > 420) {
    // A load while a chest is open can crash the engine: it goes on drawing the things in it
    if (g_locks[g_at]->_GetClassDef() == oCMobContainer::classDef) g_locks[g_at]->Close(p);
    g_locks[g_at]->StopInteraction(p);
    g_at++;
    Next(T_START);
  }
}

static void PlayWithKeys(LockGame& g, int step, float realMove, bool realTurning, float& move, bool& turning) {
  static float start = 0;
  static WORD held = 0;
  move = realMove;
  turning = realTurning;
  auto hold = [&](WORD k) {
    if (k != held) {
      if (held) Key(held, false);
      if (k) Key(k, true);
      held = k;
    }
  };
  if (step == 1) {
    held = 0;
    start = 0;
  }
  if (step == 60) {
    start = g.pick;
    Mouse(100);
  }
  if (step == 75) {
    Log("TEST keys: 100 steps of the mouse move the pick by %.1f degrees", g.pick - start);
    start = g.pick;
    hold(kA);
  }
  if (step == 105) {
    hold(0);
    Log("TEST keys: %.1f degrees with A", g.pick - start);
  }
  if (step == 115 && !g_left) {
    g_leaving = 1;
    Key(kS, true);
  }
  if (step < 125 || g_leaving) return;
  if (g_do == T_BREAK) Next(T_AIM);
  if (g_do == T_AIM) {
    const float off = g.Target() - g.pick;
    if (fabsf(off) < 2) {
      hold(0);
      Log("TEST keys: aimed, now W");
      Next(T_TURN);
    } else if (g_load % 2) {
      if (step % 3 == 0) Mouse(off > 0 ? 8 : -8);
    } else hold(off > 0 ? kD : kA);
  } else if (g_do == T_TURN && g_frames > 10) {
    hold(kW);
    if (g.turn > 70) Next(T_AFTER);
  }
}

// ZLOCKPICK_MODE, ZLOCKPICK_DIFFICULTY and ZLOCKPICK_LEVEL: 0 to 3, ZLOCKPICK_LOCK: which of the nearest locks. Without them another lock and difficulty with each load, so that a test sees all
int Test_Level(int level) { return Wish("ZLOCKPICK_LEVEL", On() && !g_demo && g_only.empty() ? std::max(g_load - 1, 0) % 4 : level); }
Mode Test_Mode(Mode mode) { return (Mode)Wish("ZLOCKPICK_MODE", mode); }
Difficulty Test_Difficulty(Difficulty d) {
  return (Difficulty)Wish("ZLOCKPICK_DIFFICULTY", On() && !g_demo && !g_show && !g_film ? std::max(g_load - 1, 0) % 3 : d);
}

// the next right thing for the lock as it is now
static void PlayRight(LockGame& g, float& move, bool& turning) {
  static bool pushed = false;
  if (g.setup.mode == PLATES) {
    pushed = !pushed;
    if (!pushed) return;
    int which, to;
    g.BestPush(which, to);
    if (g.at != which) turning = true;
    else move = (float)to;
    return;
  }
  if (g.setup.mode != TUMBLERS) {
    const float off = g.Target() - g.pick;
    // a new ring wants a push of its own
    static int done = 0;
    if (done != g.done) {
      done = g.done;
      return;
    }
    if (g.turn > 0 || fabsf(off) < 1) turning = true;
    else move = std::clamp(off, -1.5f, 1.5f);
    return;
  }
  int pin = 0;
  while (pin < g.setup.stages - 1 && g.pins[pin].state == LockGame::SET) pin++;
  if (g.PinAt() != pin) {
    move = g.PinAt() < pin ? 3.0f : -3.0f;
    pushed = false;
    return;
  }
  const auto state = g.pins[pin].state;
  pushed = !pushed && (state == LockGame::DOWN || state == LockGame::TOP);
  turning = pushed;
}

// ================================================================ the film
static float FilmSeconds() {
  static ULONGLONG before = 0;
  const ULONGLONG now = GetTickCount64();
  const float seconds = std::min(0.05f, (now - before) / 1000.0f);
  before = now;
  return seconds;
}

// listens, falls for a false click, pushes too long once so that the pick breaks, and then finds the place
static void FilmAngle(LockGame& g, float seconds, float& move, bool& turning) {
  struct Stop {
    float place, hold;
  };
  static std::vector<Stop> plan;
  static size_t at = 0;
  static int done = -1, picks = 0;
  static float wait = 0, held = 0, speed = 0;
  static bool broken = false, back = false;
  if (done != g.done || picks != Picks()) {
    if (done >= 0 && picks != Picks()) broken = true;
    done = g.done;
    picks = Picks();
    plan.clear();
    const float target = g.Target(), beside = target + (target > g.pick ? -1 : 1) * (g.setup.zone + 5);
    const bool breaks = !broken && (g.setup.mode == FEEL || g.done == 1);
    if (g.setup.decoys && g.setup.zone < 90 && (breaks || !g.done)) plan.push_back({ g.decoys[g.done][0], breaks && g.setup.mode == RINGS ? 9.0f : 0.1f });
    if (breaks && g.setup.mode == FEEL) plan.push_back({ beside, 9.0f });
    plan.push_back({ target, 9.0f });
    at = 0;
    wait = 0.7f;
    held = speed = 0;
    back = false;
  }
  if (back) {
    if (g.turn > 0) return;
    back = false;
    wait = 0.35f;
    at++;
  }
  if (at >= plan.size()) at = plan.size() - 1;
  if ((wait -= seconds) > 0) return;
  const float off = plan[at].place - g.pick;
  if (fabsf(off) > 0.4f && g.turn <= 0 && held == 0) {
    // slowly enough to hear the clicks
    const float want = std::clamp(off * 4, -36.0f, 36.0f);
    speed += std::clamp(want - speed, -160 * seconds, 160 * seconds);
    move = speed * seconds;
    if (fabsf(move) > fabsf(off)) move = off;
    if (fabsf(off - move) <= 0.4f) wait = 0.3f;
    return;
  }
  speed = 0;
  turning = true;
  held += g.stuck ? seconds : 0.0001f;
  if (held > plan[at].hold) {
    back = true;
    held = 0;
    turning = false;
  }
}

static void FilmPins(LockGame& g, float seconds, float& move, bool& turning) {
  static int picks = 0, before = -1, falls = 0;
  static bool broken = false, pushed = false;
  static float wait = 0;
  if (!picks) picks = Picks();
  if (picks != Picks()) {
    picks = Picks();
    broken = true;
    wait = 0.9f;
  }
  int pin = 0;
  while (pin < g.setup.stages - 1 && g.pins[pin].state == LockGame::SET) pin++;
  if (before != pin) {
    before = pin;
    wait = std::max(wait, 0.35f);
  }
  if (pushed) {
    pushed = false;
    return;
  }
  if ((wait -= seconds) > 0) return;
  const float to = -90 + (pin + 0.5f) * 180 / g.setup.stages, off = to - g.pick;
  if (fabsf(off) > 1) {
    move = std::clamp(off, -90 * seconds, 90 * seconds);
    return;
  }
  const auto state = g.pins[pin].state;
  // the first pin only falls once, to see how it moves. The second one is pushed too early until the pick breaks
  const bool early = !broken && g.done == 1, watch = !g.done && falls < 1;
  if (state == LockGame::DOWN) {
    turning = pushed = true;
    if (watch) {
      falls++;
      wait = 1.1f;
    }
  } else if (early && state == LockGame::RISING && g.PinHeight(pin) > 0.45f) {
    turning = pushed = true;
    wait = 0.6f;
  } else if (!early && state == LockGame::TOP) turning = pushed = true;
}

// tries some plates, pushes one against its end until the pick breaks, and then finds the way
static void FilmPlates(LockGame& g, float seconds, float& move, bool& turning) {
  static int picks = 0, count = 0;
  static bool broken = false, before = false;
  static float wait = 0.8f;
  if (!picks) picks = Picks();
  if (picks != Picks()) {
    picks = Picks();
    broken = true;
    wait = 1.2f;
  }
  if (before) {
    before = false;
    return;
  }
  if ((wait -= seconds) > 0) return;
  before = true;
  if (!broken && count >= 5) {
    move = 1;
    wait = 0.45f;
    return;
  }
  int which, to;
  g.BestPush(which, to);
  if (g.at != which) {
    turning = true;
    wait = 0.20f;
    return;
  }
  move = (float)to;
  wait = 0.50f;
  count++;
}

// Presses the keys of the standing plates: W, S, D, the action key for a while, and S again to leave
static int g_press = 0, g_gone = 0;
float Test_Key(int key, float real) {
  if (!g_plates) return real;
  const int t = g_press;
  if (key == GAME_UP) return t > 60 && t < 66;
  if (key == GAME_DOWN) return (t > 90 && t < 96) || t > 420;
  if (key == GAME_RIGHT) return t > 120 && t < 126;
  if (key == GAME_ACTION) return t > 160 && t < 330;
  return 0;
}
static void PressPlates(LockGame& g) {
  const int n = g.setup.stages;
  static int old[kMostPlates];
  auto say = [&](bool ok, const char* what) { Log("TEST %s %s", ok ? "ok" : "!!! BAD", what); };
  g_press++;
  if (g_press == 60) std::copy(g.plate, g.plate + kMostPlates, old);
  if (g_press == 80) say(g.at == n - 2, "W chooses the plate behind");
  if (g_press == 110) say(g.at == n - 1, "S chooses the plate in front");
  if (g_press == 150) say(!std::equal(old, old + kMostPlates, g.plate) || g.wear > 0, "D pushes");
  if (g_press == 400) say(std::equal(g.first, g.first + kMostPlates, g.plate), "holding the action key puts all plates back");
}

static void LeftPlates(oCMobLockable* m) {
  if (g_press < 420 || Playing()) {
    g_gone = 0;
    return;
  }
  if (++g_gone < 200) return;
  Log("TEST %s S at the front leaves, locked %d", m->IsInteractingWith(oCNpc::player) ? "!!! BAD" : "ok", IsLocked(m));
  Next(T_END);
}

// the letter to try now, 0 = none. After two right ones a wrong one
char Test_Combination(oCMobLockable* mob, int moves) {
  if (!On() || !g_film || g_at >= g_locks.size() || mob != g_locks[g_at]) return 0;
  static float wait = 0;
  static bool wrong = false;
  if (g_do == T_LOOK) {
    Next(T_AIM);
    wait = 1.5f;
  }
  if ((wait -= FilmSeconds()) > 0) return 0;
  wait = 0.8f;
  const char* letters = mob->pickLockStr.ToChar();
  if (moves >= mob->pickLockStr.Length()) return 0;
  const char right = (letters[moves] | 32) == 'l' ? 'l' : 'r';
  Log("FILM move %d: %c", moves, right);
  if (moves == 2 && !wrong) {
    wrong = true;
    return right == 'l' ? 'r' : 'l';
  }
  return right;
}

void Test_Play(oCMobLockable* mob, float& move, bool& turning) {
  if (!On() || g_demo || g_at >= g_locks.size() || mob != g_locks[g_at]) return;
  LockGame& g = Game();
  const float oldMove = move;
  const bool oldTurning = turning;
  move = 0;
  turning = false;
  static int step = 0;
  if (g_do == T_LOOK) {
    step = 0;
    Next(g_show || g_film ? T_AIM : T_BREAK);
  }
  step++;
  if (g_plates) {
    move = oldMove;
    PressPlates(g);
    return;
  }
  if (g_keys) {
    PlayWithKeys(g, step, oldMove, oldTurning, move, turning);
    return;
  }
  if (step < 40) return;
  if (g_film) {
    if (g_do != T_AIM) return;
    const float seconds = FilmSeconds();
    if (g.setup.mode == PLATES) FilmPlates(g, seconds, move, turning);
    else if (g.setup.mode == TUMBLERS) FilmPins(g, seconds, move, turning);
    else FilmAngle(g, seconds, move, turning);
    return;
  }
  if (g_show) {
    static int rest = 0;
    if (g.setup.mode == PLATES) {
      if (++rest % 12 < 2 && g.Left() > 4) PlayRight(g, move, turning);
      else turning = g.Left() <= 4 && rest % 150 == 0;
      return;
    }
    if (g.done < g.setup.stages / 2) {
      PlayRight(g, move, turning);
      rest = 0;
      return;
    }
    // a little beside the next place, then a push now and then
    const float to = g.setup.mode == TUMBLERS ? -90 + (g.done + 0.5f) * 180 / g.setup.stages : g.Target() + (g.Target() > 0 ? -1 : 1) * (g.setup.zone + 7);
    if (fabsf(g.pick - to) > 1 && g.turn <= 0) {
      move = std::clamp(to - g.pick, -1.0f, 1.0f);
      rest = 0;
    } else if (g.setup.mode == TUMBLERS) turning = ++rest % 90 == 60;
    else turning = ++rest > 30 && rest < 42;
    return;
  }
  if (g_do == T_BREAK) {
    if (Picks() < g_picksBefore) {
      Next(T_AIM);
      return;
    }
    // always to the same side
    if (g.setup.mode == PLATES) {
      move = step % 4 < 2 ? 1.0f : 0.0f;
      return;
    }
    // the pin gets a second push much too early
    if (g.setup.mode == TUMBLERS) {
      turning = step % 4 < 2;
      return;
    }
    // to the wrong end, then push until the pick breaks
    const float wrong = g.Target() > 0 ? -70.0f : 70.0f;
    if (fabsf(g.pick - wrong) > 1 && g.turn <= 0) move = g.pick < wrong ? 1.5f : -1.5f;
    else turning = true;
  } else if (g_do == T_AIM) PlayRight(g, move, turning);
  else if (g_do == T_AFTER) turning = true;
}

}  // namespace ENGINE
