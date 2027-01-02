// Paints the plates with a square window and the parts of the locks with tumblers and sliding plates. The same way as cargo xtask texture paints the others:
// everything is a map of heights with a material for each pixel, lit by a torch from the top left.
//   paint art     -> art\<game>\<level>_case.dxt, art\<game>\parts.dxt and art\all\<level>_stack.dxt, and .bmp files to look at in the folder of the second argument
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
#include <vector>

static const int W = 960, H = 640;
// R: pixels of one unit, the radius of the largest plug. The plates need less than the parts
struct C3 {
  float r, g, b;
};
static C3 operator*(C3 a, float k) { return { a.r * k, a.g * k, a.b * k }; }
static C3 operator*(C3 a, C3 b) { return { a.r * b.r, a.g * b.g, a.b * b.b }; }
static C3 operator+(C3 a, C3 b) { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
using Map = std::vector<float>;
using Paint = std::vector<C3>;
using P2 = std::pair<float, float>;
static float Clamp(float x, float a = 0, float b = 1) { return std::min(b, std::max(a, x)); }
static float Smooth(float a, float b, float x) {
  const float t = Clamp((x - a) / (b - a));
  return t * t * (3 - 2 * t);
}
static float Box(float x, float y, float hx, float hy, float r = 0) {
  const float qx = std::fabs(x) - hx + r, qy = std::fabs(y) - hy + r;
  return std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
}
static float Segment(float x, float y, P2 a, P2 b, float* at = nullptr) {
  const float dx = b.first - a.first, dy = b.second - a.second, t = Clamp(((x - a.first) * dx + (y - a.second) * dy) / (dx * dx + dy * dy + 1e-9f));
  if (at) *at = t;
  return std::hypot(x - a.first - t * dx, y - a.second - t * dy);
}
static float Path(float x, float y, const std::vector<P2>& p, float w0, float w1) {
  float d = 9;
  const int n = (int)p.size() - 1;
  for (int i = 0; i < n; i++) {
    float t;
    const float q = Segment(x, y, p[i], p[i + 1], &t);
    d = std::min(d, q - (w0 + (w1 - w0) * (i + t) / n));
  }
  return d;
}
static std::vector<P2> Spiral(float x, float y, float r, float a, float turns, float s, float shrink) {
  std::vector<P2> p;
  for (int i = 0; i <= 34; i++) {
    const float k = i / 34.0f, w = a + s * turns * 6.283f * k, q = r * (1 - (1 - shrink) * k);
    p.push_back({ x + q * cosf(w), y + q * sinf(w) });
  }
  return p;
}

enum Kind { IRON, BLACK, BROWN, STEEL, BRASS, GOLD, BRONZE, COPPER };
struct Metal {
  C3 a, b;
  float rough, shine;
};
static const Metal kMetal[] = {
  { { .024f, .025f, .027f }, { .085f, .086f, .090f }, .40f, .34f }, { { .014f, .014f, .016f }, { .050f, .050f, .055f }, .38f, .32f },
  { { .022f, .015f, .015f }, { .070f, .050f, .048f }, .42f, .26f }, { { .060f, .062f, .068f }, { .160f, .163f, .175f }, .32f, .55f },
  { { .052f, .028f, .007f }, { .200f, .115f, .032f }, .33f, .50f }, { { .080f, .045f, .010f }, { .310f, .185f, .045f }, .30f, .70f },
  { { .030f, .021f, .011f }, { .115f, .082f, .044f }, .40f, .32f }, { { .050f, .017f, .008f }, { .205f, .080f, .038f }, .34f, .50f }
};

struct Scene {
  float R;
  unsigned seed;
  Paint rgb = Paint(W * H);
  Map a = Map(W * H);
  C3 L, HV;
  Scene(float r, unsigned s) : R(r), seed(s * 2654435761u + 99) { Torch(-.55f, -.62f, .56f); }
  void Torch(float x, float y, float z) {
    auto unit = [](C3 v) {
      const float l = std::sqrt(v.r * v.r + v.g * v.g + v.b * v.b);
      return v * (1 / l);
    };
    L = unit({ x, y, z });
    HV = unit(L + C3{ 0, 0, 1 });
  }
  float X(int i) const { return (i % W + .5f - W / 2) / R; }
  float Y(int i) const { return (i / W + .5f - H / 2) / R; }
  float Random() {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 8) / 16777216.0f;
  }
  Map Each(const std::function<float(float, float)>& f) const {
    Map m(W * H);
    for (int i = 0; i < W * H; i++) m[i] = f(X(i), Y(i));
    return m;
  }
  Map Noise(float cx, float cy) {
    const int gw = (int)(W / cx) + 4, gh = (int)(H / cy) + 4;
    Map g(gw * gh), m(W * H);
    for (float& v : g) v = Random();
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const float u = x / cx, v = y / cy;
        const int i = (int)u, k = (int)v;
        const float fu = Smooth(0, 1, u - i), fv = Smooth(0, 1, v - k);
        m[y * W + x] = (g[k * gw + i] * (1 - fu) + g[k * gw + i + 1] * fu) * (1 - fv) + (g[(k + 1) * gw + i] * (1 - fu) + g[(k + 1) * gw + i + 1] * fu) * fv;
      }
    return m;
  }
  Map Cloud(float cx, int octaves = 5, float keep = .55f, float cy = 0) {
    if (!cy) cy = cx;
    Map s(W * H);
    float all = 0, t = 1;
    for (int o = 0; o < octaves; o++) {
      if (std::min(cx, cy) < 1.3f && std::max(cx, cy) < 3) break;
      const Map n = Noise(std::max(cx, 1.3f), std::max(cy, 1.3f));
      for (int i = 0; i < W * H; i++) s[i] += t * n[i];
      all += t;
      t *= keep;
      cx /= 2;
      cy /= 2;
    }
    for (float& v : s) v /= all;
    return s;
  }
  static Map Blur(Map m, float r) {
    if (r < .3f) return m;
    const int k = std::max(1, (int)std::lround(r * .98f));
    Map o(W * H);
    for (int pass = 0; pass < 6; pass++) {
      const bool down = pass > 2;
      const int n = down ? H : W, lines = down ? W : H, step = down ? W : 1, next = down ? 1 : W;
      for (int l = 0; l < lines; l++) {
        const float* q = &m[l * next];
        float* w = &o[l * next];
        double sum = 0;
        for (int i = -k; i <= k; i++) sum += q[std::clamp(i, 0, n - 1) * step];
        for (int i = 0; i < n; i++) {
          w[i * step] = (float)(sum / (2 * k + 1));
          sum += q[std::min(i + k + 1, n - 1) * step] - q[std::max(i - k, 0) * step];
        }
      }
      m.swap(o);
    }
    return m;
  }
  // heights in pixels
  Paint Work(Map h, Kind kind, float rust = .3f, float rough = 1, C3 tint = { 1, 1, 1 }, int scratches = 60, float dents = 1) {
    const Metal& m = kMetal[kind];
    const float px = R / 165;
    const Map f = Cloud(170 * px, 6, .62f), g = Cloud(14 * px, 4, .7f), fine = Cloud(3, 2), big = Cloud(60 * px, 2), spots = Cloud(120 * px, 6, .68f);
    Map s(W * H);
    for (int n = 0; n < scratches; n++) {
      const P2 a = { (Random() - .5f) * W / R, (Random() - .5f) * H / R };
      const float q = Random() * 6.28f, l = .08f + powf(Random(), 2) * .7f, power = .3f + .7f * Random();
      const P2 b = { a.first + cosf(q) * l, a.second + sinf(q) * l };
      const int x0 = std::max(0, (int)(std::min(a.first, b.first) * R + W / 2) - 4), x1 = std::min(W, (int)(std::max(a.first, b.first) * R + W / 2) + 5),
                y0 = std::max(0, (int)(std::min(a.second, b.second) * R + H / 2) - 4), y1 = std::min(H, (int)(std::max(a.second, b.second) * R + H / 2) + 5);
      for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
          const int i = y * W + x;
          s[i] = std::max(s[i], expf(-powf(Segment(X(i), Y(i), a, b) * R / .75f, 2)) * power);
        }
    }
    for (int i = 0; i < W * H; i++)
      h[i] += (big[i] - .5f) * 9 * dents * rough * px + (g[i] - .5f) * 1.5f * rough + (fine[i] - .5f) * .75f * rough - s[i] * 1.6f;
    const Map near = Blur(h, 4), far = Blur(h, 12), b9 = Blur(h, 9), b3 = Blur(h, 3);
    const bool yellow = kind >= BRASS;
    Paint o(W * H);
    const float power = 2 / (m.rough * m.rough);
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        const int i = y * W + x;
        const float t = Clamp(.15f + .9f * (f[i] - .25f) + .35f * (g[i] - .5f)), worn = Clamp((h[i] - near[i]) * .22f) * (.4f + .9f * g[i]),
                    low = Clamp((far[i] - h[i]) * .14f);
        const float ru = Clamp(Smooth(.60f - .25f * rust, .80f - .2f * rust, spots[i]) * rust * 1.15f + low * rust, 0, .88f);
        // old copper gets green, brass gets dark, iron gets red
        const C3 old = kind == COPPER ? C3{ .030f, .052f, .040f } * (.5f + g[i])
                       : yellow       ? C3{ .026f, .027f, .017f } * (.5f + g[i])
                                      : C3{ .082f, .031f, .012f } * (.35f + 1.2f * g[i]);
        C3 c = (m.a * (1 - t) + m.b * t) * tint;
        c = c * (1 - ru) + old * ru + (m.b * 1.8f + C3{ .03f, .03f, .03f }) * (worn * .30f * (1 - ru)) + m.b * (3 * s[i] * .10f * (1 - ru));
        const float gx = (h[y * W + std::min(x + 1, W - 1)] - h[y * W + std::max(x - 1, 0)]) / 2,
                    gy = (h[std::min(y + 1, H - 1) * W + x] - h[std::max(y - 1, 0) * W + x]) / 2, len = 1 / std::sqrt(gx * gx + gy * gy + 1);
        auto dot = [&](C3 v) { return Clamp((-gx * v.r - gy * v.g + v.b) * len); };
        const float lam = dot(L), sp = dot(HV), fill = dot({ .62f, .55f, .56f }),
                    hollow = Clamp(1 - std::max(b9[i] - h[i], 0.0f) * .10f - std::max(b3[i] - h[i], 0.0f) * .12f, .18f, 1.15f);
        C3 q = c * (C3{ 1, .86f, .68f } * (lam * 1.75f) + C3{ .8f, .9f, 1.1f } * .16f + C3{ .5f, .7f, 1 } * (fill * .22f));
        q = q + C3{ 1, .90f, .74f } * (powf(sp, power) * m.shine * (.5f + .5f * lam) * (1 - .85f * ru) * (.35f + 1.1f * g[i]));
        o[i] = q * hollow;
      }
    return o;
  }
  Map Round(const Map& d, float wide, float high) const {
    Map h(W * H);
    for (int i = 0; i < W * H; i++) h[i] = high * std::sqrt(Clamp(1 - powf(Clamp(1 + d[i] * R / wide), 2)));
    return h;
  }
  Map Bevel(const Map& d, float wide, float high) const {
    Map h(W * H);
    for (int i = 0; i < W * H; i++) h[i] = high * Smooth(0, 1, Clamp(-d[i] * R / wide));
    return h;
  }
  // d: distance in units. drop: length of its shadow in pixels
  void Put(const Map& d, const Paint& c, int drop = 8, float dark = .75f) {
    Map m(W * H);
    for (int i = 0; i < W * H; i++) m[i] = Clamp(.5f - d[i] * R / 1.4f);
    if (drop) {
      Map moved(W * H);
      const int dx = (int)(drop * .75f);
      for (int y = drop; y < H; y++)
        for (int x = dx; x < W; x++) moved[y * W + x] = m[(y - drop) * W + x - dx];
      const Map soft = Blur(moved, drop * .7f), edge = Blur(m, 2.5f);
      for (int i = 0; i < W * H; i++) rgb[i] = rgb[i] * (1 - std::max(soft[i] * dark, edge[i] * .6f));
    }
    for (int i = 0; i < W * H; i++) {
      rgb[i] = rgb[i] * (1 - m[i]) + c[i] * m[i];
      a[i] += m[i] * (1 - a[i]);
    }
  }
  void Rivets(const std::vector<P2>& at, float r, Kind kind, C3 tint = { 1, 1, 1 }, float rust = .35f) {
    Map d(W * H, 9), h(W * H);
    for (int i = 0; i < W * H; i++)
      for (const P2& p : at) {
        const float q = std::hypot(X(i) - p.first, Y(i) - p.second);
        d[i] = std::min(d[i], q - r);
        h[i] = std::max(h[i], r * R * .75f * std::sqrt(Clamp(1 - q * q / (r * r))));
      }
    Put(d, Work(h, kind, rust, .5f, tint, 20, .3f), (int)(5 * R / 165), .8f);
  }
  // takes a piece away again
  void Cut(const Map& d) {
    for (int i = 0; i < W * H; i++) a[i] *= 1 - Clamp(.5f - d[i] * R / 1.4f);
  }
};

