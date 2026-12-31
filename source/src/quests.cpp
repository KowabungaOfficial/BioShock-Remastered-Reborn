// Places where the story can come to a stand, and points of the levels that lead to nowhere. The causes were read out of the levels' own scripts; what is done about them
// uses the same scripts and the same variables the level makers used. Nothing here changes what happens to somebody who does not run into one of these mistakes.
#include "engine.h"
#include <sstream>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include <math.h>
#include <string.h>
#include <shlwapi.h>
UObj* Player(); UObj* LevelInfoNow(); bool CallScript(UObj* o, const char* name, void* parms); extern volatile DWORD g_lastTurn, g_turnsSince;

// ------------------------------------------------------------------ the level that is running
static UObj* LevelNow() { UObj* p = Player(); static const Field f = FieldIn("Actor", "XLevel"); return p && f.ok() ? p->At<UObj*>(f.off) : nullptr; }
template <class F> static void Actors(F f) { UObj* l = LevelNow(); if (!l) return; UObj** a = l->At<UObj**>(0x44); const int n = l->At<int>(0x48); for (int i = 0; a && i < n; ++i) if (a[i]) f(a[i]); }
void LevelActors(const std::function<void(UObj*)>& f) { Actors(f); }
static std::string Named(UObj* o, const char* cls, const char* field) { const Field f = FieldIn(cls, field); return f.ok() ? NameOf(o->At<uint32_t>(f.off), o->At<uint32_t>(f.off + 4)) : ""; }
static std::string LevelName() { UObj* l = LevelNow(); UObj* p = l; while (p && p->At<UObj*>(0x1c)) p = p->At<UObj*>(0x1c); return p ? ObjName(p) : ""; }
static float* Loc(UObj* o) { static const Field f = FieldIn("Actor", "Location"); return &o->At<float>(f.off); }
static float Dist(UObj* a, UObj* b) { const float *p = Loc(a), *q = Loc(b); return sqrtf((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2])); }
static bool Flag(UObj* o, const char* cls, const char* name) { const Field f = FieldIn(cls, name); return o && f.ok() && (o->At<uint32_t>(f.off) & f.mask); }
static void SetFlag(UObj* o, const char* cls, const char* name, bool on) { const Field f = FieldIn(cls, name); if (!o || !f.ok()) return; uint32_t& v = o->At<uint32_t>(f.off); v = on ? v | f.mask : v & ~f.mask; }
static std::map<std::string, std::vector<UObj*>> s_scripts;      // the level's scripts by their labels; made once for every level (scripts do not come or go during play)
static UObj* Script(const char* label) { auto i = s_scripts.find(label); return i == s_scripts.end() ? nullptr : i->second[0]; }
static bool Enabled(const char* label) { return Flag(Script(label), "Script", "enabled"); }
static bool Running(const char* label) { return Flag(Script(label), "Script", "bIsExecuting"); }
static bool RunIt(const char* label) { UObj* s = Script(label); if (!s || Flag(s, "Script", "bIsExecuting")) return false; uint8_t none[64] = {}; return CallScript(s, "executeFromExec", none); }
static UObj* Labelled(const char* label) { UObj* r = nullptr; Actors([&](UObj* a) { if (!r && Named(a, "Actor", "Label") == label) r = a; }); return r; }

// ------------------------------------------------------------------ the story's variables ("global_…"): they travel with the player from level to level
static UObj* Var(const std::string& name) {
    UObj* li = LevelInfoNow(); static const Field c = FieldIn("LevelInfo", "GlobalTravelContainer"), t = FieldIn("GlobalTravelContainer", "TravelObjects"); if (!li || !c.ok() || !t.ok()) return nullptr; UObj* b = li->At<UObj*>(c.off); if (!b) return nullptr;
    UObj** a = b->At<UObj**>(t.off); const int n = b->At<int>(t.off + 4); for (int i = 0; a && i < n; ++i) if (a[i] && !_stricmp(ObjName(a[i]).c_str(), name.c_str())) return a[i]; return nullptr; }
