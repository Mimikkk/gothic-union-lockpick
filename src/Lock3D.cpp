#include "Lock3D.h"
#include <cmath>

namespace lock3d {

namespace {

constexpr float kPi = 3.14159265f;
struct V3 {
  float x, y, z;
};
V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
V3 operator*(V3 a, float f) { return { a.x * f, a.y * f, a.z * f }; }
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Unit(V3 a) {
  const float l = sqrtf(Dot(a, a));
  return l > 0 ? a * (1 / l) : a;
}
float Mix(float a, float b, float t) { return a + (b - a) * t; }
float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3 - 2 * t);
}

struct Color {
  float r, g, b;
};
Color operator*(Color c, float f) { return { c.r * f, c.g * f, c.b * f }; }
Color operator*(Color a, Color b) { return { a.r * b.r, a.g * b.g, a.b * b.b }; }

// x to the right, y down, z towards the player. One unit is the radius of the largest plug, the front of the plate is z = 0
constexpr float kEye = 8.0f;
const V3 kTorch = { -2.9f, -3.3f, 3.6f };
constexpr Color kFire = { 1.0f, 0.88f, 0.70f };

// what a picture covers, in units. The same numbers are in cargo xtask texture
constexpr float kPlateSize = 512 * 2.25f / 165, kPlugSize = 256 * 2.25f / 165;
constexpr float kPickWide = 64 * 2.25f / 165, kPickHigh = 256 * 2.25f / 165, kPickAt = -1.40f;
constexpr float kWrenchWide = 256 * 2.25f / 165, kWrenchHigh = 128 * 2.25f / 165, kWrenchX = 1.0f, kWrenchY = 0.55f;
constexpr float kHole[4] = { 0.74f, 0.86f, 0.93f, 1.0f };

struct Corner {
  V3 p;
  float u, v;
  Color c;
  float a;
};

struct Painter {
  Canvas& canvas;
  float cx, cy, scale, strength;
  float cosY, sinY, cosX, sinX;
  V3 eye, torch;
  float flicker = 1;
  // things in the lock are only seen through this hole of the plate
  bool clip = false;
  std::vector<Vertex> hole;

  Painter(Canvas& c, float x, float y, float s, float all, float yaw, float pitch) : canvas(c), cx(x), cy(y), scale(s), strength(all) {
    cosY = cosf(yaw);
    sinY = sinf(yaw);
    cosX = cosf(pitch);
    sinX = sinf(pitch);
    eye = Back({ 0, 0, kEye });
    // the torch belongs to the room: the light wanders over the metal when the lock tilts
    torch = Back(kTorch);
  }
  V3 Turn(V3 p) const {
    const V3 a = { p.x * cosY + p.z * sinY, p.y, -p.x * sinY + p.z * cosY };
    return { a.x, a.y * cosX + a.z * sinX, -a.y * sinX + a.z * cosX };
  }
  V3 Back(V3 p) const {
    const V3 a = { p.x, p.y * cosX - p.z * sinX, p.y * sinX + p.z * cosX };
    return { a.x * cosY - a.z * sinY, a.y, a.x * sinY + a.z * cosY };
  }
  Vertex Project(const Corner& c) const {
    const V3 p = Turn(c.p);
    const float s = scale * kEye / (kEye - p.z);
    return { cx + p.x * s, cy + p.y * s, c.u, c.v, c.c.r, c.c.g, c.c.b, c.a * strength };
  }
  // how bright metal is at this place. shiny: 0 to 1
  float Light(V3 p, V3 normal, float shiny, float power = 14) const {
    const V3 to = torch - p, l = Unit(to), h = Unit(l + Unit(eye - p));
    const float near = 26.0f / (Dot(to, to) + 4), lam = std::max(0.0f, Dot(normal, l)), spec = powf(std::max(0.0f, Dot(normal, h)), power);
    return (0.27f + 1.30f * lam * near + 1.15f * shiny * spec * near) * flicker;
  }
  void Hole(float radius) {
    hole.clear();
    for (int i = 0; i < 40; i++) {
      const float a = i * 2 * kPi / 40;
      hole.push_back(Project({ { sinf(a) * radius, -cosf(a) * radius, 0 }, 0, 0, {}, 1 }));
    }
  }
  void Window(float w, float h) {
    hole.clear();
    for (const V3 at : { V3{ -w, -h, 0 }, V3{ w, -h, 0 }, V3{ w, h, 0 }, V3{ -w, h, 0 } }) hole.push_back(Project({ at, 0, 0, {}, 1 }));
  }
  void Out(Picture picture, bool add, const Vertex* v, int n) {
    // turned away or too small
    if (!clip) {
      canvas.Polygon(picture, add, v, n);
      return;
    }
    Vertex a[56], b[56];
    int have = n;
    bool inside = true;
    std::copy(v, v + n, a);
    const int m = (int)hole.size();
    auto side = [&](const Vertex& e, const Vertex& f, const Vertex& p) { return (f.x - e.x) * (p.y - e.y) - (f.y - e.y) * (p.x - e.x); };
    for (int i = 0; i < m && have > 2; i++) {
      const Vertex &e = hole[i], &f = hole[(i + 1) % m];
      bool all = true;
      for (int k = 0; k < have; k++) all = all && side(e, f, a[k]) >= 0;
      if (all) continue;
      inside = false;
      int count = 0;
      for (int k = 0; k < have; k++) {
        const Vertex &p = a[k], &q = a[(k + 1) % have];
        const float sp = side(e, f, p), sq = side(e, f, q);
        if (sp >= 0) b[count++] = p;
        if ((sp >= 0) != (sq >= 0)) {
          const float t = sp / (sp - sq);
          Vertex x;
          for (int z = 0; z < 8; z++) (&x.x)[z] = Mix((&p.x)[z], (&q.x)[z], t);
          b[count++] = x;
        }
      }
      have = std::min(count, 54);
      std::copy(b, b + have, a);
    }
    if (inside) {
      canvas.Polygon(picture, add, v, n);
      return;
    }
    // the renderer of the game takes a few corners at once
    for (int k = 1; k + 1 < have; k += 5) {
      Vertex part[8];
      int count = 0;
      part[count++] = a[0];
      for (int q = k; q < have && q <= k + 5; q++) part[count++] = a[q];
      if (count > 2) canvas.Polygon(picture, add, part, count);
    }
  }
  // Colors above 1 are brighter than the picture: what is too much for one polygon comes on top as light
  void Poly(Picture picture, const Corner* c, int n) {
    Vertex v[8];
    float most = 0;
    for (int i = 0; i < n; i++) {
      v[i] = Project(c[i]);
      most = std::max({ most, v[i].r, v[i].g, v[i].b });
    }
    if (most <= 1.02f) {
      Out(picture, false, v, n);
      return;
    }
    Vertex base[8], more[8];
    for (int i = 0; i < n; i++) {
      base[i] = more[i] = v[i];
      for (int k = 4; k < 7; k++) {
        float &b = (&base[i].x)[k], &m = (&more[i].x)[k];
        m = std::clamp(b - 1, 0.0f, 1.0f);
        b = std::min(b, 1.0f);
      }
    }
    Out(picture, false, base, n);
    Out(picture, true, more, n);
  }
  void Quad(Picture picture, const Corner& a, const Corner& b, const Corner& c, const Corner& d) {
    const Corner q[4] = { a, b, c, d };
    Poly(picture, q, 4);
  }
  bool Faces(V3 p, V3 normal) const { return Dot(normal, eye - p) > 0; }
};