struct Image {
  int w, h;
  std::vector<float> p;
};
// (cx, cy): the place in the middle, in units
static Image Export(const Scene& s, float cx, float cy, int w, int h, float texel, float gain = 1) {
  Image m{ w, h, std::vector<float>(w * h * 4) };
  const float x0 = W / 2 + cx * s.R - w * texel / 2, y0 = H / 2 + cy * s.R - h * texel / 2;
  auto curve = [](float v) {
    v = powf(Clamp(1 - expf(-v * 1.75f)), 1 / 2.2f);
    return v * .25f + .75f * v * v * (3 - 2 * v);
  };
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      float all[4] = {}, n = 0;
      const int k = std::max(1, (int)std::ceil(texel)) * 2;
      for (int j = 0; j < k; j++)
        for (int i = 0; i < k; i++) {
          const int px = (int)std::floor(x0 + (x + (i + .5f) / k) * texel), py = (int)std::floor(y0 + (y + (j + .5f) / k) * texel);
          n++;
          if (px < 0 || py < 0 || px >= W || py >= H) continue;
          const float a = s.a[py * W + px];
          const C3 c = s.rgb[py * W + px] * (gain / std::max(a, .02f));
          const C3 t = { curve(c.r), curve(c.g), curve(c.b) };
          const float grey = t.r * .3f + t.g * .59f + t.b * .11f;
          all[0] += (grey + (t.r - grey) * .9f) * a;
          all[1] += (grey + (t.g - grey) * .9f) * a;
          all[2] += (grey + (t.b - grey) * .9f) * a;
          all[3] += a;
        }
      float* o = &m.p[(y * w + x) * 4];
      for (int c = 0; c < 3; c++) o[c] = all[3] > 0 ? all[c] / all[3] : 0;
      o[3] = all[3] / n;
    }
  // crisp, as painted by hand
  Image r = m;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      auto at = [&](int i, int j, int c) { return m.p[(std::clamp(j, 0, h - 1) * w + std::clamp(i, 0, w - 1)) * 4 + c]; };
      float* o = &r.p[(y * w + x) * 4];
      for (int c = 0; c < 3; c++) {
        const float q = at(x, y, c), b = (at(x - 1, y, c) + at(x + 1, y, c) + at(x, y - 1, c) + at(x, y + 1, c)) / 4;
        o[c] = Clamp(((Clamp(q + (q - b) * .95f) - .5f) * 1.15f + .47f) * .80f);
      }
      o[3] = Clamp((o[3] - .5f) * 1.5f + .5f);
    }
  return r;
}
static void Block(const Image& m, int bx, int by, unsigned char* out) {
  float c[16][4], mean[3] = {}, all = 0;
  unsigned long long alpha = 0;
  for (int i = 0; i < 16; i++) {
    memcpy(c[i], &m.p[((by * 4 + i / 4) * m.w + bx * 4 + i % 4) * 4], 16);
    alpha |= (unsigned long long)std::lround(Clamp(c[i][3]) * 15) << i * 4;
    const float w = c[i][3] + 1e-3f;
    for (int k = 0; k < 3; k++) mean[k] += c[i][k] * w;
    all += w;
  }
  float cov[3][3] = {}, axis[3] = { .6f, .6f, .5f };
  for (float& v : mean) v /= all;
  for (auto& p : c)
    for (int a = 0; a < 3; a++)
      for (int b = 0; b < 3; b++) cov[a][b] += (p[a] - mean[a]) * (p[b] - mean[b]) * (p[3] + 1e-3f);
  for (int n = 0; n < 12; n++) {
    float q[3] = {}, l = 1e-12f;
    for (int a = 0; a < 3; a++) {
      for (int b = 0; b < 3; b++) q[a] += cov[a][b] * axis[b];
      q[a] += axis[a] * 1e-6f;
      l += q[a] * q[a];
    }
    for (int a = 0; a < 3; a++) axis[a] = q[a] / std::sqrt(l);
  }
  float lo = 1e9f, hi = -1e9f;
  for (auto& p : c)
    if (p[3] > .03f) {
      float t = 0;
      for (int k = 0; k < 3; k++) t += (p[k] - mean[k]) * axis[k];
      lo = std::min(lo, t);
      hi = std::max(hi, t);
    }
  if (lo > hi) lo = hi = 0;
  const float in = (hi - lo) / 32;
  float e[4][3];
  auto pack = [&](float t, float* q) {
    const int r = (int)std::lround(Clamp(mean[0] + axis[0] * t) * 31), g = (int)std::lround(Clamp(mean[1] + axis[1] * t) * 63),
              b = (int)std::lround(Clamp(mean[2] + axis[2] * t) * 31);
    q[0] = r / 31.0f;
    q[1] = g / 63.0f;
    q[2] = b / 31.0f;
    return (unsigned)(r << 11 | g << 5 | b);
  };
  unsigned c0 = pack(hi - in, e[0]), c1 = pack(lo + in, e[1]);
  if (c0 < c1) {
    std::swap(c0, c1);
    std::swap(e[0], e[1]);
  }
  for (int k = 0; k < 3; k++) {
    e[2][k] = (2 * e[0][k] + e[1][k]) / 3;
    e[3][k] = (e[0][k] + 2 * e[1][k]) / 3;
  }
  unsigned bits = 0;
  for (int i = 0; i < 16; i++) {
    int best = 0;
    float least = 1e9f;
    for (int n = 0; n < 4; n++) {
      float d = 0;
      for (int k = 0; k < 3; k++) d += powf(c[i][k] - e[n][k], 2);
      if (d < least) {
        least = d;
        best = n;
      }
    }
    bits |= best << i * 2;
  }
  memcpy(out, &alpha, 8);
  out[8] = (unsigned char)c0;
  out[9] = (unsigned char)(c0 >> 8);
  out[10] = (unsigned char)c1;
  out[11] = (unsigned char)(c1 >> 8);
  memcpy(out + 12, &bits, 4);
}
static void Save(Image m, const std::string& path) {
  std::vector<Image> levels{ m };
  while (std::min(levels.back().w, levels.back().h) > 8) {
    const Image& p = levels.back();
    Image q{ p.w / 2, p.h / 2, std::vector<float>(p.w * p.h) };
    for (int y = 0; y < q.h; y++)
      for (int x = 0; x < q.w; x++) {
        float c[4] = {};
        for (int n = 0; n < 4; n++) {
          const float* v = &p.p[((y * 2 + n / 2) * p.w + x * 2 + n % 2) * 4];
          for (int k = 0; k < 3; k++) c[k] += v[k] * v[3];
          c[3] += v[3];
        }
        for (int k = 0; k < 3; k++) q.p[(y * q.w + x) * 4 + k] = c[k] / std::max(c[3], 1e-3f);
        q.p[(y * q.w + x) * 4 + 3] = c[3] / 4;
      }
    levels.push_back(q);
  }
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) {
    printf("cannot write %s\n", path.c_str());
    exit(1);
  }
  const unsigned head[3] = { (unsigned)m.w, (unsigned)m.h, (unsigned)levels.size() };
  fwrite(head, 4, 3, f);
  for (const Image& l : levels)
    for (int y = 0; y < l.h / 4; y++)
      for (int x = 0; x < l.w / 4; x++) {
        unsigned char b[16];
        Block(l, x, y, b);
        fwrite(b, 1, 16, f);
      }
  fclose(f);
}
static void SaveBmp(const Image& m, const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return;
  const int row = (m.w * 3 + 3) & ~3;
  unsigned char head[54] = { 'B', 'M' };
  auto put = [&](int at, int v) {
    for (int i = 0; i < 4; i++) head[at + i] = (unsigned char)(v >> i * 8);
  };
  put(2, 54 + row * m.h);
  put(10, 54);
  put(14, 40);
  put(18, m.w);
  put(22, m.h);
  head[26] = 1;
  head[28] = 24;
  put(34, row * m.h);
  fwrite(head, 1, 54, f);
  for (int y = m.h - 1; y >= 0; y--) {
    for (int x = 0; x < m.w; x++) {
      const float* p = &m.p[(y * m.w + x) * 4];
      for (int k = 2; k >= 0; k--) fputc((int)(Clamp(p[k] * p[3] + .25f * (1 - p[3])) * 255), f);
    }
    for (int i = m.w * 3; i < row; i++) fputc(0, f);
  }
  fclose(f);
}

