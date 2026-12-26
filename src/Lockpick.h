#pragma once
#include "Engine.h"
#include "Rules.h"

namespace ENGINE {
  class oCMobLockable;

  // Plugin.cpp
  void Log(const char* format, ...);
  LockGame& Game();
  bool Playing();
  void SetDifficulty(Difficulty d);

  // Test.cpp - only does something with the environment variable ZLOCKPICK_TEST
  void Test_OnFrame();
  int Test_Level(int level);
  void Test_Play(oCMobLockable* mob, float& move, bool& turning);
}
