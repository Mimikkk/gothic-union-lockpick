// zLockpick, for Gothic, Gothic II and Archolos - picking a lock by feeling for the right angle, instead of remembering a row of "left" and "right".
//
// Only the moves are new. Everything around them stays the work of the game and its scripts:
//  - who may try at all (talent, picks, locks that only a key opens) is decided by oCMobLockable::CanOpen as before
//  - the opening is done by the original oCMobLockable::Interact with the last correct move, so that scripts, sounds, messages and
//    quests see the same as always
//  - skill, the thief's equipment and the spell that opens a part of a lock make the zone wider, as they made the combination shorter
//  - dexterity makes a pick last longer. Whoever never broke a pick in the original game does not break one here

#include <Windows.h>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>
#include "Engine.h"
#include <cstdio>
#include <string>
#include "Draw.h"
#include "Lockpick.h"

#define ZLP_VERSION "1.3.0"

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
static Difficulty g_difficulty = EASY;
static bool g_enabled = true;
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

void SetDifficulty(Difficulty d) { g_difficulty = d; }

// Gothic.ini, section [LOCKPICK]. Missing entries are added by the game
static void ReadSettings() {
  static bool done = false;
  if (done || !zoptions) return;
  done = true;
  const zSTRING section("LOCKPICK");
  g_enabled = zoptions->ReadInt(section, "Enabled", 1) != 0;
  zSTRING level = zoptions->ReadString(section, "Difficulty", "easy");
  std::string s = level.ToChar() ? level.ToChar() : "";
  for (char& c : s) c = (char)tolower((unsigned char)c);
  // medium or srednia, with or without the Polish letter in front
  g_difficulty = s.find("medium") == 0 || s.find("redni") != std::string::npos ? MEDIUM : EASY;
  g_mouseSpeed = zoptions->ReadReal(section, "MouseSpeed", 1.0f);
  const zSTRING look = zoptions->ReadString(section, "Look", "gothic");
  g_gothicLook = !(look.ToChar() && !_stricmp(look.ToChar(), "brass"));
  Log("zLockpick " ZLP_VERSION ": %s, look %s, difficulty %s, mouse speed %.2f", g_enabled ? "on" : "off", g_gothicLook ? "gothic" : "brass", g_difficulty == MEDIUM ? "medium" : "easy", g_mouseSpeed);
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
static int StepsLeft(oCMobLockable* mob, oCNpc* npc) {
  int n = mob->pickLockStr.Length();
  // without the scripts of Archolos a skill does not shorten the combination
  if (ScriptInt("PICKLOCKBONUS", -1) >= 0) {
    const int skill = npc->GetTalentSkill(5);
    if (skill == 2) n -= 2;
    if (skill == 3) n -= 4;
    if (npc->IsInInv(zSTRING("ITKE_NUGGET"), 1)) n = 0;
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

static int PicksLeft(oCNpc* npc) {
  oCItem* item = npc->IsInInv(zSTRING(kPick), 1);
  return item ? item->amount : 0;
}

static void Sound(const char* name) {
  zCSoundFX* s = zsound ? zsound->LoadSoundFX(zSTRING(name)) : nullptr;
  if (!s) return;
  zsound->PlaySound(s, 0);
  s->Release();
}

// ================================================================ one lock
static LockGame g_game;
static oCMobLockable* g_mob = nullptr;
// the keys that started the interaction have to be released first
static bool g_ready = false;
static unsigned long long g_lastStep = 0;
static float g_strength = 0;
static int g_picks = 0;
// the whole length of the combination
static int g_moves = 0;

LockGame& Game() { return g_game; }
bool Playing() { return g_mob && GetTickCount64() - g_lastStep < 150; }

// The original game does the opening. It wants a key that has just been pressed, and the right letter
static int __fastcall AlwaysToggled(void*, void*, unsigned short) { return TRUE; }

void __fastcall Interact_h(oCMobLockable*, void*, oCNpc*, int, int, int, int, int);
static auto Hook_Interact = Union::CreateHook((void*)At(0x00681FF0, 0x00723CF0), &Interact_h, Union::HookType::Hook_Detours);

static void Open(oCMobLockable* mob, oCNpc* npc) {
  static FunctionTable copy;
  void** table = copy.Of(zinput);
  table[3] = (void*)&AlwaysToggled;
  void** original = *(void***)zinput;

  const int length = mob->pickLockStr.Length();
  int at = std::clamp(Moves(mob) + StepsLeft(mob, npc) - 1, 0, length - 1);
  *(void***)zinput = table;
  // normally one move. More only if scripts want a longer combination than this plugin knows of
  for (; at < length && Locked(mob); at++) {
    SetMoves(mob, at);
    const bool left = (mob->pickLockStr.ToChar()[at] | 32) == 'l';
    Hook_Interact(mob, nullptr, npc, At(1, 0), 0, 0, left, !left);
  }
  *(void***)zinput = original;
  if (Locked(mob)) { SetMoves(mob, 0); Log("!!! the lock did not open"); }
}

// The same steps as in oCMobLockable::Interact (0x00724013 - 0x007241FC)
static void Break(oCMobLockable* mob, oCNpc* npc) {
  parser->SetInstance(zSTRING("SELF"), mob);
  const int function = parser->GetIndex(zSTRING("G_PICKLOCK"));
  if (function >= 0) parser->CallFunc(function, 0, 1);
  if (oCItem* item = npc->RemoveFromInv(zSTRING(kPick), 1)) {
    ogame->GetWorld()->RemoveVob(item);
  }
  SetMoves(mob, 0);
  if (!PicksLeft(npc)) mob->StopInteraction(npc);
}

static bool IsOurs(oCMobLockable* mob, oCNpc* npc) {
  if (!g_enabled || !npc || npc != oCNpc::player || !zinput || !parser || !Locked(mob) || mob->pickLockStr.Length() <= 0) return false;
  // the lock of a gate that opens only when a spell unlocks it (script function Spell_Logic_PickLock). With a pick the lock would be
  // open and the gate closed for good, so this one keeps the original 20 moves
  const zSTRING& name = mob->GetObjectName();
  if (name.ToChar() && !strcmp(name.ToChar(), "MG103_OPENGATE_CHEST")) return false;
  if (mob->keyInstance.Length() > 0 && npc->IsInInv(mob->keyInstance, 1)) return false;
  return mob->IsInState(npc, 0) && PicksLeft(npc) > 0;
}

void __fastcall Interact_h(oCMobLockable* mob, void* edx, oCNpc* npc, int action, int up, int down, int left, int right) {
  ReadSettings();
  const bool ours = IsOurs(mob, npc);
  // In Gothic I whoever lets go of the action key leaves the chest. A lock is left with S, as in Gothic II
  if (At(1, 0) && ours && down) return Hook_Interact(mob, edx, npc, 0, 0, 0, 0, 0);
  if (!ours || down) return Hook_Interact(mob, edx, npc, action, up, down, left, right);

  static LARGE_INTEGER before{}, frequency{};
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
  float seconds = (now.QuadPart - before.QuadPart) / (float)frequency.QuadPart;
  before = now;
  if (seconds > 0.05f || seconds < 0) seconds = 0.05f;

  const int steps = StepsLeft(mob, npc);
  const LockSetup setup = MakeSetup(g_difficulty, steps, BreakChance(npc));
  const bool again = Playing();
  if (g_mob != mob) {
    // The zone of a lock stays where it is until another lock is tried
    g_mob = mob;
    // rand() alone gives the same places after each start of the game
    g_game.NewLock(setup, (unsigned)(now.QuadPart * 2654435761u + rand()) % 10000 / 9999.0f);
    Log("lock '%s' (%s): %d steps, zone %.1f degrees at %.0f, a pick lasts %.1f s", mob->GetObjectName().ToChar() ? mob->GetObjectName().ToChar() : "",
        g_difficulty == MEDIUM ? "medium" : "easy", steps, setup.zone * 2, g_game.target, setup.endurance);
  }
  if (!again) { g_ready = false; g_strength = 0; g_game.turn = 0; g_game.stuck = false; }
  // a spell, a potion or other equipment may have changed the lock in the meantime
  g_game.setup = setup;
  g_lastStep = GetTickCount64();
  g_picks = PicksLeft(npc);
  g_moves = mob->pickLockStr.Length();
  g_strength = std::min(1.0f, g_strength + seconds * 6);

  // W and the action key turn the lock. The mouse moves the pick, or A and D (and so a gamepad as well)
  const bool pushed = up || zinput->GetState(GAME_UP) > 0.3f || zinput->GetState(GAME_ACTION) > 0.3f;
  if (!pushed) g_ready = true;
  float mx = 0, my = 0, mz = 0;
  zinput->GetMousePos(mx, my, mz);
  // in Archolos A and D are steps to the side, Q and E turn: both work here
  const float keys = std::max(zinput->GetState(GAME_RIGHT), zinput->GetState(GAME_STRAFERIGHT)) - std::max(zinput->GetState(GAME_LEFT), zinput->GetState(GAME_STRAFELEFT));
  float move = mx * 0.35f * g_mouseSpeed + keys * 60 * seconds;
  bool turning = pushed && g_ready;
  Test_Play(mob, move, turning);

  switch (g_game.Step(seconds, move, turning)) {
    case LockGame::STUCK: Sound("PICKLOCK_FAILURE"); break;
    case LockGame::BROKEN:
      Log("the pick broke, %d left", g_picks - 1);
      Break(mob, npc);
      g_game.NewPick();
      g_ready = false;
      if (!PicksLeft(npc)) g_mob = nullptr;
      return;
    case LockGame::OPEN:
      Log("open");
      Open(mob, npc);
      g_mob = nullptr;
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
  if (!Playing()) return;
  const LockPicture picture = { g_game.pick, g_game.turn, g_game.wear, g_game.stuck, g_strength, (GetTickCount() % 100000) / 1000.0f, Test_Level(LockLevel(g_moves)), ScriptInt("PICKLOCKBONUS", -1) >= 0 };
  if (!g_gothicLook || !DrawLockGothic(picture)) DrawLock(picture);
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

void __fastcall Render_h(void*, void*);
static auto Hook_Render = Union::CreateHook((void*)At(0x0063DBE0, 0x006C86A0), &Render_h, Union::HookType::Hook_Detours);
void __fastcall Render_h(void* self, void* edx) {
  ReadSettings();
  Test_OnFrame();
  static bool shown = false;
  if (screen && Playing() != shown) {
    shown = !shown;
    if (!g_view) PrepareView();
    if (shown) screen->InsertItem(g_view); else screen->RemoveItem(g_view);
  }
  if (shown) {
    g_view->ClrPrintwin();
    const bool pl = Polish();
    const unsigned char alpha = (unsigned char)(255 * g_strength);
    // code page 1250
    const char* level = g_difficulty == MEDIUM ? (pl ? "\x8Crednia" : "Medium") : (pl ? "\xA3" "atwa" : "Easy");
    Line(g_gothicLook ? 7180 : 6350, pl ? "Mysz lub A/D: wytrych     W lub akcja: obr\xF3\xE6 zamek     S: odejd\x9F" : "Mouse or A/D: pick     W or action: turn the lock     S: leave", zCOLOR(230, 215, 180, alpha));
    static const char* const names[2][4] = { { "simple", "solid", "masterly", "legendary" }, { "prosty", "solidny", "mistrzowski", "legendarny" } };
    static const zCOLOR colors[4] = { zCOLOR(150, 205, 140, 255), zCOLOR(235, 200, 110, 255), zCOLOR(235, 120, 90, 255), zCOLOR(200, 130, 255, 255) };
    const int lock = Test_Level(LockLevel(g_moves));
    zCOLOR shade = colors[lock];
    shade.alpha = alpha;
    Line(g_gothicLook ? 330 : 1050, std::string(pl ? "Zamek: " : "Lock: ") + names[pl][lock], shade);
    Line(g_gothicLook ? 7480 : 6650, std::string(pl ? "Wytrychy: " : "Picks: ") + std::to_string(g_picks) + (pl ? "     Trudno\x9C\xE6: " : "     Difficulty: ") + level, zCOLOR(170, 160, 140, alpha));
  }
  Hook_Render(self, edx);
}

} // namespace ENGINE

BOOL WINAPI DllMain(HMODULE, DWORD reason, LPVOID) {
  if (reason == DLL_PROCESS_ATTACH && GetGameVersion() != ENGINE_VERSION) return FALSE;
  return TRUE;
}