// ================================================================ the plates. The windows are the same as kWindow in src\Lock3D.cpp
static const float kWindow[4][2] = { { 1.04f, 1.00f }, { 1.08f, 1.00f }, { 1.06f, 1.02f }, { 1.02f, .94f } };
struct Game {
  const char* name;
  C3 tint;
  Kind bands;
};
static const Game kGames[3] = { { "g1", { .90f, .97f, 1.08f }, IRON }, { "g2", { 1.10f, .98f, .94f }, BROWN }, { "km", { 1, 1, 1 }, BLACK } };

static void Case(Scene& s, int level, const Game& g) {
  const float hx = kWindow[level][0], hy = kWindow[level][1], R = s.R, px = R / 165;
  const int N = W * H;
  auto window = [&](float x, float y) { return Box(x, y, hx, hy, .03f); };
  Map d(N), h;
  if (level == 0) {
    const Map wob = s.Cloud(120 * px, 4), bend = s.Cloud(210 * px, 3);
    for (int i = 0; i < N; i++) {
      const float x = s.X(i), y = s.Y(i), w = (wob[i] - .5f) * .13f;
      d[i] = std::max(std::max(Box(x - .02f, y + .02f, 1.42f, 1.46f, .08f) + w, x - y - 2.66f + w * .6f), -(window(x, y) + w * .35f));
    }
    h = s.Bevel(d, 6 * px, 7 * px);
    for (int i = 0; i < N; i++) h[i] += (bend[i] - .5f) * 15 * px + 14 * px * Smooth(1.75f, 2.55f, -s.X(i) + s.Y(i));
    s.Put(d, s.Work(h, IRON, .50f, 1.1f, g.tint * C3{ .92f, .80f, .72f }, 70, 1.1f), (int)(12 * px));
    s.Rivets({ { -1.22f, -1.24f }, { 1.20f, -1.19f }, { -1.22f, 1.23f }, { 1.21f, 1.22f } }, .105f, IRON, g.tint, .45f);
    s.Rivets({ { -1.22f, 0 }, { 1.24f, .02f } }, .075f, IRON, g.tint, .5f);
  } else if (level == 1) {
    d = s.Each([&](float x, float y) {
      return std::max({ std::fabs(y) - .56f, std::fabs(x) - 2.36f - .16f * cosf(Clamp(y / .56f, -1, 1) * 3.14159f), 1.2f - std::fabs(x) });
    });
    h = s.Bevel(d, 10 * px, 9 * px);
    for (int i = 0; i < N; i++) h[i] -= 4 * px * expf(-powf((std::fabs(s.Y(i)) - .43f) * 55, 2));
    s.Put(d, s.Work(h, g.bands, .45f, 1, g.tint, 60), (int)(12 * px));
    s.Rivets({ { 1.95f, -.25f }, { 1.95f, .25f }, { -1.95f, -.25f }, { -1.95f, .25f } }, .085f, g.bands, g.tint);
    d = s.Each([&](float x, float y) { return std::max(Box(x, y, 1.50f, 1.42f, .10f), -window(x, y)); });
    h = s.Bevel(d, 11 * px, 13 * px);
    for (int i = 0; i < N; i++) h[i] -= 6 * px * expf(-powf((Box(s.X(i), s.Y(i), 1.41f, 1.33f, .06f)) * 42, 2));
    s.Put(d, s.Work(h, IRON, .38f, .9f, g.tint, 90), (int)(15 * px));
    const Map e = s.Each([&](float x, float y) { return std::fabs(Box(x, y, hx + .085f, hy + .085f, .05f)) - .075f; });
    s.Put(e, s.Work(s.Round(e, .075f * R, 10 * px), IRON, .3f, .6f, g.tint, 30), (int)(6 * px));
    s.Rivets({ { -1.31f, -1.23f }, { 1.31f, -1.23f }, { -1.31f, 1.23f }, { 1.31f, 1.23f } }, .085f, IRON, g.tint, .25f);
  } else if (level == 2) {
    // wrought work as on the doors of the city
    d = s.Each([&](float x, float y) {
      const float ax = std::fabs(x);
      if (ax < 1.2f) return 9.0f;
      float q = Path(ax, y, { { 1.3f, 0.f }, { 3.05f, 0.f } }, .125f, .085f);
      static const std::vector<std::vector<P2>> big = [] {
        std::vector<std::vector<P2>> v;
        for (float k : { -1.f, 1.f }) {
          std::vector<P2> p{ { 1.55f, 0.f }, { 1.80f, k * .10f }, { 2.02f, k * .30f }, { 2.12f, k * .55f } },
              c = Spiral(1.84f, k * .60f, .285f, 0, .95f, k, .22f);
          p.insert(p.end(), c.begin(), c.end());
          v.push_back(p);
        }
        return v;
      }();
      static const std::vector<std::vector<P2>> small = [] {
        std::vector<std::vector<P2>> v;
        for (float k : { -1.f, 1.f }) {
          std::vector<P2> p{ { 2.35f, 0.f }, { 2.55f, k * .07f }, { 2.70f, k * .20f } }, c = Spiral(2.52f, k * .25f, .185f, -.27f * k, .85f, k, .25f);
          p.insert(p.end(), c.begin(), c.end());
          v.push_back(p);
        }
        return v;
      }();
      for (auto& p : big) q = std::min(q, Path(ax, y, p, .085f, .050f));
      for (auto& p : small) q = std::min(q, Path(ax, y, p, .062f, .040f));
      for (float k : { -1.f, 1.f }) q = std::min({ q, std::hypot(ax - 1.84f, y - k * .60f) - .095f, std::hypot(ax - 3.13f, y - k * .15f) - .09f });
      return std::min({ q, std::hypot((ax - 3.28f) / 1.65f, y) - .115f, std::hypot(ax - 2.24f, y) - .15f });
    });
    s.Put(d, s.Work(s.Round(d, .105f * R, 13 * px), g.bands, .28f, .7f, g.tint, 50, .6f), (int)(11 * px));
    const std::vector<P2> vine = Spiral(.42f, 1.27f, .115f, 3.1f, 1.1f, 1, .2f),
                          leaf = { { .30f, 1.30f }, { .22f, 1.27f }, { .14f, 1.25f }, { .07f, 1.255f }, { 0.f, 1.28f } },
                          stem = { { .53f, 1.24f }, { .62f, 1.22f }, { .72f, 1.21f }, { .82f, 1.215f }, { .92f, 1.235f }, { 1.02f, 1.265f }, { 1.12f, 1.28f } };
    d = s.Each([&](float x, float y) {
      const float ax = std::fabs(x), ay = std::fabs(y), c = Clamp(x, -1.42f, 1.42f);
      return std::max({ Box(x, y, 1.42f, 1.50f - .08f * cosf(c * 4.4f), .05f), -(std::hypot(ax - 1.49f, ay - 1.57f) - .24f), -window(x, y) });
    });
    h = s.Bevel(d, 10 * px, 12 * px);
    for (int i = 0; i < N; i++) {
      const float x = s.X(i), y = s.Y(i), ax = std::fabs(x), ay = std::fabs(y),
                  cut = std::min({ Path(ax, ay - .11f, vine, .020f, .012f), Path(ax, ay - .11f, leaf, .016f, .020f), Path(ax, ay - .11f, stem, .016f, .006f) });
      if (window(x, y) > .1f) h[i] -= 5 * px * expf(-powf((d[i] * R / px + 20) / 2.6f, 2));
      h[i] -= 5 * px * Smooth(.012f, -.012f, cut);
    }
    s.Put(d, s.Work(h, IRON, .18f, .6f, g.tint, 70, .6f), (int)(15 * px));
    // a golden cord around the window
    const Map e = s.Each([&](float x, float y) { return std::fabs(Box(x, y, hx + .10f, hy + .10f, .10f)) - .088f; });
    h = s.Round(e, .088f * R, 12 * px);
    for (int i = 0; i < N; i++) {
      const float x = s.X(i), y = s.Y(i), side = Box(x, y, hx + .10f, hy + .10f, .10f),
                  along = std::fabs(x) - hx > std::fabs(y) - hy ? (x > 0 ? y : -y) : (y > 0 ? -x : x);
      h[i] += 4 * px * cosf(along * 40 + side * 22);
    }
    s.Put(e, s.Work(h, BRASS, .45f, .4f, { 1, 1, 1 }, 30, .3f), (int)(7 * px));
    s.Rivets({ { -1.33f, 0.f }, { 1.33f, 0.f } }, .06f, BRASS, { 1, 1, 1 }, .3f);
  } else {
    // the wheel of blades from the doors of the old temple
    const Map wob = s.Cloud(160 * px, 3);
    for (int i = 0; i < N; i++) d[i] = std::max(std::hypot(s.X(i), s.Y(i)) - 2.02f + (wob[i] - .5f) * .02f, -window(s.X(i), s.Y(i)));
    h = s.Bevel(d, 12 * px, 14 * px);
    for (int i = 0; i < N; i++) h[i] -= 10 * px * Smooth(1.80f, 1.76f, std::hypot(s.X(i), s.Y(i)));
    s.Put(d, s.Work(h, g.bands, .25f, 1, g.tint, 80), (int)(18 * px));
    Map e(N, 9), b(N);
    for (int n = 0; n < 12; n++) {
      const float a = n * 6.283f / 12, c = cosf(a), k = sinf(a);
      for (int i = 0; i < N; i++) {
        const float x = s.X(i), y = s.Y(i), qx = x * c + y * k, qy = -x * k + y * c;
        const float o = std::max({ std::hypot(qx + .02f, qy + 1.52f) - .300f, -(std::hypot(qx - .30f, qy + 1.63f) - .27f), 1.27f - std::hypot(x, y) });
        if (o < 0) b[i] = 20 * px * std::sqrt(Clamp(1 - powf(Clamp(1 + o / .24f), 2))) + 3 * px * Smooth(-.10f, -.02f, o);
        e[i] = std::min(e[i], o);
      }
    }
    s.Put(e, s.Work(b, BRONZE, .5f, .9f, { 1, 1, 1 }, 60, .6f), (int)(7 * px));
    std::vector<P2> ring;
    for (int i = 0; i < 30; i++) ring.push_back({ sinf(i * 6.283f / 30) * 1.905f, -cosf(i * 6.283f / 30) * 1.905f });
    s.Rivets(ring, .088f, BRONZE, { 1, 1, 1 }, .4f);
    // a square of gold in the wheel
    e = s.Each([&](float x, float y) { return std::fabs(Box(x, y, hx + .075f, hy + .075f, .04f)) - .070f; });
    h = s.Round(e, .070f * R, 11 * px);
    for (int i = 0; i < N; i++) {
      const float x = s.X(i), y = s.Y(i);
      h[i] += 3 * px * cosf((std::fabs(x) - hx > std::fabs(y) - hy ? y : x) * 52);
    }
    s.Put(e, s.Work(h, GOLD, .35f, .4f, { 1, 1, 1 }, 30, .3f), (int)(7 * px));
  }
}

