#include "saver_engine.h"

#include <xtl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <string>
#include "AtgConsole.h"

static const int SAVER_NUM_STYLES   = 46;
static const int SAVER_NUM_COLORS   = 22;
static const int SAVER_NUM_SIZES    = 6;
static const int SAVER_NUM_SPEEDS   = 5;
static const int SAVER_NUM_DENSITY  = 5;
static const int SAVER_NUM_FADES    = 5;
static const int SAVER_NUM_CHARSETS = 8;
static const int SAVER_NUM_IDLES    = 5;
static const int SAVER_NUM_RENDERS  = 4;

static const int SAVER_NUM_HUD_MODES  = 3; // 0=Off, 1=Quick, 2=Verbose
static const int SAVER_NUM_HUD_POS    = 6; // BL, BR, TL, TR, BC, TC
static const int SAVER_NUM_HUD_SIZES  = 5; // Tiny, Small, Normal, Large, Huge
static const int SAVER_NUM_HUD_COLORS = 10;

struct SaverConfig
{
    int style;        // 0 = Color Rain (Glass Matrix) default
    int color;        // 0..21
    int fontSize;     // 0 = Random
    int speed;        // 2 = Normal
    int density;      // 2 = Normal
    int fade;         // 2 = Normal
    int charset;      // 0 = Full ASCII Mix
    int idleMode;     // 0=Off, 1=15s, 2=30s, 3=1m, 4=2m
    int renderMode;   // 0=ASCII, 1=Pixel Solid, 2=Pixel CRT/LED, 3=Hybrid
    int showQueueHud; // 0=Off, 1=Quick, 2=Verbose
    int hudPos;       // 0=Bottom-Left, 1=Bottom-Right, 2=Top-Left, 3=Top-Right, 4=Bottom-Center, 5=Top-Center
    int hudSize;      // 0=Tiny, 1=Small, 2=Normal, 3=Large, 4=Huge
    int hudColor;     // 0..9
};

static SaverConfig g_saverCfg = { 0, 0, 0, 2, 2, 2, 0, 3, 0, 1, 0, 1, 0 };

