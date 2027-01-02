// Draws the locks into files, without the game:  preview <folder of the pictures, for example art\km> <folder for the results>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../src/Lock3D.h"
using namespace lock3d;

struct Image {
  int w = 0, h = 0;
  std::vector<float> rgba;
};
// the first level of a file from cargo xtask texture: DXT3
static Image Load(const std::string& path) {
  Image m;
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) {
    printf("missing: %s\n", path.c_str());
    exit(1);
  }
  unsigned head[3];
  fread(head, 4, 3, f);
  m.w = head[0];
  m.h = head[1];
  std::vector<unsigned char> b(m.w * m.h);
  fread(b.data(), 1, b.size(), f);
  fclose(f);
  m.rgba.resize(m.w * m.h * 4);
  for (int i = 0; i < (m.w / 4) * (m.h / 4); i++) {
    const unsigned char* q = &b[i * 16];
    const unsigned c0 = q[8] | q[9] << 8, c1 = q[10] | q[11] << 8, bits = q[12] | q[13] << 8 | q[14] << 16 | (unsigned)q[15] << 24;
    float c[4][3];
    for (int k = 0; k < 2; k++) {
      const unsigned v = k ? c1 : c0;
      c[k][0] = (v >> 11) / 31.0f;
      c[k][1] = (v >> 5 & 63) / 63.0f;
      c[k][2] = (v & 31) / 31.0f;
    }
    for (int k = 0; k < 3; k++) {
      c[2][k] = (2 * c[0][k] + c[1][k]) / 3;
      c[3][k] = (c[0][k] + 2 * c[1][k]) / 3;
    }
    for (int p = 0; p < 16; p++) {
      float* o = &m.rgba[(((i / (m.w / 4)) * 4 + p / 4) * m.w + (i % (m.w / 4)) * 4 + p % 4) * 4];
      for (int k = 0; k < 3; k++) o[k] = c[bits >> p * 2 & 3][k];
      o[3] = (q[p / 2] >> (p % 2 * 4) & 15) / 15.0f;
    }
  }
  return m;
}
struct Screen : Canvas {
  int w, h, polygons = 0;
  std::vector<float> rgb;
  Image pictures[kPictures];
  Screen(int width, int height) : w(width), h(height), rgb(width * height * 3) {
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++)
        for (int k = 0; k < 3; k++) rgb[(y * w + x) * 3 + k] = (k == 0 ? 0.30f : k == 1 ? 0.27f : 0.22f) * (0.7f + 0.3f * y / h);
  }
  void Polygon(Picture picture, bool add, const Vertex* v, int n) override {
    polygons++;
    for (int i = 1; i + 1 < n; i++) Triangle(pictures[picture], add, v[0], v[i], v[i + 1]);
  }
  void Triangle(const Image& m, bool add, const Vertex& a, const Vertex& b, const Vertex& c) {
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (std::fabs(area) < 1e-5f) return;
    const int x0 = std::max(0, (int)std::min({ a.x, b.x, c.x })), x1 = std::min(w - 1, (int)std::max({ a.x, b.x, c.x }) + 1),
              y0 = std::max(0, (int)std::min({ a.y, b.y, c.y })), y1 = std::min(h - 1, (int)std::max({ a.y, b.y, c.y }) + 1);
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        const float px = x + 0.5f, py = y + 0.5f;
        const float wb = ((px - a.x) * (c.y - a.y) - (py - a.y) * (c.x - a.x)) / area, wc = ((b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x)) / area,
                    wa = 1 - wb - wc;
        // an edge belongs to one of the two triangles
        if (wa < 0 || wb <= 0 || wc < 0) continue;
        float s[8];
        for (int k = 2; k < 8; k++) s[k] = (&a.x)[k] * wa + (&b.x)[k] * wb + (&c.x)[k] * wc;
        float t[4] = { 1, 1, 1, 1 };
        if (m.w) {
          const float u = std::clamp(s[2] * m.w - 0.5f, 0.0f, m.w - 1.001f), q = std::clamp(s[3] * m.h - 0.5f, 0.0f, m.h - 1.001f);
          const int ui = (int)u, qi = (int)q;
          const float fu = u - ui, fq = q - qi;
          for (int k = 0; k < 4; k++)
            t[k] = (m.rgba[(qi * m.w + ui) * 4 + k] * (1 - fu) + m.rgba[(qi * m.w + ui + 1) * 4 + k] * fu) * (1 - fq) +
                   (m.rgba[((qi + 1) * m.w + ui) * 4 + k] * (1 - fu) + m.rgba[((qi + 1) * m.w + ui + 1) * 4 + k] * fu) * fq;
        }
        const float al = std::clamp(t[3] * s[7], 0.0f, 1.0f);
        float* o = &rgb[(y * w + x) * 3];
        for (int k = 0; k < 3; k++) o[k] = std::min(1.0f, o[k] * (add ? 1 : 1 - al) + t[k] * std::clamp(s[4 + k], 0.0f, 1.0f) * al);
      }
  }
};
static void Save(const std::string& path, const std::vector<unsigned char>& bgr, int w, int h) {
  FILE* f = fopen(path.c_str(), "wb");
  const int row = (w * 3 + 3) & ~3, size = 54 + row * h;
  unsigned char head[54] = { 'B', 'M' };
  auto put = [&](int at, int v) {
    for (int i = 0; i < 4; i++) head[at + i] = (unsigned char)(v >> i * 8);
  };
  put(2, size);
  put(10, 54);
  put(14, 40);
  put(18, w);
  put(22, h);
  head[26] = 1;
  head[28] = 24;
  put(34, row * h);
  fwrite(head, 1, 54, f);
  for (int y = h - 1; y >= 0; y--) {
    fwrite(&bgr[y * w * 3], 1, w * 3, f);
    fwrite("\0\0\0", 1, row - w * 3, f);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  const std::string art = argc > 1 ? argv[1] : "art/km", out = argc > 2 ? argv[2] : ".";
  const int w = argc > 3 ? atoi(argv[3]) : 960, h = w * 9 / 16;
  static const char *const levels[4] = { "simple", "solid", "master", "legend" }, *const letters[4] = { "LRL", "RRLLR", "LLLLRRL", "RLLLLRLRLRLLLRL" },
                           *const modes[4] = { "feel", "rings", "tumblers", "plates" };
  for (int m = 0; m < 4; m++) {
    std::vector<unsigned char> sheet(w * 2 * h * 2 * 3);
    int most = 0;
    for (int l = 0; l < 4; l++) {
      Screen s(w, h);
      s.pictures[PLATE] = Load(art + "/" + levels[l] + ".dxt");
      s.pictures[PLUG] = Load(art + "/" + levels[l] + "_plug.dxt");
      s.pictures[CASE] = Load(art + "/" + levels[l] + "_case.dxt");
      s.pictures[STACK] = Load(art + "/../all/" + levels[l] + "_stack.dxt");
      s.pictures[PARTS] = Load(art + "/parts.dxt");
      s.pictures[PICK] = Load(art + "/pick.dxt");
      s.pictures[WRENCH] = Load(art + "/wrench.dxt");
      LockGame g;
      g.NewLock(MakeSetup((Mode)m, MEDIUM, l, Thief{}), letters[l], 5 + l);
      Lock lock;
      lock.Reset(g);
      auto step = [&](float move, bool turning) {
        const auto e = g.Step(1 / 60.0f, move, turning);
        lock.Update(g, e, 1 / 60.0f);
        return e;
      };
      // half way through the lock
      const int until = l == 0 ? 0 : std::max(1, g.setup.stages / 2);
      if (m == PLATES) {
        for (int i = 0; i < g.setup.away * 2 / 3; i++) {
          int which, to;
          g.BestPush(which, to);
          while (g.at != which) lock.Update(g, g.Step(1 / 60.0f, 0, false, g.at < which ? 1 : -1), 1 / 60.0f);
          step((float)to, false);
          for (int k = 0; k < 30; k++) step(0, false);
        }
        if (l == 2)
          for (int i = 0; i < 2; i++) step(1, false);
      } else if (m == TUMBLERS) {
        for (int guard = 0; g.done < until && guard < 40000; guard++) {
          const int pin = g.done;
          if (g.PinAt() != pin) {
            step(g.PinAt() < pin ? 3.0f : -3.0f, false);
            continue;
          }
          const auto state = g.pins[pin].state;
          step(0, state == LockGame::TOP);
          if (state == LockGame::DOWN) step(0, true);
          step(0, false);
        }
        for (int i = 0; i < 60 && g.PinAt() != std::min(until, g.setup.stages - 1); i++)
          step(g.PinAt() < std::min(until, g.setup.stages - 1) ? 3.0f : -3.0f, false);
        for (int i = 0; i < 40; i++) step(0, false);
        if (l != 1) {
          step(0, true);
          for (int i = 0; i < 9; i++) step(0, false);
        }
      } else {
        for (int i = 0; i < until && m == RINGS; i++) {
          while (std::fabs(g.pick - g.Target()) > 1) step(std::clamp(g.Target() - g.pick, -1.0f, 1.0f), false);
          while (step(0, true) != LockGame::STAGE) {}
          step(0, false);
        }
        const float to = l == 1 ? -40.0f : l == 2 ? g.Target() - g.setup.zone - 6 : 35.0f;
        for (int i = 0; i < 400 && std::fabs(g.pick - to) > 1; i++) step(std::clamp(to - g.pick, -1.0f, 1.0f), false);
        for (int i = 0; i < 40; i++) step(0, false);
        if (l == 2)
          for (int i = 0; i < 28; i++) step(0, true);
      }
      lock.Draw(s, g, l, l == 3 ? g.side[g.done] : 0, 1, (float)w, (float)h);
      most = std::max(most, s.polygons);
      for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
          for (int k = 0; k < 3; k++) sheet[((y + l / 2 * h) * w * 2 + x + l % 2 * w) * 3 + k] = (unsigned char)(s.rgb[(y * w + x) * 3 + 2 - k] * 255);
    }
    Save(out + "/" + modes[m] + ".bmp", sheet, w * 2, h * 2);
    printf("%s: at most %d polygons\n", modes[m], most);
  }
}