// ================================================================ the parts. The same places as in src\Lock3D.cpp, 146 pixels of the picture for one unit
static Image Parts(const Game& g) {
  const float R = 292, texel = 2, px = R / 165;
  const int N = W * H;
  Image all{ 512, 512, std::vector<float>(512 * 512 * 4) };
  auto part = [&](unsigned seed, int x, int y, int w, int h, float gain, const std::function<void(Scene&)>& paint) {
    Scene s(R, seed);
    s.Torch(-.42f, -.52f, .66f);
    paint(s);
    const Image m = Export(s, 0, 0, w, h, texel, gain);
    for (int j = 0; j < h; j++) memcpy(&all.p[((y + j) * 512 + x) * 4], &m.p[j * w * 4], w * 16);
  };
  // the rail of the tumblers
  part(4, 0, 64, 384, 64, 1.2f, [&](Scene& s) {
    Map d = s.Each([](float x, float y) { return Box(x, y, 1.29f, .15f, .02f); });
    Map h = s.Bevel(d, 8 * px, 9 * px);
    for (int i = 0; i < N; i++) {
      const float y = std::fabs(s.Y(i));
      h[i] -= 3 * px * expf(-powf((y - .095f) * 95, 2));
    }
    s.Put(d, s.Work(h, IRON, .30f, 1, g.tint, 60), 0);
    std::vector<P2> at;
    for (int k = -4; k <= 4; k++) at.push_back({ k * .29f, 0.f });
    const Map e = s.Each([&](float x, float y) {
      float q = 9;
      for (auto& p : at) q = std::min(q, std::fabs(x - p.first) * .8f + std::fabs(y) - .058f);
      return q;
    });
    s.Put(e, s.Work(s.Bevel(e, 4 * px, 4 * px), BRASS, .3f, .5f, { 1, 1, 1 }, 10, .2f), 4);
  });
  // the back of the lock: sheet iron, black from soot
  part(5, 0, 128, 256, 256, .75f, [&](Scene& s) {
    const Map d(N, -1);
    Map h(N);
    for (int i = 0; i < N; i++) h[i] = 3 * px * cosf(s.X(i) * 9) * cosf(s.Y(i) * 7 + s.X(i) * 2);
    s.Put(d, s.Work(h, IRON, .70f, 1.7f, g.tint * C3{ .8f, .72f, .66f }, 90, 1.7f), 0);
  });
  // a tumbler: a forged bar with a shoulder of brass and a foot for the pick
  part(6, 384, 0, 80, 256, 1.3f, [&](Scene& s) {
    Map d = s.Each([](float x, float y) {
      const float body = Box(x, y - .02f, .140f - .010f * Clamp((y + .8f) / 1.6f), .74f, .03f);
      // the foot gets wider and ends in a blunt wedge
      const float foot = std::max(std::fabs(x) - (.125f + .105f * Smooth(.38f, .60f, y) - .15f * Smooth(.66f, .84f, y)), std::max(.36f - y, y - .82f));
      const float eye = std::hypot(x, y + .72f) - .150f;
      return std::max(std::min({ body, foot, eye }), -(std::hypot(x, y + .73f) - .060f));
    });
    Map h = s.Bevel(d, 14 * px, 13 * px);
    // the marks of the hammer, and a rune cut in
    for (int i = 0; i < N; i++) {
      const float x = s.X(i), y = s.Y(i);
      h[i] += 1.2f * px * cosf(y * 26 + x * 5) * Smooth(-.1f, 0, y) * Smooth(.45f, .35f, y);
      const float rune = std::min(
          { Segment(x, y, { 0.f, .08f }, { 0.f, .36f }), Segment(x, y, { 0.f, .12f }, { .055f, .19f }), Segment(x, y, { 0.f, .22f }, { -.055f, .29f }) });
      h[i] -= 4.5f * px * Smooth(.020f, .004f, rune);
    }
    s.Put(d, s.Work(h, IRON, .28f, .9f, g.tint, 40, .7f), 0);
    const Map e = s.Each([](float x, float y) { return Box(x, y + .28f, .195f, .095f, .025f); });
    h = s.Bevel(e, 9 * px, 10 * px);
    for (int i = 0; i < N; i++) h[i] -= 3 * px * expf(-powf((s.Y(i) + .28f) * 70, 2));
    s.Put(e, s.Work(h, BRASS, .28f, .6f, { 1, 1, 1 }, 25, .4f), 8);
  });
  // a leaf spring, along its length
  part(7, 464, 0, 48, 256, 1.2f, [&](Scene& s) {
    const Map d = s.Each([](float x, float y) { return Box(x, y, .13f, .84f, .02f); });
    s.Put(d, s.Work(s.Round(d, .13f * R, 8 * px), STEEL, .35f, .8f, { .9f, .92f, 1 }, 60, .5f), 0);
  });
  // the pin of the plates
  part(8, 256, 128, 64, 64, 1.5f, [&](Scene& s) {
    const Map d = s.Each([](float x, float y) { return std::hypot(x, y) - .185f; });
    Map h(N);
    for (int i = 0; i < N; i++) {
      const float q = std::hypot(s.X(i), s.Y(i));
      h[i] = 30 * px * std::sqrt(Clamp(1 - q * q / .036f)) - 5 * px * expf(-powf((q - .135f) * 60, 2));
    }
    s.Put(d, s.Work(h, COPPER, .06f, .35f, { 1.35f, .85f, .75f }, 6, .2f), 0);
  });
  // the catch that falls below the shoulder of a tumbler
  part(9, 320, 128, 64, 64, 1.4f, [&](Scene& s) {
    Map d = s.Each([](float x, float y) {
      return std::min(std::hypot(x + .09f, y) - .085f, Path(x, y, { { -.09f, 0.f }, { .05f, .01f }, { .185f, .045f } }, .075f, .022f));
    });
    s.Put(d, s.Work(s.Round(d, .07f * R, 9 * px), BRASS, .22f, .5f, { 1, 1, 1 }, 12, .3f), 0);
    s.Rivets({ { -.09f, 0.f } }, .042f, IRON, g.tint, .2f);
  });
  return all;
}