static float Get(const char* name, float none = 0) { UObj* v = Var(name); if (!v) return none; if (IsA(v, "VariableBool")) return Flag(v, "VariableBool", "value") ? 1.f : 0.f; if (IsA(v, "VariableFloat")) return v->At<float>(FieldIn("VariableFloat", "value").off); return none; }
static bool Set(const char* name, float x) { UObj* v = Var(name); if (!v) return false; if (IsA(v, "VariableBool")) SetFlag(v, "VariableBool", "value", x != 0); else if (IsA(v, "VariableFloat")) v->At<float>(FieldIn("VariableFloat", "value").off) = x; else return false; return true; }

// ------------------------------------------------------------------ the player's list of tasks
static UObj* QuestIn(UObj** a, int n, const char* name, int depth) { static const Field ch = FieldIn("Quest", "Children"); for (int i = 0; a && i < n; ++i) if (a[i]) { if (!_stricmp(ObjName(a[i]).c_str(), name)) return a[i]; if (ch.ok() && depth < 4) if (UObj* q = QuestIn(a[i]->At<UObj**>(ch.off), a[i]->At<int>(ch.off + 4), name, depth + 1)) return q; } return nullptr; }
static UObj* Quests() { static UObj* last = nullptr; static UObj* lv = nullptr; extern volatile LONG g_levelCount; static LONG of = -1; UObj* l = LevelNow(); if (last && lv == l && of == g_levelCount) return last; lv = l; of = g_levelCount; last = nullptr; int n = 0; UObj** o = Objects(&n); UObj* pc = Player(); UObj* pw = pc ? pc->At<UObj*>(FieldIn("Controller", "Pawn").off) : nullptr; for (int i = 0; i < n; ++i) if (o[i] && ObjName(ObjClass(o[i])) == "QuestManager" && pw && o[i]->At<UObj*>(FieldIn("QuestManager", "PlayerOwner").off) == pw) last = o[i]; return last; }
static int Quest(const char* name) { UObj* m = Quests(); static const Field t = FieldIn("QuestManager", "TopLevelQuests"); if (!m || !t.ok()) return 0; UObj* q = QuestIn(m->At<UObj**>(t.off), m->At<int>(t.off + 4), name, 0); return !q ? 0 : Flag(q, "Quest", "Completed") ? 2 : Flag(q, "Quest", "Hidden") ? 0 : 1; }      // 0 never given, 1 open, 2 done

static void Say(const char* what) { Log("Story: %s", what); }
static DWORD s_seen[8]; static bool For(int slot, bool on, DWORD ms) { const DWORD t = GetTickCount(); if (!on) { s_seen[slot] = 0; return false; } if (!s_seen[slot]) s_seen[slot] = t ? t : 1; return t - s_seen[slot] >= ms; }      // has this been so for that long?

