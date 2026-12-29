// Draws the lock with polygons in the colors of iron and brass, so no texture has to be installed and it is sharp in every resolution.
#pragma once
#include "Engine.h"
#include "Rules.h"

namespace lock3d { class Lock; }

namespace ENGINE {
  struct LockPicture {
    float pick, turn, wear;
    // the pick trembles against a stuck lock
    bool stuck;
    // 0 to 1: fades in and out
    float strength;
    // seconds since the start
    float time;
    // 0 simple, 1 solid, 2 masterly, 3 legendary: each of them looks different
    int level;
    // the iron of Archolos is darker than that of Gothic II
    bool archolos;
  };
  // the plain look, made of polygons
  void DrawLock(const LockPicture& p);

  // Skin.cpp: the Gothic look, painted (art\lock.py). false = its pictures could not be loaded, the plain one has to do
  bool DrawLockGothic(const LockPicture& p);
  // the same pictures as parts of a lock in three dimensions (Lock3D.cpp)
  bool DrawLock3D(lock3d::Lock& lock, const LockGame& game, int level, int side, float strength, bool archolos);
}
