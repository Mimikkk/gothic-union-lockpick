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
// brings the player to a chest in an empty hut and leaves the lock to them
static bool g_demo = false;
static bool On() {
  static const bool on = [] {
    char v[80] = {};
    const bool found = GetEnvironmentVariableA("ZLOCKPICK_TEST", v, sizeof(v)) > 0;
    g_keys = !strcmp(v, "keys");
    g_last = !strcmp(v, "last");
    if (!strncmp(v, "lock=", 5)) g_only = v + 5;
    g_demo = !strcmp(v, "demo");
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
static enum { T_FIND, T_START, T_LOOK, T_BREAK, T_AIM, T_TURN, T_AFTER, T_END } g_do = T_FIND;
static bool IsLocked(oCMobLockable* m) { return m->locked != 0; }
static int Picks() { oCItem* i = oCNpc::player->IsInInv(kPick, 1); return i ? i->amount : 0; }
static void Next(decltype(g_do) d) { g_do = d; g_frames = 0; }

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
      for (int i = 0; i < gates.GetNum(); i++) if ((gates[i]->GetPositionWorld() - v->GetPositionWorld()).Length() < 3000) return true;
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
    std::sort(all.begin(), all.end(), [&](oCMobLockable* a, oCMobLockable* b) { return (a->GetPositionWorld() - here).Length() < (b->GetPositionWorld() - here).Length(); });
    if (!g_only.empty()) std::erase_if(all, [](oCMobLockable* m) { const char* n = m->GetObjectName().ToChar(); return !n || g_only != n; });
    if (g_demo) {
      const zVEC3 hut(-54714, -172, -116309);
      std::sort(all.begin(), all.end(), [&](oCMobLockable* a, oCMobLockable* b) { return (a->GetPositionWorld() - hut).Length() < (b->GetPositionWorld() - hut).Length(); });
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
    if (g_load - 1 < (int)few.size() || (!g_only.empty() && !few.empty())) g_locks.push_back(few[(g_load - 1) * 7 % few.size()]);
    g_world = name ? name : "";
    Log("TEST %d objects with locks, %d locked with a combination, %u to try", found.GetNum(), locked, (unsigned)g_locks.size());
    p->SetTalentSkill(5, 1);
    if (!g_last) p->PutInInv(kPick, 20);
    Next(T_START);
  }
  else if (g_do == T_START) {
    if (g_at >= g_locks.size()) { Log("TEST done"); Next(T_END); return; }
    if (g_frames < 60) return;
    oCMobLockable* m = g_locks[g_at];
    if (!g_only.empty() && g_frames > 100) {
      // like a person: turn with the mouse until the chest is in focus, then the action key
      static float sign = 1, last = 0;
      static int still = 0, pressed = 0;
      if (Playing()) { Key(0x1D, false); g_picksBefore = Picks(); Next(T_LOOK); return; }
      if (g_frames > 2200) { Log("TEST !!! the lock was not reached"); Next(T_END); return; }
      if (pressed) { if (--pressed == 100) Key(0x1D, false); return; }
      if (g_frames < 200 || g_frames % 2) return;
      const zVEC3 to = m->GetPositionWorld() - p->GetPositionWorld(), at = p->GetAtVectorWorld();
      const float off = atan2f(at[2] * to[0] - at[0] * to[2], at[0] * to[0] + at[2] * to[2]) * 57.3f;
      if (g_frames % 60 == 0) {
        if (last && fabsf(off) > fabsf(last) + 8) sign = -sign;
        last = off;
      }
      if (fabsf(off) > 5) { still = 0; Mouse((int)(sign * (std::clamp(off * 0.6f, -14.0f, 14.0f) + (off > 0 ? 1 : -1)))); return; }
      if (++still > 25) {
        still = 0;
        pressed = 112;
        Log("TEST action key, in focus: %s", p->GetFocusVob() == m ? "the lock" : "something else");
        Key(0x1D, true);
      }
      return;
    }
    if (!g_demo) SetDifficulty(g_load % 2 == 0 ? MEDIUM : EASY);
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
    if (g_demo) { Log("DEMO ready, the lock has %d moves", m->pickLockStr.Length()); Next(T_END); return; }
    Log("TEST lock %d: %s, combination %s, key '%s', can open: %d", g_load, m->_GetClassDef()->className.ToChar(), m->pickLockStr.ToChar(),
        m->keyInstance.ToChar() ? m->keyInstance.ToChar() : "", m->CanInteractWith(p));
    zVEC3 there, here = p->GetPositionWorld();
    const int free = m->GetFreePosition(p, there);
    Log("TEST   without the lock: %d, lock alone: %d, talent %d, picks %d, body state %d, weapon %d, free place %d at %.0f cm, state %d of %d", ((int(__thiscall*)(void*, oCNpc*))At(0x0067F5F0, 0x00720F40))(m, p), m->CanOpen(p),
        p->HasTalent(5, 1), Picks(), p->GetBodyState(), p->GetWeaponMode(), free, (there - here).Length(), m->state, m->state_num);
    g_picksBefore = Picks();
    // a new game begins with a talk, and in a talk the player cannot do anything
    if (p->IsMovLock() || p->state.CanPlayerUseAIState()) {
      Log("TEST   the player was busy: %d %d", p->IsMovLock(), p->state.CanPlayerUseAIState());
      p->state.ClearAIState();
      p->SetMovLock(FALSE);
    }
    m->StartInteraction(p);
    Next(T_LOOK);
  }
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
  }
  else if (g_last && g_do == T_BREAK && !Picks()) {
    static int since = 0;
    if (++since < 200) return;
    since = 0;
    oCMobLockable* m = g_locks[g_at];
    const bool fine = IsLocked(m) && !Playing() && !m->IsInteractingWith(p) && !m->CanInteractWith(p);
    Log("TEST %s after the last pick broke: locked %d, still there %d", fine ? "ok" : "!!! BAD", IsLocked(m), m->IsInteractingWith(p));
    Log("TEST done");
    Next(T_END);
  }
  else if (g_do == T_LOOK && g_frames > 600) { Log("TEST !!! the interaction with lock %d did not start", g_load); g_at++; Next(T_START); }
  else if (g_do == T_AFTER && g_frames == 40 && g_keys) Key(kW, false);
  else if (g_do == T_AFTER && g_frames == 200) {
    oCMobLockable* m = g_locks[g_at];
    Log("TEST %s lock %d: locked %d, state %d, picks %d -> %d", !IsLocked(m) && Picks() == g_picksBefore - (g_keys ? 0 : 1) ? "ok" : "!!! BAD", g_load, IsLocked(m), m->state, g_picksBefore, Picks());
  }
  else if (g_do == T_AFTER && g_frames > 420) {
#if defined(__G1)
    // Gothic I cannot load a save while a chest is open
    if (g_locks[g_at]->_GetClassDef() == oCMobContainer::classDef) g_locks[g_at]->Close(p);
    g_locks[g_at]->StopInteraction(p);
#endif
    g_at++;
    Next(T_START);
  }
}

