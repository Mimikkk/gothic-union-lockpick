#pragma once
#include "Engine.h"
#include "Rules.h"

namespace ENGINE {
  class oCMobLockable;

  // Plugin.cpp
  void Log(const char* format, ...);
  LockGame& Game();
  bool Playing();

  // Test.cpp - only does something with the environment variable ZLOCKPICK_TEST
  void Test_OnFrame();
  int Test_Level(int level);
  void Test_Play(oCMobLockable* mob, float& move, bool& turning);
  // the state of a key, from the test instead of the keyboard
  float Test_Key(int key, float real);
  char Test_Combination(oCMobLockable* mob, int moves);
  // a test chooses these by itself
  Mode Test_Mode(Mode mode);
  Difficulty Test_Difficulty(Difficulty d);
}