// ================================================================ parts
// The picture of the plate, several times behind each other: this gives every outline its thickness, scrolls and all
void Plate(Painter& p, Picture picture, float thick) {
  constexpr int kLayers = 9, kGrid = 10;
  const float half = kPlateSize / 2;
  for (int l = 0; l < kLayers; l++) {
    const float z = -thick * (1 - l / (float)kLayers), dark = 0.10f + 0.34f * l / kLayers;
    const int grid = 3;
    for (int y = 0; y < grid; y++)
      for (int x = 0; x < grid; x++) {
        auto corner = [&](int i, int k) {
          const float u = i / (float)grid, v = k / (float)grid;
          return Corner{ { (u * 2 - 1) * half, (v * 2 - 1) * half, z }, u, v, kFire * (dark * p.flicker), 1 };
        };
        p.Quad(picture, corner(x, y), corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1));
      }
  }
  for (int y = 0; y < kGrid; y++)
    for (int x = 0; x < kGrid; x++) {
      auto corner = [&](int i, int k) {
        const float u = i / (float)kGrid, v = k / (float)kGrid;
        const V3 at = { (u * 2 - 1) * half, (v * 2 - 1) * half, 0 };
        return Corner{ at, u, v, kFire * p.Light(at, { 0, 0, 1 }, 1.0f, 10), 1 };
      };
      p.Quad(picture, corner(x, y), corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1));
    }
}

// a soft shadow or light in the shape of a ring
template <class F> void Glow(Painter& p, float r0, float r1, float z, Color c, bool, F strength, float edge0, float edge1, int parts = 40) {
  for (int i = 0; i < parts; i++) {
    const float a = i * 2 * kPi / parts, b = (i + 1) * 2 * kPi / parts, sa = strength(a), sb = strength(b);
    if (sa <= 0 && sb <= 0) continue;
    auto at = [&](float r, float w, float s) { return Corner{ { sinf(w) * r, -cosf(w) * r, z }, 0.5f, 0.5f, c, std::clamp(s, 0.0f, 1.0f) }; };
    p.Quad(PLAIN, at(r0, a, sa * edge0), at(r1, a, sa * edge1), at(r1, b, sb * edge1), at(r0, b, sb * edge0));
  }
}

// A ring of metal with bevelled edges, cut out of the picture of the plug and turned by an angle. r0 = 0: a disc
// bottom and inside: how far its outer and its inner wall reach down, no further than to what lies next to it
void Ring(Painter& p, float r0, float r1, float top, float bottom, float inside, float turn, Color tint, float shiny, int parts = 44) {
  const float bevel = std::min(0.030f, (r1 - r0) * 0.22f);
  auto picture = [&](float r, float a, float& u, float& v) {
    u = 0.5f + sinf(a - turn) * r / kPlugSize;
    v = 0.5f - cosf(a - turn) * r / kPlugSize;
  };
  auto corner = [&](float r, float a, float z, V3 n) {
    Corner c;
    c.p = { sinf(a) * r, -cosf(a) * r, z };
    // the walls show the metal next to the edge
    picture(std::clamp(r, r0 + bevel, r1 - bevel * 1.5f), a, c.u, c.v);
    c.c = tint * kFire * (p.Light(c.p, n, shiny) * 1.55f);
    c.a = 1;
    return c;
  };
  auto out = [](float a, float side, float up) { return Unit(V3{ sinf(a) * side, -cosf(a) * side, up }); };
  for (int pass = 0; pass < 3; pass++)
    for (int i = 0; i < parts; i++) {
      const float a = i * 2 * kPi / parts, b = (i + 1) * 2 * kPi / parts, m = (a + b) / 2;
      if (pass == 0) {
        // the inner wall
        if (r0 > 0 && inside < top - bevel && p.Faces({ sinf(m) * r0, -cosf(m) * r0, top }, out(m, -1, 0))) {
          Corner q[4] = { corner(r0, a, top - bevel, out(a, -1, 0)), corner(r0, b, top - bevel, out(b, -1, 0)), corner(r0, b, inside, out(b, -1, 0)),
                          corner(r0, a, inside, out(a, -1, 0)) };
          q[2].c = q[2].c * 0.35f;
          q[3].c = q[3].c * 0.35f;
          p.Poly(PLUG, q, 4);
        }
        // the outer wall, dark towards the bottom
        if (bottom >= top - bevel || !p.Faces({ sinf(m) * r1, -cosf(m) * r1, top }, out(m, 1, 0))) continue;
        Corner q[4] = { corner(r1, a, top - bevel, out(a, 1, 0)), corner(r1, b, top - bevel, out(b, 1, 0)), corner(r1, b, bottom, out(b, 1, 0)),
                        corner(r1, a, bottom, out(a, 1, 0)) };
        q[2].c = q[2].c * 0.25f;
        q[3].c = q[3].c * 0.25f;
        p.Poly(PLUG, q, 4);
      } else if (pass == 1) {
        p.Quad(PLUG, corner(r1, a, top - bevel, out(a, 1, 0.8f)), corner(r1, b, top - bevel, out(b, 1, 0.8f)), corner(r1 - bevel, b, top, out(b, 0.5f, 1)),
               corner(r1 - bevel, a, top, out(a, 0.5f, 1)));
        if (r0 > 0)
          p.Quad(PLUG, corner(r0 + bevel, a, top, out(a, -0.5f, 1)), corner(r0 + bevel, b, top, out(b, -0.5f, 1)), corner(r0, b, top - bevel, out(b, -1, 0.8f)),
                 corner(r0, a, top - bevel, out(a, -1, 0.8f)));
      } else {
        const float in = r0 > 0 ? r0 + bevel : 0, edge = r1 - bevel;
        if (in > 0)
          p.Quad(PLUG, corner(in, a, top, { 0, 0, 1 }), corner(edge, a, top, { 0, 0, 1 }), corner(edge, b, top, { 0, 0, 1 }), corner(in, b, top, { 0, 0, 1 }));
        else {
          const float middle = edge * 0.5f;
          p.Quad(PLUG, corner(middle, a, top, { 0, 0, 1 }), corner(edge, a, top, { 0, 0, 1 }), corner(edge, b, top, { 0, 0, 1 }),
                 corner(middle, b, top, { 0, 0, 1 }));
          const Corner q[3] = { corner(0, a, top, { 0, 0, 1 }), corner(middle, a, top, { 0, 0, 1 }), corner(middle, b, top, { 0, 0, 1 }) };
          p.Poly(PLUG, q, 3);
        }
      }
    }
}

// the wall and the ground of the hole in the plate
void Well(Painter& p, float r, float depth, Color ground) {
  constexpr int kParts = 40;
  for (int i = 0; i < kParts; i++) {
    const float a = i * 2 * kPi / kParts, b = (i + 1) * 2 * kPi / kParts, m = (a + b) / 2;
    auto at = [&](float w, float k, float z, Color c) { return Corner{ { sinf(w) * r * k, -cosf(w) * r * k, z }, 0.5f, 0.5f, c, 1 }; };
    const Corner q[3] = { at(a, 0, -depth, ground), at(a, 1, -depth, ground * 0.35f), at(b, 1, -depth, ground * 0.35f) };
    p.Poly(PLAIN, q, 3);
    const V3 in = { -sinf(m), cosf(m), 0 };
    if (!p.Faces({ sinf(m) * r, -cosf(m) * r, 0 }, in)) continue;
    auto lit = [&](float w, float z, float dark) {
      const V3 at1 = { sinf(w) * r, -cosf(w) * r, z };
      return Color{ 0.26f, 0.23f, 0.20f } * (p.Light(at1, { -sinf(w), cosf(w), 0 }, 0.6f) * dark);
    };
    p.Quad(PLAIN, at(a, 1, 0, lit(a, 0, 1)), at(b, 1, 0, lit(b, 0, 1)), at(b, 1, -depth, lit(b, -depth, 0.2f)), at(a, 1, -depth, lit(a, -depth, 0.2f)));
  }
}