// ------------------------------------------------------------------ Fort Frolic: the curtain of the Fleet Hall closes again, and Cohen's Masterpiece starts from nothing
// Every arrival in Fort Frolic runs a script that sets the whole task to zero and hangs the curtain up, as long as "started for the first time" is true. One place clears that: the
// television at the end of the station's stairs. But it does so only if the player is not "slow" (the frost at the station), and stepping into the small bathysphere next door and out again makes
// him so first. From then on the next return to Fort Frolic wipes out everything. Whoever is slow has started: that is all that was missing.
static void Curtain(bool here) {
    if (Get("global_RecStartedFirstTime") != 0 && (Get("global_RecPlayerIsSlow") != 0 || Get("global_TheaterQuest") > 0) && !Running("SetPressureScript")) { Set("global_RecStartedFirstTime", 0); Say("Fort Frolic has been started: coming back does not begin it again"); }
    if (!here || Running("SetPressureScript") || Get("global_FrameQuest", -1) != 0 || Get("global_NumFriendsKilled", -1) != 0 || !Quest("TakeFirstPhoto")) return;
    // It has happened already, in a save from before: the player's list of tasks still knows how far he was
    const bool first = Quest("TakeFirstPhoto") == 2, hung = Quest("ReplaceFirstPhoto") == 2; static const char* kF[3][2] = {{"Cobb", "1"}, {"Finnegan", "3"}, {"Rodriguez", "4"}}; int killed = 1, photos = first, placed = hung, order = first; std::string n;
    for (int pass = 0; pass < 2; ++pass) for (auto& k : kF) { const int a = Quest((std::string("Kill") + k[0] + "UpdateA").c_str()), b = Quest((std::string("Kill") + k[0] + "UpdateB").c_str()); if (!pass) { if (a || b) { ++killed; Set((std::string("global_Friend") + k[1] + "Killed").c_str(), 1); } if (b == 2) { ++photos; ++placed; Set((std::string("global_Friend") + k[1] + "Photographed").c_str(), (float)++order); } } else if (b == 1) { ++photos; Set((std::string("global_Friend") + k[1] + "Photographed").c_str(), (float)++order); } }
    Set("global_Friend2Killed", 1); if (first) Set("global_Friend2Photographed", 1); Set("global_NumFriendsKilled", (float)killed); Set("global_NumFriendsPhotographed", (float)photos); Set("global_NumFramesSwapped", (float)placed); Set("global_FrameQuest", (float)(first ? 4 + placed : 3)); Set("global_TheaterQuest", 5);
    // which of the four frames hold a photograph: those the game took its sign from
    int used = 0; for (int k = 1; k <= 4; ++k) { UObj* f = Labelled(("frame_" + std::to_string(k)).c_str()); const bool u = f && used < placed && !Flag(f, "PictureFrame", "bShowHudElements"); if (u) ++used; Set(("global_Frame" + std::to_string(k) + "Used").c_str(), u ? 1.f : 0.f); }
    Actors([&](UObj* a) { if (Named(a, "Actor", "Label") == "MasterpieceCurtain") SetFlag(a, "Actor", "bHidden", true); });
    Set("global_RecStartedFirstTime", 0); Log("Story: Cohen's Masterpiece had been set to nothing; put back from the list of tasks: %d of the four dead, %d photographed, %d hung up", killed, photos, placed); }

// ------------------------------------------------------------------ Fort Frolic, Rapture Records: Silas Cobb
// The fight is a chain of scripts, each started by something that Cobb or his burning splicers do. If one of them is kept busy by somebody else (a Big Daddy under Hypnotize), the next link is never
// started: the doors stay locked. The chain is watched, and the next script started if it is long due.
static void Cobb() {
    if (Get("global_RecCobbAttackActive") == 0 && Get("global_Friend1Killed") == 0) return;
    const bool thrown = !Enabled("CobbAttackInvisibleTarget_2") || Running("CobbAttackInvisibleTarget_2");
    if (For(0, Get("global_RecCobbAttackActive") != 0 && !Enabled("SpawnCobb") && thrown && Enabled("KillInvisioTarget2Script") && !Running("KillInvisioTarget2Script") && Labelled("CobbInvisibleTarget_2"), 20000)) { s_seen[0] = 0; Say("Silas Cobb has not thrown his bomb: the fight goes on without it"); RunIt("KillInvisioTarget2Script"); }
    UObj* door = Labelled("RecordStoreDoors"); const bool locked = door && Flag(door, "ShockDoor", "bLocked");
    // his three splicers: dead or gone
    int alive = 0; for (int i = 1; i <= 3; ++i) { UObj* c = Labelled(("BurningRecordCrawler_" + std::to_string(i)).c_str()); static const Field h = FieldIn("Pawn", "Health"); if (c && h.ok() && IsA(c, "Pawn") && c->At<float>(h.off) > 0) ++alive; }
    const bool sent = Get("global_RecCobbCrawlersDeployed") != 0, all = Get("global_RecCobbCrawlersSpawned") >= 3 && alive == 0;
    if (For(1, locked && sent && all && Get("global_Friend1Killed") == 0 && Enabled("CobbAttacks") && !Running("CobbAttacks") && !Running("CobbCrawlerSpawn"), 60000)) { s_seen[1] = 0; Say("Silas Cobb's splicers are gone, and he did not come: he does now"); RunIt("CobbAttacks"); }
    // fewer than three came, and nobody is left to send the next
    if (For(2, locked && sent && !all && alive == 0 && Get("global_Friend1Killed") == 0 && Enabled("CobbCrawlerSpawnQuery") && !Running("CobbCrawlerSpawn") && !Running("CobbCrawlerSpawnQuery"), 30000)) { s_seen[2] = 0; Set("global_RecCobbCrawlersAlive", 0); Set("global_RecCobbCrawlersDead", Get("global_RecCobbCrawlersSpawned")); Say("Silas Cobb's next splicer did not come: he does now"); RunIt("CobbCrawlerSpawnQuery"); }
    if (For(3, locked && Get("global_Friend1Killed") != 0, 5000)) { s_seen[3] = 0; uint8_t none[64] = {}; Actors([&](UObj* a) { if (Named(a, "Actor", "Label") == "RecordStoreDoors") { CallScript(a, "Unlock", none); const bool still = Flag(a, "ShockDoor", "bLocked"); if (still) SetFlag(a, "ShockDoor", "bLocked", false); uint8_t n2[64] = {}; CallScript(a, "OpenAndHold", n2); if (g_cfg.dbgLog) Log("The door: %s after its own function", still ? "still locked" : "not locked"); } }); Say("Silas Cobb is dead, and the doors of Rapture Records were locked: they open"); } }

