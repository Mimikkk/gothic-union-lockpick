// The Gothic look of the lock: four locks of forged iron, from simple to legendary, painted by cargo xtask texture. The pictures are inside the DLL, so nothing has
// to be installed next to it. They become textures of the engine, and so they work with every renderer.
#include <Windows.h>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <string>
#include "Draw.h"
#include "Lock3D.h"
#include "Lockpick.h"

namespace ENGINE {

namespace {

constexpr float kHalfTurn = 3.14159265f;

// The resources are the bytes of DXT3, the format that the game uses for its own pictures with holes: width, height, number of levels, then
// all levels. Packing them here would take a second
zCTexture* MakeTexture(const char* name) {
  HMODULE module = nullptr;
  GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)&MakeTexture, &module);
  // 10 = RT_RCDATA
  const HRSRC found = FindResourceA(module, name, MAKEINTRESOURCEA(10));
  const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
  const unsigned* head = loaded ? (const unsigned*)LockResource(loaded) : nullptr;
  if (!head) {
    Log("!!! the picture %s is missing", name);
    return nullptr;
  }

  // The same way as the engine makes its textures: a picture in memory first, then everything at once
  zCTextureConvert* memory = zrenderer->CreateTextureConvert();
  zCTexture* texture = zrenderer->CreateTexture();
  if (!memory || !texture) return nullptr;
  zCTextureInfo info;
  info.texFormat = zRND_TEX_FORMAT_DXT3;
  info.sizeX = info.refSizeX = head[0];
  info.sizeY = info.refSizeY = head[1];
  info.numMipMap = head[2];
  const char* from = (const char*)(head + 3);
  // 2 = to write
  memory->Lock(2);
  bool fine = memory->SetTextureInfo(info) != 0;
  for (int i = 0; fine && i < info.numMipMap; i++) {
    void* to = nullptr;
    int pitch = 0;
    // 16 bytes for 16 pixels
    const size_t size = (size_t)(info.sizeX >> i) * (info.sizeY >> i);
    fine = memory->GetTextureBuffer(i, to, pitch) && to;
    if (fine) memcpy(to, from, size);
    from += size;
  }
  memory->Unlock();
  // the engine must not look for a file with it, and it would wait for that file
  texture->cacheState = zRES_CACHED_IN;
  fine = fine && zCTextureExchange::CopyContents(memory, texture);
  delete memory;
  if (!fine) {
    Log("!!! the renderer does not take the picture %s", name);
    return nullptr;
  }
  texture->hasAlpha = TRUE;
  return texture;
}

struct Place {
  float x, y;
};
Place Turned(Place c, float r, float angle) { return { c.x + sinf(angle) * r, c.y - cosf(angle) * r }; }

