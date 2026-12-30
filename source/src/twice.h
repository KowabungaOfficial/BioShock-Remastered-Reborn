// twice.cpp: what the Remaster and what the original says of the things of a level
#pragma once
#include "engine.h"
#include <vector>
struct Seen { bool ok = false; std::vector<uint8_t> mem; std::vector<std::vector<uint8_t>> list; };
bool TwiceFirst(UObj* o, Seen& r, void (*read)(void*), void* what); void TwiceNow(UObj* o, Seen& r); void TwiceSecond(UObj* o, const Seen& r); bool TwiceLevel(UObj* level); void TwicePackage(UObj* pack); bool TwiceAny(); void TwiceForget(); void TwiceRead(UObj* o); void TwiceSaid(FILE* f); void TwiceEarly();
void TwiceSaving(bool begins); int TwiceCheck(FILE* f);