// ------------------------------------------------------------------ Neptune's Bounty: three Spider Splicers have to be photographed
// There are three who belong to the story, and each is gone for good at some point: the one behind the window of the interrogation room cannot be reached any more from below, and any of them can be gone
// without a picture. More are sent when three are dead; but one that was photographed does not count as dead, and one that vanished does not either, so the number is not always reached.
// When what is left to photograph is too little, whoever is missing comes again, by the script that sent him the first time (for the one behind the window by the one that lets him loose in the halls),
// and the level's own way of sending others, whose pictures count as well, is started at once.
static void Spiders() {
    const float have = Get("global_researchPoints"); if (Get("global_ResearchSplicers") == 0 || have >= 3 || !Script("QuestEvent_3CrawlersDied")) { For(4, false, 0); return; }
    static const struct { const char *who, *photo, *first, *again; } k[3] = {{"PhotographyGrenadierAI", "QuestEvent_Research_WindowCrawler", "Event_JesusLove", "Event_SpawnInterroCrawlerBackup"}, {"JetPostalInitialCrawler", "QuestEvent_Research_PostalCrawler", "Event_SpawnJetPostalCrawler", "Event_SpawnJetPostalCrawler"}, {"McdonaghScriptedCrawler", "QuestEvent_Research_McdonaghCrawler", "Event_McdonaghScriptedAmbushCrawler_SpawnsWalkin", "Event_McdonaghScriptedAmbushCrawler_SpawnsWalkin"}};
    UObj* there[3] = {}; Actors([&](UObj* a) { if (!IsA(a, "Pawn")) return; const std::string l = Named(a, "Actor", "Label"); for (int i = 0; i < 3; ++i) if (l == k[i].who) there[i] = a; });      // (a dead one can be photographed too)
    int left = 0, gone = -1; UObj* pc = Player(); static const Field pw = FieldIn("Controller", "Pawn"); UObj* me = pc && pw.ok() ? pc->At<UObj*>(pw.off) : nullptr; UObj* post = Labelled("PatrolPoint70ScriptedNode");
    for (int i = 0; i < 3; ++i) { if (!Enabled(k[i].photo)) continue; bool ok = there[i] || Enabled(k[i].first);      // he is there, or his time has not come yet
        if (!i && there[0] && post && Dist(there[0], post) < 700 && (!me || Dist(there[0], me) > 2500)) ok = false;      // still behind his window, and nobody in the room in front of it
        if (ok) ++left; else if (gone < 0) gone = i; }
    if (!For(4, have + left < 3, 15000)) return; s_seen[4] = 0;
    if (Get("global_FisheriesDeadCrawlers") < 3 && !Running("QuestEvent_3CrawlersDied")) { if (!Set("global_FisheriesDeadCrawlers", 2)) RunIt("QuestEvent_3CrawlersDied"); Set("global_FisheriesDeadCrawlers", 2); RunIt("QuestEvent_3CrawlersDied"); }
    static int tries = 0, last = -1; if (gone == last && ++tries > 1) { for (int i = gone + 1; i < 3; ++i) if (Enabled(k[i].photo) && !there[i] && !Enabled(k[i].first)) { gone = i; break; } } else if (gone != last) { last = gone; tries = 0; }      // whoever did not come is left for the next one
    const bool back = gone >= 0 && RunIt(k[gone].again); Log("Story: %g of 3 Spider Splicers photographed and %d left: %s", have, left, back ? "one of them comes again" : "others come now"); }