static void PlayWithKeys(LockGame& g, int step, float realMove, bool realTurning, float& move, bool& turning) {
  static float start = 0;
  static WORD held = 0;
  move = realMove;
  turning = realTurning;
  auto hold = [&](WORD k) { if (k != held) { if (held) Key(held, false); if (k) Key(k, true); held = k; } };
  if (step == 1) { held = 0; start = 0; }
  if (step == 60) { start = g.pick; Mouse(100); }
  if (step == 75) { Log("TEST keys: 100 steps of the mouse move the pick by %.1f degrees", g.pick - start); start = g.pick; hold(kA); }
  if (step == 105) { hold(0); Log("TEST keys: %.1f degrees with A", g.pick - start); }
  if (step == 115 && !g_left) { g_leaving = 1; Key(kS, true); }
  if (step < 125 || g_leaving) return;
  if (g_do == T_BREAK) Next(T_AIM);
  if (g_do == T_AIM) {
    const float off = g.target - g.pick;
    if (fabsf(off) < 2) { hold(0); Log("TEST keys: aimed, now W"); Next(T_TURN); }
    else if (g_load % 2) { if (step % 3 == 0) Mouse(off > 0 ? 8 : -8); }
    else hold(off > 0 ? kD : kA);
  }
  else if (g_do == T_TURN && g_frames > 10) { hold(kW); if (g.turn > 70) Next(T_AFTER); }
}

// the look of another lock with each load, so that a test sees all of them
int Test_Level(int level) { return On() && !g_demo && g_only.empty() ? std::max(g_load - 1, 0) % 4 : level; }

void Test_Play(oCMobLockable* mob, float& move, bool& turning) {
  if (!On() || g_demo || g_at >= g_locks.size() || mob != g_locks[g_at]) return;
  LockGame& g = Game();
  const float oldMove = move;
  const bool oldTurning = turning;
  move = 0;
  turning = false;
  static int step = 0;
  if (g_do == T_LOOK) { step = 0; Next(T_BREAK); }
  step++;
  if (g_keys) { PlayWithKeys(g, step, oldMove, oldTurning, move, turning); return; }
  if (g_do == T_BREAK) {
    // to the wrong end, then push until the pick breaks
    const float wrong = g.target > 0 ? -70.0f : 70.0f;
    if (Picks() < g_picksBefore) { Next(T_AIM); return; }
    if (step < 40) return;
    if (fabsf(g.pick - wrong) > 1 && g.turn <= 0) move = g.pick < wrong ? 1.5f : -1.5f; else turning = true;
  }
  else if (g_do == T_AIM) {
    if (fabsf(g.pick - g.target) > 1) move = g.pick < g.target ? 1.5f : -1.5f; else Next(T_TURN);
  }
  else if (g_do == T_TURN || g_do == T_AFTER) { turning = true; if (g.turn > 80 && g_do == T_TURN) Next(T_AFTER); }
}

} // namespace ENGINE