// A picture of the size w x h with its pivot (0 to 1) in the place c, turned clockwise
void Put(zCTexture* texture, Place c, float w, float h, float px, float py, float angle, float r, float g, float b, float a) {
  const float cs = cosf(angle), sn = sinf(angle);
  static const float corner[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
  auto part = [](float f) { return (unsigned char)(std::clamp(f, 0.0f, 1.0f) * 255); };
  zTRndSimpleVertex v[4];
  for (int i = 0; i < 4; i++) {
    const float x = (corner[i][0] - px) * w, y = (corner[i][1] - py) * h;
    v[i].pos[0] = c.x + x * cs - y * sn;
    v[i].pos[1] = c.y + x * sn + y * cs;
    v[i].z = 1;
    v[i].uv[0] = corner[i][0];
    v[i].uv[1] = corner[i][1];
    v[i].color.r = part(r);
    v[i].color.g = part(g);
    v[i].color.b = part(b);
    v[i].color.alpha = part(a);
  }
  zrenderer->DrawPolySimple(texture, v, 4);
}

// a ring that shades what is below it: strength for each angle, more than 0 is light, less than 0 is shadow
template <class F> void Shade(zCTexture* white, Place c, float r0, float r1, float all, F strength, float edge0, float edge1) {
  constexpr int kParts = 64;
  for (int i = 0; i < kParts; i++) {
    const float a = i * 2 * kHalfTurn / kParts, b = (i + 1) * 2 * kHalfTurn / kParts, sa = strength(a), sb = strength(b);
    const Place p[4] = { Turned(c, r0, a), Turned(c, r1, a), Turned(c, r1, b), Turned(c, r0, b) };
    const float s[4] = { sa * edge0, sa * edge1, sb * edge1, sb * edge0 };
    zTRndSimpleVertex v[4];
    for (int k = 0; k < 4; k++) {
      v[k].pos[0] = p[k].x;
      v[k].pos[1] = p[k].y;
      v[k].z = 1;
      v[k].uv[0] = v[k].uv[1] = 0.5f;
      const bool light = sa + sb > 0;
      v[k].color.r = light ? 255 : 0;
      v[k].color.g = light ? 214 : 0;
      v[k].color.b = light ? 150 : 0;
      v[k].color.alpha = (unsigned char)(std::clamp(fabsf(s[k]) * all, 0.0f, 1.0f) * 255);
    }
    zrenderer->DrawPolySimple(white, v, 4);
  }
}

struct Lock {
  zCTexture *plate = nullptr, *plug = nullptr, *open = nullptr, *stack = nullptr;
  bool tried = false;
};
Lock g_locks[4];
zCTexture *g_pick = nullptr, *g_wrench = nullptr, *g_plain = nullptr, *g_parts = nullptr;

// what a picture covers, in units of the largest plug. The same numbers are in cargo xtask texture
constexpr float kUnit = 165;
struct Size {
  float w, h;
};
constexpr Size Covers(float w, float h) { return { w * 2.25f / kUnit, h * 2.25f / kUnit }; }
constexpr Size kPlate = Covers(512, 512), kPlug = Covers(256, 256), kPick = Covers(64, 256), kWrench = Covers(256, 128);
// the middle of the pictures of the tools, and the size of the plug in each lock
constexpr float kPickAt = -1.40f, kWrenchX = 1.0f, kWrenchY = 0.55f, kPlugSize[4] = { 0.74f, 0.86f, 0.93f, 1.0f };

bool Ready(int level, bool archolos) {
  static const char* const names[4] = { "SIMPLE", "SOLID", "MASTER", "LEGEND" };
  const std::string game = archolos ? "KM_" : "";
  static bool tried = false;
  if (!tried) {
    tried = true;
    g_pick = MakeTexture((game + "PICK").c_str());
    g_wrench = MakeTexture((game + "WRENCH").c_str());
    g_parts = MakeTexture((game + "PARTS").c_str());
    zSTRING white("WHITE.TGA");
    g_plain = zCTexture::Load(white, 0);
  }
  Lock& l = g_locks[level];
  if (!l.tried) {
    l.tried = true;
    l.plate = MakeTexture((game + names[level]).c_str());
    l.plug = MakeTexture((game + names[level] + "_PLUG").c_str());
    l.open = MakeTexture((game + names[level] + "_CASE").c_str());
    // these are the same in all games
    l.stack = MakeTexture((std::string(names[level]) + "_STACK").c_str());
    if (l.plate && l.plug && l.open && l.stack) Log("the look of the %s lock is ready%s", names[level], archolos ? ", Archolos" : "");
  }
  return l.plate && l.plug && l.open && l.stack && g_parts && g_pick && g_wrench && g_plain;
}

}  // namespace

bool DrawLockGothic(const LockPicture& p) {
  if (!zrenderer || !Ready(p.level, p.archolos)) return false;
  if (p.strength <= 0) return true;

  const zTRnd_AlphaBlendFunc oldBlend = zrenderer->GetAlphaBlendFunc();
  const zTRnd_ZBufferCmp oldCompare = zrenderer->GetZBufferCompare();
  const int oldWrite = zrenderer->GetZBufferWriteEnabled();
  zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
  zrenderer->SetZBufferCompare(zRND_ZBUFFER_CMP_ALWAYS);
  zrenderer->SetZBufferWriteEnabled(FALSE);

  const float w = (float)zrenderer->vid_xdim, h = (float)zrenderer->vid_ydim;
  // r is one unit, about the radius of the plug
  const float r = h * kUnit / 1080, s = p.strength, plug = r * kPlugSize[p.level];
  const Place c = { w * 0.5f, h * 0.47f };
  const float turn = p.turn * kHalfTurn / 180;
  const Lock& lock = g_locks[p.level];
  // the torch flickers
  const float torch = 1.0f - 0.05f * (1 + sinf(p.time * 9.1f) * 0.6f + sinf(p.time * 15.7f) * 0.4f);

  // the world behind gets dark, darker towards the lock
  Put(g_plain, { 0, 0 }, w, h, 0, 0, 0, 0.02f, 0.012f, 0, 0.52f * s);
  Shade(g_plain, c, 0, h * 0.58f, s, [](float) { return -1.0f; }, 0.70f, 0.0f);
  // the shadow of the plate
  Put(lock.plate, { c.x + r * 0.05f, c.y + r * 0.08f }, r * kPlate.w, r * kPlate.h, 0.5f, 0.5f, 0, 0, 0, 0, 0.6f * s);
  Put(lock.plate, c, r * kPlate.w, r * kPlate.h, 0.5f, 0.5f, 0, torch, torch, torch, s);

  Put(lock.plug, c, r * kPlug.w, r * kPlug.h, 0.5f, 0.5f, turn, torch, torch, torch, s);
  // the light on the plug stays where the torch is, only the metal turns below it
  Shade(
      g_plain, c, plug * 0.30f, plug * 0.98f, s,
      [](float a) {
        const float k = cosf(a + kHalfTurn / 4);
        return k > 0 ? 0.10f * k * k * k : 0.0f;
      },
      0.0f, 1.0f);
  Shade(
      g_plain, c, plug * 0.20f, plug * 0.98f, s,
      [](float a) {
        const float k = cosf(a + kHalfTurn / 4);
        return k < 0 ? 0.35f * k : 0.0f;
      },
      0.1f, 1.0f);
  // the plate throws its shadow into the hole
  Shade(g_plain, c, plug * 0.90f, plug * 1.0f, s, [](float a) { return -0.75f * (0.35f + 0.65f * std::max(0.0f, cosf(a + kHalfTurn / 4))); }, 0.0f, 1.0f);

  // the wrench sits in the keyhole and turns with the plug
  const float wx = 0.5f - kWrenchX / kWrench.w, wy = 0.5f - kWrenchY / kWrench.h;
  Put(g_wrench, { c.x + r * 0.04f, c.y + r * 0.06f }, r * kWrench.w, r * kWrench.h, wx, wy, turn, 0, 0, 0, 0.5f * s);
  Put(g_wrench, c, r * kWrench.w, r * kWrench.h, wx, wy, turn, torch, torch, torch, s);

  // the pick trembles against a stuck lock and gets hot before it breaks
  const Place top = Turned(c, r * 0.12f, turn);
  float angle = p.pick * kHalfTurn / 180;
  if (p.stuck) angle += sinf(p.time * 95) * (0.010f + 0.028f * p.wear);
  const float hot = p.stuck ? 0.25f + 0.75f * p.wear : 0.45f * p.wear, py = 0.5f + (-0.12f - kPickAt) / kPick.h;
  Put(g_pick, { top.x + r * 0.04f, top.y + r * 0.07f }, r * kPick.w, r * kPick.h, 0.5f, py, angle, 0, 0, 0, 0.45f * s);
  Put(g_pick, top, r * kPick.w, r * kPick.h, 0.5f, py, angle, torch, torch * (1 - 0.55f * hot), torch * (1 - 0.75f * hot), s);

  zrenderer->SetAlphaBlendFunc(oldBlend);
  zrenderer->SetZBufferCompare(oldCompare);
  zrenderer->SetZBufferWriteEnabled(oldWrite);
  return true;
}