// ------------------------------------------------------------------ points of the levels that lead somewhere else
// In four levels the net of ways was made anew for the Remaster, and everything that pointed at a place in it by its number points at another place now: splicers cannot use a health station
// (the spot in front of it is said to be at the other end of the level), and Little Sisters start from the wrong place when they leave their vent. The right one is the nearest.
// In six levels the ways do not know any more which of them lie in water, so that splicers on fire do not look for it. The list is what the game of 2007 has, for the ways that are the same.
static const char* const kWater[][2] = {
    {"0-Lighthouse", "2:P252"},
    {"1-Welcome", "12:T33,P112,T28,P116,P114,T76,T75,P110,T74,T20,T62 11:P160,P166 2:T71,T67,T27,P42,T57,T60,P162,T66,T70,T69,T68,T29,P41,T31 1:P197,P190 5:P196 0:P189,P194,P205 4:P195 10:P177"},
    {"1-Medical", "6:P321,P323,P324,P320,P325,P322,P326,T47,T48,P317,T51 11:T55,T56,P196,P197 0:P104,P101,P102 9:P170,P171,T9 7:P217,P256,P316,P182,P255,P173,T33 5:P167,T37,P664,P387 13:P415,T80,P306,P307,P48,P46 1:P27,T72,T71,P262,T31 8:P308,T7,P176,P174 16:P496,P495,P497,P493,P487,P491,P498,P492 17:P214"},
    {"2-Fisheries", "11:P52,P47 9:T65,T95,P200 5:P453,P449,T20,P452,T73,P94,P97,T5,P108,P107,P92,T21,T16,P448,P93,P88,P450,P103,T92 8:P463,P462,T58,P552,T59,T57,P461,P464,P451,P239,P553,T23 10:P219,P220,P222,P221 6:P80,P81,T14,T33,T31,P85 4:P231 2:P66,P49 7:T45,P391"},
    {"4-Recreation", "2:T87,P472,P602,P603,P497,T88,P557,P426,P500 7:P946,P945,P942,P944,P943 0:P702,P358,P703,P295,P439"},
    {"6-Slums", "1:P83,P1599,P149 3:P154,P153"}};
// ... and where water falls down, it no longer knew the splash on the floor under it
static const char* const kSplash[][2] = {
    {"1-Welcome", "0:WaterSplash_SmallPP_5 2:WaterSplash_SmallPP_8 4:Wel_StairRapidA_14"},
    {"1-Medical", "0:WaterSplash_SmallPP_19 2:Splash_SmallStream_0 3:WaterSplash_Small_6 4:WaterSplash_SmallPP_21 5:WaterSplash_SmallPP_17 6:WaterSplash_Small_26 7:WaterSplash_SmallPP_15 8:WaterSplash_SmallPP_0 9:WaterSplash_SmallPP_20 10:Splash_SmallStream_7 11:Splash_SmallStream_1 12:Splash_SmallStream_8 13:Splash_SmallStream_9 14:Splash_SmallStream_10"},
    {"2-Fisheries", "0:WaterSplash_Small_8 1:WaterSplashLocal_PP_2 2:Splash_Trickle_1 3:WaterSplash_Small_3 4:WaterSplash_SmallPP_16 5:WaterSplash_SmallPP_20 6:WaterSplash_SmallPP_19 8:Splash_Trickle_5 9:WaterSplash_SmallPP_13 10:WaterSplash_SmallPP_18 11:WaterSplash_SmallPP_17 12:Splash_Trickle_6 13:WaterSplash_Small_7 14:Wel_StairRapidA_10"},
    {"3-Market", "0:WaterSplash_Small_27 1:WaterSplash_Small_29 2:WaterSplash_Small_25 3:WaterSplash_Small_23 4:WaterSplash_Small_20 5:WaterSplashSpray_Small_1 6:WaterSplash_Small_28 7:WaterSplash_Small_30 8:WaterSplash_Small_3"},
    {"4-Recreation", "0:WaterSplash_Small_12 1:Splash_Trickle_4 2:Splash_Trickle_4 3:Splash_Trickle_3 4:WaterSplash_Small_21 6:WaterSplash_Small_1"}, {"5-Hephaestus", "1:Splash_Trickle_5"}};