static int ClampInt(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static DWORD NextRand(DWORD &seed)
{
    seed = seed * 1664525U + 1013904223U;
    return seed;
}

static void HsvToRgb(float h, float s, float v, unsigned char &outR, unsigned char &outG, unsigned char &outB)
{
    while (h < 0.0f) h += 360.0f;
    while (h >= 360.0f) h -= 360.0f;
    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float rf = 0.0f, gf = 0.0f, bf = 0.0f;
    if (h < 60.0f)       { rf = c; gf = x; bf = 0.0f; }
    else if (h < 120.0f) { rf = x; gf = c; bf = 0.0f; }
    else if (h < 180.0f) { rf = 0.0f; gf = c; bf = x; }
    else if (h < 240.0f) { rf = 0.0f; gf = x; bf = c; }
    else if (h < 300.0f) { rf = x; gf = 0.0f; bf = c; }
    else                 { rf = c; gf = 0.0f; bf = x; }
    outR = (unsigned char)ClampInt((int)((rf + m) * 255.0f + 0.5f), 0, 255);
    outG = (unsigned char)ClampInt((int)((gf + m) * 255.0f + 0.5f), 0, 255);
    outB = (unsigned char)ClampInt((int)((bf + m) * 255.0f + 0.5f), 0, 255);
}

static void PickTrailColor(int colorTheme, DWORD &seed, unsigned char &r, unsigned char &g, unsigned char &b)
{
    if (colorTheme == 0)
    {
        float hue = (float)(NextRand(seed) % 3600U) * 0.1f;
        float sat = 0.80f + (float)(NextRand(seed) % 21U) * 0.01f;
        HsvToRgb(hue, sat, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 1)
    {
        unsigned int pick = NextRand(seed) % 3U;
        float hue = (pick == 0) ? (175.0f + (float)(NextRand(seed) % 36U))
                  : (pick == 1) ? (265.0f + (float)(NextRand(seed) % 46U))
                                : (315.0f + (float)(NextRand(seed) % 32U));
        HsvToRgb(hue, 0.95f, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 2)
    {
        float hue = (float)(NextRand(seed) % 550U) * 0.1f;
        HsvToRgb(hue, 0.96f, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 3)
    {
        float hue = 115.0f + (float)(NextRand(seed) % 1140U) * 0.1f;
        HsvToRgb(hue, 0.88f, 1.0f, r, g, b);
        return;
    }
    if (colorTheme == 4)
    {
        float hue = (float)(NextRand(seed) % 3600U) * 0.1f;
        float sat = 0.42f + (float)(NextRand(seed) % 22U) * 0.01f;
        HsvToRgb(hue, sat, 1.0f, r, g, b);
        return;
    }
    static const unsigned char kStaticRgb[17][3] = {
        { 0x39, 0xFF, 0x14 }, { 0x00, 0xE6, 0x76 }, { 0xB2, 0xFF, 0x00 },
        { 0x00, 0xF5, 0xFF }, { 0x66, 0xFF, 0xFF }, { 0x2E, 0xA8, 0xFF },
        { 0x3B, 0x6E, 0xFF }, { 0x6C, 0x4D, 0xFF }, { 0xB8, 0x4D, 0xFF },
        { 0xDF, 0x29, 0xFF }, { 0xFF, 0x4D, 0xA6 }, { 0xFF, 0x00, 0x88 },
        { 0xFF, 0x24, 0x24 }, { 0xFF, 0x6A, 0x00 }, { 0xFF, 0xB8, 0x00 },
        { 0xFF, 0x95, 0x00 }, { 0xE8, 0xEE, 0xFF }
    };
    int idx = ClampInt(colorTheme - 5, 0, 16);
    r = kStaticRgb[idx][0]; g = kStaticRgb[idx][1]; b = kStaticRgb[idx][2];
}

static D3DCOLOR MakeLitColor(unsigned char baseR, unsigned char baseG, unsigned char baseB, float brightness, bool isHead)
{
    int cr, cg, cb;
    if (isHead)
    {
        cr = (int)baseR + ((255 - (int)baseR) * 78) / 100;
        cg = (int)baseG + ((255 - (int)baseG) * 78) / 100;
        cb = (int)baseB + ((255 - (int)baseB) * 78) / 100;
    }
    else
    {
        cr = (int)((float)baseR * brightness);
        cg = (int)((float)baseG * brightness);
        cb = (int)((float)baseB * brightness);
    }
    return 0xFF000000U | ((DWORD)ClampInt(cr, 0, 255) << 16) | ((DWORD)ClampInt(cg, 0, 255) << 8) | (DWORD)ClampInt(cb, 0, 255);
}

static int SaverGetDefaultColorForStyle(int style)
{
    static const int kDefaults[SAVER_NUM_STYLES] = {
        0, 5, 0, 21, 1, 3, 2, 0, 8, 19, 1, 1, 6, 0, 0, 2, 0, 0, 3, 2, 19, 19, 18, 0,
        1, 3, 0, 18, 8, 19, 5, 0, 19, 3, 10, 4, 8, 0, 2, 0, 9, 21, 19, 0, 2, 0
    };
    return kDefaults[ClampInt(style, 0, SAVER_NUM_STYLES - 1)];
}

static const char *kSaverStyleNames[SAVER_NUM_STYLES] = {
    "Color Rain (Glass Matrix)",
    "Matrix Digital Rain (Classic)",
    "Confetti Bursts",
    "Starfield Warp",
    "Neon Skyline & Phasing Moon",
    "Aurora Borealis Pine Forest",
    "Ocean Sunset (Setting Sun Cycle)",
    "Generative Plasma Art",
    "Digital Clock (Bouncing)",
    "Analog Clock (Live Dial)",
    "AI Pong Demo",
    "Space Shooter Demo",
    "Auto-Runner Platformer",
    "Fireworks Show",
    "3D Spinning ASCII Donut",
    "ASCII Fireplace",
    "Bouncing Xbox 360 Logo",
    "3D Hypnotic Vortex Tunnel",
    "Alpine Snow Peaks (360 Pan)",
    "Golden Mountain Lake (360 Pan)",
    "Misty Autumn Lake (360 Pan)",
    "Gold Concept Hypercar",
    "Desert Canyon & Phasing Moon",
    "OutRun 3D Car Racing Sim",
    "Cosmic Nebula Cloud",
    "Rotating Spiral Galaxy",
    "3D Space Wormhole",
    "Stargate SG-1 (Milky Way)",
    "Stargate Atlantis (Pegasus)",
    "Legend of Zelda (Triforce)",
    "Conway's Game of Life",
    "Mandelbrot Fractal Zoom",
    "Chladni Figures (Shifting Sands)",
    "Tropical Aquarium",
    "Prank Error & Update Screens",
    "Floating Soap Bubbles",
    "Underwater Rising Bubbles",
    "Rolling Glass Marbles",
    "Retro Lava Lamp (Metaballs)",
    "Shifting Rainbows",
    "Snowflake Generator",
    "Deep Space Voyage",
    "Retro News Reel Ticker",
    "Nyan Cat (Rainbow Trail)",
    "Ocean Sunset (Classic Waves)",
    "Slideshow (Auto-Cycle All)"
};

static const char *kSaverRenderNames[SAVER_NUM_RENDERS] = {
    "ASCII Text",
    "Pixel Art (Solid Blocks)",
    "Pixel Art (CRT / LED Grid)",
    "Hybrid (Pixel + ASCII)"
};

static const DWORD kSaverIdleMs[SAVER_NUM_IDLES] = { 0, 15000U, 30000U, 60000U, 120000U };

static void SaverResetDefaults()
{
    g_saverCfg.style        = 0; // Color Rain (Glass Matrix)
    g_saverCfg.color        = 0; // Rainbow (Full 360)
    g_saverCfg.fontSize     = 0; // Random
    g_saverCfg.speed        = 2; // Normal
    g_saverCfg.density      = 2; // Normal
    g_saverCfg.fade         = 2; // Normal
    g_saverCfg.charset      = 0; // Full ASCII Mix
    g_saverCfg.idleMode     = 3; // 1 Minute
    g_saverCfg.renderMode   = 0; // ASCII
    g_saverCfg.showQueueHud = 1; // Quick
    g_saverCfg.hudPos       = 0; // Bottom-Left
    g_saverCfg.hudSize      = 1; // Small
    g_saverCfg.hudColor     = 0; // Cyber Cyan
}

void SaverLoadSettings()
{
    SaverResetDefaults();
    FILE *f = fopen("game:\\screensaver.ini", "r");
    if (!f) return;
    int s = 0, c = 0, fs = 0, sp = 2, dn = 2, fd = 2, cs = 0, id = 3, rm = 0, qh = 1, hp = 0, hs = 1, hc = 0;
    int n = fscanf(f, "%d %d %d %d %d %d %d %d %d %d %d %d %d", &s, &c, &fs, &sp, &dn, &fd, &cs, &id, &rm, &qh, &hp, &hs, &hc);
    fclose(f);
    if (n >= 2)
    {
        g_saverCfg.style = ClampInt(s, 0, SAVER_NUM_STYLES - 1);
        g_saverCfg.color = ClampInt(c, 0, SAVER_NUM_COLORS - 1);
    }
    if (n >= 8)
    {
        g_saverCfg.fontSize = ClampInt(fs, 0, SAVER_NUM_SIZES - 1);
        g_saverCfg.speed    = ClampInt(sp, 0, SAVER_NUM_SPEEDS - 1);
        g_saverCfg.density  = ClampInt(dn, 0, SAVER_NUM_DENSITY - 1);
        g_saverCfg.fade     = ClampInt(fd, 0, SAVER_NUM_FADES - 1);
        g_saverCfg.charset  = ClampInt(cs, 0, SAVER_NUM_CHARSETS - 1);
        g_saverCfg.idleMode = ClampInt(id, 0, SAVER_NUM_IDLES - 1);
    }
    if (n >= 9)  g_saverCfg.renderMode   = ClampInt(rm, 0, SAVER_NUM_RENDERS - 1);
    if (n >= 10) g_saverCfg.showQueueHud = ClampInt(qh, 0, SAVER_NUM_HUD_MODES - 1);
    if (n >= 11) g_saverCfg.hudPos       = ClampInt(hp, 0, SAVER_NUM_HUD_POS - 1);
    if (n >= 12) g_saverCfg.hudSize      = ClampInt(hs, 0, SAVER_NUM_HUD_SIZES - 1);
    if (n >= 13) g_saverCfg.hudColor     = ClampInt(hc, 0, SAVER_NUM_HUD_COLORS - 1);
}

static void SaverSaveSettings()
{
    FILE *f = fopen("game:\\screensaver.ini", "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d %d %d %d %d %d %d %d\n",
            g_saverCfg.style, g_saverCfg.color, g_saverCfg.fontSize, g_saverCfg.speed,
            g_saverCfg.density, g_saverCfg.fade, g_saverCfg.charset, g_saverCfg.idleMode,
            g_saverCfg.renderMode, g_saverCfg.showQueueHud, g_saverCfg.hudPos,
            g_saverCfg.hudSize, g_saverCfg.hudColor);
    fflush(f);
    fclose(f);
}

static D3DCOLOR SaverGetHudColor(int idx)
{
    static const D3DCOLOR kHudCols[SAVER_NUM_HUD_COLORS] = {
        0xFF00F5FF, // 0: Cyber Cyan
        0xFF39FF14, // 1: Matrix Green
        0xFFFFFFFF, // 2: Pure White
        0xFFFFB800, // 3: Solar Gold
        0xFFFF2424, // 4: Crimson Red
        0xFFFF6A00, // 5: Blaze Orange
        0xFF2EA8FF, // 6: Electric Blue
        0xFFB84DFF, // 7: Royal Purple
        0xFFFF4DA6, // 8: Neon Pink
        0xFF9EA8B8  // 9: Soft Gray
    };
    return kHudCols[ClampInt(idx, 0, SAVER_NUM_HUD_COLORS - 1)];
}

static float SaverGetHudScale(int idx)
{
    static const float kHudScales[SAVER_NUM_HUD_SIZES] = { 0.58f, 0.72f, 0.86f, 1.05f, 1.25f };
    return kHudScales[ClampInt(idx, 0, SAVER_NUM_HUD_SIZES - 1)];
}

static char g_hudItemId[16] = {0};
static unsigned int g_hudCurIdx = 0;
static unsigned int g_hudTotalCount = 0;
static char g_hudShortTitle[104] = {0};

extern "C" void SaverGetQueueTag(char *outBuf, size_t outCap)
{
    if (!outBuf || outCap == 0) return;
    outBuf[0] = '\0';
    if (g_hudTotalCount > 0)
    {
        if (g_hudItemId[0])
            _snprintf(outBuf, outCap - 1, "[%s | %u/%u] ", g_hudItemId, g_hudCurIdx, g_hudTotalCount);
        else
            _snprintf(outBuf, outCap - 1, "[%u/%u] ", g_hudCurIdx, g_hudTotalCount);
        outBuf[outCap - 1] = '\0';
    }
}

void SaverSetQueueProgress(const char *itemId, unsigned int curIdx, unsigned int totalCount, const char *gameName)
{
    g_hudCurIdx = curIdx;
    g_hudTotalCount = totalCount;
    if (itemId && itemId[0])
    {
        strncpy(g_hudItemId, itemId, sizeof(g_hudItemId) - 1);
        g_hudItemId[sizeof(g_hudItemId) - 1] = '\0';
    }
    else
    {
        g_hudItemId[0] = '\0';
    }

    g_hudShortTitle[0] = '\0';
    if (gameName && gameName[0])
    {
        char tmp[128];
        strncpy(tmp, gameName, sizeof(tmp) - 1);
        tmp[sizeof(tmp) - 1] = '\0';
        char *dot = strrchr(tmp, '.');
        if (dot && strlen(dot) <= 5) *dot = '\0';
        char *par = strchr(tmp, '(');
        if (par && par > tmp + 3) *par = '\0';
        size_t len = strlen(tmp);
        while (len > 0 && (tmp[len - 1] == ' ' || tmp[len - 1] == '-')) tmp[--len] = '\0';
        if (len > 68)
        {
            tmp[65] = '.'; tmp[66] = '.'; tmp[67] = '.'; tmp[68] = '\0';
        }
        strncpy(g_hudShortTitle, tmp, sizeof(g_hudShortTitle) - 1);
        g_hudShortTitle[sizeof(g_hudShortTitle) - 1] = '\0';
    }
}

static void SaverFormatHudLine(const char *raw, int hudMode, char *out, size_t outCap)
{
    if (!out || outCap == 0) return;
    out[0] = '\0';
    if (!raw || !raw[0] || hudMode <= 0) return;
    while (*raw == ' ' || *raw == '\t') raw++;

    char qPrefix[24] = {0};
    if (g_hudTotalCount > 0)
    {
        _snprintf(qPrefix, sizeof(qPrefix) - 1, "[%u/%u] ", g_hudCurIdx, g_hudTotalCount);
    }

    if (hudMode >= 2)
    {
        // Verbose: queue progress + full most-recent queue line
        _snprintf(out, outCap, "%s%s", qPrefix, raw);
        out[outCap - 1] = '\0';
        return;
    }

    // Quick mode: concise glanceable status with queue progress
    // Smoothly alternate between live step status (4s) and clean title (2s) across ALL stages
    // (Download, Extraction, GOD Conversion, etc.)
    if (g_hudShortTitle[0])
    {
        DWORD phase = (GetTickCount() / 1000U) % 6U;
        if (phase >= 4U || strncmp(raw, "[Downloading:", 13) == 0)
        {
            strncpy(out, g_hudShortTitle, outCap - 1);
            out[outCap - 1] = '\0';
            return;
        }
    }

    char body[96] = {0};
    const char *colonSp = strstr(raw, "]: ");
    if (colonSp && (strncmp(raw, "GOD [", 5) == 0 || strncmp(raw, "ZIP->", 5) == 0))
    {
        const char *tag = (strncmp(raw, "GOD [", 5) == 0) ? "GOD " : "ZIP ";
        _snprintf(body, sizeof(body) - 1, "%s%s", tag, colonSp + 3);
    }
    else if (strncmp(raw, "Downloaded ", 11) == 0)
    {
        const char *spd = strstr(raw, "Speed:");
        const char *comma = strchr(raw + 11, ',');
        char amt[48] = {0};
        if (comma && (size_t)(comma - (raw + 11)) < sizeof(amt) - 1)
            strncpy(amt, raw + 11, (size_t)(comma - (raw + 11)));
        else
            strncpy(amt, raw + 11, sizeof(amt) - 1);
        // Shorten " out of " -> "/" to keep Quick HUD compact so speed always fits
        char *oof = strstr(amt, " out of ");
        if (oof)
        {
            char compactAmt[48] = {0};
            size_t leftLen = (size_t)(oof - amt);
            if (leftLen < sizeof(compactAmt) - 2)
            {
                strncpy(compactAmt, amt, leftLen);
                compactAmt[leftLen] = '\0';
                _snprintf(amt, sizeof(amt) - 1, "%s/%s", compactAmt, oof + 8);
            }
        }
        const char *etaPtr = strstr(raw, "Time Remaining ");
        char etaBuf[24] = {0};
        if (etaPtr)
        {
            const char *eStart = etaPtr + 15;
            const char *eEnd = strchr(eStart, ' ');
            char rawEta[20] = {0};
            if (eEnd && (size_t)(eEnd - eStart) < sizeof(rawEta) - 1)
                strncpy(rawEta, eStart, (size_t)(eEnd - eStart));
            else
                strncpy(rawEta, eStart, sizeof(rawEta) - 1);
            // Strip leading "0:" if hours == 0 so "0:2:15" -> "2:15"
            const char *dispEta = (strncmp(rawEta, "0:", 2) == 0) ? (rawEta + 2) : rawEta;
            _snprintf(etaBuf, sizeof(etaBuf) - 1, " | ETA %s", dispEta);
        }
        if (spd)
        {
            const char *spdEnd = strchr(spd, ',');
            char sBuf[32] = {0};
            if (spdEnd && (size_t)(spdEnd - (spd + 7)) < sizeof(sBuf) - 1)
                strncpy(sBuf, spd + 7, (size_t)(spdEnd - (spd + 7)));
            else
                strncpy(sBuf, spd + 7, sizeof(sBuf) - 1);
            _snprintf(body, sizeof(body) - 1, "DL %s | %s%s", amt, sBuf, etaBuf);
        }
        else
        {
            _snprintf(body, sizeof(body) - 1, "DL %s%s", amt, etaBuf);
        }
    }
    else if (strstr(raw, "Extract") || strstr(raw, "extract") || strstr(raw, "Decompress"))
    {
        // Show clean extraction step (preserving any percentage if present)
        const char *pct = strchr(raw, '%');
        if (pct)
            strncpy(body, raw, sizeof(body) - 1);
        else
            strncpy(body, "Extracting...", sizeof(body) - 1);
    }
    else if (strstr(raw, "http://") || strstr(raw, "https://"))
    {
        strncpy(body, "Connecting...", sizeof(body) - 1);
    }
    else
    {
        strncpy(body, raw, sizeof(body) - 1);
    }
    _snprintf(out, outCap, "%s%s", qPrefix, body);
    out[outCap - 1] = '\0';
    if (strlen(out) > 68) { out[65] = '.'; out[66] = '.'; out[67] = '.'; out[68] = '\0'; }
}

static void SaverWaitRelease()
{
    XINPUT_STATE st;
    for (;;)
    {
        ZeroMemory(&st, sizeof(st));
        if (XInputGetState(0, &st) != ERROR_SUCCESS ||
            (st.Gamepad.wButtons == 0 && abs(st.Gamepad.sThumbLX) < 12000 && abs(st.Gamepad.sThumbLY) < 12000))
            break;
        Sleep(25);
    }
}

static bool SaverAnyInputDown()
{
    XINPUT_STATE st;
    ZeroMemory(&st, sizeof(st));
    if (XInputGetState(0, &st) != ERROR_SUCCESS) return false;
    return (st.Gamepad.wButtons != 0 ||
            st.Gamepad.bLeftTrigger > 128 || st.Gamepad.bRightTrigger > 128 ||
            abs(st.Gamepad.sThumbLX) > 16000 || abs(st.Gamepad.sThumbLY) > 16000 ||
            abs(st.Gamepad.sThumbRX) > 16000 || abs(st.Gamepad.sThumbRY) > 16000);
}

#include "extra_styles.h"
#include "bonus_styles.h"

struct SaverGlassTrail { char ch; float y, scale; unsigned char baseR, baseG, baseB; float brightness, fadeFactor; bool isHead; };
struct SaverGlassCol   { float x, scale, rowStep, curY; bool active; int speedTicks, tickAccum, waitTicks; unsigned char r, g, b; float fadeFactor; std::vector<SaverGlassTrail> trail; };
struct SaverParticle   { float x, y, vx, vy, scale; unsigned char r, g, b; char ch; int life; };

static const char *SaverCharsetStr(int m)
{
    if (m == 1) return "01";
    if (m == 2) return "0123456789ABCDEF";
    if (m == 3) return "!@#$%^&*+=:<>?/~|[]{}()\\_-";
    if (m == 4) return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (m == 5) return "[]{}()<>^v#=@%O*+-/\\|";
    if (m == 6) return "|-+/\\=_[]<>{}#*:;~";
    if (m == 7) return ".*+oO@#%^~:;";
    return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!@#$%^&*+=:<>?/~|[]{}()\\";
}

static float SaverPickScale(int m, DWORD &seed)
{
    if (m == 1) return 0.60f;
    if (m == 2) return 0.80f;
    if (m == 3) return 1.00f;
    if (m == 4) return 1.25f;
    if (m == 5) return 1.55f;
    return 0.55f + (float)(NextRand(seed) % 101U) * 0.01f;
}

static DWORD SaverFrameSleep(int sp, int st)
{
    static const DWORD kRain[5] = { 110, 80, 55, 35, 18 };
    static const DWORD kStd[5]  = { 150, 110, 75, 50, 28 };
    int idx = ClampInt(sp, 0, 4);
    return (st == 0) ? kRain[idx] : kStd[idx];
}

static float SaverPickFade(int m, DWORD &seed)
{
    static const float kMin[5]  = { 0.66f, 0.75f, 0.82f, 0.88f, 0.93f };
    static const float kSpan[5] = { 0.08f, 0.08f, 0.09f, 0.06f, 0.04f };
    int idx = ClampInt(m, 0, 4);
    return kMin[idx] + (float)(NextRand(seed) % 100U) * 0.01f * kSpan[idx];
}

static int SaverPickCooldown(int m, DWORD &seed)
{
    static const int kMin[5] = { 30, 16, 6, 2, 0 };
    static const int kMax[5] = { 95, 65, 45, 22, 10 };
    int idx = ClampInt(m, 0, 4);
    return kMin[idx] + (int)(NextRand(seed) % (DWORD)(kMax[idx] - kMin[idx] + 1));
}

struct SaverRunnerState
{
    int W, H;
    float screenW, screenH, baseCellW, baseCellH;
    DWORD seed;
    int burst;
    float animTime;
    float shootX, shootY, shootVx, shootVy;
    int shootLife;
    int slideIdx;
    DWORD lastSlideTick;

    std::vector<SaverGlassCol> glassCols;
    std::vector<int> hy, tl, sp, tk;
    std::vector<unsigned char> colR, colG, colB;
    std::vector<float> colScale;
    std::vector<SaverParticle> pts;
    ExtraStylesState ex;
    BonusStylesState bs;
    std::vector<ATG::Console::ScreenGlyph> frameGlyphs;
    std::vector<ATG::Console::ScreenGlyph> sortedGlyphs;

    void Init(ATG::Console &con, const SaverConfig &cfg)
    {
        UINT bbW = 1280, bbH = 720;
        con.GetBackBufferSize(&bbW, &bbH);
        W = 88; H = 28;
        screenW = (float)bbW; screenH = (float)bbH;
        baseCellW = screenW / (float)W; baseCellH = screenH / (float)H;
        seed = GetTickCount();
        burst = 0; animTime = 0.0f; shootLife = 0;
        slideIdx = 0; lastSlideTick = GetTickCount();

        InitGlass(cfg);
        hy.assign(W, 0); tl.assign(W, 6); sp.assign(W, 1); tk.assign(W, 0);
        colR.assign(W, 0x39); colG.assign(W, 0xFF); colB.assign(W, 0x14); colScale.assign(W, 1.0f);
        for (int c = 0; c < W; ++c)
        {
            hy[c] = (int)(NextRand(seed) % (DWORD)H);
            tl[c] = 4 + (int)(NextRand(seed) % 10U);
            sp[c] = 1 + (int)(NextRand(seed) % 2U);
            colScale[c] = SaverPickScale(cfg.fontSize, seed);
            PickTrailColor(cfg.color, seed, colR[c], colG[c], colB[c]);
        }
        InitPts(cfg);
        ex.Init(screenW, screenH, W, H, cfg.color, seed);
        bs.Init(screenW, screenH, W, H, cfg.color, seed);
        frameGlyphs.reserve(2048);
        sortedGlyphs.reserve(2048);
    }

    void InitGlass(const SaverConfig &cfg)
    {
        static const int kInitPct[5] = { 14, 24, 38, 58, 82 };
        int pct = kInitPct[ClampInt(cfg.density, 0, 4)];
        glassCols.clear(); glassCols.resize((size_t)W);
        for (int c = 0; c < W; ++c)
        {
            SaverGlassCol &col = glassCols[c];
            col.scale = SaverPickScale(cfg.fontSize, seed);
            col.rowStep = baseCellH * col.scale;
            if (col.rowStep < 12.0f) col.rowStep = 12.0f;
            float jit = ((float)(NextRand(seed) % 100U) * 0.01f - 0.5f) * (baseCellW * 0.45f);
            col.x = baseCellW * (float)c + jit;
            if (col.x < 0.0f) col.x = 0.0f;
            if (col.x > screenW - 12.0f) col.x = screenW - 12.0f;
            col.active = ((int)(NextRand(seed) % 100U) < pct);
            col.curY = col.active ? (float)(NextRand(seed) % (DWORD)(screenH * 0.50f + 1.0f)) : 0.0f;
            col.speedTicks = 1 + (int)(NextRand(seed) % 3U);
            col.tickAccum = (int)(NextRand(seed) % (DWORD)col.speedTicks);
            col.waitTicks = col.active ? 0 : SaverPickCooldown(cfg.density, seed);
            col.fadeFactor = SaverPickFade(cfg.fade, seed);
            PickTrailColor(cfg.color, seed, col.r, col.g, col.b);
        }
    }

    void InitPts(const SaverConfig &cfg)
    {
        const char *cg = "*+o.#~*@";
        pts.resize((size_t)(48 + cfg.density * 36));
        for (size_t i = 0; i < pts.size(); ++i)
        {
            pts[i].x = (float)(NextRand(seed) % (DWORD)screenW);
            pts[i].y = (float)(NextRand(seed) % (DWORD)screenH);
            pts[i].vx = ((int)(NextRand(seed) % 3U) - 1) * 10.0f;
            pts[i].vy = 14.0f + (float)(NextRand(seed) % 14U);
            pts[i].scale = SaverPickScale(cfg.fontSize, seed);
            PickTrailColor(cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
            pts[i].ch = cg[NextRand(seed) % 8U];
            pts[i].life = 14 + (int)(NextRand(seed) % 24U);
        }
    }

    DWORD StepAndRender(ATG::Console &con, SaverConfig cfg, const char *headline = NULL, const char *detail = NULL, const char *queueStatusLine = NULL)
    {
        int activeStyle = cfg.style;
        if (activeStyle == 45)
        {
            if ((GetTickCount() - lastSlideTick) >= 30000U)
            {
                lastSlideTick = GetTickCount();
                slideIdx = (slideIdx + 1) % 45;
                cfg.color = SaverGetDefaultColorForStyle(slideIdx);
                InitGlass(cfg);
                ex.Init(screenW, screenH, W, H, cfg.color, seed);
                bs.Init(screenW, screenH, W, H, cfg.color, seed);
            }
            activeStyle = slideIdx;
            cfg.color = SaverGetDefaultColorForStyle(activeStyle);
        }

        const char *glyphSet = SaverCharsetStr(cfg.charset);
        const DWORD numGlyphs = (DWORD)strlen(glyphSet);
        frameGlyphs.clear();

        if (activeStyle == 0)
        {
            for (int c = 0; c < W; ++c)
            {
                SaverGlassCol &col = glassCols[c];
                for (size_t t = 0; t < col.trail.size(); )
                {
                    if (col.trail[t].isHead) { col.trail[t].isHead = false; col.trail[t].brightness = 0.96f; }
                    else col.trail[t].brightness *= col.trail[t].fadeFactor;
                    if (col.trail[t].brightness < 0.04f) { col.trail.erase(col.trail.begin() + t); continue; }
                    ++t;
                }
                if (!col.active)
                {
                    if (--col.waitTicks <= 0)
                    {
                        col.active = true; col.curY = 0.0f;
                        col.scale = SaverPickScale(cfg.fontSize, seed);
                        col.rowStep = baseCellH * col.scale; if (col.rowStep < 12.0f) col.rowStep = 12.0f;
                        col.speedTicks = 1 + (int)(NextRand(seed) % 3U); col.tickAccum = 0;
                        col.fadeFactor = SaverPickFade(cfg.fade, seed);
                        PickTrailColor(cfg.color, seed, col.r, col.g, col.b);
                    }
                }
                else if (++col.tickAccum >= col.speedTicks)
                {
                    col.tickAccum = 0;
                    if (col.curY < screenH)
                    {
                        SaverGlassTrail ng;
                        ng.ch = glyphSet[NextRand(seed) % numGlyphs]; ng.y = col.curY; ng.scale = col.scale;
                        ng.baseR = col.r; ng.baseG = col.g; ng.baseB = col.b;
                        ng.brightness = 1.0f; ng.fadeFactor = col.fadeFactor; ng.isHead = true;
                        col.trail.push_back(ng);
                    }
                    col.curY += col.rowStep;
                    if (col.curY >= screenH) { col.active = false; col.waitTicks = SaverPickCooldown(cfg.density, seed); }
                }
                for (size_t t = 0; t < col.trail.size(); ++t)
                {
                    ATG::Console::ScreenGlyph sg = { col.x, col.trail[t].y, col.trail[t].scale,
                        MakeLitColor(col.trail[t].baseR, col.trail[t].baseG, col.trail[t].baseB, col.trail[t].brightness, col.trail[t].isHead),
                        col.trail[t].ch, 0 };
                    frameGlyphs.push_back(sg);
                }
            }
        }
        else if (activeStyle == 1)
        {
            int trailBoost = 3 + cfg.fade * 3;
            for (int c = 0; c < W; ++c)
            {
                int len = tl[c] + trailBoost;
                for (int r = 0; r < H; ++r)
                {
                    int d = hy[c] - r; if (d < 0) d += H;
                    if (d < len)
                    {
                        float br = (d == 0) ? 1.0f : (1.0f - (float)d / (float)len);
                        char ch = (d == 0) ? glyphSet[NextRand(seed) % numGlyphs] : glyphSet[(DWORD)(c * 7 + r * 13 + hy[c]) % numGlyphs];
                        ATG::Console::ScreenGlyph sg = { baseCellW * (float)c, baseCellH * (float)r, colScale[c],
                            MakeLitColor(colR[c], colG[c], colB[c], br * br, d == 0), ch, 0 };
                        frameGlyphs.push_back(sg);
                    }
                }
                if (++tk[c] >= sp[c])
                {
                    tk[c] = 0; hy[c] = (hy[c] + 1) % H;
                    if (hy[c] == 0) { colScale[c] = SaverPickScale(cfg.fontSize, seed); PickTrailColor(cfg.color, seed, colR[c], colG[c], colB[c]); }
                }
            }
        }
        else if (activeStyle == 2)
        {
            const char *cg = "*+o.#~*@";
            if (++burst % 10 == 0 && pts.size() >= 8)
            {
                float bx = 80.0f + (float)(NextRand(seed) % (DWORD)(screenW - 160.0f));
                float by = 60.0f + (float)(NextRand(seed) % (DWORD)(screenH - 120.0f));
                float dx[] = { -20, 0, 20, -20, 20, -14, 0, 14 }, dy[] = { -16, -18, -16, 0, 0, 16, 18, 16 };
                for (int k = 0; k < 8; ++k)
                {
                    size_t i = (size_t)((burst + k) % pts.size());
                    pts[i].x = bx; pts[i].y = by; pts[i].vx = dx[k]; pts[i].vy = dy[k];
                    pts[i].scale = SaverPickScale(cfg.fontSize, seed);
                    PickTrailColor(cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
                    pts[i].ch = cg[k % 8]; pts[i].life = 14 + cfg.fade * 4;
                }
            }
            for (size_t i = 0; i < pts.size(); ++i)
            {
                if (pts[i].y >= 0.0f && pts[i].y < screenH && pts[i].x >= 0.0f && pts[i].x < screenW)
                {
                    float br = (float)pts[i].life / (float)(16 + cfg.fade * 4); if (br > 1.0f) br = 1.0f;
                    ATG::Console::ScreenGlyph sg = { pts[i].x, pts[i].y, pts[i].scale,
                        MakeLitColor(pts[i].r, pts[i].g, pts[i].b, br, pts[i].life >= 14), pts[i].ch, 0 };
                    frameGlyphs.push_back(sg);
                }
                pts[i].x += pts[i].vx; pts[i].y += pts[i].vy;
                if (pts[i].x < 0.0f) pts[i].x += screenW; if (pts[i].x >= screenW) pts[i].x -= screenW;
                if (--pts[i].life <= 0 || pts[i].y >= screenH || pts[i].y < 0.0f)
                {
                    pts[i].x = (float)(NextRand(seed) % (DWORD)screenW); pts[i].y = 0.0f;
                    pts[i].vx = ((int)(NextRand(seed) % 3U) - 1) * 10.0f; pts[i].vy = 14.0f + (float)(NextRand(seed) % 14U);
                    pts[i].scale = SaverPickScale(cfg.fontSize, seed);
                    PickTrailColor(cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
                    pts[i].life = 20 + cfg.fade * 6;
                }
            }
        }
        else if (activeStyle == 3)
        {
            float cx = screenW * 0.5f, cy = screenH * 0.5f;
            for (size_t i = 0; i < pts.size(); ++i)
            {
                float dx = pts[i].x - cx, dy = pts[i].y - cy;
                if (fabsf(dx) < 2.0f && fabsf(dy) < 2.0f) dx = 6.0f;
                float dist = sqrtf(dx * dx + dy * dy);
                float mult = 1.06f + (float)cfg.speed * 0.03f;
                pts[i].x = cx + dx * mult; pts[i].y = cy + dy * mult;
                if (pts[i].x < 0.0f || pts[i].x >= screenW || pts[i].y < 0.0f || pts[i].y >= screenH)
                {
                    pts[i].x = cx + ((float)(NextRand(seed) % 160U) - 80.0f);
                    pts[i].y = cy + ((float)(NextRand(seed) % 90U) - 45.0f);
                    pts[i].scale = SaverPickScale(cfg.fontSize, seed);
                    PickTrailColor(cfg.color, seed, pts[i].r, pts[i].g, pts[i].b);
                }
                float br = dist / (screenW * 0.45f); if (br > 1.0f) br = 1.0f; if (br < 0.25f) br = 0.25f;
                ATG::Console::ScreenGlyph sg = { pts[i].x, pts[i].y, (cfg.fontSize == 0) ? (0.55f + br * 0.95f) : pts[i].scale,
                    MakeLitColor(pts[i].r, pts[i].g, pts[i].b, br, br > 0.85f), (dist > screenW * 0.24f) ? '*' : '.', 0 };
                frameGlyphs.push_back(sg);
            }
        }
        else if (activeStyle == 4)
        {
            // === STYLE 4: NEON SKYLINE & PHASING MOON (EXACT MATCH TO ASCIISCREENSAVER360) ===
            float speedMul = 0.4f + (float)cfg.speed * 0.35f;
            animTime += 0.045f * speedMul;

            // 1. Relocating twinkling stars + drifting/phasing moon (anti-burn-in!)
            RenderRelocatingStars(bs, screenW, screenH * 0.44f, 35 + cfg.density * 14, speedMul, seed, frameGlyphs);
            float moonX = fmodf(screenW * 0.72f + animTime * 14.0f, screenW + 160.0f) - 80.0f;
            float moonY = screenH * 0.19f + sinf(animTime * 0.25f) * 32.0f;
            float phaseOff = sinf(animTime * 0.26f) * 5.2f;
            for (int dy = -2; dy <= 2; ++dy)
            {
                for (int dx = -4; dx <= 4; ++dx)
                {
                    float d2 = ((float)dx * dx) / 16.0f + ((float)dy * dy) / 4.5f;
                    if (d2 > 1.0f) continue;
                    float sdx = (float)dx - phaseOff;
                    if ((sdx * sdx) / 14.0f + ((float)dy * dy) / 4.2f < 0.85f) continue;
                    float px = moonX + (float)dx * 13.0f;
                    if (px < 0.0f || px >= screenW) continue;
                    ATG::Console::ScreenGlyph mg = { px, moonY + (float)dy * 19.0f, 0.88f, MakeLitColor(225, 235, 255, 0.92f - d2 * 0.2f, d2 < 0.4f), (d2 < 0.65f) ? '@' : 'O', 0 };
                    frameGlyphs.push_back(mg);
                }
            }
            // Occasional shooting star
            if (shootLife <= 0 && (NextRand(seed) % 90U) == 0)
            {
                shootX = screenW * 0.15f + (float)(NextRand(seed) % (DWORD)(screenW * 0.65f));
                shootY = screenH * 0.05f + (float)(NextRand(seed) % (DWORD)(screenH * 0.22f));
                shootVx = 18.0f + (float)(NextRand(seed) % 10U);
                shootVy = 5.0f + (float)(NextRand(seed) % 5U);
                shootLife = 16;
            }
            if (shootLife > 0)
            {
                for (int t = 0; t < 6; ++t)
                {
                    float br = 1.0f - (float)t * 0.16f;
                    ATG::Console::ScreenGlyph sg = { shootX - shootVx * (float)t * 0.6f, shootY - shootVy * (float)t * 0.6f, 0.78f,
                        MakeLitColor(190, 240, 255, br, t == 0), (t == 0) ? '*' : ((t < 3) ? '-' : '.'), 0 };
                    frameGlyphs.push_back(sg);
                }
                shootX += shootVx; shootY += shootVy;
                shootLife--;
            }

            // 2. Distant scrolling mountain ridge (mid-back layer, scale 0.82)
            const float horizonY = screenH * 0.68f;
            for (int c = 0; c < W; ++c)
            {
                float worldX = (float)c + animTime * 1.4f;
                float mh = 2.5f + 2.4f * sinf(worldX * 0.09f) + 1.6f * sinf(worldX * 0.23f + 1.2f) + 0.9f * cosf(worldX * 0.41f);
                int peakRows = (int)mh;
                if (peakRows < 1) peakRows = 1;
                for (int r = 0; r < peakRows; ++r)
                {
                    float py = horizonY - (float)(r + 1) * baseCellH * 0.85f;
                    float frac = (float)r / (float)peakRows;
                    unsigned char mr = 55, mg = 45, mb = 115;
                    if (cfg.color >= 5) { DWORD ds = 0; PickTrailColor(cfg.color, ds, mr, mg, mb); }
                    ATG::Console::ScreenGlyph sg = { baseCellW * (float)c, py, 0.82f,
                        MakeLitColor(mr, mg, mb, 0.22f + frac * 0.35f, false), (r == peakRows - 1) ? '^' : ((c % 2 == 0) ? '/' : '\\'), 0 };
                    frameGlyphs.push_back(sg);
                }
            }

            // 3. Scrolling Neon City Skyline + Water Reflections (mid & foreground layers)
            const int bldStep = 4;
            float cityScroll = animTime * 3.8f;
            int firstBld = (int)floorf(cityScroll / (float)bldStep);
            for (int b = firstBld - 1; b <= firstBld + (W / bldStep) + 2; ++b)
            {
                DWORD bh = (DWORD)(b * 73856093U ^ 0x9E3779B9U);
                int bw = 2 + (int)(bh % 3U);
                int bHeight = 3 + (int)((bh >> 4) % 9U);
                float screenCol = (float)(b * bldStep) - cityScroll;

                unsigned char wr, wg, wb;
                DWORD colorSeed = bh ^ 0x12345U;
                PickTrailColor(cfg.color, colorSeed, wr, wg, wb);

                for (int bx = 0; bx < bw; ++bx)
                {
                    float px = (screenCol + (float)bx) * baseCellW;
                    if (px < -baseCellW || px >= screenW) continue;

                    // Blinking rooftop beacon on tall towers
                    if (bHeight >= 9 && bx == bw / 2 && ((int)(animTime * 4.0f + (float)b) % 2 == 0))
                    {
                        ATG::Console::ScreenGlyph bg = { px, horizonY - (float)(bHeight + 1) * baseCellH, 0.95f, 0xFFFF2424, '*', 0 };
                        frameGlyphs.push_back(bg);
                    }

                    for (int by = 0; by < bHeight; ++by)
                    {
                        float py = horizonY - (float)(by + 1) * baseCellH;
                        DWORD wh = (DWORD)((b * 31 + bx * 17 + by * 13) * 2654435761U);
                        bool lit = ((wh % 100U) < (DWORD)(35 + cfg.density * 10));
                        ATG::Console::ScreenGlyph sg;
                        sg.x = px; sg.y = py; sg.scale = 0.96f; sg.isOverlay = 0;
                        if (by == bHeight - 1)
                        {
                            sg.ch = '_';
                            sg.color = MakeLitColor(wr, wg, wb, 0.55f, false);
                        }
                        else if (lit)
                        {
                            sg.ch = ((wh >> 8) % 2 == 0) ? '#' : '=';
                            sg.color = MakeLitColor(wr, wg, wb, 0.85f, ((wh >> 12) % 9 == 0));
                        }
                        else
                        {
                            sg.ch = '|';
                            sg.color = 0xFF181C2C;
                        }
                        frameGlyphs.push_back(sg);
                    }

                    // Shimmering neon water reflection below horizon!
                    int reflRows = (bHeight / 2) + 2;
                    for (int ry = 0; ry < reflRows; ++ry)
                    {
                        float py = horizonY + (float)(ry + 1) * baseCellH * 0.92f;
                        if (py >= screenH - 8.0f) break;
                        float wave = sinf(animTime * 4.5f + (float)ry * 1.3f + (float)b * 0.7f);
                        float br = (1.0f - (float)ry / (float)(reflRows + 1)) * (0.45f + 0.35f * (0.5f + 0.5f * wave));
                        ATG::Console::ScreenGlyph rg = { px + wave * 6.0f, py, 1.24f, MakeLitColor(wr, wg, wb, br, false), (wave > 0.25f) ? '~' : '-', 0 };
                        frameGlyphs.push_back(rg);
                    }
                }
            }
        }
        else if (activeStyle == 5)
        {
            float speedMul = 0.45f + (float)cfg.speed * 0.35f; animTime += 0.055f * speedMul;
            int aRows = (int)(H * 0.68f); const char *aRamp = " .:-~=|*#";
            for (int c = 0; c < W; ++c)
            {
                float nx = (float)c / (float)W;
                float cBase = 0.28f + 0.16f * sinf(nx * 5.2f + animTime * 0.8f) + 0.10f * cosf(nx * 11.0f - animTime * 1.3f);
                float cH = 0.24f + 0.08f * sinf(nx * 7.5f + animTime * 1.1f);
                for (int r = 1; r < aRows; ++r)
                {
                    float ny = (float)r / (float)H, dist = cBase - ny;
                    if (dist < -0.05f || dist > cH) continue;
                    float norm = 1.0f - fabsf(dist) / (cH + 0.01f);
                    float intensity = norm * (0.55f + 0.45f * sinf(nx * 18.0f + ny * 9.0f + animTime * 2.4f));
                    if (intensity < 0.16f) continue;
                    unsigned char ar, ag, ab;
                    if (cfg.color == 0) HsvToRgb(fmodf(nx * 360.0f + (1.0f - norm) * 120.0f + animTime * 45.0f, 360.0f), 0.95f, 1.0f, ar, ag, ab);
                    else if (cfg.color == 3) HsvToRgb(128.0f + (1.0f - norm) * 165.0f + 22.0f * sinf(animTime * 0.5f + nx * 3.0f), 0.90f, 1.0f, ar, ag, ab);
                    else { DWORD cs = (DWORD)(c * 19 + r * 7); PickTrailColor(cfg.color, cs, ar, ag, ab); }
                    ATG::Console::ScreenGlyph sg = { baseCellW * (float)c, baseCellH * (float)r, 0.94f, MakeLitColor(ar, ag, ab, intensity, intensity > 0.90f), aRamp[ClampInt((int)(intensity * 8.0f), 1, 8)], 0 };
                    frameGlyphs.push_back(sg);
                }
            }
            float tScroll = animTime * 2.2f; int ft = (int)floorf(tScroll / 3.0f);
            for (int t = ft - 1; t <= ft + (W / 3) + 2; ++t)
            {
                DWORD th = (DWORD)(t * 48271U ^ 0x55AA55AAU); int treeH = 3 + (int)(th % 5U);
                float px = ((float)(t * 3) - tScroll) * baseCellW;
                if (px < -30.0f || px >= screenW + 10.0f) continue;
                for (int r = 0; r < treeH; ++r)
                {
                    ATG::Console::ScreenGlyph tg = { px, screenH - (float)(treeH - r) * baseCellH * 0.85f, 1.28f, (r == 0) ? 0xFF1D4D32 : 0xFF0E2B1C, (r == 0) ? '^' : ((r == treeH - 1) ? '|' : 'A'), 0 };
                    frameGlyphs.push_back(tg);
                }
            }
        }
        else if (activeStyle == 6)
        {
            // Setting & Rising Sun Cycle + Horizontal Drift + Night Stars (anti-burn-in!)
            float speedMul = 0.45f + (float)cfg.speed * 0.35f; animTime += 0.055f * speedMul;
            const float horizonY = screenH * 0.54f;
            float cycle = sinf(animTime * 0.22f); // +1 = high noon/sunset, 0 = horizon, -1 = deep below horizon (night)
            float sunCx = screenW * 0.50f + sinf(animTime * 0.11f) * (screenW * 0.22f);
            float sunCy = horizonY - cycle * 175.0f;
            float sunVis = (cycle + 0.35f) / 1.35f;
            if (sunVis < 0.0f) sunVis = 0.0f; if (sunVis > 1.0f) sunVis = 1.0f;

            // Relocating night stars appear smoothly when the sun dips below the horizon!
            if (cycle < 0.15f)
            {
                int starN = (int)((0.15f - cycle) * 42.0f);
                if (starN > 45) starN = 45;
                RenderRelocatingStars(bs, screenW, horizonY - 24.0f, starN, speedMul, seed, frameGlyphs);
            }

            if (sunVis > 0.01f)
            {
                for (int r = 0; r < H; ++r)
                {
                    float py = baseCellH * (float)r; if (py > horizonY) break;
                    for (int c = 0; c < W; ++c)
                    {
                        float px = baseCellW * (float)c;
                        float dx = (px - sunCx) / 148.0f, dy = (py - sunCy) / 112.0f, d2 = dx * dx + dy * dy;
                        if (d2 <= 1.0f)
                        {
                            if (dy > 0.15f && ((r + (int)(animTime * 1.5f)) % 3 == 0)) continue;
                            float t = (dy + 1.0f) * 0.5f;
                            unsigned char sr, sgC, sb;
                            if (cfg.color == 0) HsvToRgb(fmodf(t * 180.0f + animTime * 45.0f, 360.0f), 0.95f, 1.0f, sr, sgC, sb);
                            else if (cfg.color == 2) HsvToRgb(52.0f * sunVis - t * 48.0f, 0.95f, 1.0f, sr, sgC, sb);
                            else { DWORD cs = (DWORD)r; PickTrailColor(cfg.color, cs, sr, sgC, sb); }
                            ATG::Console::ScreenGlyph sg = { px, py, 1.00f, MakeLitColor(sr, sgC, sb, (1.0f - t * 0.15f) * sunVis, t < 0.22f && sunVis > 0.6f), (d2 < 0.72f) ? '#' : '=', 0 };
                            frameGlyphs.push_back(sg);
                        }
                    }
                }
            }
            int sRow = (int)(horizonY / baseCellH);
            for (int r = sRow; r < H; ++r)
            {
                float py = baseCellH * (float)r, depth = (float)(r - sRow + 1) / (float)(H - sRow + 1);
                float gW = (24.0f + (1.0f - depth) * 120.0f) * sunVis;
                for (int c = 0; c < W; ++c)
                {
                    float px = baseCellW * (float)c, wv = sinf((float)c * (0.28f - depth * 0.12f) + animTime * (2.0f + depth * 3.0f) + (float)r * 0.9f);
                    float dC = fabsf(px - sunCx + wv * 18.0f); bool inG = (gW > 4.0f && dC < gW);
                    if (!inG && ((c + r) % 2 != 0)) continue;
                    unsigned char wr = 18, wg = 70, wb = 175; float br = 0.22f + 0.32f * (0.5f + 0.5f * wv) + depth * 0.22f;
                    if (inG) { HsvToRgb(48.0f * sunVis - depth * 32.0f, 0.92f, 1.0f, wr, wg, wb); br = (0.45f + (1.0f - dC / gW) * 0.55f) * sunVis; }
                    ATG::Console::ScreenGlyph sg = { px, py, 0.92f + depth * 0.42f, MakeLitColor(wr, wg, wb, br, inG && br > 0.85f), inG ? '=' : '~', 0 };
                    frameGlyphs.push_back(sg);
                }
            }
        }
        else if (activeStyle == 7)
        {
            animTime += 0.06f * (0.45f + (float)cfg.speed * 0.35f);
            const char *pRamp = " .:-=+*#%@"; int stepC = (cfg.density <= 1) ? 2 : 1;
            for (int r = 0; r < H; ++r)
            {
                float ny = (float)r / (float)H - 0.5f;
                for (int c = 0; c < W; c += stepC)
                {
                    float nx = (float)c / (float)W - 0.5f, dist = sqrtf(nx * nx * 2.2f + ny * ny * 2.2f);
                    float norm = (sinf(nx * 10.0f + animTime) + sinf(ny * 8.0f - animTime * 0.8f) + sinf((nx + ny) * 8.0f + animTime * 0.6f) + sinf(dist * 14.0f - animTime * 1.5f) + 4.0f) * 0.125f;
                    if (norm < 0.14f) continue;
                    unsigned char pr, pg, pb;
                    if (cfg.color == 0) HsvToRgb(fmodf(norm * 360.0f + animTime * 35.0f, 360.0f), 0.92f, 1.0f, pr, pg, pb);
                    else { DWORD cs = (DWORD)(norm * 255.0f); PickTrailColor(cfg.color, cs, pr, pg, pb); }
                    ATG::Console::ScreenGlyph sg = { baseCellW * (float)c, baseCellH * (float)r, 1.00f, MakeLitColor(pr, pg, pb, norm, norm > 0.88f), pRamp[ClampInt((int)(norm * 9.0f), 1, 9)], 0 };
                    frameGlyphs.push_back(sg);
                }
            }
        }
        else if (activeStyle == 8)  { animTime += 0.05f; RenderDigitalClock(ex, screenW, screenH, animTime, cfg.color, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 9)  { animTime += 0.05f; RenderAnalogClock(ex, screenW, screenH, animTime, cfg.color, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 10) { RenderAiPong(ex, screenW, screenH, cfg.color, cfg.speed, cfg.fade, 0, seed, frameGlyphs); } // pure AI (non-interactive)
        else if (activeStyle == 11) { animTime += 0.04f; RenderSpaceShooterDemo(ex, screenW, screenH, animTime, cfg.color, cfg.speed, cfg.density, seed, frameGlyphs); }
        else if (activeStyle == 12) { RenderAutoRunnerDemo(ex, screenW, screenH, cfg.color, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 13) { RenderFireworksShow(ex, screenW, screenH, cfg.color, cfg.speed, cfg.density, cfg.fade, seed, frameGlyphs); }
        else if (activeStyle == 14) { animTime += 0.05f; RenderSpinningDonut(ex, screenW, screenH, animTime, cfg.color, cfg.speed, frameGlyphs); }
        else if (activeStyle == 15) { RenderAsciiFireplace(ex, screenW, screenH, cfg.color, cfg.density, cfg.fade, seed, frameGlyphs); }
        else if (activeStyle == 16) { RenderBouncingXboxLogo(ex, screenW, screenH, cfg.color, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 17) { animTime += 0.04f * (0.5f + (float)cfg.speed * 0.35f); RenderHypnoticTunnel(screenW, screenH, animTime, cfg.color, cfg.density, frameGlyphs); }
        else if (activeStyle >= 18 && activeStyle <= 21) { animTime += 0.05f * (0.5f + (float)cfg.speed * 0.35f); RenderAnimatedArtScene(activeStyle - 18, screenW, screenH, animTime, cfg.density, seed, frameGlyphs); }
        else if (activeStyle == 22) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderDesertCanyon(screenW, screenH, animTime, cfg.density, frameGlyphs); }
        else if (activeStyle == 23) { RenderCarRacingSim(ex, screenW, screenH, cfg.color, cfg.speed, cfg.density, 0, seed, frameGlyphs); } // pure autopilot (non-interactive)
        else if (activeStyle == 24) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderNebula(bs, screenW, screenH, animTime, cfg.color, cfg.density, seed, frameGlyphs); }
        else if (activeStyle == 25) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderSpiralGalaxy(bs, screenW, screenH, animTime, cfg.color, cfg.density, seed, frameGlyphs); }
        else if (activeStyle == 26) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderWormhole(screenW, screenH, animTime, cfg.color, cfg.density, frameGlyphs); }
        else if (activeStyle == 27) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderStargate(bs, screenW, screenH, animTime, cfg.speed, false, seed, frameGlyphs); }
        else if (activeStyle == 28) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderStargate(bs, screenW, screenH, animTime, cfg.speed, true, seed, frameGlyphs); }
        else if (activeStyle == 29) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderZeldaTriforce(bs, screenW, screenH, animTime, seed, frameGlyphs); }
        else if (activeStyle == 30) { RenderGameOfLife(bs, screenW, screenH, cfg.color, seed, frameGlyphs); }
        else if (activeStyle == 31) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderMandelbrotZoom(bs, screenW, screenH, animTime, cfg.color, cfg.speed, frameGlyphs); }
        else if (activeStyle == 32) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderChladniSands(screenW, screenH, animTime, cfg.color, frameGlyphs); }
        else if (activeStyle == 33) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderAquarium(bs, screenW, screenH, animTime, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 34) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderPrankScreens(screenW, screenH, animTime, frameGlyphs); }
        else if (activeStyle == 35) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderBubblesScene(bs, screenW, screenH, animTime, cfg.speed, false, seed, frameGlyphs); }
        else if (activeStyle == 36) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderBubblesScene(bs, screenW, screenH, animTime, cfg.speed, true, seed, frameGlyphs); }
        else if (activeStyle == 37) { RenderRollingMarbles(bs, screenW, screenH, cfg.speed, frameGlyphs); }
        else if (activeStyle == 38) { RenderLavaLamp(bs, screenW, screenH, cfg.color, cfg.speed, frameGlyphs); }
        else if (activeStyle == 39) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderShiftingRainbows(bs, screenW, screenH, animTime, seed, frameGlyphs); }
        else if (activeStyle == 40) { RenderSnowflakes(bs, screenW, screenH, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 41) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderSpaceVoyage(bs, screenW, screenH, animTime, cfg.speed, seed, frameGlyphs); }
        else if (activeStyle == 42) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderNewsReel(bs, screenW, screenH, animTime, cfg.speed, frameGlyphs); }
        else if (activeStyle == 43) { animTime += 0.05f * (0.45f + (float)cfg.speed * 0.35f); RenderNyanCat(bs, screenW, screenH, animTime, cfg.speed, seed, frameGlyphs); }
        else
        {
            // === STYLE 44: OCEAN SUNSET (CLASSIC WAVES — RESTORED ORIGINAL) ===
            float speedMul = 0.45f + (float)cfg.speed * 0.35f; animTime += 0.055f * speedMul;
            const float horizonY = screenH * 0.54f, sunCx = screenW * 0.50f, sunCy = horizonY - 22.0f;
            for (int cl = 0; cl < 5 + cfg.density; ++cl)
            {
                DWORD ch = (DWORD)(cl * 2654435761U);
                float cx = fmodf((float)(ch % (DWORD)screenW) + animTime * (12.0f + (float)(cl % 3) * 5.0f), screenW + 160.0f) - 80.0f;
                float cy = screenH * 0.07f + (float)((ch >> 8) % (DWORD)(screenH * 0.28f));
                const char *cloudStr = " .--==--.. ";
                for (int k = 0; cloudStr[k]; ++k)
                {
                    if (cloudStr[k] == ' ') continue;
                    ATG::Console::ScreenGlyph sg = { cx + (float)k * 13.0f, cy, 0.78f, 0xFF6B3A5E, cloudStr[k], 0 };
                    frameGlyphs.push_back(sg);
                }
            }
            for (int r = 0; r < H; ++r)
            {
                float py = baseCellH * (float)r; if (py > horizonY) break;
                for (int c = 0; c < W; ++c)
                {
                    float px = baseCellW * (float)c;
                    float dx = (px - sunCx) / 148.0f, dy = (py - sunCy) / 112.0f, d2 = dx * dx + dy * dy;
                    if (d2 <= 1.0f)
                    {
                        if (dy > 0.15f && ((r + (int)(animTime * 1.5f)) % 3 == 0)) continue;
                        float t = (dy + 1.0f) * 0.5f;
                        unsigned char sr, sgC, sb;
                        if (cfg.color == 0) HsvToRgb(fmodf(t * 180.0f + animTime * 45.0f, 360.0f), 0.95f, 1.0f, sr, sgC, sb);
                        else if (cfg.color == 2) HsvToRgb(52.0f - t * 62.0f, 0.95f, 1.0f, sr, sgC, sb);
                        else { DWORD cs = (DWORD)r; PickTrailColor(cfg.color, cs, sr, sgC, sb); }
                        ATG::Console::ScreenGlyph sg = { px, py, 1.00f, MakeLitColor(sr, sgC, sb, 1.0f - t * 0.15f, t < 0.22f), (d2 < 0.72f) ? '#' : ((d2 < 0.90f) ? '=' : ':'), 0 };
                        frameGlyphs.push_back(sg);
                    }
                }
            }
            int sRow = (int)(horizonY / baseCellH);
            for (int r = sRow; r < H; ++r)
            {
                float py = baseCellH * (float)r, depth = (float)(r - sRow + 1) / (float)(H - sRow + 1);
                float gW = 24.0f + (1.0f - depth) * 120.0f;
                for (int c = 0; c < W; ++c)
                {
                    float px = baseCellW * (float)c, wv = sinf((float)c * (0.28f - depth * 0.12f) + animTime * (2.0f + depth * 3.0f) + (float)r * 0.9f);
                    float dC = fabsf(px - sunCx + wv * 18.0f); bool inG = (dC < gW);
                    if (!inG && ((c + r) % 2 != 0)) continue;
                    unsigned char wr = 24, wg = 90, wb = 195; float br = 0.25f + 0.35f * (0.5f + 0.5f * wv) + depth * 0.25f;
                    char ch = (wv > 0.25f) ? '~' : '-';
                    if (inG)
                    {
                        float gf = 1.0f - (dC / gW);
                        if (cfg.color == 0) HsvToRgb(fmodf(depth * 180.0f + animTime * 45.0f, 360.0f), 0.92f, 1.0f, wr, wg, wb);
                        else if (cfg.color == 2) HsvToRgb(48.0f - depth * 38.0f, 0.92f, 1.0f, wr, wg, wb);
                        else { DWORD cs = (DWORD)r; PickTrailColor(cfg.color, cs, wr, wg, wb); }
                        br = 0.45f + gf * 0.55f;
                        ch = (gf > 0.7f && wv > 0.3f) ? '*' : ((wv > 0.0f) ? '=' : '~');
                    }
                    ATG::Console::ScreenGlyph sg = { px, py, 0.92f + depth * 0.42f, MakeLitColor(wr, wg, wb, br, inG && br > 0.92f), ch, 0 };
                    frameGlyphs.push_back(sg);
                }
            }
        }

        for (size_t i = 0; i < frameGlyphs.size(); ++i) frameGlyphs[i].isOverlay = 0;
        sortedGlyphs.clear();
        for (size_t i = 0; i < frameGlyphs.size(); ++i) if (frameGlyphs[i].scale < 0.88f) sortedGlyphs.push_back(frameGlyphs[i]);
        for (size_t i = 0; i < frameGlyphs.size(); ++i) if (frameGlyphs[i].scale >= 0.88f && frameGlyphs[i].scale < 1.22f) sortedGlyphs.push_back(frameGlyphs[i]);
        for (size_t i = 0; i < frameGlyphs.size(); ++i) if (frameGlyphs[i].scale >= 1.22f) sortedGlyphs.push_back(frameGlyphs[i]);

        // Optional centered Success Screen banner overlay (always crisp ASCII text)
        if (headline && headline[0])
        {
            const char *bar = "==================================================";
            float cx = screenW * 0.5f;
            float cy = screenH * 0.5f - 80.0f;
            size_t oStart = sortedGlyphs.size();
            EmitAsciiString(sortedGlyphs, cx - 350.0f, cy,          14.0f, 1.00f, 0xFFFFB000, bar);
            EmitAsciiString(sortedGlyphs, cx - (float)strlen(headline) * 7.5f, cy + 32.0f, 15.0f, 1.10f, 0xFF39FF14, headline);
            if (detail && detail[0])
                EmitAsciiString(sortedGlyphs, cx - (float)strlen(detail) * 7.0f, cy + 72.0f, 14.0f, 0.95f, 0xFFFFFFFF, detail);
            const char *hint = "Press A to continue...";
            EmitAsciiString(sortedGlyphs, cx - (float)strlen(hint) * 7.0f, cy + 114.0f, 14.0f, 1.00f, 0xFF39FF14, hint);
            EmitAsciiString(sortedGlyphs, cx - 350.0f, cy + 148.0f, 14.0f, 1.00f, 0xFFFFB000, bar);
            for (size_t k = oStart; k < sortedGlyphs.size(); ++k) sortedGlyphs[k].isOverlay = 1;
        }

        // Optional Queue HUD status overlay (customizable Quick/Verbose, Position, Font Size & Color)
        if (queueStatusLine && queueStatusLine[0] && cfg.showQueueHud > 0)
        {
            char formatted[104];
            SaverFormatHudLine(queueStatusLine, cfg.showQueueHud, formatted, sizeof(formatted));
            if (formatted[0])
            {
                float hScale = SaverGetHudScale(cfg.hudSize);
                float stepX = 14.5f * hScale;
                float textH = 26.0f * hScale;
                int maxChars = (int)((screenW - 36.0f) / stepX);
                if (maxChars < 12) maxChars = 12;
                if ((int)strlen(formatted) > maxChars) formatted[maxChars] = '\0';
                float textW = (float)strlen(formatted) * stepX;

                float hx = 18.0f;
                float hy = screenH - textH - 12.0f;
                if (cfg.hudPos == 1)      { hx = screenW - textW - 18.0f; hy = screenH - textH - 12.0f; } // Bottom-Right
                else if (cfg.hudPos == 2) { hx = 18.0f;                   hy = 14.0f; }                   // Top-Left
                else if (cfg.hudPos == 3) { hx = screenW - textW - 18.0f; hy = 14.0f; }                   // Top-Right
                else if (cfg.hudPos == 4) { hx = (screenW - textW) * 0.5f; hy = screenH - textH - 12.0f; }// Bottom-Center
                else if (cfg.hudPos == 5) { hx = (screenW - textW) * 0.5f; hy = 14.0f; }                  // Top-Center
                if (hx < 14.0f) hx = 14.0f;

                D3DCOLOR hCol = SaverGetHudColor(cfg.hudColor);
                size_t qStart = sortedGlyphs.size();
                EmitAsciiString(sortedGlyphs, hx, hy, stepX, hScale, hCol, formatted);
                for (size_t k = qStart; k < sortedGlyphs.size(); ++k) sortedGlyphs[k].isOverlay = 1;
            }
        }

        con.DisplayScreenGlyphs(sortedGlyphs.empty() ? NULL : &sortedGlyphs.front(), (UINT)sortedGlyphs.size(), cfg.renderMode);
        return SaverFrameSleep(cfg.speed, activeStyle);
    }
};

