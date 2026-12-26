// The Gothic look of the lock: a plate of forged iron with runes, painted by art\lock.py. The pictures are inside the DLL, so nothing has
// to be installed next to it. They become textures of the engine, and so they work with every renderer.
#include <Windows.h>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include "Draw.h"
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
  if (!head) { Log("!!! the picture %s is missing", name); return nullptr; }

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
  if (!fine) { Log("!!! the renderer does not take the picture %s", name); return nullptr; }
  texture->hasAlpha = TRUE;
  return texture;
}

struct Place { float x, y; };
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
    v[i].color.r = part(r); v[i].color.g = part(g); v[i].color.b = part(b); v[i].color.alpha = part(a);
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
      v[k].pos[0] = p[k].x; v[k].pos[1] = p[k].y; v[k].z = 1; v[k].uv[0] = v[k].uv[1] = 0.5f;
      const bool light = sa + sb > 0;
      v[k].color.r = light ? 255 : 0; v[k].color.g = light ? 214 : 0; v[k].color.b = light ? 150 : 0;
      v[k].color.alpha = (unsigned char)(std::clamp(fabsf(s[k]) * all, 0.0f, 1.0f) * 255);
    }
    zrenderer->DrawPolySimple(white, v, 4);
  }
}

zCTexture* g_plate = nullptr, * g_runes = nullptr, * g_cylinder = nullptr, * g_pick = nullptr, * g_wrench = nullptr, * g_plain = nullptr;

bool Ready() {
  static bool tried = false, ready = false;
  if (tried) return ready;
  tried = true;
  g_plate = MakeTexture("PLATE");
  g_runes = MakeTexture("RUNES");
  g_cylinder = MakeTexture("CYLINDER");
  g_pick = MakeTexture("PICK");
  g_wrench = MakeTexture("WRENCH");
  zSTRING white("WHITE.TGA");
  g_plain = zCTexture::Load(white, 0);
  ready = g_plate && g_runes && g_cylinder && g_pick && g_wrench && g_plain;
  if (ready) Log("the Gothic look is ready");
  return ready;
}

} // namespace

bool DrawLockGothic(const LockPicture& p) {
  if (!zrenderer || !Ready()) return false;
  if (p.strength <= 0) return true;

  const zTRnd_AlphaBlendFunc oldBlend = zrenderer->GetAlphaBlendFunc();
  const zTRnd_ZBufferCmp oldCompare = zrenderer->GetZBufferCompare();
  const int oldWrite = zrenderer->GetZBufferWriteEnabled();
  zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
  zrenderer->SetZBufferCompare(zRND_ZBUFFER_CMP_ALWAYS);
  zrenderer->SetZBufferWriteEnabled(FALSE);

  const float w = (float)zrenderer->vid_xdim, h = (float)zrenderer->vid_ydim;
  // r is the radius of the cylinder, 0.366 of the plate
  const float r = h * 0.142f, plate = r / 0.366f, s = p.strength;
  const Place c = { w * 0.5f, h * 0.465f };
  const float turn = p.turn * kHalfTurn / 180;
  // the torch flickers
  const float torch = 1.0f - 0.05f * (1 + sinf(p.time * 9.1f) * 0.6f + sinf(p.time * 15.7f) * 0.4f);

  // the world behind gets dark, darker towards the lock
  Put(g_plain, { 0, 0 }, w, h, 0, 0, 0, 0.02f, 0.012f, 0, 0.52f * s);
  Shade(g_plain, c, 0, h * 0.55f, s, [](float) { return -1.0f; }, 0.75f, 0.0f);
  // the shadow of the plate
  Put(g_plate, { c.x + r * 0.07f, c.y + r * 0.11f }, plate * 2.03f, plate * 2.03f, 0.5f, 0.5f, 0, 0, 0, 0, 0.6f * s);
  Put(g_plate, c, plate * 2, plate * 2, 0.5f, 0.5f, 0, torch, torch, torch, s);
  // the runes glow as far as the lock turns, and shiver when it is stuck
  const float glow = std::clamp(p.turn / 90, 0.0f, 1.0f) * (p.stuck ? 0.75f + 0.25f * sinf(p.time * 42) : 1.0f);
  if (glow > 0.01f) {
    zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_ADD);
    Put(g_runes, c, plate * 2, plate * 2, 0.5f, 0.5f, 0, 1, 1, 1, glow * s);
    zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
  }

  Put(g_cylinder, c, r * 2.02f, r * 2.02f, 0.5f, 0.5f, turn, torch, torch, torch, s);
  // the light on the cylinder stays where the torch is, only the metal turns below it
  Shade(g_plain, c, r * 0.30f, r * 0.98f, s, [](float a) { const float k = cosf(a + kHalfTurn / 4); return k > 0 ? 0.30f * k * k * k : 0.0f; }, 0.0f, 1.0f);
  Shade(g_plain, c, r * 0.20f, r * 0.98f, s, [](float a) { const float k = cosf(a + kHalfTurn / 4); return k < 0 ? 0.60f * k : 0.0f; }, 0.1f, 1.0f);
  // the plate throws its shadow into the hole
  Shade(g_plain, c, r * 0.90f, r * 1.0f, s, [](float a) { return -0.75f * (0.35f + 0.65f * std::max(0.0f, cosf(a + kHalfTurn / 4))); }, 0.0f, 1.0f);

  const Place hold = Turned(c, -r * 0.34f, turn), top = Turned(c, r * 0.13f, turn);
  Put(g_wrench, { hold.x + r * 0.03f, hold.y + r * 0.05f }, r * 2.3f, r * 1.15f, 70.0f / 1024, 60.0f / 512, turn, 0, 0, 0, 0.5f * s);
  Put(g_wrench, hold, r * 2.3f, r * 1.15f, 70.0f / 1024, 60.0f / 512, turn, torch, torch, torch, s);

  // the pick trembles against a stuck lock and gets hot before it breaks
  float angle = p.pick * kHalfTurn / 180;
  if (p.stuck) angle += sinf(p.time * 95) * (0.010f + 0.028f * p.wear);
  const float hot = p.stuck ? 0.25f + 0.75f * p.wear : 0.45f * p.wear, wide = r * 0.36f, length = r * 2.45f;
  Put(g_pick, { top.x + r * 0.04f, top.y + r * 0.07f }, wide, length, 0.5f, 0.012f, angle + kHalfTurn, 0, 0, 0, 0.45f * s);
  Put(g_pick, top, wide, length, 0.5f, 0.012f, angle + kHalfTurn, torch, torch * (1 - 0.55f * hot), torch * (1 - 0.75f * hot), s);

  zrenderer->SetAlphaBlendFunc(oldBlend);
  zrenderer->SetZBufferCompare(oldCompare);
  zrenderer->SetZBufferWriteEnabled(oldWrite);
  return true;
}

} // namespace ENGINE
