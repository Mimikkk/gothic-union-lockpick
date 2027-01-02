// The locks in three dimensions, without anything of the engine: everything ends up as flat polygons with a picture and colors.
// The game draws them with its own renderer (Skin.cpp), tools\preview.cpp draws them into files.
#pragma once
#include <vector>
#include "Rules.h"

namespace lock3d {

enum Picture { PLATE, PLUG, PICK, WRENCH, PLAIN, CASE, PARTS, STACK, kPictures };

struct Vertex {
  float x, y, u, v, r, g, b, a;
};

struct Canvas {
  virtual ~Canvas() = default;
  // add: the light of the polygon is added to what is there. At most 8 corners
  virtual void Polygon(Picture picture, bool add, const Vertex* v, int n) = 0;
};

// What moves only for the eye: rings that sink, sparks, the pick that broke
class Lock {
public:
  void Reset(const LockGame& g);
  void Update(const LockGame& g, LockGame::Event event, float seconds);
  // side: the direction of the next ring for those who can tell, -1, 0 or 1. strength: 0 to 1, fades in and out
  void Draw(Canvas& canvas, const LockGame& g, int level, int side, float strength, float width, float height);

private:
  struct Spark {
    float x, y, z, vx, vy, vz, life;
  };
  float time = 0, yaw = 0, pitch = 0, bend = 0, enter = 1, kick = 0, flash = 0, open = 0, pickSeen = 0, hookX = 0, aim = 0;
  float sink[kMostStages] = {}, lift[kMostStages] = {}, angle[kMostStages] = {}, set[kMostStages] = {};
  float slide[kMostPlates] = {}, pop[kMostPlates] = {};
  // the broken end: seconds since it broke
  float broken = 9, brokenAngle = 0;
  std::vector<Spark> sparks;
  unsigned random = 77;
  float Random();
};

}