// ================================================================ the plates that stand one behind the other. The same shape as kShape in src\Lock3D.cpp
// 213 pixels of the picture for one unit: the face, the top with its holes, a plain band for the sides, and one piece of the bolt
static Image Stack(int level) {
  const float R = 373, texel = 1.75f, px = R / 165;
  const int N = W * H;
  Image all{ 512, 512, std::vector<float>(512 * 512 * 4) };
  auto part = [&](unsigned seed, int x, int y, int w, int h, float gain, const std::function<void(Scene&)>& paint) {
    Scene s(R, seed + level * 20);
    s.Torch(-.42f, -.52f, .66f);
    paint(s);
    const Image m = Export(s, 0, 0, w, h, texel, gain);
    for (int j = 0; j < h; j++) memcpy(&all.p[((y + j) * 512 + x) * 4], &m.p[j * w * 4], w * 16);
  };
  const Kind body = level == 2 ? STEEL : level == 3 ? BLACK : IRON, trim = level == 2 ? BRASS : level == 3 ? GOLD : level == 1 ? BROWN : IRON;
  const float rust = level == 0 ? .55f : level == 1 ? .30f : .12f;
  const C3 plain = level == 0 ? C3{ .95f, .82f, .74f } : level == 3 ? C3{ 1.5f, 1.45f, 1.6f } : C3{ 1, 1, 1 };
  auto outline = [](float x, float y) {
    const float r = x > 0 ? .26f : .10f;
    const float box = Box(x, y, 1.20f, .60f, r), horns = std::min(std::hypot(x + 1.155f, y + .60f) - .045f, std::hypot(x + .85f, y + .60f) - .055f);
    return std::max(std::min(box, horns), -(std::hypot(x + 1.02f, y + .64f) - .13f));
  };
  auto slot = [](float x, float y) {
    return std::min(Box(x - .12f, y - .06f, .80f, .040f, .035f),
                    std::min(std::hypot(x - .12f, y - .06f) - .105f, std::hypot(std::fabs(x - .12f) - .80f, y - .06f) - .065f));
  };
  part(21, 0, 0, 512, 288, 1.05f, [&](Scene& s) {
    const Map d = s.Each(outline);
    Map h = s.Bevel(d, 9 * px, 9 * px);
    // the field inside the rim lies deeper
    for (int i = 0; i < N; i++) h[i] -= 9 * px * Smooth(-.075f, -.115f, d[i]) + 6 * px * expf(-powf(slot(s.X(i), s.Y(i)) * 26, 2)) * -1.0f;
    s.Put(d, s.Work(h, body, rust, level == 0 ? 1.2f : .8f, plain * C3{ .8f, .8f, .8f }, 90, level == 0 ? 1.2f : .7f), 0);
    if (level) {
      const Map e = s.Each([&](float x, float y) { return std::fabs(outline(x, y) + .095f) - .016f; });
      s.Put(e, s.Work(s.Round(e, .016f * R, 5 * px), trim, .25f, .6f, { 1, 1, 1 }, 20, .3f), 4);
    }
    if (level == 0) s.Rivets({ { -.95f, .42f }, { 1.02f, .40f }, { 1.02f, -.38f } }, .055f, IRON, { 1, 1, 1 }, .5f);
    if (level == 1) s.Rivets({ { -.98f, .43f }, { 0.f, .45f }, { .98f, .43f }, { .98f, -.40f }, { 0.f, -.42f } }, .045f, IRON, { 1, 1, 1 }, .3f);
    if (level == 2) {
      // vines on both sides of the slot
      const std::vector<P2> a = Spiral(-.62f, .33f, .10f, 0, 1.05f, 1, .25f), b = Spiral(.86f, .33f, .10f, 3.14f, 1.05f, -1, .25f), c = [] {
        std::vector<P2> v;
        for (int i = 0; i <= 40; i++) v.push_back({ -.51f + i * .0315f, .355f - .035f * cosf(i * 6.283f / 10) });
        return v;
      }();
      const Map e = s.Each([&](float x, float y) {
        y = std::fabs(y - .06f) + .06f;
        return std::min({ Path(x, y - .02f, a, .022f, .010f), Path(x, y - .02f, b, .022f, .010f), Path(x, y - .02f, c, .014f, .014f) });
      });
      s.Put(e, s.Work(s.Round(e, .02f * R, 5 * px), BRASS, .3f, .5f, { 1, 1, 1 }, 20, .3f), 4);
    }
    if (level == 3) {
      // the blades of the old temple
      Map e(N, 9);
      for (int i = 0; i < N; i++)
        for (int k = 0; k < 6; k++)
          for (int side = 0; side < 2; side++) {
            const float x = s.X(i) + .62f - k * .30f, y = (s.Y(i) - .06f) * (side ? 1 : -1) - .27f;
            e[i] = std::min(e[i], std::max(std::hypot(x, y) - .115f, -(std::hypot(x - .07f, y + .045f) - .095f)));
          }
      s.Put(e, s.Work(s.Round(e, .05f * R, 8 * px), GOLD, .3f, .6f, { 1, 1, 1 }, 20, .4f), 5);
    }
    const Map o = s.Each(slot);
    Paint dark(N);
    for (int i = 0; i < N; i++) dark[i] = C3{ .30f, .24f, .17f } * (.004f + .16f * expf(std::min(o[i], 0.0f) * 55) * Clamp((s.Y(i) - .06f) * 14));
    s.Put(o, dark, 0);
  });
  part(22, 0, 288, 512, 64, 1.55f, [&](Scene& s) {
    const Map d = s.Each([](float x, float y) { return Box(x, y, 1.30f, .150f, .0f); });
    Map h(N);
    for (int i = 0; i < N; i++) {
      const float x = s.X(i) - .12f, y = s.Y(i);
      h[i] = 6 * px * Smooth(.135f, .105f, std::fabs(y)) - 2.5f * px * expf(-powf((std::fabs(y) - .092f) * 100, 2));
      for (int k = -3; k <= 3; k++) h[i] += 2.5f * px * expf(-powf((std::hypot(x - k * .25f, y) - .078f) * 65, 2));
    }
    s.Put(d, s.Work(h, body, rust * .8f, .9f, plain, 90, .7f), 0);
    if (level > 1)
      for (const float k : { -1.0f, 1.0f }) {
        const Map e = s.Each([&](float, float y) { return std::fabs(y - k * .112f) - .012f; });
        s.Put(e, s.Work(s.Round(e, .012f * R, 4 * px), trim, .2f, .5f, { 1, 1, 1 }, 20, .3f), 3);
      }
    const Map ring = s.Each([](float x, float y) { return std::fabs(std::hypot(x - .12f, y) - .078f) - .017f; });
    s.Put(ring, s.Work(s.Round(ring, .017f * R, 5 * px), GOLD, .1f, .4f, { 1.1f, 1.1f, 1.1f }, 5, .2f), 3);
    const Map o = s.Each([](float x, float y) {
      float q = 9;
      for (int k = -3; k <= 3; k++) q = std::min(q, std::hypot(x - .12f - k * .25f, y) - .060f);
      return q;
    });
    Paint dark(N);
    for (int i = 0; i < N; i++) dark[i] = C3{ .30f, .24f, .18f } * (.004f + .20f * expf(o[i] * 70) * Clamp(s.Y(i) * 16));
    s.Put(o, dark, 0);
  });
  part(23, 0, 352, 512, 64, 1.45f, [&](Scene& s) {
    Map h(N);
    for (int i = 0; i < N; i++) {
      const float y = std::fabs(s.Y(i));
      h[i] = 6 * px * Smooth(.135f, .105f, y) - 2.5f * px * expf(-powf((y - .092f) * 100, 2));
    }
    s.Put(Map(N, -1), s.Work(h, body, rust, .9f, plain, 90, .8f), 0);
    if (level > 1)
      for (const float k : { -1.0f, 1.0f }) {
        const Map e = s.Each([&](float, float y) { return std::fabs(y - k * .112f) - .012f; });
        s.Put(e, s.Work(s.Round(e, .012f * R, 4 * px), trim, .2f, .5f, { 1, 1, 1 }, 20, .3f), 3);
      }
  });
  // along the bolt: one piece with a ring at its end
  part(24, 0, 416, 512, 96, 1.5f, [&](Scene& s) {
    Map h(N);
    for (int i = 0; i < N; i++)
      h[i] = 8 * px * expf(-powf((s.X(i) + 1.06f) * 14, 2)) - 5 * px * expf(-powf((s.X(i) + .90f) * 30, 2)) + 2 * px * cosf(s.X(i) * 5 + 1);
    s.Put(Map(N, -1), s.Work(h, level == 2 ? BRASS : level == 3 ? BRONZE : STEEL, rust * .8f, 1, { 1, 1, 1 }, 90, .8f), 0);
  });
  return all;
}

