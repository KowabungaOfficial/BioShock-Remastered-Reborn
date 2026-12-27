// Objects of the engine, read by their places
#pragma once
#include "common.h"
struct UObj { void** vt; template <class T> T& At(int o) { return *(T*)((uint8_t*)this + o); } };
UObj* Engine(); UObj* Client(); UObj* Viewport(); UObj* RenderConfig();
bool EngineCommand(const std::wstring& cmd, std::string* answer);
std::string NameOf(uint32_t idx, uint32_t num); std::string ObjName(UObj* o); UObj* ObjClass(UObj* o); UObj** Objects(int* n);
// reflect.cpp: fields by their names
struct Field { int off, size; uint32_t mask; bool ok() const { return off >= 0; } };
UObj* ClassOf(const char* name); UObj* SuperOf(UObj* c); bool IsA(UObj* o, const char* cls); UObj* FieldOf(UObj* cls, const char* name); Field FieldIn(const char* cls, const char* name);
