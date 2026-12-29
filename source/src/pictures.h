// Pictures the mod puts into the game: out of the game's own large files, or out of BioShockReborn\textures
#pragma once
#include "engine.h"
#include <string>
// what: "bulk:<package.name>:<width>:<height>:<format 3, 7 or 8>" or "own:<name>"; at the end "|r,g,b" (each color times that) or "|r,g,b,r,g,b" (and plus that, 0 to 255). by: a thing of the level it is for
UObj* PictureOf(const std::string& what, UObj* by);
bool PictureThere(const std::string& what);      // can it be had at all?
void PicturesNewLevel(); const char* PicturesStatus(); void PicturesSaid(FILE* f);
