// Draws the lock with polygons in the colors of iron and brass, so no texture has to be installed and it is sharp in every resolution.
#pragma once
#include "Engine.h"
#include "Rules.h"

namespace ENGINE {
  struct LockPicture {
    float pick, turn, wear;
    // the pick trembles against a stuck lock
    bool stuck;
    // 0 to 1: fades in and out
    float strength;
    // seconds since the start
    float time;
  };
  void DrawLock(const LockPicture& p);
}