// Non-interactive full-screen screensaver OR Fireworks Success Screen
void SaverRunScreen(ATG::Console &con, const char *headline, const char *detail, bool fireworksSuccessMode, const char *previewHudLine)
{
    SaverWaitRelease();
    SaverConfig runCfg = g_saverCfg;
    if (fireworksSuccessMode)
    {
        // Fireworks Show at default settings for Omni Success Screen
        runCfg.style = 13; runCfg.color = 0; runCfg.fontSize = 0;
        runCfg.speed = 2; runCfg.density = 2; runCfg.fade = 2;
        runCfg.charset = 0; runCfg.renderMode = 0;
    }

    SaverRunnerState runner;
    runner.Init(con, runCfg);
    DWORD startTick = GetTickCount();

    for (;;)
    {
        XINPUT_STATE st;
        ZeroMemory(&st, sizeof(st));
        if (XInputGetState(0, &st) == ERROR_SUCCESS)
        {
            bool anyStick = (abs(st.Gamepad.sThumbLX) > 16000 || abs(st.Gamepad.sThumbLY) > 16000);
            if (!headline)
            {
                if (st.Gamepad.wButtons != 0 || anyStick) { SaverWaitRelease(); return; }
            }
            else
            {
                if (st.Gamepad.wButtons & XINPUT_GAMEPAD_A) { SaverWaitRelease(); return; }
                if (st.Gamepad.wButtons != 0 || anyStick) { startTick = GetTickCount(); }
            }
        }
        if (headline && fireworksSuccessMode && ((GetTickCount() - startTick) >= 60000U))
        {
            SaverRunScreen(con, NULL, NULL, false);
            startTick = GetTickCount();
            continue;
        }
        DWORD ms = runner.StepAndRender(con, runCfg, headline, detail, previewHudLine);
        Sleep(ms);
    }
}