static int s_stations = 0, s_vents = 0, s_water = 0, s_splash = 0;
static void Ways(const std::string& level) {
    s_stations = s_vents = s_water = s_splash = 0; std::vector<UObj*> ways, st, ve; std::map<std::string, UObj*> name; const Field a = FieldIn("HealthStation", "AggressorUseNavigationPoint"), v = FieldIn("GathererVent", "FrontPathNode"), w = FieldIn("NavigationPoint", "FluidVolumeBelow"); UObj* pn = ClassOf("PathNode");
    Actors([&](UObj* o) { UObj* c = ObjClass(o); if (c == pn) ways.push_back(o); if (IsA(o, "NavigationPoint") || IsA(o, "FluidVolume") || IsA(o, "CascadingWaterVolume") || IsA(o, "Emitter")) name[ObjName(o)] = o; if (a.ok() && IsA(o, "HealthStation")) st.push_back(o); else if (v.ok() && IsA(o, "GathererVent")) ve.push_back(o); });
    auto Near = [&](UObj* o) { UObj* b = nullptr; float d = 400; for (UObj* p : ways) { const float x = Dist(p, o); if (x < d) { d = x; b = p; } } return b; };
    for (UObj* o : st) { UObj*& p = o->At<UObj*>(a.off); if (p && Dist(p, o) < 400) continue; if (UObj* b = Near(o)) { p = b; ++s_stations; } }
    for (UObj* o : ve) { UObj*& p = o->At<UObj*>(v.off); if (p && Dist(p, o) < 400) continue; if (UObj* b = Near(o)) { p = b; ++s_vents; } }
    if (w.ok()) for (auto& k : kWater) if (!_stricmp(level.c_str(), k[0])) { const char* p = k[1]; while (*p) { char* e; const std::string vol = "FluidVolume_" + std::to_string(strtol(p, &e, 10)); auto fv = name.find(vol); p = e + 1; for (;;) { const char t = *p++; const std::string n = (t == 'T' ? "PatrolPoint_" : "PathNode_") + std::to_string(strtol(p, &e, 10)); auto i = name.find(n); if (i != name.end() && fv != name.end() && !i->second->At<UObj*>(w.off)) { i->second->At<UObj*>(w.off) = fv->second; ++s_water; } p = e; if (*p != ',') break; ++p; } while (*p == ' ') ++p; } }
    const Field sp = FieldIn("CascadingWaterVolume", "WaterSplashEffect"); if (sp.ok()) for (auto& k : kSplash) if (!_stricmp(level.c_str(), k[0])) { std::istringstream is(k[1]); std::string q; while (is >> q) { const size_t c = q.find(':'); auto vol = name.find("CascadingWaterVolume_" + q.substr(0, c)), em = name.find(q.substr(c + 1)); if (vol != name.end() && em != name.end() && !vol->second->At<UObj*>(sp.off)) { vol->second->At<UObj*>(sp.off) = em->second; ++s_splash; } } }
    if (s_splash) Log("%s: %d streams of water have their splash again", level.c_str(), s_splash);
    if (s_stations + s_vents + s_water) Log("%s: %d health stations, %d vents and %d ways in water lead where they should again", level.c_str(), s_stations, s_vents, s_water); }

