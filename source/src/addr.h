// Places in BioshockHD.exe (GOG build 122872, linked to 0x10900000) that more than one part of the mod uses
#pragma once
namespace A {
constexpr unsigned DeviceMaterial = 0x10e2a620, ShaderLoaded = 0x10b55860, MeshLoaded = 0x10aef4b0, ActorLoaded = 0x10a963d0, MakeObject = 0x10d8bdd0, SavePackage = 0x10d89ec0, ErrorOut = 0x11a402dc, ListAdd = 0x10908bb0, NewLevel = 0x10bab0c0, CompileShader = 0x10e470c0;      // the drawing form of a material; a material, a shape, a thing were read from a file; a new object; a saved game is written; ...
constexpr unsigned TellSlots = 0x10e115a0, ReadThing = 0x10dca870, MakeThing = 0x10dcaae0, FileGone = 0x10dcb3a0, OpenPackage = 0x10d877e0, MakePackage = 0x10d87db0, LightRow = 0x10af3c20, LightRowKind = 0x11698748, ReadLightRow = 0x10af6dc0;      // a material tells how it uses its pictures; files of the engine: a thing reads itself; a thing is made; a file is closed; a package is opened; a new empty one; a row of stored light, its kind, it is read
constexpr unsigned TextureLoaded = 0x10ba4de0, TextureWhere = 0x10c75cf0, TextureData = 0x10ba53f0, StreamOpen = 0x10dd0e30, LevelEmpty = 0x10baa750, StringSet = 0x109043f0, Memory = 0x11bf13fc;      // a texture was read from a file; where its large sizes are; they have been read; one size lets go of its data; a text is set; the game's memory
constexpr unsigned TextureInit = 0x128, TextureFlags = 0xc8;      // a texture gets its first size (place in the table of its functions); its flags
constexpr int DeviceBind = 0x7c, DrawSlot = 4;      // in a material: its drawing forms; in a thread's own data: which of them that thread uses
constexpr int MaterialStep = 12;      // one entry of a shape's list of materials
constexpr int MeshUv = 0xb4, MeshIndex = 0xe0, MeshCorners = 0xe8;      // in a shape: its lists of places in the picture, its corners, how many
}