namespace {
struct GameCanvas : lock3d::Canvas {
  zCTexture* pictures[lock3d::kPictures];
  bool adding = false;
  void Polygon(lock3d::Picture picture, bool add, const lock3d::Vertex* p, int n) override {
    if (add != adding) {
      adding = add;
      zrenderer->SetAlphaBlendFunc(add ? zRND_ALPHA_FUNC_ADD : zRND_ALPHA_FUNC_BLEND);
    }
    auto part = [](float f) { return (unsigned char)(std::clamp(f, 0.0f, 1.0f) * 255); };
    zTRndSimpleVertex v[8];
    for (int i = 0; i < n; i++) {
      v[i].pos[0] = p[i].x;
      v[i].pos[1] = p[i].y;
      v[i].z = 1;
      v[i].uv[0] = p[i].u;
      v[i].uv[1] = p[i].v;
      v[i].color.r = part(p[i].r);
      v[i].color.g = part(p[i].g);
      v[i].color.b = part(p[i].b);
      v[i].color.alpha = part(p[i].a);
    }
    zrenderer->DrawPolySimple(pictures[picture], v, n);
  }
};
}

bool DrawLock3D(lock3d::Lock& lock, const LockGame& game, int level, int side, float strength, bool archolos) {
  if (!zrenderer || !Ready(level, archolos)) return false;
  const zTRnd_AlphaBlendFunc oldBlend = zrenderer->GetAlphaBlendFunc();
  const zTRnd_ZBufferCmp oldCompare = zrenderer->GetZBufferCompare();
  const int oldWrite = zrenderer->GetZBufferWriteEnabled();
  zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
  zrenderer->SetZBufferCompare(zRND_ZBUFFER_CMP_ALWAYS);
  zrenderer->SetZBufferWriteEnabled(FALSE);
  GameCanvas canvas;
  canvas.pictures[lock3d::PLATE] = g_locks[level].plate;
  canvas.pictures[lock3d::PLUG] = g_locks[level].plug;
  canvas.pictures[lock3d::CASE] = g_locks[level].open;
  canvas.pictures[lock3d::STACK] = g_locks[level].stack;
  canvas.pictures[lock3d::PARTS] = g_parts;
  canvas.pictures[lock3d::PICK] = g_pick;
  canvas.pictures[lock3d::WRENCH] = g_wrench;
  canvas.pictures[lock3d::PLAIN] = g_plain;
  lock.Draw(canvas, game, level, side, strength, (float)zrenderer->vid_xdim, (float)zrenderer->vid_ydim);
  zrenderer->SetAlphaBlendFunc(oldBlend);
  zrenderer->SetZBufferCompare(oldCompare);
  zrenderer->SetZBufferWriteEnabled(oldWrite);
  return true;
}

}  // namespace ENGINE