int g_questsOff = 0;      // tests: as the game does it
static UObj* s_level = nullptr; static float s_time = 0; static std::string s_name;
void QuestsTick() {
    static DWORD last = 0; const DWORD t = GetTickCount(); if (t - last < 500) return; last = t; UObj* l = LevelNow(); UObj* li = LevelInfoNow(); if (!l || !li) { s_level = nullptr; return; }
    static const Field ts = FieldIn("LevelInfo", "TimeSeconds"); const float now = ts.ok() ? li->At<float>(ts.off) : 0; extern volatile LONG g_levelCount; static LONG of = -1; if (l != s_level || now < s_time || of != g_levelCount) { s_level = nullptr; } of = g_levelCount; s_time = now;      // (a level that is loaded again can lie at the same place; its clock starts anew)
    if (!s_level) { if (g_turnsSince < 5) return; s_level = l; s_name = LevelName(); s_scripts.clear(); memset(s_seen, 0, sizeof s_seen); Actors([&](UObj* a) { if (ObjName(ObjClass(a)) == "Script") s_scripts[Named(a, "Actor", "Label")].push_back(a); }); if (!g_questsOff) Ways(s_name); }
    if (g_turnsSince < 30 || g_questsOff) return; const bool rec = !_stricmp(s_name.c_str(), "4-Recreation"); Curtain(rec); if (rec) Cobb(); if (!_stricmp(s_name.c_str(), "2-Fisheries")) Spiders(); }