// The pick as a bent strip: from its tip to the eye at its end. from and to: the part of its length, 0 to 1
struct Rod {
  V3 tip;
  float angle, rise, bend, from = 0, to = 1;
};
constexpr float kRodLength = 2.62f;
// shorter than it is painted: upright it would reach over the edge of the screen
constexpr float kShort = 0.84f;
void DrawRod(Painter& p, const Rod& r, bool shadow, Color c, float alpha) {
  constexpr int kParts = 10;
  const V3 along = { sinf(r.angle), -cosf(r.angle), 0 }, across = { cosf(r.angle), sinf(r.angle), 0 };
  auto corner = [&](int i, float side) {
    const float t = Mix(r.from, r.to, i / (float)kParts), s = t * kRodLength, w = kPickWide * 0.30f;
    // the bend is strongest near the tip, the hand holds the other end
    const float b = r.bend * sinf(t * kPi) * (1 - t);
    V3 at = r.tip + along * (s * kShort) + across * (side * w + b);
    at.z += r.rise * t;
    const float v = 0.5f + (-0.12f - s + 0.085f - kPickAt) / kPickHigh;
    Corner k{ at, 0.5f + side * 0.30f, v, c, alpha };
    if (shadow) {
      const float up = std::max(0.0f, at.z) + 0.02f;
      k.p = { at.x + up * 0.42f, at.y + up * 0.50f, 0.01f };
      k.a = alpha * (0.62f - 0.40f * std::min(1.0f, up));
    }
    // round metal: the light comes from the upper left
    else
      k.c = c * kFire * (p.Light(at, Unit(V3{ 0, 0, 1 } + across * (side * 0.8f)), 0.9f, 20) * 1.35f);
    return k;
  };
  for (int i = 0; i < kParts; i++) p.Quad(PICK, corner(i, -1), corner(i, 1), corner(i + 1, 1), corner(i + 1, -1));
}

void Wrench(Painter& p, float turn, float z, bool shadow, float shift) {
  constexpr int kX = 8;
  const float cs = cosf(turn), sn = sinf(turn);
  auto corner = [&](int i, int k) {
    const float u = 0.19f + 0.81f * i / kX, v = (float)k;
    const float x = kWrenchX + (u - 0.5f) * kWrenchWide, y = kWrenchY + (v - 0.5f) * kWrenchHigh;
    V3 at = { x * cs - y * sn, x * sn + y * cs + shift, z + 0.42f * std::max(0.0f, x) / 2 };
    Corner c{ at, u, v, {}, 1 };
    if (shadow) {
      c.p = { at.x + at.z * 0.42f, at.y + at.z * 0.50f, 0.01f };
      c.c = { 0, 0, 0 };
      c.a = 0.5f;
    } else c.c = kFire * (p.Light(at, { 0, 0, 1 }, 0.8f) * 1.15f);
    return c;
  };
  for (int i = 0; i < kX; i++) p.Quad(WRENCH, corner(i, 0), corner(i + 1, 0), corner(i + 1, 1), corner(i, 1));
}

// the window of the plates for tumblers and slats: half of its width and height. The same numbers are in tools\paint.cpp
constexpr float kWindow[4][2] = { { 1.04f, 1.00f }, { 1.08f, 1.00f }, { 1.06f, 1.02f }, { 1.02f, 0.94f } };
// where the parts lie in their picture (tools\paint.cpp), in pixels
struct Part {
  float x, y, w, h;
};
constexpr float kPartPixels = 146, kPartSheet = 512;
constexpr Part kRail = { 0, 64, 384, 64 }, kBack = { 0, 128, 256, 256 }, kTumbler = { 384, 0, 80, 256 }, kLeaf = { 464, 0, 48, 256 },
               kPin = { 256, 128, 64, 64 }, kCatch = { 320, 128, 64, 64 };