// Settings Menu (settings only — no interactive screensaver controls)
void SaverShowSettingsMenu(ATG::Console &con, const char *appTitle)
{
    const char *cNames[SAVER_NUM_COLORS] = {
        "\x8D" "R\x82" "a\x90" "i\x81" "n\x83" "b\x8F" "o\x84" "w \x85" "(Full 360 Spectrum)\x9D",
        "\x83" "Neon Cyber\x9D", "\x8D" "Fire & Ember\x9D", "\x81" "Ocean Aurora\x9D", "\x85" "Pastel Prism\x9D",
        "\x81" "Matrix Green\x9D", "\x81" "Emerald Green\x9D", "\x81" "Acid Lime\x9D", "\x83" "Cyber Cyan\x9D",
        "\x83" "Ice Aqua\x9D", "\x8F" "Electric Blue\x9D", "\x8F" "Deep Cobalt\x9D", "\x84" "Indigo Glow\x9D",
        "\x84" "Royal Purple\x9D", "\x84" "Ultraviolet\x9D", "\x85" "Neon Pink\x9D", "\x85" "Hot Magenta\x9D",
        "\x8D" "Crimson Red\x9D", "\x82" "Blaze Orange\x9D", "\x90" "Solar Gold\x9D", "\x82" "Warm Amber\x9D", "\x9D" "Pure White\x9D"
    };
    const char *szNames[SAVER_NUM_SIZES]    = { "Random (0.55x - 1.55x)", "Tiny (0.60x)", "Small (0.80x)", "Normal (1.00x)", "Large (1.25x)", "Huge (1.55x)" };
    const char *spNames[SAVER_NUM_SPEEDS]   = { "Very Slow", "Slow", "Normal", "Fast", "Hyper" };
    const char *dnNames[SAVER_NUM_DENSITY]  = { "Sparse", "Light", "Normal", "Heavy", "Storm" };
    const char *fdNames[SAVER_NUM_FADES]    = { "Short (Fast Fade)", "Medium-Short", "Normal", "Long (Slow Fade)", "Ultra Long" };
    const char *csNames[SAVER_NUM_CHARSETS] = {
        "Full ASCII Mix", "Binary (0 & 1)", "Hexadecimal (0-9 A-F)",
        "Symbols & Punctuation", "Alphanumeric (0-9 A-Z)",
        "Geometric Shapes", "Circuit / Tech Grid", "Stars & Sparkles"
    };
    const char *idNames[SAVER_NUM_IDLES]      = { "Off", "15 Seconds", "30 Seconds", "1 Minute", "2 Minutes" };
    const char *hmNames[SAVER_NUM_HUD_MODES]  = { "\x8DOff\x9D", "\x81Quick (Compact)\x9D", "\x83Verbose (Full Line)\x9D" };
    const char *hpNames[SAVER_NUM_HUD_POS]    = { "Bottom-Left", "Bottom-Right", "Top-Left", "Top-Right", "Bottom-Center", "Top-Center" };
    const char *hsNames[SAVER_NUM_HUD_SIZES]  = { "Tiny (0.58x)", "Small (0.72x)", "Normal (0.86x)", "Large (1.05x)", "Huge (1.25x)" };
    const char *hcNames[SAVER_NUM_HUD_COLORS] = {
        "\x83" "Cyber Cyan\x9D", "\x81" "Matrix Green\x9D", "\x9D" "Pure White\x9D",
        "\x90" "Solar Gold\x9D", "\x8D" "Crimson Red\x9D", "\x82" "Blaze Orange\x9D",
        "\x8F" "Electric Blue\x9D", "\x84" "Royal Purple\x9D", "\x85" "Neon Pink\x9D", "\x9D" "Soft Gray\x9D"
    };

    SaverConfig orig = g_saverCfg;
    const int NUM_ROWS = 13;
    int selRow = 0;
    SaverWaitRelease();
    WORD prev = 0; XINPUT_STATE st;
    bool dirty = true;

    for (;;)
    {
        if (dirty)
        {
            const char *labels[NUM_ROWS] = {
                "Style     ", "Render    ", "Color     ", "Font Size ", "Speed     ",
                "Density   ", "Trail Fade", "Characters", "Auto-Start",
                "Queue HUD ", "HUD Pos   ", "HUD Size  ", "HUD Color "
            };
            const char *vals[NUM_ROWS] = {
                kSaverStyleNames[g_saverCfg.style], kSaverRenderNames[g_saverCfg.renderMode],
                cNames[g_saverCfg.color], szNames[g_saverCfg.fontSize], spNames[g_saverCfg.speed],
                dnNames[g_saverCfg.density], fdNames[g_saverCfg.fade], csNames[g_saverCfg.charset],
                idNames[g_saverCfg.idleMode], hmNames[g_saverCfg.showQueueHud],
                hpNames[g_saverCfg.hudPos], hsNames[g_saverCfg.hudSize], hcNames[g_saverCfg.hudColor]
            };
            std::string scr = std::string("\x83") + (appTitle ? appTitle : "Screensaver") + " - Screensaver Settings\x9D\n";
            scr += "======================================================\n\n";
            for (int r = 0; r < NUM_ROWS; ++r)
            {
                char line[256];
                if (r == selRow) _snprintf(line, sizeof(line), "  \x8F> %s:  < %s >\x9D\n", labels[r], vals[r]);
                else             _snprintf(line, sizeof(line), "    \x90%s:\x9D    %s\n", labels[r], vals[r]);
                scr += line;
            }
            scr += "\n------------------------------------------------------\n";
            scr += "  \x90[Up/Down]\x9D Row   \x90[Left/Right / LB/RB]\x9D Change Value\n";
            scr += "  \x8F[X]\x9D Preview   \x81[A]\x9D Save & Return   \x8F[Y]\x9D Defaults   \x8D[B]\x9D Cancel\n";
            con.ClearNoRender();
            con.Display(scr.c_str());
            dirty = false;
        }

        ZeroMemory(&st, sizeof(st));
        WORD btn = (XInputGetState(0, &st) == ERROR_SUCCESS) ? st.Gamepad.wButtons : 0;
        WORD prs = btn & ~prev; prev = btn;

        if (prs & XINPUT_GAMEPAD_DPAD_UP)   { selRow = (selRow + NUM_ROWS - 1) % NUM_ROWS; dirty = true; }
        if (prs & XINPUT_GAMEPAD_DPAD_DOWN) { selRow = (selRow + 1) % NUM_ROWS; dirty = true; }
        int delta = 0;
        if (prs & (XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_LEFT_SHOULDER))  delta = -1;
        if (prs & (XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_RIGHT_SHOULDER)) delta = +1;
        if (delta != 0)
        {
            if (selRow == 0) { g_saverCfg.style = (g_saverCfg.style + SAVER_NUM_STYLES + delta) % SAVER_NUM_STYLES; g_saverCfg.color = SaverGetDefaultColorForStyle(g_saverCfg.style); }
            if (selRow == 1) g_saverCfg.renderMode = (g_saverCfg.renderMode + SAVER_NUM_RENDERS  + delta) % SAVER_NUM_RENDERS;
            if (selRow == 2) g_saverCfg.color      = (g_saverCfg.color      + SAVER_NUM_COLORS   + delta) % SAVER_NUM_COLORS;
            if (selRow == 3) g_saverCfg.fontSize   = (g_saverCfg.fontSize   + SAVER_NUM_SIZES    + delta) % SAVER_NUM_SIZES;
            if (selRow == 4) g_saverCfg.speed      = (g_saverCfg.speed      + SAVER_NUM_SPEEDS   + delta) % SAVER_NUM_SPEEDS;
            if (selRow == 5) g_saverCfg.density    = (g_saverCfg.density    + SAVER_NUM_DENSITY  + delta) % SAVER_NUM_DENSITY;
            if (selRow == 6) g_saverCfg.fade       = (g_saverCfg.fade       + SAVER_NUM_FADES    + delta) % SAVER_NUM_FADES;
            if (selRow == 7)  g_saverCfg.charset      = (g_saverCfg.charset      + SAVER_NUM_CHARSETS   + delta) % SAVER_NUM_CHARSETS;
            if (selRow == 8)  g_saverCfg.idleMode     = (g_saverCfg.idleMode     + SAVER_NUM_IDLES      + delta) % SAVER_NUM_IDLES;
            if (selRow == 9)  g_saverCfg.showQueueHud = (g_saverCfg.showQueueHud + SAVER_NUM_HUD_MODES  + delta) % SAVER_NUM_HUD_MODES;
            if (selRow == 10) g_saverCfg.hudPos       = (g_saverCfg.hudPos       + SAVER_NUM_HUD_POS    + delta) % SAVER_NUM_HUD_POS;
            if (selRow == 11) g_saverCfg.hudSize      = (g_saverCfg.hudSize      + SAVER_NUM_HUD_SIZES  + delta) % SAVER_NUM_HUD_SIZES;
            if (selRow == 12) g_saverCfg.hudColor     = (g_saverCfg.hudColor     + SAVER_NUM_HUD_COLORS + delta) % SAVER_NUM_HUD_COLORS;
            dirty = true;
        }
        if (prs & XINPUT_GAMEPAD_X) { SaverRunScreen(con, NULL, NULL, false, g_saverCfg.showQueueHud ? "GOD [Preview Title | 4D5307E6]: 64% (2510.2 / 3911.6 MB) [Part 16/25]" : NULL); prev = 0; dirty = true; }
        if (prs & XINPUT_GAMEPAD_Y) { SaverResetDefaults(); dirty = true; }
        if (prs & XINPUT_GAMEPAD_A) { SaverSaveSettings(); SaverWaitRelease(); return; }
        if (prs & XINPUT_GAMEPAD_B) { g_saverCfg = orig; SaverWaitRelease(); return; }
        Sleep(40);
    }
}