// ------------------------------------------------------------------ tests: vars [part] | setvar <name> <value> | script <label> [run|on|off] | quests | who <label>
void QuestTest(FILE* f, const std::string& what, const std::string& a, const std::string& b) {
    if (what == "vars") { UObj* li = LevelInfoNow(); const Field c = FieldIn("LevelInfo", "GlobalTravelContainer"), t = FieldIn("GlobalTravelContainer", "TravelObjects"); UObj* o = li && c.ok() ? li->At<UObj*>(c.off) : nullptr; if (!o) { fprintf(f, "no variables\n"); return; } UObj** l = o->At<UObj**>(t.off); const int n = o->At<int>(t.off + 4);
        for (int i = 0; i < n; ++i) if (l[i]) { const std::string s = ObjName(l[i]); if (a.empty() || StrStrIA(s.c_str(), a.c_str())) fprintf(f, "%s = %g (%s)\n", s.c_str(), Get(s.c_str(), -999), ObjName(ObjClass(l[i])).c_str()); } }
    else if (what == "questfix") { g_questsOff = a == "0"; fprintf(f, g_questsOff ? "off\n" : "on\n"); }
    else if (what == "setvar") fprintf(f, Set(a.c_str(), (float)atof(b.c_str())) ? "ok\n" : "no such variable\n");
    else if (what == "script") { int k = 0; for (auto& s : s_scripts) if (StrStrIA(s.first.c_str(), a.c_str()) && (b.empty() || !_stricmp(s.first.c_str(), a.c_str()))) for (UObj* o : s.second) { if (b == "on" || b == "off") SetFlag(o, "Script", "enabled", b == "on"); if (b == "run") { uint8_t none[64] = {}; CallScript(o, "executeFromExec", none); } if (++k < 60) fprintf(f, "%s %s: %s%s\n", ObjName(o).c_str(), s.first.c_str(), Flag(o, "Script", "enabled") ? "on" : "off", Flag(o, "Script", "bIsExecuting") ? ", running" : ""); } fprintf(f, "%d of %zu in %s\n", k, s_scripts.size(), s_name.c_str()); }
    else if (what == "quests") { UObj* m = Quests(); const Field t = FieldIn("QuestManager", "TopLevelQuests"), ch = FieldIn("Quest", "Children"); if (!m) { fprintf(f, "no list of tasks\n"); return; } for (int i = 0; i < m->At<int>(t.off + 4); ++i) { UObj* q = m->At<UObj**>(t.off)[i]; if (!q) continue; auto St = [](UObj* x) { return Flag(x, "Quest", "Completed") ? " done" : Flag(x, "Quest", "Hidden") ? nullptr : " open"; }; if (St(q)) fprintf(f, "%s%s\n", ObjName(q).c_str(), St(q)); for (int j = 0; j < q->At<int>(ch.off + 4); ++j) { UObj* c = q->At<UObj**>(ch.off)[j]; if (c && St(c)) fprintf(f, "%s%s (of %s)\n", ObjName(c).c_str(), St(c), ObjName(q).c_str()); } } }
    else if (what == "who") { const Field h = FieldIn("Pawn", "Health"); Actors([&](UObj* o) { const std::string l = Named(o, "Actor", "Label"); if (!StrStrIA(l.c_str(), a.c_str()) || ObjName(ObjClass(o)) == "Script") return; const float* p = Loc(o); fprintf(f, "%s %s (%s) %.0f %.0f %.0f%s", ObjName(ObjClass(o)).c_str(), ObjName(o).c_str(), l.c_str(), p[0], p[1], p[2], Flag(o, "Actor", "bHidden") ? " hidden" : ""); if (IsA(o, "Pawn")) fprintf(f, " health %g", o->At<float>(h.off)); if (IsA(o, "ShockDoor")) fprintf(f, " %s", Flag(o, "ShockDoor", "bLocked") ? "locked" : "not locked"); fprintf(f, "\n"); }); }
    else if (what == "repop") {      // repop [zone]: the level's zones that fill up again; a zone that is named does so now
        const Field zn = FieldIn("SpawnZoneInfo", "SpawnZoneName"), nx = FieldIn("SpawnZoneInfo", "NextAggressorRepopulationTime"), de = FieldIn("SpawnZoneInfo", "DesiredAggressorCount"), sp = FieldIn("SpawnZoneInfo", "AggressorSpawners"), tm = FieldIn("LevelInfo", "TimeSeconds"); UObj* li = LevelInfoNow(); const float now = li->At<float>(tm.off); int n = 0; UObj** o = Objects(&n); for (int i = 0; i < n; ++i) if (o[i] && ObjName(ObjClass(o[i])) == "SpawningManager" && ObjName(o[i]).find("Default") != 0) { fprintf(f, "%s: coming again %d, first ones made %d\n", ObjName(o[i]).c_str(), Flag(o[i], "SpawningManager", "bRepopulationEnabled"), Flag(o[i], "SpawningManager", "bInitialAIsSpawned")); if (b == "on") SetFlag(o[i], "SpawningManager", "bRepopulationEnabled", true); }
        for (int i = 0; i < n; ++i) if (o[i] && ObjName(ObjClass(o[i])) == "SpawnZoneInfo") { const std::string z = NameOf(o[i]->At<uint32_t>(zn.off), o[i]->At<uint32_t>(zn.off + 4)); if (z == a) { SetFlag(o[i], "SpawnZoneInfo", "bAggressorRepopulationEnabled", true); o[i]->At<float>(nx.off) = now + 1; } if (!a.empty() && z != a) continue; const Field lc = FieldIn("SpawnZoneInfo", "LastAICountInSpawnZoneTime"); fprintf(f, "counted %.0f s ago; ", now - o[i]->At<float>(lc.off)); int on = 0; UObj** q = o[i]->At<UObj**>(sp.off); const int k = o[i]->At<int>(sp.off + 4); std::string names; for (int j = 0; j < k; ++j) if (Flag(q[j], "SpawnerBase", "bIsEnabledForRepopulation")) { ++on; names += " " + Named(q[j], "Actor", "Label"); }
            fprintf(f, "%s: %s, next in %.0f s, wants %d to %d, %d of %d places on:%s\n", z.c_str(), Flag(o[i], "SpawnZoneInfo", "bAggressorRepopulationEnabled") ? "on" : "off", o[i]->At<float>(nx.off) - now, o[i]->At<int>(de.off), o[i]->At<int>(de.off + 4), on, k, names.substr(0, 300).c_str()); } }
    else if (what == "ways") { fprintf(f, "%s: put right: %d health stations, %d vents, %d ways in water\n", s_name.c_str(), s_stations, s_vents, s_water); const Field n = FieldIn("HealthStation", "AggressorUseNavigationPoint"); Actors([&](UObj* o) { if (IsA(o, "HealthStation")) { UObj* p = o->At<UObj*>(n.off); fprintf(f, "%s: %s, %.0f away\n", ObjName(o).c_str(), ObjName(p).c_str(), p ? Dist(p, o) : -1.f); } }); } }