// A flat part with some thickness, and its shadow. drop: how high it lies above what is behind it
void Piece(Painter& p, const Part& part, V3 at, float sx, float sy, float thick, Color tint, float shiny, float drop, bool shadow, float angle = 0) {
  const float hx = part.w / kPartPixels / 2 * sx, hy = part.h / kPartPixels / 2 * sy, cs = cosf(angle), sn = sinf(angle);
  // half a pixel stays away from the neighbour
  auto corner = [&](float a, float b, float dx, float dy, float z, Color c, float alpha) {
    const float x = a * hx, y = b * hy;
    return Corner{ { at.x + x * cs - y * sn + dx, at.y + x * sn + y * cs + dy, z },
                   (part.x + 0.5f + (a + 1) / 2 * (part.w - 1)) / kPartSheet,
                   (part.y + 0.5f + (b + 1) / 2 * (part.h - 1)) / kPartSheet,
                   c,
                   alpha };
  };
  auto flat = [&](float dx, float dy, float z, Color c, float alpha) {
    p.Quad(PARTS, corner(-1, -1, dx, dy, z, c, alpha), corner(1, -1, dx, dy, z, c, alpha), corner(1, 1, dx, dy, z, c, alpha),
           corner(-1, 1, dx, dy, z, c, alpha));
  };
  if (shadow)
    for (const float k : { 1.0f, 0.55f }) flat((drop + thick) * 0.42f * k, (drop + thick) * 0.50f * k, at.z - thick, { 0, 0, 0 }, 0.42f);
  const int layers = thick > 0.05f ? 5 : thick > 0.02f ? 3 : 1;
  for (int l = 0; l < layers; l++) flat(0, 0, at.z - thick * (1 - l / (float)layers), tint * kFire * ((0.10f + 0.34f * l / layers) * p.flicker), 1);
  // long parts catch the light in one place
  const int nx = std::clamp((int)(part.w / 48), 1, 8), ny = std::clamp((int)(part.h / 48), 1, 5);
  for (int i = 0; i < nx; i++)
    for (int k = 0; k < ny; k++) {
      auto lit = [&](int a, int b) {
        Corner c = corner(a * 2.0f / nx - 1, b * 2.0f / ny - 1, 0, 0, at.z, tint, 1);
        c.c = tint * kFire * (p.Light(c.p, { 0, 0, 1 }, shiny, 12) * 1.12f);
        return c;
      };
      p.Quad(PARTS, lit(i, k), lit(i + 1, k), lit(i + 1, k + 1), lit(i, k + 1));
    }
}
// a leaf spring along a curve
void Leaf(Painter& p, V3 a, V3 b, V3 c, float w, Color tint) {
  constexpr int kParts = 7;
  auto place = [&](float t) { return a * ((1 - t) * (1 - t)) + b * (2 * t * (1 - t)) + c * (t * t); };
  auto corner = [&](int i, float side) {
    const float t = i / (float)kParts;
    const V3 at = place(t), way = Unit(place(t + 0.05f) - place(t - 0.05f)), across = { -way.y, way.x, 0 };
    // it is bent, so it shines where it looks at the torch
    const V3 normal = Unit(V3{ across.x * 0.7f, across.y * 0.7f, 0.7f });
    return Corner{ at + across * (side * w * (1 - 0.35f * t)), (kLeaf.x + kLeaf.w * (0.5f + side * 0.40f)) / kPartSheet,
                   (kLeaf.y + 8 + (kLeaf.h - 16) * t) / kPartSheet, tint * p.Light(at, normal, 1.0f, 10), 1 };
  };
  for (int i = 0; i < kParts; i++) p.Quad(PARTS, corner(i, -1), corner(i, 1), corner(i + 1, 1), corner(i + 1, -1));
}
// a glow around a place
void Halo(Painter& p, V3 at, float r, Color c) {
  constexpr int kParts = 14;
  for (int i = 0; i < kParts; i++) {
    const float a = i * 2 * kPi / kParts, b = (i + 1) * 2 * kPi / kParts;
    const Corner q[3] = { { at, .5f, .5f, c, 1 },
                          { at + V3{ sinf(a) * r, -cosf(a) * r, 0 }, .5f, .5f, c, 0 },
                          { at + V3{ sinf(b) * r, -cosf(b) * r, 0 }, .5f, .5f, c, 0 } };
    Vertex v[3];
    for (int k = 0; k < 3; k++) v[k] = p.Project(q[k]);
    p.Out(PLAIN, true, v, 3);
  }
}
// the inside of the lock behind the window
void Box(Painter& p, float w, float h, float depth) {
  constexpr int kGrid = 6;
  for (int y = 0; y < kGrid; y++)
    for (int x = 0; x < kGrid; x++) {
      auto corner = [&](int i, int k) {
        const float a = i / (float)kGrid * 2 - 1, b = k / (float)kGrid * 2 - 1,
                    edge = (1 - 0.65f * powf(fabsf(a), 4)) * (1 - 0.65f * powf(fabsf(b), 4)) * (b < -0.4f ? 0.6f : 1.0f);
        const V3 at = { a * w * 1.1f, b * h * 1.1f, -depth };
        return Corner{ at, (kBack.x + 1 + (a + 1) / 2 * (kBack.w - 2)) / kPartSheet, (kBack.y + 1 + (b + 1) / 2 * (kBack.h - 2)) / kPartSheet,
                       kFire * (p.Light(at, { 0, 0, 1 }, 0.3f) * 0.50f * edge), 1 };
      };
      p.Quad(PARTS, corner(x, y), corner(x + 1, y), corner(x + 1, y + 1), corner(x, y + 1));
    }
  const V3 c[4] = { { -w, -h, 0 }, { w, -h, 0 }, { w, h, 0 }, { -w, h, 0 } }, in[4] = { { 0, 1, 0 }, { -1, 0, 0 }, { 0, -1, 0 }, { 1, 0, 0 } };
  for (int i = 0; i < 4; i++) {
    const V3 a = c[i], b = c[(i + 1) % 4];
    if (!p.Faces(a, in[i])) continue;
    auto at = [&](V3 q, float z, float dark) {
      q.z = z;
      return Corner{ q, 0.5f, 0.5f, Color{ 0.26f, 0.23f, 0.20f } * (p.Light(q, in[i], 0.6f) * dark), 1 };
    };
    p.Quad(PLAIN, at(a, 0, 1), at(b, 0, 1), at(b, -depth, 0.2f), at(a, -depth, 0.2f));
  }
}
// the shadow that the plate throws into its window
void Edge(Painter& p, float w, float h) {
  const float deep = 0.16f;
  auto at = [](float x, float y, float a) { return Corner{ { x, y, 0 }, .5f, .5f, { 0, 0, 0 }, a }; };
  p.Quad(PLAIN, at(-w, -h, 0.80f), at(w, -h, 0.80f), at(w, -h + deep, 0), at(-w, -h + deep, 0));
  p.Quad(PLAIN, at(-w, -h, 0.70f), at(-w + deep, -h, 0), at(-w + deep, h, 0), at(-w, h, 0.70f));
  p.Quad(PLAIN, at(w - deep * 0.5f, -h, 0), at(w, -h, 0.45f), at(w, h, 0.45f), at(w - deep * 0.5f, h, 0));
  p.Quad(PLAIN, at(-w, h - deep * 0.5f, 0), at(w, h - deep * 0.5f, 0), at(w, h, 0.45f), at(-w, h, 0.45f));
}

// A tool that sticks out of the front plate towards the player. painted: the pick of the other locks, otherwise a plain rod
void StandingTool(Painter& p, V3 from, V3 way, float length, float half, bool painted, Color c, float alpha, float bend) {
  constexpr int kParts = 8;
  // it always shows its broad side
  const V3 look = Unit(p.eye - from), across = Unit(V3{ way.y * look.z - way.z * look.y, way.z * look.x - way.x * look.z, way.x * look.y - way.y * look.x });
  auto corner = [&](int i, float side) {
    const float t = i / (float)kParts;
    V3 at = from + way * (t * length) + across * (side * half);
    at.x += bend * sinf(t * kPi) * 0.5f;
    // the end with the eye is outside, the tip is hidden in the lock
    const float s = kRodLength - (1 - t) * length / kShort, v = 0.5f + (-0.12f - s + 0.085f - kPickAt) / kPickHigh;
    return Corner{ at, painted ? 0.5f + side * 0.30f : 0.5f, painted ? v : 0.5f,
                   c * kFire * (p.Light(at, Unit(look + across * (side * 0.8f)), 0.9f, 20) * 1.35f), alpha };
  };
  for (int i = 0; i < kParts; i++) {
    if (painted) {
      p.Quad(PICK, corner(i, -1), corner(i, 1), corner(i + 1, 1), corner(i + 1, -1));
      continue;
    }
    auto dark = [](Corner k) {
      k.c = k.c * 0.30f;
      return k;
    };
    p.Quad(PLAIN, dark(corner(i, -1)), corner(i, 0), corner(i + 1, 0), dark(corner(i + 1, -1)));
    p.Quad(PLAIN, corner(i, 0), dark(corner(i, 1)), dark(corner(i + 1, 1)), corner(i + 1, 0));
  }
}

// ================================================================ the plates that stand one behind the other
constexpr float kPlateThick = 0.26f, kPlateStep = 0.36f, kHoleStep = 0.25f, kHoleAt = 0.12f, kCupX = -1.02f, kTopY = -0.60f;
// the edge of a plate from the left over the top to the right: what is seen of it from above. The same shape as in tools\paint.cpp
constexpr float kShape[][2] = { { -1.20f, -0.50f },   { -1.195f, -0.61f }, { -1.155f, -0.645f }, { -1.140f, -0.60f }, { -1.105f, -0.545f }, { -1.02f, -0.51f },
                                { -0.935f, -0.545f }, { -0.895f, -0.60f }, { -0.850f, -0.655f }, { -0.80f, -0.62f },  { -0.77f, -0.60f },   { 0.94f, -0.60f },
                                { 1.04f, -0.58f },    { 1.124f, -0.524f }, { 1.18f, -0.44f },    { 1.20f, -0.34f },   { 1.20f, 0.34f },     { 1.18f, 0.44f },
                                { 1.124f, 0.524f },   { 1.04f, 0.58f },    { 0.94f, 0.60f } };

