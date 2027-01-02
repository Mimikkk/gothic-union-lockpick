#include <Windows.h>
#include <Union/Hook.h>
#include <ZenGin/zGothicAPI.h>
#include "Engine.h"
#include <cmath>
#include "Draw.h"

namespace ENGINE {

namespace {

struct Point {
  float x, y;
};
struct Color {
  float r, g, b, a;
};

constexpr float kPi = 3.14159265f;
float g_strength = 1;
zCTexture* g_white = nullptr;

Color Mix(const Color& a, const Color& b, float t) { return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t }; }
Color Light(const Color& c, float f) { return { c.r * f, c.g * f, c.b * f, c.a }; }
Color Clear(Color c) {
  c.a = 0;
  return c;
}

void Polygon(const Point* p, const Color* c, int n) {
  zTRndSimpleVertex v[4];
  for (int i = 0; i < n; i++) {
    auto part = [](float f) { return (unsigned char)(f <= 0 ? 0 : f >= 1 ? 255 : f * 255); };
    v[i].pos[0] = p[i].x;
    v[i].pos[1] = p[i].y;
    v[i].z = 1;
    v[i].uv[0] = v[i].uv[1] = 0.5f;
    v[i].color.r = part(c[i].r);
    v[i].color.g = part(c[i].g);
    v[i].color.b = part(c[i].b);
    v[i].color.alpha = part(c[i].a * g_strength);
  }
  zrenderer->DrawPolySimple(g_white, v, n);
}
void Quad(Point a, Point b, Point c, Point d, const Color& ca, const Color& cb, const Color& cc, const Color& cd) {
  const Point p[4] = { a, b, c, d };
  const Color k[4] = { ca, cb, cc, cd };
  Polygon(p, k, 4);
}

Point At(Point c, float r, float angle) { return { c.x + sinf(angle) * r, c.y - cosf(angle) * r }; }

// color: function of the angle (0 = up, clockwise) for the inner and for the outer edge
template <class In, class Out> void Ring(Point c, float r0, float r1, In in, Out out, int parts = 72) {
  for (int i = 0; i < parts; i++) {
    const float a = i * 2 * kPi / parts, b = (i + 1) * 2 * kPi / parts;
    Quad(At(c, r0, a), At(c, r1, a), At(c, r1, b), At(c, r0, b), in(a), out(a), out(b), in(b));
  }
}
template <class In, class Out> void Disc(Point c, float r, In in, Out out) {
  Ring(c, 0, r, in, out);
  // a soft edge of 1.5 pixels
  Ring(c, r, r + 1.5f, out, [&](float a) { return Clear(out(a)); });
}

// a rod between two points, bright in the middle like round metal
void Rod(Point a, Point b, float wa, float wb, const Color& color) {
  const float dx = b.x - a.x, dy = b.y - a.y, length = sqrtf(dx * dx + dy * dy);
  if (length < 0.01f) return;
  const Point n = { -dy / length, dx / length };
  auto side = [&](Point p, float w) { return Point{ p.x + n.x * w, p.y + n.y * w }; };
  const Color dark = Light(color, 0.30f), bright = Light(color, 1.25f), mid = Light(color, 0.75f);
  Quad(side(a, -wa - 1.5f), side(b, -wb - 1.5f), side(b, -wb), side(a, -wa), Clear(dark), Clear(dark), dark, dark);
  Quad(side(a, -wa), side(b, -wb), side(b, -wb * 0.25f), side(a, -wa * 0.25f), dark, dark, bright, bright);
  Quad(side(a, -wa * 0.25f), side(b, -wb * 0.25f), side(b, wb), side(a, wa), bright, bright, mid, mid);
  Quad(side(a, wa), side(b, wb), side(b, wb + 1.5f), side(a, wa + 1.5f), mid, mid, Clear(dark), Clear(dark));
}

}  // namespace

