cmake_minimum_required(VERSION 3.21)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
project(zLockpick CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(GENERATE_UNION_API_LIB ON CACHE BOOL "" FORCE)
# one build for each engine: -DENGINE=G2A (Gothic II Night of the Raven, Archolos) or -DENGINE=G1 (Gothic I)
set(ENGINE G2A CACHE STRING "G2A or G1")
set(GOTHIC_API_${ENGINE} ON CACHE BOOL "" FORCE)
add_subdirectory(deps/union-api)
add_subdirectory(deps/gothic-api)

add_library(zLockpick SHARED src/Plugin.cpp src/Draw.cpp src/Skin.cpp src/Lock3D.cpp src/Test.cpp art/lock_${ENGINE}.rc)
target_link_libraries(zLockpick PRIVATE gothic_api union_api_lib)
# The same warnings in all plugins, and none about the headers of Union (4740: their assembler). 4456 to 4459: a short name may hide another one.
# cargo xtask build --strict makes errors of them
option(STRICT "warnings are errors" OFF)
target_compile_options(zLockpick PRIVATE /bigobj /W4 /wd4996 /wd4740 /wd4456 /wd4457 /wd4458 /wd4459 /utf-8 /external:I${CMAKE_CURRENT_SOURCE_DIR}/deps /external:W0 $<$<BOOL:${STRICT}>:/WX>)
target_compile_definitions(zLockpick PRIVATE _CRT_SECURE_NO_WARNINGS)

# the rules of the game without the engine: runs outside the game
add_executable(rules_test tests/rules_test.cpp)
# all looks as pictures, without the game: preview art\km <folder>
add_executable(preview EXCLUDE_FROM_ALL tools/preview.cpp src/Lock3D.cpp)
target_compile_definitions(preview PRIVATE _CRT_SECURE_NO_WARNINGS)
# paints the pictures of the locks with tumblers and plates: paint art <folder for a look at them>
add_executable(paint EXCLUDE_FROM_ALL tools/paint.cpp)
target_compile_options(paint PRIVATE /O2)
target_compile_definitions(paint PRIVATE _CRT_SECURE_NO_WARNINGS)
