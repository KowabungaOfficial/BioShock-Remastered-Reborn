// The sound library belongs to one thread at a time (crashes.cpp)
#pragma once
#include "engine.h"
#include <string>
struct SoundHold { CRITICAL_SECTION* c; explicit SoundHold(UObj* d) { uint8_t* l = d ? d->At<uint8_t*>(0xe4) : nullptr; c = l ? (CRITICAL_SECTION*)(l + 4) : nullptr; if (c) EnterCriticalSection(c); } ~SoundHold() { if (c) LeaveCriticalSection(c); } };
void SoundReverbTick(); void SoundReverbNote(FILE* f, int ms); void SoundTape(FILE* f, const std::string& name, int ms);
