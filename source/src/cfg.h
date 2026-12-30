// The settings, in memory. Their names in the ini are the names here (cfg_names.inc).
#pragma once
enum DisplayMode { DM_FULLSCREEN = 0, DM_BORDERLESS = 1, DM_WINDOWED = 2 };
enum Renderer    { R_VULKAN = 0, R_D3D11 = 1 };
struct Settings {
    // Display
    int renderer = R_VULKAN, displayMode = DM_BORDERLESS, resW = 0, resH = 0, refresh = 0;      // 0: the desktop's
    int aspect = 0;                               // 0: the picture's own
    int vsync = 0, fpsLimit = 0, dxvkHud = 0;
    // Image quality
    int renderScale = 100;                        // percent of the picture's size the scene is drawn at
    int aaMode = 3;                               // 0 off, 1 FXAA (the game's), 2 SMAA, 3 TAA
    float taaSharp = 0.5f; int taaSmaa = 1, taaJitter = 1;
    int aniso = 16, deepColor = 1, reflections = 1, realReflections = 1, ripples = 1, drawDistance = 2, sharpLods = 1, streaming = 1;
    // Shadows and lighting
    int shadowRes = 4096, shadowSoft = 1, shadowFar = 1; float shadowSize = 1.f;
    int ao = 1; float aoStrength = 1.f; int ssr = 0; float ssrStrength = 0.5f;
    // The game's effects, each with a switch
    int bloom = 1, dof = 1, fog = 1, indoorFog = 1, lightShafts = 1, sunRays = 1, heatHaze = 1, exposure = 0, grading = 1, tint = 1, radialBlur = 1, gaussBlur = 1, screenBlood = 1, atmosphere = 1, softParticles = 1;
    // What the mod adds
    int glare = 0, motionBlur = 0; float motionBlurAmount = 0.5f; int godRays = 0; float godRaysAmount = 0.5f;
    float sharpen = 0.f; int vignetteOn = 0, chromaOn = 0, grainOn = 0, halo = 0, flare = 0, lensDirt = 0, lensBend = 0; float vignette = 0.4f, chroma = 0.4f, grain = 0.3f;
    // Colour
    float brightness = 0.f, contrast = 1.f, saturation = 1.f, vibrance = 0.f, gamma = 1.f, temperature = 0.f;
    // Camera
    float fov = 100.f, weaponFov = 0.f; int fovLock = 0; int autoCenter = 1, idleZoom = 1, headBob = 1, weaponSway = 1, camShake = 1, viewKick = 1;
    // Picture layout
    int hudSides = 1, uiKeep = 1, sharpText = 1; float hudScale = 1.f;
    // Controller
    int pad = 1, padPrompts = 0, padSwapAB = 0, padMapLo = 0x76543210, padMapHi = (int)0xfedcba98, padInvertY = 0, rawMouse = 1; float padSensX = 1.f, padSensY = 1.f; int padCurve = 1; float padDeadL = 0.12f, padDeadR = 0.10f, padDeadT = 0.12f; float rumble = 1.f; int aimAssist = 1;
    int gyro = 0; float gyroSens = 1.f, gyroVert = 1.f; int gyroSpace = 0, gyroAimScale = 1, gyroInvertX = 0, gyroInvertY = 0; float gyroSmooth = 0.f;
    // Game
    int fixMaterials = 1, textures = 1, water = 1; float waterStrength = 1.f;      // textures: 0 the Remaster's, where the wrong ones are pointed to the right ones in the game's files, and none made for this mod; 1 Reborn's; 2 those of the original game of 2007, out of the player's own copy
    // Sound
    int reverb = 1, filmSound = 1;
    // Game
    int skipIntros = 0, fastStart = 1, saveBackups = 1, updates = 1, smoothAnims = 1;
    // Debug
    int dbgRemote = 0, dbgPassthrough = 0, dbgBare = 0, dbgNoFence = 0, dbgLog = 0, dbgWhole = 127, dbgAway = 0, dbgAo = 0, dbgTaa = 0;
};
