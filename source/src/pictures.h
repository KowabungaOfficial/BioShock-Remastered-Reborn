// Pictures the mod puts into the game: out of the game's own large files, or out of BioShockReborn\textures
#pragma once
#include "engine.h"
#include <string>
#include <unordered_map>
#include <vector>
// what: "bulk:<package.name>:<width>:<height>:<format 3, 7 or 8>" or "own:<name>"; at the end "|r,g,b" (each color times that) or "|r,g,b,r,g,b" (and plus that, 0 to 255). by: a thing of the level it is for
UObj* PictureOf(const std::string& what, UObj* by);
bool PictureThere(const std::string& what);      // can it be had at all?
void PicturesNewLevel(); const char* PicturesStatus(int look, bool fix); void PicturesSaid(FILE* f);
struct Place { int file; uint32_t at, size; }; bool ReadCatalog(const std::wstring& path, std::vector<std::wstring>& names, std::unordered_map<std::string, Place>& list);      // the list of the large pictures of a game
void SmallerSizes(int w, int h, int form, std::vector<std::vector<uint8_t>>& level);      // adds the sizes below the last one, down to 4 points
// original.cpp, whole.cpp: "Textures: Original 2007", out of the player's own copy of that game
void OriginalEarly(); void OriginalForget(UObj* t); void OriginalNewLevel(); void OriginalTexture(UObj* t, int form); const char* OriginalStatus(); void OriginalSaid(FILE* f);
void WholeEarly(); void WholeNewLevel(); void WholeSaid(FILE* f); bool WholeOn(); bool WholeFrom(UObj* o);      // is that choice on? does a thing hold what the original's file says?
void ProgramsEarly();