// ============================================================================
// SAFE BACKGROUND QUEUE SCREENSAVER MONITOR
// Runs over active Omni / X-Store conversion & download queues:
//  - Main thread continues updating console text buffer in RAM (zero lost progress)
//  - Background thread renders smooth screensaver via D3D thread-ownership lock
//  - First key/stick press is 100% consumed by wake & immediately renders live progress!
// ============================================================================
static volatile LONG g_qSaverStop = 0;
static volatile LONG g_qSaverActive = 0;
static volatile DWORD g_qSaverWakeGuardUntil = 0;
static HANDLE g_qSaverThread = NULL;
static ATG::Console *g_qSaverCon = NULL;

extern "C" bool SaverIsQueueOverlayBlockingInput()
{
    if (g_qSaverActive) return true;
    DWORD guard = g_qSaverWakeGuardUntil;
    if (guard != 0 && (LONG)(guard - GetTickCount()) > 0) return true;
    return false;
}

static bool SaverBackButtonDown()
{
    XINPUT_STATE st;
    ZeroMemory(&st, sizeof(st));
    return (XInputGetState(0, &st) == ERROR_SUCCESS) && ((st.Gamepad.wButtons & XINPUT_GAMEPAD_BACK) != 0);
}

// Thread-safe glyph overlay settings menu (runs while queue continues in background without touching console text buffer)
static void SaverShowOverlaySettingsMenu(ATG::Console &con)
{
    const char *cNames[SAVER_NUM_COLORS] = {
        "Rainbow (Full 360)", "Neon Cyber", "Fire & Ember", "Ocean Aurora", "Pastel Prism",
        "Matrix Green", "Emerald Green", "Acid Lime", "Cyber Cyan", "Ice Aqua",
        "Electric Blue", "Deep Cobalt", "Indigo Glow", "Royal Purple", "Ultraviolet",
        "Neon Pink", "Hot Magenta", "Crimson Red", "Blaze Orange", "Solar Gold",
        "Warm Amber", "Pure White"
    };
    const char *szNames[]                    = { "Random (Mixed)", "Tiny", "Small", "Medium", "Large", "Extra Large" };
    const char *spNames[SAVER_NUM_SPEEDS]    = { "Very Slow", "Slow", "Normal", "Fast", "Hyper" };
    const char *dnNames[SAVER_NUM_DENSITY]   = { "Sparse", "Light", "Normal", "Dense", "Overdrive" };
    const char *fdNames[SAVER_NUM_FADES]     = { "Short Trails", "Medium Trails", "Normal", "Long Trails", "Eternal Glow" };
    const char *csNames[]  = { "Full ASCII Mix", "Binary (0 / 1)", "Hexadecimal", "Matrix Symbols", "Katakana-Style", "Blocks & Lines" };
    const char *idNames[]  = { "Off", "10 Seconds", "30 Seconds", "1 Minute", "3 Minutes", "5 Minutes" };
    const char *hmNames[SAVER_NUM_HUD_MODES] = { "Off", "Quick (Compact)", "Verbose (Full)" };
    const char *hpNames[SAVER_NUM_HUD_POS]   = { "Bottom-Left", "Bottom-Right", "Top-Left", "Top-Right", "Bottom-Center", "Top-Center" };
    const char *hsNames[SAVER_NUM_HUD_SIZES] = { "Tiny (0.58x)", "Small (0.72x)", "Normal (0.86x)", "Large (1.05x)", "Huge (1.25x)" };
    const char *hcNames[SAVER_NUM_HUD_COLORS]= { "Cyber Cyan", "Matrix Green", "Solar Gold", "Pure White", "Neon Pink", "Electric Blue", "Crimson Red", "Blaze Orange", "Royal Purple", "Acid Lime" };
    const char *labels[13] = {
        "Style", "Render Mode", "Color Theme", "Font Size", "Animation Speed",
        "Density", "Trail / Glow", "Character Set", "Idle Auto-Start", "Queue HUD",
        "HUD Position", "HUD Font Size", "HUD Color"
    };

    SaverConfig orig = g_saverCfg;
    int selRow = 0;
    WORD prev = 0;
    SaverWaitRelease();

    std::vector<ATG::Console::ScreenGlyph> glyphs;
    glyphs.reserve(1024);

    while (!g_qSaverStop)
    {
        const char *vals[13] = {
            kSaverStyleNames[g_saverCfg.style], kSaverRenderNames[g_saverCfg.renderMode],
            cNames[g_saverCfg.color], szNames[g_saverCfg.fontSize], spNames[g_saverCfg.speed],
            dnNames[g_saverCfg.density], fdNames[g_saverCfg.fade], csNames[g_saverCfg.charset],
            idNames[g_saverCfg.idleMode], hmNames[g_saverCfg.showQueueHud],
            hpNames[g_saverCfg.hudPos], hsNames[g_saverCfg.hudSize], hcNames[g_saverCfg.hudColor]
        };

        glyphs.clear();
        EmitAsciiString(glyphs, 90.0f, 44.0f, 14.0f, 0.95f, 0xFF00E5FF, "Screensaver Settings (Queue Running In Background)");
        EmitAsciiString(glyphs, 90.0f, 72.0f, 12.0f, 0.72f, 0xFF8899AA, "D-Pad Up/Down: Row   Left/Right: Change   A: Save   B/Back: Cancel");

        for (int i = 0; i < 13; ++i)
        {
            float y = 112.0f + (float)i * 38.0f;
            bool isSel = (i == selRow);
            D3DCOLOR rowCol = isSel ? 0xFF39FF14 : 0xFFDDE6EE;
            D3DCOLOR valCol = isSel ? 0xFF00E5FF : 0xFFFFD060;
            char line[64];
            _snprintf(line, sizeof(line) - 1, "%s %-16s:", isSel ? ">" : " ", labels[i]);
            line[sizeof(line) - 1] = '\0';
            EmitAsciiString(glyphs, 90.0f, y, 13.0f, 0.85f, rowCol, line);
            char vbuf[64];
            _snprintf(vbuf, sizeof(vbuf) - 1, "< %s >", vals[i]);
            vbuf[sizeof(vbuf) - 1] = '\0';
            EmitAsciiString(glyphs, 360.0f, y, 13.0f, 0.85f, valCol, vbuf);
        }

        // Show live queue status at bottom
        char rawLine[160] = {0};
        con.GetLatestLine(rawLine, sizeof(rawLine));
        char hudLine[104] = {0};
        SaverFormatHudLine(rawLine, 1, hudLine, sizeof(hudLine));
        if (hudLine[0])
            EmitAsciiString(glyphs, 90.0f, 640.0f, 11.5f, 0.72f, 0xFF00E5FF, hudLine);

        for (size_t k = 0; k < glyphs.size(); ++k) glyphs[k].isOverlay = 1;
        con.DisplayScreenGlyphs(glyphs.empty() ? NULL : &glyphs.front(), (UINT)glyphs.size(), 0);

        XINPUT_STATE st;
        ZeroMemory(&st, sizeof(st));
        WORD btn = 0;
        if (XInputGetState(0, &st) == ERROR_SUCCESS)
        {
            btn = st.Gamepad.wButtons;
            if (st.Gamepad.sThumbLY > 16000)  btn |= XINPUT_GAMEPAD_DPAD_UP;
            if (st.Gamepad.sThumbLY < -16000) btn |= XINPUT_GAMEPAD_DPAD_DOWN;
            if (st.Gamepad.sThumbLX < -16000) btn |= XINPUT_GAMEPAD_DPAD_LEFT;
            if (st.Gamepad.sThumbLX > 16000)  btn |= XINPUT_GAMEPAD_DPAD_RIGHT;
        }
        WORD prs = (WORD)(btn & ~prev);
        prev = btn;

        if (prs & XINPUT_GAMEPAD_DPAD_UP)   selRow = (selRow + 12) % 13;
        if (prs & XINPUT_GAMEPAD_DPAD_DOWN) selRow = (selRow + 1) % 13;
        int delta = (prs & XINPUT_GAMEPAD_DPAD_LEFT) ? -1 : ((prs & XINPUT_GAMEPAD_DPAD_RIGHT) ? 1 : 0);
        if (delta != 0)
        {
            if (selRow == 0) { g_saverCfg.style = (g_saverCfg.style + SAVER_NUM_STYLES + delta) % SAVER_NUM_STYLES; g_saverCfg.color = SaverGetDefaultColorForStyle(g_saverCfg.style); }
            if (selRow == 1)  g_saverCfg.renderMode   = (g_saverCfg.renderMode   + SAVER_NUM_RENDERS    + delta) % SAVER_NUM_RENDERS;
            if (selRow == 2)  g_saverCfg.color        = (g_saverCfg.color        + SAVER_NUM_COLORS     + delta) % SAVER_NUM_COLORS;
            if (selRow == 3)  g_saverCfg.fontSize     = (g_saverCfg.fontSize     + SAVER_NUM_SIZES      + delta) % SAVER_NUM_SIZES;
            if (selRow == 4)  g_saverCfg.speed        = (g_saverCfg.speed        + SAVER_NUM_SPEEDS     + delta) % SAVER_NUM_SPEEDS;
            if (selRow == 5)  g_saverCfg.density      = (g_saverCfg.density      + SAVER_NUM_DENSITY    + delta) % SAVER_NUM_DENSITY;
            if (selRow == 6)  g_saverCfg.fade         = (g_saverCfg.fade         + SAVER_NUM_FADES      + delta) % SAVER_NUM_FADES;
            if (selRow == 7)  g_saverCfg.charset      = (g_saverCfg.charset      + SAVER_NUM_CHARSETS   + delta) % SAVER_NUM_CHARSETS;
            if (selRow == 8)  g_saverCfg.idleMode     = (g_saverCfg.idleMode     + SAVER_NUM_IDLES      + delta) % SAVER_NUM_IDLES;
            if (selRow == 9)  g_saverCfg.showQueueHud = (g_saverCfg.showQueueHud + SAVER_NUM_HUD_MODES  + delta) % SAVER_NUM_HUD_MODES;
            if (selRow == 10) g_saverCfg.hudPos       = (g_saverCfg.hudPos       + SAVER_NUM_HUD_POS    + delta) % SAVER_NUM_HUD_POS;
            if (selRow == 11) g_saverCfg.hudSize      = (g_saverCfg.hudSize      + SAVER_NUM_HUD_SIZES  + delta) % SAVER_NUM_HUD_SIZES;
            if (selRow == 12) g_saverCfg.hudColor     = (g_saverCfg.hudColor     + SAVER_NUM_HUD_COLORS + delta) % SAVER_NUM_HUD_COLORS;
        }
        if (prs & XINPUT_GAMEPAD_A)
        {
            SaverSaveSettings();
            SaverWaitRelease();
            return;
        }
        if (prs & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_BACK))
        {
            g_saverCfg = orig;
            SaverWaitRelease();
            return;
        }
        Sleep(33);
    }
}