void DrawLock(const LockPicture& p) {
  if (!zrenderer || p.strength <= 0) return;
  if (!g_white) {
    zSTRING name("WHITE.TGA");
    g_white = zCTexture::Load(name, 0);
  }
  if (!g_white) return;
  g_strength = p.strength;

  const zTRnd_AlphaBlendFunc oldBlend = zrenderer->GetAlphaBlendFunc();
  const zTRnd_ZBufferCmp oldCompare = zrenderer->GetZBufferCompare();
  const int oldWrite = zrenderer->GetZBufferWriteEnabled();
  zrenderer->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
  zrenderer->SetZBufferCompare(zRND_ZBUFFER_CMP_ALWAYS);
  zrenderer->SetZBufferWriteEnabled(FALSE);

  const float w = (float)zrenderer->vid_xdim, h = (float)zrenderer->vid_ydim, r = h * 0.15f;
  const Point c = { w * 0.5f, h * 0.46f };
  const float turn = p.turn * kPi / 180;

  // the world behind gets darker
  const Color night = { 0, 0, 0, 0.42f };
  Quad({ 0, 0 }, { w, 0 }, { w, h }, { 0, h }, night, night, night, night);
  Ring(c, r * 1.45f, r * 2.3f, [](float) { return Color{ 0, 0, 0, 0.55f }; }, [](float) { return Color{ 0, 0, 0, 0 }; });

  // the plate of iron. The light comes from the top left
  auto lit = [](float a) { return 0.5f + 0.5f * cosf(a + kPi / 4); };
  const Color iron = { 0.27f, 0.26f, 0.25f, 1 }, brass = { 0.62f, 0.47f, 0.24f, 1 }, steel = { 0.66f, 0.67f, 0.70f, 1 };
  Disc(c, r * 1.45f, [&](float) { return Light(iron, 0.95f); }, [&](float a) { return Light(iron, 0.55f + 0.5f * lit(a)); });
  Ring(c, r * 1.36f, r * 1.45f, [&](float a) { return Light(iron, 0.7f + 1.3f * lit(a)); }, [&](float a) { return Light(iron, 0.35f + 0.6f * lit(a)); });
  for (int i = 0; i < 6; i++) {
    const Point n = At(c, r * 1.21f, (i + 0.5f) * kPi / 3);
    Disc(n, r * 0.062f, [&](float) { return Light(iron, 1.9f); }, [&](float a) { return Light(iron, 0.4f + 1.2f * lit(a)); });
  }
  // the gap around the cylinder, and the cylinder with its turned grooves
  Ring(c, r, r * 1.06f, [](float) { return Color{ 0, 0, 0, 1 }; }, [&](float a) { return Light(iron, 0.3f + 0.6f * (1 - lit(a))); });
  auto sheen = [&](float a) {
    const float s = cosf(2 * (a + kPi / 4));
    return 0.72f + 0.42f * s * s * s;
  };
  Disc(c, r, [&](float a) { return Light(brass, 0.55f + 0.3f * sheen(a)); }, [&](float a) { return Light(brass, sheen(a)); });
  for (float g : { 0.93f, 0.72f, 0.52f }) {
    Ring(c, r * g, r * (g + 0.012f), [&](float a) { return Light(brass, 0.45f * sheen(a)); }, [&](float a) { return Light(brass, 1.25f * sheen(a)); });
  }
  // a notch shows how far the cylinder has been turned
  Rod(At(c, r * 0.80f, turn), At(c, r * 0.91f, turn), r * 0.02f, r * 0.02f, Light(brass, 0.45f));

  // the keyhole turns with the cylinder
  const Color hole = { 0.03f, 0.025f, 0.02f, 1 }, rim = Light(brass, 0.42f);
  const Point top = At(c, r * 0.13f, turn), bottom = At(c, -r * 0.42f, turn);
  auto slot = [&](float more, const Color& k) {
    Disc(top, r * 0.17f + more, [&](float) { return k; }, [&](float) { return k; });
    const float sx = cosf(turn), sy = sinf(turn), a = r * 0.075f + more, b = r * 0.13f + more;
    const Point low = At(c, -r * 0.42f - more, turn);
    Quad({ top.x - sx * a, top.y - sy * a }, { top.x + sx * a, top.y + sy * a }, { low.x + sx * b, low.y + sy * b }, { low.x - sx * b, low.y - sy * b }, k, k,
         k, k);
  };
  slot(r * 0.03f, rim);
  slot(0, hole);

  // the tension tool sits at the bottom of the keyhole and turns the cylinder
  const Point hold = At(c, -r * 0.33f, turn), knee = At(c, -r * 1.02f, turn - 0.10f), end = At(knee, r * 1.15f, turn + kPi * 0.62f);
  Rod({ knee.x + 4, knee.y + 6 }, { end.x + 4, end.y + 6 }, r * 0.045f, r * 0.05f, { 0, 0, 0, 0.35f });
  Rod(hold, knee, r * 0.035f, r * 0.045f, Light(steel, 0.8f));
  Rod(knee, end, r * 0.045f, r * 0.05f, Light(steel, 0.8f));
  Disc(knee, r * 0.045f, [&](float) { return Light(steel, 0.9f); }, [&](float) { return Light(steel, 0.5f); });

  // the pick: its tip stays in the keyhole. A worn pick trembles more and gets a red glow
  float tremble = 0;
  if (p.stuck) tremble = sinf(p.time * 95) * (0.012f + 0.03f * p.wear);
  const float angle = p.pick * kPi / 180 + tremble;
  const Point tip = At(top, r * 0.02f, angle), neck = At(top, r * 1.15f, angle), grip = At(top, r * 1.30f, angle), last = At(top, r * 2.05f, angle);
  const Color worn = Mix(steel, { 0.85f, 0.30f, 0.16f, 1 }, p.stuck ? 0.25f + 0.6f * p.wear : 0.35f * p.wear), leather = { 0.34f, 0.20f, 0.11f, 1 };
  Rod({ tip.x + 5, tip.y + 8 }, { last.x + 5, last.y + 8 }, r * 0.03f, r * 0.07f, { 0, 0, 0, 0.35f });
  Rod(tip, neck, r * 0.018f, r * 0.034f, worn);
  Rod(neck, grip, r * 0.034f, r * 0.062f, Light(brass, 0.9f));
  Rod(grip, last, r * 0.062f, r * 0.074f, leather);
  Disc(last, r * 0.074f, [&](float) { return Light(leather, 1.2f); }, [&](float a) { return Light(leather, 0.4f + 0.7f * lit(a)); });
  for (float g : { 1.42f, 1.66f, 1.90f }) Rod(At(top, r * g, angle), At(top, r * (g + 0.03f), angle), r * 0.070f, r * 0.070f, Light(brass, 0.8f));

  zrenderer->SetAlphaBlendFunc(oldBlend);
  zrenderer->SetZBufferCompare(oldCompare);
  zrenderer->SetZBufferWriteEnabled(oldWrite);
}

}  // namespace ENGINE