int main(int argc, char** argv) {
  const std::string art = argc > 1 ? argv[1] : "art", look = argc > 2 ? argv[2] : "";
  static const char* const names[4] = { "simple", "solid", "master", "legend" };
  std::vector<std::thread> work;
  for (int l = 0; l < 4; l++)
    work.emplace_back([&, l] {
      const Image m = Stack(l);
      Save(m, art + "/all/" + names[l] + "_stack.dxt");
      if (!look.empty()) SaveBmp(m, look + "/stack_" + names[l] + ".bmp");
    });
  for (const Game& g : kGames) {
    work.emplace_back([&, g] {
      const Image m = Parts(g);
      Save(m, art + "/" + g.name + "/parts.dxt");
      if (!look.empty()) SaveBmp(m, look + "/" + g.name + "_parts.bmp");
    });
    for (int l = 0; l < 4; l++)
      work.emplace_back([&, g, l] {
        Scene s(120, l + 5);
        Case(s, l, g);
        // the same size as the other plates: 512 pixels for 512 * 2.25 / 165 units
        const Image m = Export(s, 0, 0, 512, 512, 2.25f / 165 * 120);
        Save(m, art + "/" + g.name + "/" + names[l] + "_case.dxt");
        if (!look.empty()) SaveBmp(m, look + "/" + g.name + "_" + names[l] + ".bmp");
      });
  }
  for (auto& t : work) t.join();
  puts("painted");
}