static DWORD WINAPI QueueSaverThreadProc(LPVOID)
{
    ATG::Console *con = g_qSaverCon;
    if (!con) return 0;

    DWORD lastInput = GetTickCount();
    SaverRunnerState runner;
    bool runnerInited = false;

    while (!g_qSaverStop)
    {
        DWORD idleLimit = kSaverIdleMs[ClampInt(g_saverCfg.idleMode, 0, SAVER_NUM_IDLES - 1)];
        if (!g_qSaverActive)
        {
            if (SaverBackButtonDown())
            {
                con->SetSuppressRender(TRUE);
                InterlockedExchange(&g_qSaverActive, 1);
                SaverShowOverlaySettingsMenu(*con);
                runnerInited = false;
                g_qSaverWakeGuardUntil = GetTickCount() + 450U;
                InterlockedExchange(&g_qSaverActive, 0);
                con->SetSuppressRender(FALSE);
                con->Render();
                lastInput = GetTickCount();
                continue;
            }
            if (SaverAnyInputDown())
            {
                lastInput = GetTickCount();
            }
            else if (idleLimit > 0 && (GetTickCount() - lastInput) >= idleLimit)
            {
                con->SetSuppressRender(TRUE);
                InterlockedExchange(&g_qSaverActive, 1);
                if (!runnerInited) { runner.Init(*con, g_saverCfg); runnerInited = true; }
            }
            Sleep(50);
        }
        else
        {
            if (SaverBackButtonDown())
            {
                SaverShowOverlaySettingsMenu(*con);
                runner.Init(*con, g_saverCfg);
                runnerInited = true;
                lastInput = GetTickCount();
                continue;
            }
            if (SaverAnyInputDown())
            {
                // Consume first wake press completely before handing input back to queue!
                g_qSaverWakeGuardUntil = GetTickCount() + 650U;
                SaverWaitRelease();
                g_qSaverWakeGuardUntil = GetTickCount() + 350U;
                InterlockedExchange(&g_qSaverActive, 0);
                con->SetSuppressRender(FALSE);
                con->Render(); // Instantly reveal exact live true progress!
                lastInput = GetTickCount();
                continue;
            }
            char statusLine[160] = {0};
            if (g_saverCfg.showQueueHud)
                con->GetLatestLine(statusLine, sizeof(statusLine));
            DWORD ms = runner.StepAndRender(*con, g_saverCfg, NULL, NULL, statusLine[0] ? statusLine : NULL);
            // Break sleep into small chunks so wake & stop are instant!
            for (DWORD waited = 0; waited < ms && !g_qSaverStop; waited += 25)
            {
                if (SaverAnyInputDown()) break;
                Sleep(25);
            }
        }
    }

    if (g_qSaverActive)
    {
        InterlockedExchange(&g_qSaverActive, 0);
        con->SetSuppressRender(FALSE);
        con->Render();
    }
    return 0;
}

void SaverStartQueueMonitor(ATG::Console &con)
{
    if (g_qSaverThread != NULL) return;
    g_qSaverCon = &con;
    InterlockedExchange(&g_qSaverStop, 0);
    InterlockedExchange(&g_qSaverActive, 0);
    g_qSaverWakeGuardUntil = 0;
    con.SetSharedD3DMode(TRUE);
    g_qSaverThread = CreateThread(NULL, 65536, QueueSaverThreadProc, NULL, 0, NULL);
}

void SaverStopQueueMonitor(ATG::Console &con)
{
    if (g_qSaverThread != NULL)
    {
        InterlockedExchange(&g_qSaverStop, 1);
        WaitForSingleObject(g_qSaverThread, 5000);
        CloseHandle(g_qSaverThread);
        g_qSaverThread = NULL;
    }
    InterlockedExchange(&g_qSaverActive, 0);
    con.SetSuppressRender(FALSE);
    con.SetSharedD3DMode(FALSE);
    g_qSaverCon = NULL;
}