// x: the middle of the plate, z: its front. face: how much light gets to its front
void StandingPlate(Painter& p, float x, float z, Color tint, float face) {
  auto corner = [&](float px, float py, float back, V3 n, float u, float v, float f) {
    const V3 at = { x + px, py, z - back * kPlateThick };
    return Corner{ at, u, v, tint * kFire * (p.Light(at, n, 0.9f, 12) * f), 1 };
  };
  float along = 0;
  constexpr int kPoints = sizeof(kShape) / sizeof(kShape[0]);
  for (int i = 0; i + 1 < kPoints; i++) {
    const float ax = kShape[i][0], ay = kShape[i][1], bx = kShape[i + 1][0], by = kShape[i + 1][1],
                length = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
    const V3 n = Unit(V3{ by - ay, ax - bx, 0 });
    const bool top = ay == kTopY && by == kTopY && length > 1;
    const float from = along;
    along += length;
    if (!p.Faces({ x + ax, ay, z }, n)) continue;
    const int parts = top ? 10 : length > 0.5f ? 4 : 1;
    // inside the cup it is darker
    const float dark = i >= 3 && i < 7 ? 0.45f : 1.25f;
    for (int k = 0; k < parts; k++) {
      const float s = k / (float)parts, t = (k + 1) / (float)parts, x0 = Mix(ax, bx, s), x1 = Mix(ax, bx, t), y0 = Mix(ay, by, s), y1 = Mix(ay, by, t);
      // 213 pixels for one unit
      const float u0 = top ? 0.5f + x0 * 213.2f / 512 : 0.05f + (from + s * length) * 0.36f,
                  u1 = top ? 0.5f + x1 * 213.2f / 512 : 0.05f + (from + t * length) * 0.36f;
      const float v0 = ((top ? 320 : 384) + 28.0f) / 512, v1 = ((top ? 320 : 384) - 28.0f) / 512;
      p.Quad(STACK, corner(x0, y0, 0, n, u0, v0, dark), corner(x1, y1, 0, n, u1, v0, dark), corner(x1, y1, 1, n, u1, v1, dark),
             corner(x0, y0, 1, n, u0, v1, dark));
    }
  }
  constexpr int kX = 8, kY = 4;
  const float hx = 256 / 213.2f, hy = 144 / 213.2f;
  for (int k = 0; k < kY; k++)
    for (int i = 0; i < kX; i++) {
      auto at = [&](int a, int b) {
        const float u = a / (float)kX, v = b / (float)kY;
        return corner((u * 2 - 1) * hx, (v * 2 - 1) * hy, 0, { 0, 0, 1 }, (u * 511 + 0.5f) / 512, (v * 287 + 0.5f) / 512, face);
      };
      p.Quad(STACK, at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1));
    }
}

// a pin in the top of a plate. up: 0 = deep in its hole, 1 = it has jumped up. hole: the middle of the hole nearest to it
void StandingPin(Painter& p, float x, float z, float up, float r, Color tint, float hole) {
  constexpr int kParts = 12;
  const float top = kTopY + 0.014f - 0.154f * up;
  auto place = [&](int i, float y) {
    const float a = i * 2 * kPi / kParts;
    return V3{ x + sinf(a) * r, y, z + cosf(a) * r };
  };
  const bool deep = top > kTopY - 0.002f;
  if (!deep)
    for (int i = 0; i < kParts; i++) {
      const float a = (i + 0.5f) * 2 * kPi / kParts;
      const V3 n = { sinf(a), 0, cosf(a) };
      if (!p.Faces(place(i, top), n)) continue;
      auto c = [&](int k, float y, float f) {
        const V3 at = place(k, y);
        return Corner{ at, (kPin.x + 32) / kPartSheet, (kPin.y + 32) / kPartSheet, tint * kFire * (p.Light(at, n, 0.8f) * f), 1 };
      };
      p.Quad(PARTS, c(i, top, 1), c(i + 1, top, 1), c(i + 1, kTopY, 0.45f), c(i, kTopY, 0.45f));
    }
  // its head: the painted one, laid down
  const float s = r * 64 / 54;
  auto c = [&](float a, float b) {
    const V3 at = { x + a * s, top - 0.02f * up, z + b * s };
    return Corner{ at, (kPin.x + 32 + a * 31) / kPartSheet, (kPin.y + 32 + b * 31) / kPartSheet, tint * kFire * (p.Light(at, { 0, -1, 0 }, 1.0f) * 1.3f), 1 };
  };
  if (!deep) {
    p.Quad(PARTS, c(-1, -1), c(1, -1), c(1, 1), c(-1, 1));
    return;
  }
  // Below the top only what the eye sees through the hole: the square of the head is cut along the edge of the hole
  constexpr int kEdges = 16;
  constexpr float kHoleSize = 0.055f;
  struct Point {
    float a, b;
  } now[kEdges + 8] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } }, next[kEdges + 8];
  int have = 4;
  const float y = top - 0.02f * up, t = (kTopY - p.eye.y) / (y - p.eye.y);
  // how far a point of the head is outside of an edge, where the look at it goes through the top of the plate
  auto outside = [&](Point q, int i) {
    const float w = (i + 0.5f) * 2 * kPi / kEdges;
    return sinf(w) * (Mix(p.eye.x, x + q.a * s, t) - hole) + cosf(w) * (Mix(p.eye.z, z + q.b * s, t) - z) - kHoleSize;
  };
  for (int i = 0; i < kEdges && have; i++) {
    int count = 0;
    for (int k = 0; k < have; k++) {
      const Point &f = now[k], &g = now[(k + 1) % have];
      const float of = outside(f, i), og = outside(g, i);
      if (of <= 0) next[count++] = f;
      if ((of <= 0) != (og <= 0)) {
        const float m = of / (of - og);
        next[count++] = { Mix(f.a, g.a, m), Mix(f.b, g.b, m) };
      }
    }
    have = count;
    std::copy(next, next + count, now);
  }
  for (int k = 1; k + 1 < have; k += 6) {
    Corner part[8];
    int count = 0;
    part[count++] = c(now[0].a, now[0].b);
    for (int q = k; q < have && q <= k + 6; q++) part[count++] = c(now[q].a, now[q].b);
    p.Poly(PARTS, part, count);
  }
}

// the bolt above the plates, one piece for each of them
void Bolt(Painter& p, float x, float y, float back, float front, int pieces, float r) {
  constexpr int kParts = 14;
  auto corner = [&](int i, float z, float u) {
    const float a = i * 2 * kPi / kParts;
    const V3 n = { sinf(a), -cosf(a), 0 }, at = { x + n.x * r, y + n.y * r, z };
    return Corner{ at, u, (418 + 92 * fabsf(1 - 2 * i / (float)kParts)) / 512, kFire * (p.Light(at, n, 1.0f, 12) * 1.15f), 1 };
  };
  for (int k = 0; k < pieces; k++) {
    const float z0 = Mix(front, back, k / (float)pieces), z1 = Mix(front, back, (k + 1) / (float)pieces);
    for (int i = 0; i < kParts; i++) {
      const float a = (i + 0.5f) * 2 * kPi / kParts;
      if (!p.Faces({ x + sinf(a) * r, y - cosf(a) * r, z0 }, { sinf(a), -cosf(a), 0 })) continue;
      p.Quad(STACK, corner(i, z0, 0.02f), corner(i + 1, z0, 0.02f), corner(i + 1, z1, 0.40f), corner(i, z1, 0.40f));
    }
  }
  for (int i = 0; i < kParts; i++)
    for (const float s : { 1.0f, 0.62f }) {
      auto at = [&](int k, float q) {
        const float a = k * 2 * kPi / kParts;
        const V3 v = { x + sinf(a) * r * q * s, y - cosf(a) * r * q * s, front + 0.002f };
        return Corner{ v, 0.55f + sinf(a) * 0.08f * q, 0.90f + cosf(a) * 0.05f * q, kFire * (p.Light(v, { 0, 0, 1 }, 0.8f) * (s < 1 ? 0.25f : 1.0f)), 1 };
      };
      const Corner q[3] = { at(i, 0), at(i, 1), at(i + 1, 1) };
      p.Poly(STACK, q, 3);
    }
}

}  // namespace

// ================================================================ what moves
float Lock::Random() {
  random ^= random << 13;
  random ^= random >> 17;
  random ^= random << 5;
  return (random >> 8) / 16777216.0f;
}

static constexpr float kStandYaw = -0.62f, kStandPitch = 0.52f;
static float RestAngle(int i, int done) { return i == done ? -kPi / 2 : -kPi / 2 - 0.9f * (i - done) - 0.35f * (i % 2); }

