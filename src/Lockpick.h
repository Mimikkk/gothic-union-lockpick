#pragma once
#include "Rules.h"

namespace Gothic_II_Addon {
  class oCMobLockable;

  // Plugin.cpp
  void Log(const char* format, ...);
  LockGame& Game();
  bool Playing();
  void SetDifficulty(Difficulty d);

  // Test.cpp - only does something with the environment variable ZLOCKPICK_TEST
  void Test_OnFrame();
  void Test_Play(oCMobLockable* mob, float& move, bool& turning);
}
