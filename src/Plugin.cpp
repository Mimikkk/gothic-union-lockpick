// zLockpick, for Gothic, Gothic II and Archolos - four ways to pick a lock (Rules.h), instead of remembering a row of "left" and "right".
//
// Only the moves are new. Everything around them stays the work of the game and its scripts:
//  - who may try at all (talent, picks, locks that only a key opens) is decided by oCMobLockable::CanOpen as before
//  - the opening is done by the original oCMobLockable::Interact with the last correct move, so that scripts, sounds, messages and
//    quests see the same as always
//  - skill and dexterity make a pick bear more mistakes. The thief's equipment and the spell that opens a part of a lock take a ring or a
//    pin away. The lock itself stays as hard as its combination is long

#include <Windows.h>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>
#include "Engine.h"
#include <cstdio>
#include <algorithm>
#include <string>
#include <vector>
#include "Draw.h"
#include "Lock3D.h"
#include "Lockpick.h"

#define ZLP_VERSION "1.4.0"

HOOKSPACE(zLockpick, GetGameVersion() == ENGINE_VERSION);

namespace ENGINE {

// A copy of the virtual functions of an object, to replace some of them. The entry in front of the first function says which class the
// object has. Other plugins ask for it with dynamic_cast, and without it the game ends with a runtime error.
struct FunctionTable {
  static constexpr int kSize = 64;
  void* entries[kSize + 1];
  void** Of(void* object) {
    memcpy(entries, *(void***)object - 1, sizeof(entries));
    return entries + 1;
  }
};

// pickLockNr counts the correct moves
static bool Locked(oCMobLockable* m) { return m->locked != 0; }
static int Moves(oCMobLockable* m) { return m->pickLockNr; }
static void SetMoves(oCMobLockable* m, int n) { m->pickLockNr = n; }

// ================================================================ settings and log
static Mode g_mode = FEEL;
static Difficulty g_difficulty = MEDIUM;
// the flat pictures of version 1.3, only for FEEL
static bool g_flat = false;
static float g_mouseSpeed = 1;
// the painted lock, or the plain one of brass
static bool g_gothicLook = true;

void Log(const char* format, ...) {
  static std::string path = [] {
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string s = exe;
    s = s.substr(0, s.find_last_of("/\\") + 1) + "zLockpick.log";
    // one file for each start of the game
    DeleteFileA(s.c_str());
    return s;
  }();
  FILE* f = fopen(path.c_str(), "ab");
  if (!f) return;
  SYSTEMTIME t;
  GetLocalTime(&t);
  fprintf(f, "%02d:%02d:%02d  ", t.wHour, t.wMinute, t.wSecond);
  va_list a;
  va_start(a, format);
  vfprintf(f, format, a);
  va_end(a);
  fputs("\r\n", f);
  fclose(f);
}

// Gothic.ini, section [LOCKPICK], and the menu of Union (menu\menu.toml). Missing entries are added by the game. The menu may change them at any time
static void ReadSettings() {
  if (!zoptions) return;
  const zSTRING section("LOCKPICK");
  // version 1.3 had Enabled=0 for the original locks
  const int off = zoptions->ReadInt(section, "Enabled", 1) == 0;
  g_mode = Test_Mode((Mode)std::clamp(zoptions->ReadInt(section, "Mode", off ? ORIGINAL : FEEL), 0, 4));
  g_difficulty = Test_Difficulty((Difficulty)std::clamp(zoptions->ReadInt(section, "Level", MEDIUM), 0, 2));
  g_flat = zoptions->ReadInt(section, "Flat", 0) != 0;
  static const float speeds[5] = { 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };
  g_mouseSpeed = zoptions->ReadReal(section, "MouseSpeed", 1.0f) * speeds[std::clamp(zoptions->ReadInt(section, "Mouse", 2), 0, 4)];
  const zSTRING look = zoptions->ReadString(section, "Look", "gothic");
  g_gothicLook = !(look.ToChar() && !_stricmp(look.ToChar(), "brass"));
  static int before = -1;
  const int now = g_mode * 100 + g_difficulty * 10 + g_flat;
  static const char *const modes[] = { "feel", "rings", "tumblers", "plates", "original" }, *const levels[] = { "easy", "medium", "hard" };
  if (now != before)
    Log("zLockpick " ZLP_VERSION ": %s, %s%s%s, mouse speed %.2f", modes[g_mode], levels[g_difficulty], g_flat ? ", flat" : "", g_gothicLook ? "" : ", brass",
        g_mouseSpeed);
  before = now;
}

// The language of the game, by the words in its scripts: the most common of three that only one language has. The scripts are
// the only place where every Gothic, every translation and every mod say what they speak
static bool Polish() {
  static const bool pl = [] {
    if (!parser) return false;
    int polish = 0, other = 0;
    auto& table = parser->symtab.table;
    for (int i = 0; i < table.GetNum(); i++) {
      zCPar_Symbol* s = table[i];
      if (!s || s->type != zPAR_TYPE_STRING || !s->stringdata) continue;
      for (int k = 0; k < (int)s->ele; k++) {
        const char* text = s->stringdata[k].ToChar();
        if (!text) continue;
        // code page 1250: with the letters that Polish has
        for (const char* word : { " si\xEA", " nie ", " jest " }) polish += strstr(text, word) != nullptr;
        for (const char* word : { " the ", " you ", " nicht ", " ist ", " der ", " \xED\xE5 ", " non ", " es " }) other += strstr(text, word) != nullptr;
      }
    }
    Log("language: %s (%d to %d)", polish > other ? "Polish" : "English", polish, other);
    return polish > other;
  }();
  return pl;
}

// ================================================================ what the scripts of Archolos make of a lock
static int ScriptInt(const char* name, int missing) {
  zCPar_Symbol* s = parser ? parser->GetSymbol(zSTRING(name)) : nullptr;
  return s && s->type == zPAR_TYPE_INT && s->ele == 1 ? s->single_intdata : missing;
}

// The combination that is left. Same rules as the script function GetPickLockStrLen
static bool Archolos() { return ScriptInt("PICKLOCKBONUS", -1) >= 0; }
static bool OpensAll(oCNpc* npc) { return Archolos() && npc->IsInInv(zSTRING("ITKE_NUGGET"), 1) != nullptr; }
static int StepsLeft(oCMobLockable* mob, oCNpc* npc) {
  int n = mob->pickLockStr.Length();
  // without the scripts of Archolos a skill does not shorten the combination
  if (Archolos()) {
    const int skill = npc->GetTalentSkill(5);
    if (skill == 2) n -= 2;
    if (skill == 3) n -= 4;
    if (OpensAll(npc)) n = 0;
    n -= std::max(0, ScriptInt("PICKLOCKBONUS", 0));
  }
  return std::max(0, n) - Moves(mob);
}

// the talent for locks
[[maybe_unused]] static const int kTalent = 5;
#if defined(__G1)
static const char* const kPick = "ITKELOCKPICK";
#else
static const char* const kPick = "ITKE_LOCKPICK";
#endif

// Original: a wrong move breaks the pick if a random number up to 100 is above the dexterity. In Archolos up to 200, or 100 with a
// ring for thieves, or 50 with the whole set (script function BreakLockpickChance_Hook)
static float BreakChance(oCNpc* npc) {
#if defined(__G1)
  // Gothic I has a chance of its own for the talent instead of the dexterity
  return std::clamp(npc->GetTalentValue(kTalent) / 100.0f, 0.0f, 1.0f);
#else
  int range = 100;
  if (ScriptInt("SETBONUS_THIEF_COUNT", -1) >= 0) range = ScriptInt("ITRI_THIEF_02_CHECK", 0) != 1 ? 200 : ScriptInt("SETBONUS_THIEF_COUNT", 0) == 3 ? 50 : 100;
  return std::clamp(1.0f - npc->GetAttribute(NPC_ATR_DEXTERITY) / (float)range, 0.0f, 1.0f);
#endif
}

static Thief TheThief(oCMobLockable* mob, oCNpc* npc) {
  Thief t;
  t.dexterity = 1 - BreakChance(npc);
#if defined(__G1)
  t.tier = npc->GetTalentSkill(kTalent) >= 2 ? 2 : 0;
#else
  // Gothic II only has one level of the talent, so the dexterity decides
  const int dexterity = npc->GetAttribute(NPC_ATR_DEXTERITY);
  t.tier = Archolos() ? std::clamp(npc->GetTalentSkill(kTalent) - 1, 0, 2) : dexterity >= 100 ? 2 : dexterity >= 60 ? 1 : 0;
#endif
  t.help = (ScriptInt("PICKLOCKBONUS", 0) > 0) + (Moves(mob) > 0);
  return t;
}

static int PicksLeft(oCNpc* npc) {
  oCItem* item = npc->IsInInv(zSTRING(kPick), 1);
  return item ? item->amount : 0;
}

// volume: 0 to 1
static void Sound(const char* name, float volume = 1) {
  zCSoundFX* s = zsound ? zsound->LoadSoundFX(zSTRING(name)) : nullptr;
  if (!s) return;
  if (volume >= 1) zsound->PlaySound(s, 0);
  else zsound->PlaySound(s, 0, zSND_FREQ_DEFAULT, volume, zSND_PAN_DEFAULT);
  s->Release();
}

// The same number for the same lock every time, by its place in the world: its plates are always linked in the same way
static unsigned NumberOf(oCMobLockable* mob) {
  const zVEC3 at = mob->GetPositionWorld();
  unsigned n = 2166136261u;
  for (int i = 0; i < 3; i++) n = (n ^ (unsigned)(int)floorf(at[i] / 10 + 0.5f)) * 16777619u;
  for (const char* c = mob->pickLockStr.ToChar(); c && *c; c++) n = (n ^ (unsigned char)(*c | 32)) * 16777619u;
  return n;
}

// ================================================================ one lock
static LockGame g_game;
static oCMobLockable* g_mob = nullptr;
// the keys that started the interaction have to be released first
static bool g_ready = false;
static unsigned long long g_lastStep = 0;
static float g_strength = 0;
static int g_picks = 0;
// what the eye sees of it, and what happened since the last picture
static lock3d::Lock g_lock;
static std::vector<LockGame::Event> g_events;
static int g_level = 0, g_side = 0;
// the picture stays for a moment when the lock is open or the last pick is gone
static unsigned long long g_ended = 0;
// the whole length of the combination
static int g_moves = 0;

LockGame& Game() { return g_game; }
bool Playing() { return g_mob && GetTickCount64() - g_lastStep < 150; }
// the bolt above the plates needs a moment to fall
static unsigned Fade() { return g_game.setup.mode == PLATES ? 1100 : 450; }
static bool Fading() { return GetTickCount64() - g_ended < Fade(); }
static void End() {
  g_mob = nullptr;
  g_ended = GetTickCount64();
}

// The original game does the opening. It wants a key that has just been pressed, and the right letter
static int __fastcall AlwaysToggled(void*, void*, unsigned short) { return TRUE; }

void __fastcall Interact_h(oCMobLockable*, void*, oCNpc*, int, int, int, int, int);
static auto Hook_Interact = Union::CreateHook((void*)At(0x00681FF0, 0x00723CF0), &Interact_h, Union::HookType::Hook_Detours);

static void PressKey(oCMobLockable* mob, oCNpc* npc, bool left) {
  static FunctionTable copy;
  void** table = copy.Of(zinput);
  table[3] = (void*)&AlwaysToggled;
  void** original = *(void***)zinput;
  *(void***)zinput = table;
  Hook_Interact(mob, nullptr, npc, At(1, 0), 0, 0, left, !left);
  *(void***)zinput = original;
}

static void Open(oCMobLockable* mob, oCNpc* npc) {
  const int length = mob->pickLockStr.Length();
  int at = std::clamp(Moves(mob) + StepsLeft(mob, npc) - 1, 0, length - 1);
  // normally one move. More only if scripts want a longer combination than this plugin knows of
  for (; at < length && Locked(mob); at++) {
    SetMoves(mob, at);
    PressKey(mob, npc, (mob->pickLockStr.ToChar()[at] | 32) == 'l');
  }
  if (Locked(mob)) {
    SetMoves(mob, 0);
    Log("!!! the lock did not open");
  }
}

// The same steps as in oCMobLockable::Interact (0x00724013 - 0x007241FC)
static void Break(oCMobLockable* mob, oCNpc* npc) {
  parser->SetInstance(zSTRING("SELF"), mob);
  const int function = parser->GetIndex(zSTRING("G_PICKLOCK"));
  if (function >= 0) parser->CallFunc(function, 0, 1);
  if (oCItem* item = npc->RemoveFromInv(zSTRING(kPick), 1)) { ogame->GetWorld()->RemoveVob(item); }
  SetMoves(mob, 0);
  if (!PicksLeft(npc)) mob->StopInteraction(npc);
}

static bool IsOurs(oCMobLockable* mob, oCNpc* npc) {
  if (g_mode == ORIGINAL || !npc || npc != oCNpc::player || !zinput || !parser || !Locked(mob) || mob->pickLockStr.Length() <= 0) return false;
  // the lock of a gate that opens only when a spell unlocks it (script function Spell_Logic_PickLock). With a pick the lock would be
  // open and the gate closed for good, so this one keeps the original 20 moves
  const zSTRING& name = mob->GetObjectName();
  if (name.ToChar() && !strcmp(name.ToChar(), "MG103_OPENGATE_CHEST")) return false;
  if (mob->keyInstance.Length() > 0 && npc->IsInInv(mob->keyInstance, 1)) return false;
  return mob->IsInState(npc, 0) && PicksLeft(npc) > 0;
}

void __fastcall Interact_h(oCMobLockable* mob, void* edx, oCNpc* npc, int action, int up, int down, int left, int right) {
  if (!Playing()) ReadSettings();
  const bool ours = IsOurs(mob, npc);
  if (g_mode == ORIGINAL && npc == oCNpc::player && Locked(mob))
    if (const char letter = Test_Combination(mob, Moves(mob))) return PressKey(mob, npc, letter == 'l');
  // In Gothic I whoever lets go of the action key leaves the chest. A lock is left with S, as in Gothic II
  // standing plates: S goes to the one in front, and only from there away from the lock
  const bool standing = ours && g_mob == mob && Playing() && g_game.setup.mode == PLATES;
  if (standing) down = 0;
  if (At(1, 0) && ours && down) return Hook_Interact(mob, edx, npc, 0, 0, 0, 0, 0);
  if (!ours || down) return Hook_Interact(mob, edx, npc, action, up, down, left, right);
  // SystemPack of Gothic I with Gothic2_Control=1 says that W is always held at a chest: the lock would wait for ever until it is let go
  if (At(1, 0)) up = 0;

  static LARGE_INTEGER before{}, frequency{};
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
  float seconds = (now.QuadPart - before.QuadPart) / (float)frequency.QuadPart;
  before = now;
  if (seconds > 0.05f || seconds < 0) seconds = 0.05f;

  const Thief thief = TheThief(mob, npc);
  g_moves = mob->pickLockStr.Length();
  g_level = Test_Level(LockLevel(g_moves));
  LockSetup setup = MakeSetup(g_mode, g_difficulty, g_level, thief);
  if (OpensAll(npc)) {
    setup.mode = FEEL;
    setup.stages = 1;
    setup.zone = 180;
    setup.decoys = 0;
  }
  const bool again = Playing();
  const LockSetup& now1 = g_game.setup;
  if (g_mob != mob || now1.mode != setup.mode || now1.stages != setup.stages || now1.zone != setup.zone || now1.decoys != setup.decoys ||
      now1.links != setup.links || now1.away != setup.away) {
    // A lock stays as it is until another one is tried, or a spell, equipment or the settings change it
    g_mob = mob;
    // rand() alone gives the same places after each start of the game
    g_game.NewLock(setup, mob->pickLockStr.ToChar(), setup.mode == PLATES ? NumberOf(mob) : (unsigned)(now.QuadPart * 2654435761u + rand()));
    g_lock.Reset(g_game);
    static const char *const modes[] = { "feel", "rings", "tumblers", "plates" }, *const levels[] = { "easy", "medium", "hard" };
    Log("lock '%s' (%s, %s): %d moves, level %d, %d to do, zone %.1f degrees, first at %.0f, a pick bears %.1f mistakes (skill %d, dexterity %.2f, help %d)",
        mob->GetObjectName().ToChar() ? mob->GetObjectName().ToChar() : "", modes[setup.mode], levels[g_difficulty], g_moves, g_level, setup.stages,
        setup.zone * 2, g_game.Target(), setup.mistakes, thief.tier, thief.dexterity, thief.help);
  }
  if (!again) {
    g_ready = false;
    g_strength = 0;
    g_game.turn = 0;
    g_game.stuck = false;
    g_events.clear();
    g_ended = 0;
  }
  // a potion may have made the thief more skilful in the meantime
  g_game.setup = setup;
  g_side = thief.tier == 2 && setup.mode == RINGS ? g_game.side[std::min(g_game.done, setup.stages - 1)] : 0;
  g_lastStep = GetTickCount64();
  g_picks = PicksLeft(npc);
  g_strength = std::min(1.0f, g_strength + seconds * 6);

  // W and the action key turn the lock. The mouse moves the pick, or A and D (and so a gamepad as well)
  const bool pushed = up || zinput->GetState(GAME_UP) > 0.3f || zinput->GetState(GAME_ACTION) > 0.3f;
  if (!pushed) g_ready = true;
  float mx = 0, my = 0, mz = 0;
  zinput->GetMousePos(mx, my, mz);
  // in Archolos A and D are steps to the side, Q and E turn: both work here
  const float keys =
      std::max(zinput->GetState(GAME_RIGHT), zinput->GetState(GAME_STRAFERIGHT)) - std::max(zinput->GetState(GAME_LEFT), zinput->GetState(GAME_STRAFELEFT));
  float move = mx * 0.35f * g_mouseSpeed + keys * (g_mode == TUMBLERS ? 150 : 40) * seconds;
  // Plates: W and S choose, A and D push. The mouse only chooses, so that no plate moves by accident. Holding the action key puts them all back
  static float way = 0, held = 0;
  static bool before1 = true, before2 = true;
  int choose = 0;
  if (setup.mode == PLATES) {
    const bool back = Test_Key(GAME_UP, up ? 1.0f : zinput->GetState(GAME_UP)) > 0.3f, front = Test_Key(GAME_DOWN, zinput->GetState(GAME_DOWN)) > 0.3f;
    if (!again) {
      way = held = 0;
      before1 = before2 = true;
    }
    if (front && !before2 && g_game.at == setup.stages - 1) {
      before2 = true;
      return Hook_Interact(mob, edx, npc, 0, 0, At(0, 1), 0, 0);
    }
    choose = (front && !before2) - (back && !before1);
    before1 = back;
    before2 = front;
    way += my * g_mouseSpeed / 55;
    if (!choose && fabsf(way) >= 1) {
      choose = way > 0 ? 1 : -1;
      way = 0;
    }
    held = g_ready && Test_Key(GAME_ACTION, zinput->GetState(GAME_ACTION)) > 0.3f ? held + seconds : 0;
    if (held > 0.7f && held - seconds <= 0.7f) {
      g_game.Restart();
      Sound("PICKLOCK_SUCCESS", 0.25f);
    }
    move = Test_Key(GAME_RIGHT, keys);
  }
  bool turning = pushed && g_ready && setup.mode != PLATES;
  Test_Play(mob, move, turning);

  const LockGame::Event event = g_game.Step(seconds, move, turning, choose);
  if (event != LockGame::NOTHING) g_events.push_back(event);
  switch (event) {
    case LockGame::HINT: Sound("PICKLOCK_SUCCESS", g_game.faint ? 0.16f : 0.42f); break;
    case LockGame::KICK: Sound("PICKLOCK_SUCCESS", 0.25f); break;
    case LockGame::STUCK: Sound("PICKLOCK_FAILURE"); break;
    case LockGame::STAGE:
      Sound("PICKLOCK_SUCCESS");
      Log("%d of %d done", g_game.done, g_game.setup.stages);
      break;
    case LockGame::BROKEN:
      Log("the pick broke, %d left", g_picks - 1);
      Break(mob, npc);
      g_game.NewPick();
      g_ready = false;
      if (!PicksLeft(npc)) End();
      return;
    case LockGame::OPEN:
      Log("open");
      Open(mob, npc);
      End();
      return;
    default: break;
  }
  // The rest of the original keeps the interaction going. It must not see the keys that now belong to the lock
  // In Gothic I the action key is held for the player
  Hook_Interact(mob, edx, npc, At(1, 0), 0, 0, 0, 0);
}

// ================================================================ picture
static zCView* g_view = nullptr;

static void __fastcall Blit_h(void* view, void*) {
  if (!Playing() && !Fading()) return;
  const float strength = Playing() ? g_strength : g_strength * std::min(1.0f, (1 - (GetTickCount64() - g_ended) / (float)Fade()) * Fade() / 450);
  LARGE_INTEGER a, b, f;
  QueryPerformanceCounter(&a);
  if ((g_game.setup.mode == FEEL && (g_flat || !g_gothicLook)) || !DrawLock3D(g_lock, g_game, g_level, g_side, strength, Archolos())) {
    const LockPicture picture = { g_game.pick, g_game.turn, g_game.wear, g_game.stuck, strength, (GetTickCount() % 100000) / 1000.0f, g_level, Archolos() };
    if (!g_gothicLook || !DrawLockGothic(picture)) DrawLock(picture);
  }
  QueryPerformanceCounter(&b);
  QueryPerformanceFrequency(&f);
  // the first pictures load the textures
  static int pictures = 0;
  static double sum = 0, most = 0;
  if (++pictures > 30) {
    const double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
    sum += ms;
    most = std::max(most, ms);
  }
  if (pictures == 330) Log("drawing the lock takes %.2f ms, at most %.2f", sum / 300, most);
  ((zCView*)view)->BlitText();
}

static void PrepareView() {
  // a view of its own, in which only the drawing of the background is replaced
  static FunctionTable copy;
  g_view = new zCView(0, 0, 8192, 8192);
  void** table = copy.Of(g_view);
  // zCView::Blit is the tenth function in Gothic I and the eleventh in Gothic II. By its place and not by its address: other plugins may have put a function of their own there
  table[At(9, 10)] = (void*)&Blit_h;
  *(void***)g_view = table;
  g_view->SetFont("FONT_OLD_10_WHITE_HI.TGA");
}

static void Line(int y, const std::string& s, const zCOLOR& color) {
  g_view->SetFontColor(color);
  g_view->PrintCX(y, zSTRING(s.c_str()));
}

// The menu shows 0 for an entry that is not there, so all of them have to be there before it opens. It also asks for the language of the game:
// Union itself only knows the one of Windows
int __fastcall MenuRun_h(void*, void*);
static auto Hook_MenuRun = Union::CreateHook((void*)At(0x004CEC30, 0x004DB9A0), &MenuRun_h, Union::HookType::Hook_Detours);
int __fastcall MenuRun_h(void* self, void* edx) {
  ReadSettings();
  for (const char* name : { "ZLOCKPICK:LOCKPICKPOLISH", "ZMIMIKKK:MIMIKKKPOLISH" })
    if (zCPar_Symbol* polish = zCMenu::menuParser ? zCMenu::menuParser->GetSymbol(zSTRING(name)) : nullptr) polish->SetValue(Polish() ? 1 : 0, 0);
  return Hook_MenuRun(self, edx);
}

void __fastcall Render_h(void*, void*);
static auto Hook_Render = Union::CreateHook((void*)At(0x0063DBE0, 0x006C86A0), &Render_h, Union::HookType::Hook_Detours);
void __fastcall Render_h(void* self, void* edx) {
  Test_OnFrame();
  static bool shown = false;
  static LARGE_INTEGER before{}, frequency{};
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
  const float seconds = std::clamp((now.QuadPart - before.QuadPart) / (float)frequency.QuadPart, 0.0f, 0.05f);
  before = now;
  if (Playing() || Fading()) {
    if (g_events.empty()) g_events.push_back(LockGame::NOTHING);
    for (size_t i = 0; i < g_events.size(); i++) g_lock.Update(g_game, g_events[i], i ? 0 : seconds);
    g_events.clear();
  }
  const bool visible = Playing() || Fading();
  if (screen && visible != shown) {
    shown = !shown;
    if (!g_view) PrepareView();
    if (shown) screen->InsertItem(g_view);
    else screen->RemoveItem(g_view);
  }
  if (shown) {
    g_view->ClrPrintwin();
    const bool pl = Polish();
    const unsigned char alpha = (unsigned char)(255 * (Playing() ? g_strength : 0));
    const Mode mode = g_game.setup.mode;
    const bool plain = mode == FEEL && !g_gothicLook;
    // code page 1250
    static const char* const levels[2][3] = { { "Easy", "Medium", "Hard" },
                                              { "\xA3"
                                                "atwa",
                                                "\x8Crednia", "Trudna" } };
    static const char* const help[2][4] = {
      { "Mouse or A/D: pick, slowly to hear it click     W or action: turn the lock     S: leave",
        "Mouse or A/D: pick, slowly to hear it click     W or action: turn the ring     S: leave",
        "Mouse or A/D: choose a tumbler     W or action: kick it, again at the top to hold it     S: leave",
        "W/S or mouse: choose a plate     A/D: push it     Hold action: start again     S at the front: leave" },
      { "Mysz lub A/D: wytrych, powoli us\xB3yszysz klik     W lub akcja: obr\xF3\xE6 zamek     S: odejd\x9F",
        "Mysz lub A/D: wytrych, powoli us\xB3yszysz klik     W lub akcja: obr\xF3\xE6 pier\x9C"
        "cie\xF1     S: odejd\x9F",
        "Mysz lub A/D: wyb\xF3r zapadki     W lub akcja: podbij, u g\xF3ry jeszcze raz, by zablokowa\xE6     S: odejd\x9F",
        "W/S lub mysz: wyb\xF3r p\xB3ytki     A/D: przesu\xF1     Przytrzymaj akcj\xEA: od nowa     S na pierwszej: odejd\x9F" }
    };
    const std::string keys = help[pl][mode];
    const int row = plain ? 6350 : 7500;
    // in a small window the text is wider than the screen: the first part gets a line of its own
    const size_t gap = keys.find("     ");
    zSTRING whole(keys.c_str());
    if (g_view->FontSize(whole) > 6000) {
      Line(row - 280, keys.substr(0, gap), zCOLOR(230, 215, 180, alpha));
      Line(row, keys.substr(gap + 5), zCOLOR(230, 215, 180, alpha));
    } else Line(row, keys, zCOLOR(230, 215, 180, alpha));
    static const char* const names[2][4] = { { "simple", "solid", "masterly", "legendary" }, { "prosty", "solidny", "mistrzowski", "legendarny" } };
    static const zCOLOR colors[4] = { zCOLOR(150, 205, 140, 255), zCOLOR(235, 200, 110, 255), zCOLOR(235, 120, 90, 255), zCOLOR(200, 130, 255, 255) };
    zCOLOR shade = colors[g_level];
    shade.alpha = alpha;
    const std::string progress = g_game.setup.stages > 1 ? "  " + std::to_string(g_game.done) + "/" + std::to_string(g_game.setup.stages) : "";
    Line(plain ? 1050 : 200, std::string(pl ? "Zamek: " : "Lock: ") + names[pl][g_level] + progress, shade);
    Line(plain ? 6650 : 7780,
         std::string(pl ? "Wytrychy: " : "Picks: ") + std::to_string(g_picks) + (pl ? "     Trudno\x9C\xE6: " : "     Difficulty: ") + levels[pl][g_difficulty],
         zCOLOR(170, 160, 140, alpha));
  }
  Hook_Render(self, edx);
}

}  // namespace ENGINE

BOOL WINAPI DllMain(HMODULE, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH && GetGameVersion() != ENGINE_VERSION) return FALSE;
  return TRUE;
}