void Lock::Reset(const LockGame& g) {
  *this = Lock();
  for (int i = 0; i < kMostStages; i++) angle[i] = RestAngle(i, g.done);
  for (int i = 0; i < kMostPlates; i++) slide[i] = (float)g.plate[i];
  pickSeen = g.pick;
  aim = (float)(g.setup.mode == PLATES ? g.at : g.PinAt());
  // the standing plates are seen from the side and from above
  if (g.setup.mode == PLATES) {
    yaw = kStandYaw;
    pitch = kStandPitch;
  }
  enter = 0;
}

void Lock::Update(const LockGame& g, LockGame::Event event, float seconds) {
  time += seconds;
  auto follow = [&](float& value, float to, float speed) { value += (to - value) * (1 - expf(-speed * seconds)); };
  const bool pins = g.setup.mode == TUMBLERS, plates = g.setup.mode == PLATES;
  if (event == LockGame::BROKEN) {
    broken = 0;
    enter = 0;
    brokenAngle = pickSeen;
    const V3 tip = pins ? V3{ hookX, 0.55f, 0.0f } : plates ? V3{ 0.0f, 0.10f, 1.0f } : V3{ 0, -0.12f, 0.25f };
    for (int i = 0; i < 26; i++) {
      const float a = Random() * 2 * kPi, v = 0.8f + 2.6f * Random();
      sparks.push_back({ tip.x, tip.y, tip.z, cosf(a) * v, sinf(a) * v - 1.6f, 1.4f * Random(), 0.35f + 0.45f * Random() });
    }
  }
  if (event == LockGame::STUCK)
    for (int i = 0; i < 5; i++) {
      const float a = Random() * 2 * kPi, v = 0.5f + 1.2f * Random();
      sparks.push_back({ pins ? hookX : 0.0f,
                         pins     ? 0.40f
                         : plates ? -0.05f
                                  : -0.12f,
                         plates ? 1.0f : 0.25f, cosf(a) * v, sinf(a) * v - 0.8f, Random(), 0.15f + 0.2f * Random() });
    }
  if (event == LockGame::STAGE || event == LockGame::OPEN) flash = 1;
  if (event == LockGame::KICK || (plates && event == LockGame::STAGE)) kick = 1;
  if (event == LockGame::OPEN) open = 0.001f;
  if (open > 0) open = std::min(1.0f, open + seconds * 3);
  follow(flash, 0, 5);
  follow(kick, 0, 9);
  enter = std::min(1.0f, enter + seconds * 4);
  broken += seconds;
  for (Spark& s : sparks) {
    s.x += s.vx * seconds;
    s.y += s.vy * seconds;
    s.z += s.vz * seconds;
    s.vy += 7 * seconds;
    s.life -= seconds;
  }
  std::erase_if(sparks, [](const Spark& s) { return s.life <= 0; });

  pickSeen = g.pick;
  const float push = g.turn / 90;
  if (plates) {
    follow(yaw, kStandYaw + 0.035f * kick * g.way, 10);
    follow(pitch, kStandPitch + (g.stuck ? 0.03f : 0.0f), 10);
  } else follow(yaw, 0.15f + 0.0016f * g.pick + 0.05f * push, 6);
  if (!plates) follow(pitch, -0.11f - 0.05f * push + (g.stuck ? 0.02f : 0.0f), 6);
  follow(bend, g.stuck ? 0.10f + 0.22f * g.wear : 0.04f * push, 14);
  // between two of them the pick glides
  if (pins || plates) follow(aim, (float)(plates ? g.at : g.PinAt()), 20);
  if (plates)
    for (int i = 0; i < kMostPlates; i++) {
      // a plate waits until its pin is down, and the pin waits for its hole
      if (g.InPlace(i) || pop[i] < 0.1f) follow(slide[i], (float)g.plate[i], 18);
      follow(pop[i], g.InPlace(i) && fabsf(slide[i]) < 0.04f ? 1.0f : 0.0f, g.InPlace(i) ? 16.0f : 40.0f);
    }
  for (int i = 0; i < kMostStages; i++) {
    follow(sink[i], i < g.done ? 1.0f : 0.0f, i < g.done ? 9.0f : 16.0f);
    follow(lift[i], i == g.done ? 1.0f : 0.0f, 10.0f);
    const float to = i < g.done ? 0 : i == g.done ? -kPi / 2 + g.turn * kPi / 180 : RestAngle(i, g.done);
    follow(angle[i], to, i == g.done && g.turn > 0 ? 60.0f : 12.0f);
    follow(set[i], g.pins[i].state == LockGame::SET ? 1.0f : 0.0f, 14);
  }
}

void Lock::Draw(Canvas& canvas, const LockGame& g, int level, int side, float strength, float width, float height) {
  if (strength <= 0) return;
  const bool plates = g.setup.mode == PLATES, window = g.setup.mode == TUMBLERS;
  const float unit = height * 165 / 1080 * (plates ? 2.16f - 0.075f * g.setup.stages : window ? level == 3 ? 1.46f : 1.62f : 1.13f), hole = kHole[level];
  const float shake = g.stuck ? sinf(time * 95) * (0.010f + 0.028f * g.wear) : g.tremble * sinf(time * 70) * 0.020f;
  Painter p(canvas, width * 0.5f, height * (window ? 0.47f : plates ? 0.52f : 0.50f), unit, strength, yaw, pitch);
  p.flicker = 1.0f - 0.05f * (1 + sinf(time * 9.1f) * 0.6f + sinf(time * 15.7f) * 0.4f);

  // the world behind gets dark, darker towards the lock
  {
    const Vertex dim[4] = { { 0, 0, .5f, .5f, .02f, .012f, 0, .52f * strength },
                            { width, 0, .5f, .5f, .02f, .012f, 0, .52f * strength },
                            { width, height, .5f, .5f, .02f, .012f, 0, .52f * strength },
                            { 0, height, .5f, .5f, .02f, .012f, 0, .52f * strength } };
    canvas.Polygon(PLAIN, false, dim, 4);
    Glow(p, 0, 4.2f, -0.6f, { 0, 0, 0 }, false, [](float) { return 0.72f; }, 1, 0, 28);
  }
  if (!plates) Plate(p, window ? CASE : PLATE, 0.30f);

  if (window) p.Window(kWindow[level][0] * 0.997f, kWindow[level][1] * 0.997f);
  else p.Hole(hole * 0.995f);
  p.clip = !plates;
  static constexpr Color kTint[4] = { { 1.0f, 0.94f, 0.88f }, { 1, 1, 1 }, { 1, 0.97f, 0.90f }, { 1, 1, 1.02f } };
  // the rings alternate between two metals
  static constexpr Color kOther[4] = { { 0.72f, 0.66f, 0.60f }, { 0.70f, 0.66f, 0.62f }, { 0.62f, 0.66f, 0.80f }, { 1.10f, 0.80f, 0.42f } };
  if (plates) {
    // The works of the lock, taken out: thick plates stand one behind the other, with seven holes in their upper edge. The pins stay where
    // they are. When all plates are in line, the bolt falls into their notches
    const int n = g.setup.stages;
    const float front = (n * kPlateStep - (kPlateStep - kPlateThick)) / 2, gone = Smooth(open);
    auto z = [&](int i) { return front - (n - 1 - i) * kPlateStep; };
    // the shadow of all of it
    Glow(p, 0, 2.4f, -front - 0.3f, { 0, 0, 0 }, false, [](float) { return 0.55f; }, 1, 0, 28);
    for (int i = 0; i < n; i++) {
      const float here = std::max(0.0f, 1 - fabsf(aim - i)), up = Smooth(pop[i]);
      const float nudge = i == g.at && g.stuck ? 0.012f * sinf(time * 80) : 0.0f;
      const Color c = { Mix(0.86f, 1.45f, here), Mix(0.86f, 1.34f, here), Mix(0.88f, 1.12f, here) };
      StandingPlate(p, slide[i] * kHoleStep - kHoleAt + nudge, z(i), c, i == n - 1 ? 1.0f : Mix(0.22f, 0.40f, here));
      const float middle = z(i) - kPlateThick / 2;
      if (up > 0.02f) Halo(p, { 0, kTopY - 0.10f, middle }, 0.30f, Color{ 1.0f, 0.42f, 0.10f } * (0.50f * up));
      StandingPin(p, 0, middle, up, 0.052f, Color{ 1, 1, 1 } * Mix(1.0f, 1.55f + 0.5f * flash, up), (slide[i] - roundf(slide[i])) * kHoleStep + nudge);
    }
    Bolt(p, kCupX - kHoleAt, Mix(kTopY - 0.50f, kTopY - 0.045f, gone * gone), front - n * kPlateStep - 0.05f, front + 0.16f, n, 0.118f);

    const float hot = g.stuck ? 0.25f + 0.75f * g.wear : 0.45f * g.wear, away = 1 - Smooth(enter);
    // The deeper the plate, the further the pick goes in: only what is outside is drawn
    const float depth = (n - 1 - aim) * kPlateStep + kPlateThick / 2;
    const V3 way = Unit(V3{ -0.55f, 0.30f, 1.0f });
    const V3 at = { 0.02f + kick * 0.07f * g.way + shake * 0.6f, 0.035f, front + 0.004f };
    StandingTool(p, at + way * away, way, 2.35f - depth * 0.62f, 0.105f, true, Color{ 1, 1 - 0.55f * hot, 1 - 0.75f * hot }, 1 - away, bend * g.way);
    StandingTool(p, { 0.30f, 0.07f, front + 0.003f }, Unit(V3{ -0.10f, 0.62f, 1.0f }), 0.80f, 0.030f, false, Color{ 0.62f, 0.60f, 0.58f }, 1, 0);
    if (broken < 0.9f)
      StandingTool(p, at + way * (0.5f + broken) + V3{ 0, 3.0f * broken * broken, 0 }, Unit(V3{ -0.55f - broken, 0.30f + 2 * broken, 1.0f }), 1.5f, 0.105f,
                   true, { 1, 0.6f, 0.45f }, 1 - Smooth(broken / 0.9f), 0);
    hookX = 0;
  } else if (!window) {
    const int rings = g.setup.mode == RINGS ? g.setup.stages : 0;
    const float core = rings ? std::min(0.47f, hole * 0.60f) : hole * 0.985f, wide = rings ? (hole * 0.985f - core) / rings : 0;
    const float gone = Smooth(open);
    Well(p, hole, 0.62f, { 0.02f, 0.018f, 0.016f });
    const float turn = (g.turn + 8 * gone) * kPi / 180 * (rings ? 0.35f : 1.0f), top = (rings ? 0.02f : -0.045f) - 0.30f * gone;
    // All rings lie level, so that none hides another one. The one to turn stands out, what is done has sunk in
    float high[kMostStages + 1], r0[kMostStages + 1], r1[kMostStages + 1];
    int order[kMostStages + 1];
    for (int i = 0; i <= rings; i++) {
      high[i] = i < rings ? 0.02f + 0.085f * lift[i] * (1 - sink[i]) - 0.13f * sink[i] - 0.25f * gone : top;
      r1[i] = i < rings ? hole * 0.985f - wide * i : core;
      r0[i] = i < rings ? r1[i] - wide * 0.93f : 0;
      order[i] = i;
    }
    // the lowest first
    std::sort(order, order + rings + 1, [&](int a, int b) { return high[a] < high[b]; });
    // the shadow of a part on what lies below it, away from the torch
    auto from = [](float a, float way) { return 0.25f + 0.50f * std::max(0.0f, way * cosf(a - kPi * 0.75f)); };
    for (int o = 0; o <= rings; o++) {
      const int i = order[o];
      const float z = high[i], outside = i ? high[i - 1] : -0.55f, inside = i < rings ? high[i + 1] : 0.0f;
      p.clip = z < 0.001f;
      if (i == rings) Ring(p, 0, core, z, rings ? std::min(outside, z) : -0.55f, 0, turn, kTint[level], 0.9f);
      else {
        // the rings of better locks alternate between two metals
        const Color tint = kTint[level] * ((i + rings) % 2 ? kOther[level] : Color{ 1, 1, 1 }) *
                           (i < g.done    ? 0.55f
                            : i == g.done ? 1.20f + 0.30f * g.tremble
                                          : 0.80f);
        Ring(p, r0[i], r1[i], z, std::min(outside, z), std::min(inside, z), angle[i], tint, 0.9f);
        // the mark: at the top when the ring is where it belongs
        const float a = angle[i], m0 = r0[i] + wide * 0.10f, m1 = r1[i] - wide * 0.10f;
        const V3 u = { sinf(a), -cosf(a), 0 }, s = { cosf(a), sinf(a), 0 };
        auto mark = [&](float r, float k, float up, Color c) {
          V3 at = u * r + s * k;
          at.z = z + up;
          return Corner{ at, 0.5f, 0.5f, c, 1 };
        };
        const float lit = i < g.done ? 0.9f + 1.0f * flash * (i == g.done - 1) : i == g.done ? 0.55f + 0.45f * g.tremble : 0.0f;
        const Color deep = { 0.02f + 0.95f * lit, 0.016f + 0.55f * lit, 0.012f + 0.16f * lit }, edge = { 0.03f, 0.025f, 0.02f };
        p.Quad(PLAIN, mark(m0, -0.050f, 0.002f, edge), mark(m1, -0.050f, 0.002f, edge), mark(m1, 0.050f, 0.002f, edge), mark(m0, 0.050f, 0.002f, edge));
        p.Quad(PLAIN, mark(m0 + 0.012f, -0.034f, 0.003f, deep), mark(m1 - 0.012f, -0.034f, 0.003f, deep), mark(m1 - 0.012f, 0.034f, 0.003f, deep),
               mark(m0 + 0.012f, 0.034f, 0.003f, deep));
      }
      if (!rings) continue;
      // what stands higher next to it throws a shadow here
      const float inner = i < rings ? inside - z : 0, outer = i ? outside - z : -z;
      if (inner > 0.01f) Glow(p, r0[i], r0[i] + std::min(wide * 0.8f, inner * 0.9f), z + 0.004f, { 0, 0, 0 }, false, [&](float a) { return from(a, 1); }, 1, 0);
      if (outer > 0.01f)
        Glow(p, r1[i] - std::min(wide * 0.8f, outer * 0.9f), r1[i], z + 0.004f, { 0, 0, 0 }, false, [&](float a) { return from(a, -1); }, 0, 1);
    }
    // where the marks have to go
    if (rings)
      for (const bool dark : { true, false }) {
        const float s = dark ? 1.6f : 1.0f, y = -(hole + 0.09f), z = dark ? 0.10f : 0.12f;
        const Color c = dark ? Color{ 0.02f, 0.015f, 0.01f } : Color{ 1.35f, 0.95f, 0.36f };
        const Corner q[3] = { { { 0, y + 0.075f * s, z }, .5f, .5f, c, 1 },
                              { { -0.075f * s, y - 0.055f * s, z }, .5f, .5f, c * 0.9f, 1 },
                              { { 0.075f * s, y - 0.055f * s, z }, .5f, .5f, c * 0.75f, 1 } };
        p.Poly(PLAIN, q, 3);
      }
    p.clip = false;
    if (!rings)
      Glow(p, hole * 0.86f, hole * 0.99f, 0.0f, { 0, 0, 0 }, false, [](float a) { return 0.8f * (0.35f + 0.65f * std::max(0.0f, cosf(a + kPi / 4))); }, 0, 1);

    // a master feels to which side the next ring wants to go
    if (side && rings && open <= 0) {
      const float x = side * (hole + 0.20f), k = 0.75f + 0.25f * sinf(time * 4);
      const Color gold = { 1.0f * k, 0.72f * k, 0.26f * k };
      // dark around it, so that it is also seen on golden metal
      for (const bool dark : { true, false }) {
        const float s = dark ? 1.55f : 1.0f, at = x + side * 0.05f, z = dark ? 0.16f : 0.18f;
        const Color c = dark ? Color{ 0.02f, 0.015f, 0.01f } : gold * 1.6f;
        const Corner q[3] = { { { at + side * 0.15f * s, 0, z }, .5f, .5f, c, 1 },
                              { { at - side * 0.08f * s, -0.17f * s, z }, .5f, .5f, c * 0.85f, 1 },
                              { { at - side * 0.08f * s, 0.17f * s, z }, .5f, .5f, c * 0.7f, 1 } };
        p.Poly(PLAIN, q, 3);
      }
    }

    const float rise = 0.85f;
    Rod rod{ { sinf(turn) * 0.10f, -cosf(turn) * 0.10f, top - 0.06f }, g.pick * kPi / 180 + shake, rise, bend };
    // a new pick comes from outside
    const float away = 1 - Smooth(enter);
    rod.tip = rod.tip + V3{ sinf(rod.angle), -cosf(rod.angle), 0.5f } * (away * 1.6f);
    Wrench(p, turn, top + 0.02f, true, 0);
    Wrench(p, turn, top + 0.02f, false, 0);
    DrawRod(p, rod, true, { 0, 0, 0 }, 1 - away);
    const float hot = g.stuck ? 0.25f + 0.75f * g.wear : 0.45f * g.wear;
    DrawRod(p, rod, false, Color{ 1, 1 - 0.55f * hot, 1 - 0.75f * hot }, 1 - away);
    if (broken < 0.9f) {
      Rod piece{ { 0.3f * broken, -0.12f + 3.2f * broken * broken, top + 1.2f * broken }, brokenAngle * kPi / 180 + 2.4f * broken, 0.8f, 0, 0.30f, 1 };
      DrawRod(p, piece, false, { 1, 0.6f, 0.45f }, 1 - Smooth(broken / 0.9f));
    }
  } else {
    const float wide = kWindow[level][0], high = kWindow[level][1], back = 0.42f;
    Box(p, wide, high, back);
    // a pick that is worn gets hot
    const float hot = g.stuck ? 0.25f + 0.75f * g.wear : 0.45f * g.wear, away = 1 - Smooth(enter);
    const Color heat = { 1, 1 - 0.55f * hot, 1 - 0.75f * hot };
    Rod rod;
    // Forged tumblers hang in the lock, a leaf spring presses each of them down. A kick lifts its shoulder over the rail, where the catch
    // can fall below it
    const int n = g.setup.stages;
    const float step = std::min(0.60f, wide * 1.90f / n), size = std::min(0.80f * high, step * 1.75f), lift = 0.40f * high, top = -high + 0.05f + 0.88f * size,
                rest = top + lift;
    const float railHigh = 0.17f, rail = top - 0.28f * size + 0.10f * size + 0.02f + railHigh / 2;
    float x[kMostStages], y[kMostStages];
    for (int i = 0; i < n; i++) {
      x[i] = (i - (n - 1) / 2.0f) * step;
      y[i] = rest - g.PinHeight(i) * lift;
    }
    for (int i = 0; i < n; i++) {
      const bool here = i == g.PinAt() && g.pins[i].state != LockGame::SET;
      const float s = size, tip = y[i] - 0.84f * s;
      // the spring gives way to the tumbler
      Leaf(p, { x[i] - 0.44f * step, -high + 0.03f, -0.30f }, { x[i] + 0.05f * step, Mix(-high, tip, 0.10f), -0.22f }, { x[i] + 0.10f * step, tip, -0.25f },
           0.050f, kFire * 0.8f);
      const Color c = Color{ 1, 1, 1 } * (here ? 1.25f + 0.25f * kick : g.pins[i].state == LockGame::SET ? 0.95f : 0.78f);
      Piece(p, kTumbler, { x[i], y[i], -0.22f }, s, s, 0.10f, c, 0.8f, 0.10f, true);
      // its shoulder glows when it is held
      if (set[i] > 0.02f)
        Halo(p, { x[i], y[i] - 0.28f * s, -0.19f }, 0.34f * s, Color{ 1.0f, 0.55f, 0.14f } * (0.42f * set[i] + 0.5f * flash * (i == g.done - 1)));
    }
    const float across = wide * 1.04f / 1.29f;
    Piece(p, kRail, { 0, rail, -0.08f }, across, railHigh / 0.30f, 0.09f, { 0.92f, 0.92f, 0.92f }, 0.8f, 0.10f, true);
    for (int i = 0; i < n; i++) {
      // the catch lies on the rail beside its tumbler and falls below the shoulder
      const float to = Smooth(set[i]), s = std::min(0.80f, step * 1.7f);
      Piece(p, kCatch, { x[i] - (0.245f - 0.030f * to) * s, rail - railHigh * 0.42f, -0.02f }, s * 0.80f, s * 0.80f, 0.04f,
            Color{ 1, 1, 1 } * (0.85f + 0.75f * to), 1.0f, 0.05f, true, -0.95f + 0.85f * to);
    }
    hookX = (aim - (n - 1) / 2.0f) * step;
    rod = { { hookX - away * 1.6f, std::min(high - 0.03f, y[g.PinAt()] * kick + rest * (1 - kick) + 0.86f * size), -0.12f },
            -kPi / 2 - 0.10f + shake + kick * 0.06f,
            1.05f,
            -bend };
    p.clip = false;
    Edge(p, wide, high);
    DrawRod(p, rod, true, { 0, 0, 0 }, 1 - away);
    DrawRod(p, rod, false, heat, 1 - away);
    if (broken < 0.9f) {
      Rod piece = rod;
      piece.tip = { rod.tip.x + -0.4f * broken, rod.tip.y + 0.1f + 3.2f * broken * broken, 0.1f + 1.2f * broken };
      piece.angle += -2.0f * broken;
      piece.from = 0.25f;
      DrawRod(p, piece, false, { 1, 0.6f, 0.45f }, 1 - Smooth(broken / 0.9f));
    }
  }

  for (const Spark& s : sparks) {
    const Corner tail{ { s.x - s.vx * 0.03f, s.y - s.vy * 0.03f, s.z }, .5f, .5f, { 1, .35f, .05f }, 0 },
        head{ { s.x, s.y, s.z }, .5f, .5f, { 1, .85f, .5f }, std::min(1.0f, s.life * 5) };
    const Vertex a = p.Project(tail), b = p.Project(head);
    const float dx = b.x - a.x, dy = b.y - a.y, l = sqrtf(dx * dx + dy * dy) + 0.01f, w = unit * 0.012f, nx = -dy / l * w, ny = dx / l * w;
    Vertex q[4] = { a, b, b, a };
    q[0].x -= nx;
    q[0].y -= ny;
    q[1].x -= nx;
    q[1].y -= ny;
    q[2].x += nx;
    q[2].y += ny;
    q[3].x += nx;
    q[3].y += ny;
    canvas.Polygon(PLAIN, true, q, 4);
  }
}

}
