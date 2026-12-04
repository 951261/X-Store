#ifndef ASCII_SCREENSAVER_EXTRA_STYLES_H
#define ASCII_SCREENSAVER_EXTRA_STYLES_H

#include "art_scenes.h"

// Forward-used helpers from main.cpp:
//   DWORD NextRand(DWORD &seed)
//   void HsvToRgb(float h, float s, float v, unsigned char &r, unsigned char &g, unsigned char &b)
//   void PickTrailColor(int colorTheme, DWORD &seed, unsigned char &r, unsigned char &g, unsigned char &b)
//   D3DCOLOR MakeLitColor(unsigned char baseR, unsigned char baseG, unsigned char baseB, float brightness, bool isHead)
//   int ClampInt(int v, int lo, int hi)

struct ExtraStylesState
{
    // Bouncing Digital / Analog Clock & DVD Logo
    float clkX, clkY, clkVx, clkVy;
    unsigned char clkR, clkG, clkB;
    float dvdX, dvdY, dvdVx, dvdVy;
    unsigned char dvdR, dvdG, dvdB;
    int dvdCornerFlash;

    // AI Pong
    float ballX, ballY, ballVx, ballVy;
    float padLY, padRY;
    int scoreL, scoreR;
    unsigned char pongR, pongG, pongB;
    struct TrailPt { float x, y, br; unsigned char r, g, b; };
    std::vector<TrailPt> ballTrail;

    // Space Shooter Sidescroller
    float shipY, shipVy;
    int fireCooldown, shootScore;
    struct Bullet { float x, y; unsigned char r, g, b; };
    struct Enemy  { float x, y, vx; char kind; unsigned char r, g, b; };
    struct Spark  { float x, y, vx, vy, br; unsigned char r, g, b; char ch; };
    std::vector<Bullet> bullets;
    std::vector<Enemy>  enemies;
    std::vector<Spark>  sparks;

    // Auto-Runner Platformer
    float runDist, heroY, heroVy;
    bool onGround;
    int runnerScore;
    struct Coin { float x, y; bool got; };
    std::vector<Coin> coins;

    // Fireworks
    struct Rocket { float x, y, vy, targetY; unsigned char r, g, b; bool active; };
    std::vector<Rocket> rockets;
    std::vector<Spark>  fwSparks;

    // 3D Donut angles
    float donutA, donutB;

    // Fireplace heat buffer (grid W x H)
    std::vector<float> fireHeat;
    int fireW, fireH;

    // OutRun 3D Car Racing Sim
    float racePos, raceCurve, raceCurveTarget, playerLane, raceSpeedMph;
    int raceOvertakes;
    struct RivalCar { float z, lane; unsigned char r, g, b; };
    std::vector<RivalCar> rivals;

    void Init(float screenW, float screenH, int W, int H, int colorTheme, DWORD &seed)
    {
        clkX = screenW * 0.22f; clkY = screenH * 0.30f; clkVx = 3.2f; clkVy = 2.1f;
        PickTrailColor(colorTheme, seed, clkR, clkG, clkB);

        dvdX = screenW * 0.25f; dvdY = screenH * 0.30f; dvdVx = 6.5f; dvdVy = 4.2f;
        PickTrailColor(colorTheme, seed, dvdR, dvdG, dvdB);
        dvdCornerFlash = 0;

        ballX = screenW * 0.5f; ballY = screenH * 0.5f; ballVx = 12.0f; ballVy = 7.5f;
        padLY = screenH * 0.5f; padRY = screenH * 0.5f;
        scoreL = 0; scoreR = 0;
        PickTrailColor(colorTheme, seed, pongR, pongG, pongB);
        ballTrail.clear();

        shipY = screenH * 0.5f; shipVy = 0.0f; fireCooldown = 0; shootScore = 0;
        bullets.clear(); enemies.clear(); sparks.clear();

        runDist = 0.0f; heroY = 0.0f; heroVy = 0.0f; onGround = true; runnerScore = 0;
        coins.clear();

        rockets.clear(); fwSparks.clear();

        donutA = 0.0f; donutB = 0.0f;

        fireW = W; fireH = H;
        fireHeat.assign((size_t)(W * H), 0.0f);

        racePos = 0.0f; raceCurve = 0.0f; raceCurveTarget = 0.0f;
        playerLane = 0.0f; raceSpeedMph = 148.0f; raceOvertakes = 0;
        rivals.clear();
        for (int i = 0; i < 4; ++i)
        {
            RivalCar rc;
            rc.z = 0.25f + (float)i * 0.22f;
            rc.lane = ((i % 2 == 0) ? -0.45f : 0.45f);
            PickTrailColor(0, seed, rc.r, rc.g, rc.b);
            rivals.push_back(rc);
        }
    }
};

static void EmitAsciiString(std::vector<ATG::Console::ScreenGlyph> &out, float x, float y, float stepX, float scale, D3DCOLOR col, const char *str)
{
    for (int i = 0; str[i]; ++i)
    {
        if (str[i] == ' ') continue;
        ATG::Console::ScreenGlyph sg;
        sg.x = x + (float)i * stepX;
        sg.y = y;
        sg.scale = scale;
        sg.color = col;
        sg.ch = str[i];
        out.push_back(sg);
    }
}

static void DrawBigDigit(std::vector<ATG::Console::ScreenGlyph> &out, char ch, float x, float y, float cw, float chH, float scale, unsigned char r, unsigned char g, unsigned char b)
{
    static const char *kDigits[11][5] = {
        { " ### ", "#   #", "#   #", "#   #", " ### " }, // 0
        { "  #  ", " ##  ", "  #  ", "  #  ", " ### " }, // 1
        { " ### ", "#   #", "  ## ", " #   ", "#####" }, // 2
        { "#### ", "    #", " ### ", "    #", "#### " }, // 3
        { "#   #", "#   #", "#####", "    #", "    #" }, // 4
        { "#####", "#    ", "#### ", "    #", "#### " }, // 5
        { " ### ", "#    ", "#### ", "#   #", " ### " }, // 6
        { "#####", "   # ", "  #  ", " #   ", " #   " }, // 7
        { " ### ", "#   #", " ### ", "#   #", " ### " }, // 8
        { " ### ", "#   #", " ####", "    #", " ### " }, // 9
        { "     ", "  #  ", "     ", "  #  ", "     " }, // : (10)
    };
    int idx = (ch >= '0' && ch <= '9') ? (ch - '0') : ((ch == ':') ? 10 : -1);
    if (idx < 0) return;
    for (int row = 0; row < 5; ++row)
    {
        float br = 1.0f - (float)row * 0.11f;
        D3DCOLOR col = MakeLitColor(r, g, b, br, row == 0);
        for (int c = 0; c < 5; ++c)
        {
            if (kDigits[idx][row][c] == ' ') continue;
            ATG::Console::ScreenGlyph sg;
            sg.x = x + (float)c * cw;
            sg.y = y + (float)row * chH;
            sg.scale = scale;
            sg.color = col;
            sg.ch = '#';
            out.push_back(sg);
        }
    }
}

static void RenderDigitalClock(ExtraStylesState &ex, float screenW, float screenH, float animTime, int colorTheme, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    int hr12 = st.wHour % 12;
    if (hr12 == 0) hr12 = 12;
    const char *ampm = (st.wHour >= 12) ? "PM" : "AM";
    char tStr[16];
    _snprintf(tStr, sizeof(tStr), "%02d:%02d:%02d", hr12, (int)st.wMinute, (int)st.wSecond);
    char dStr[48];
    static const char *kDays[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    _snprintf(dStr, sizeof(dStr), "%s  %04d-%02d-%02d  %s", kDays[st.wDayOfWeek % 7], (int)st.wYear, (int)st.wMonth, (int)st.wDay, ampm);

    float sc = 1.15f;
    float cw = 15.0f * sc, chH = 22.0f * sc;
    float boxW = 8.0f * (6.0f * cw);
    float boxH = 5.0f * chH + 46.0f;

    float sp = 0.5f + (float)speedMode * 0.45f;
    ex.clkX += ex.clkVx * sp;
    ex.clkY += ex.clkVy * sp;
    bool bounced = false;
    if (ex.clkX < 24.0f) { ex.clkX = 24.0f; ex.clkVx = fabsf(ex.clkVx); bounced = true; }
    if (ex.clkX + boxW > screenW - 24.0f) { ex.clkX = screenW - 24.0f - boxW; ex.clkVx = -fabsf(ex.clkVx); bounced = true; }
    if (ex.clkY < 24.0f) { ex.clkY = 24.0f; ex.clkVy = fabsf(ex.clkVy); bounced = true; }
    if (ex.clkY + boxH > screenH - 24.0f) { ex.clkY = screenH - 24.0f - boxH; ex.clkVy = -fabsf(ex.clkVy); bounced = true; }
    if (bounced) PickTrailColor(colorTheme, seed, ex.clkR, ex.clkG, ex.clkB);

    unsigned char r = ex.clkR, g = ex.clkG, b = ex.clkB;
    if (colorTheme == 0) HsvToRgb(fmodf(animTime * 28.0f, 360.0f), 0.90f, 1.0f, r, g, b);

    for (int i = 0; tStr[i]; ++i)
    {
        if (tStr[i] == ':' && (st.wMilliseconds >= 500)) continue; // smooth blinking colons
        DrawBigDigit(out, tStr[i], ex.clkX + (float)i * (6.0f * cw), ex.clkY, cw, chH, sc, r, g, b);
    }
    EmitAsciiString(out, ex.clkX + 36.0f, ex.clkY + 5.0f * chH + 16.0f, 16.0f, 1.05f, MakeLitColor(r, g, b, 0.78f, false), dStr);
}

static void RenderAnalogClock(ExtraStylesState &ex, float screenW, float screenH, float animTime, int colorTheme, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    SYSTEMTIME st;
    GetLocalTime(&st);

    float radX = 215.0f, radY = 195.0f;
    float sp = 0.4f + (float)speedMode * 0.35f;
    ex.clkX += ex.clkVx * sp * 0.6f;
    ex.clkY += ex.clkVy * sp * 0.6f;
    if (ex.clkX < radX + 30.0f) { ex.clkX = radX + 30.0f; ex.clkVx = fabsf(ex.clkVx); PickTrailColor(colorTheme, seed, ex.clkR, ex.clkG, ex.clkB); }
    if (ex.clkX > screenW - radX - 30.0f) { ex.clkX = screenW - radX - 30.0f; ex.clkVx = -fabsf(ex.clkVx); PickTrailColor(colorTheme, seed, ex.clkR, ex.clkG, ex.clkB); }
    if (ex.clkY < radY + 30.0f) { ex.clkY = radY + 30.0f; ex.clkVy = fabsf(ex.clkVy); PickTrailColor(colorTheme, seed, ex.clkR, ex.clkG, ex.clkB); }
    if (ex.clkY > screenH - radY - 30.0f) { ex.clkY = screenH - radY - 30.0f; ex.clkVy = -fabsf(ex.clkVy); PickTrailColor(colorTheme, seed, ex.clkR, ex.clkG, ex.clkB); }

    float cx = ex.clkX, cy = ex.clkY;
    unsigned char r = ex.clkR, g = ex.clkG, b = ex.clkB;
    if (colorTheme == 0) HsvToRgb(fmodf(animTime * 22.0f, 360.0f), 0.88f, 1.0f, r, g, b);

    // Outer dial ring (60 tick positions)
    for (int i = 0; i < 60; ++i)
    {
        float ang = ((float)i / 60.0f) * 6.283185f - 1.570796f;
        bool isHour = (i % 5 == 0);
        ATG::Console::ScreenGlyph sg;
        sg.x = cx + cosf(ang) * radX;
        sg.y = cy + sinf(ang) * radY;
        sg.scale = isHour ? 1.05f : 0.72f;
        sg.ch = isHour ? 'O' : '.';
        sg.color = MakeLitColor(r, g, b, isHour ? 0.90f : 0.40f, isHour && (i % 15 == 0));
        out.push_back(sg);
    }

    // Hour, Minute, Second hands
    float secF = (float)st.wSecond + (float)st.wMilliseconds * 0.001f;
    float minF = (float)st.wMinute + secF / 60.0f;
    float hrF  = (float)(st.wHour % 12) + minF / 60.0f;

    float angH = (hrF / 12.0f) * 6.283185f - 1.570796f;
    float angM = (minF / 60.0f) * 6.283185f - 1.570796f;
    float angS = (secF / 60.0f) * 6.283185f - 1.570796f;

    for (int k = 1; k <= 8; ++k)
    {
        float f = (float)k / 8.0f;
        ATG::Console::ScreenGlyph sg;
        sg.x = cx + cosf(angH) * radX * 0.50f * f;
        sg.y = cy + sinf(angH) * radY * 0.50f * f;
        sg.scale = 1.15f; sg.ch = '#';
        sg.color = MakeLitColor(r, g, b, 0.85f, k == 8);
        out.push_back(sg);
    }
    for (int k = 1; k <= 12; ++k)
    {
        float f = (float)k / 12.0f;
        ATG::Console::ScreenGlyph sg;
        sg.x = cx + cosf(angM) * radX * 0.76f * f;
        sg.y = cy + sinf(angM) * radY * 0.76f * f;
        sg.scale = 0.98f; sg.ch = '*';
        sg.color = MakeLitColor(r, g, b, 0.95f, k == 12);
        out.push_back(sg);
    }
    for (int k = 1; k <= 14; ++k)
    {
        float f = (float)k / 14.0f;
        ATG::Console::ScreenGlyph sg;
        sg.x = cx + cosf(angS) * radX * 0.88f * f;
        sg.y = cy + sinf(angS) * radY * 0.88f * f;
        sg.scale = 0.82f; sg.ch = (k == 14) ? '@' : '.';
        sg.color = (k == 14) ? 0xFFFFFFFF : 0xFFFF3838;
        out.push_back(sg);
    }
    ATG::Console::ScreenGlyph hub = { cx, cy, 1.25f, 0xFFFFFFFF, '@' };
    out.push_back(hub);
}

static void RenderAiPong(ExtraStylesState &ex, float screenW, float screenH, int colorTheme, int speedMode, int fadeMode, SHORT leftStickY, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    float padHalf = 68.0f;
    float leftX = 56.0f, rightX = screenW - 72.0f;

    // Left paddle: player can take over with Left Stick, otherwise smooth AI!
    if (abs(leftStickY) > 6000)
        ex.padLY -= ((float)leftStickY / 32768.0f) * 18.0f * sp;
    else
        ex.padLY += (ex.ballY - ex.padLY) * 0.14f * sp;
    ex.padRY += (ex.ballY - ex.padRY) * 0.13f * sp;
    if (ex.padLY < padHalf + 24.0f) ex.padLY = padHalf + 24.0f;
    if (ex.padLY > screenH - padHalf - 24.0f) ex.padLY = screenH - padHalf - 24.0f;
    if (ex.padRY < padHalf + 24.0f) ex.padRY = padHalf + 24.0f;
    if (ex.padRY > screenH - padHalf - 24.0f) ex.padRY = screenH - padHalf - 24.0f;

    // Trail decay
    float decay = 0.78f + (float)fadeMode * 0.04f;
    for (size_t i = 0; i < ex.ballTrail.size(); )
    {
        ex.ballTrail[i].br *= decay;
        if (ex.ballTrail[i].br < 0.05f) { ex.ballTrail.erase(ex.ballTrail.begin() + i); continue; }
        ++i;
    }
    ExtraStylesState::TrailPt tp = { ex.ballX, ex.ballY, 0.92f, ex.pongR, ex.pongG, ex.pongB };
    ex.ballTrail.push_back(tp);

    ex.ballX += ex.ballVx * sp;
    ex.ballY += ex.ballVy * sp;
    if (ex.ballY < 28.0f) { ex.ballY = 28.0f; ex.ballVy = fabsf(ex.ballVy); }
    if (ex.ballY > screenH - 28.0f) { ex.ballY = screenH - 28.0f; ex.ballVy = -fabsf(ex.ballVy); }

    if (ex.ballX <= leftX + 20.0f && ex.ballVx < 0.0f && fabsf(ex.ballY - ex.padLY) <= padHalf + 18.0f)
    {
        ex.ballX = leftX + 20.0f;
        ex.ballVx = fabsf(ex.ballVx) * 1.03f;
        if (ex.ballVx > 22.0f) ex.ballVx = 22.0f;
        ex.ballVy += (ex.ballY - ex.padLY) * 0.08f;
        PickTrailColor(colorTheme, seed, ex.pongR, ex.pongG, ex.pongB);
    }
    else if (ex.ballX >= rightX - 20.0f && ex.ballVx > 0.0f && fabsf(ex.ballY - ex.padRY) <= padHalf + 18.0f)
    {
        ex.ballX = rightX - 20.0f;
        ex.ballVx = -fabsf(ex.ballVx) * 1.03f;
        if (ex.ballVx < -22.0f) ex.ballVx = -22.0f;
        ex.ballVy += (ex.ballY - ex.padRY) * 0.08f;
        PickTrailColor(colorTheme, seed, ex.pongR, ex.pongG, ex.pongB);
    }
    else if (ex.ballX < 0.0f)
    {
        ex.scoreR++; ex.ballX = screenW * 0.5f; ex.ballY = screenH * 0.5f;
        ex.ballVx = 12.0f; ex.ballVy = ((NextRand(seed) % 2U) ? 7.0f : -7.0f);
        PickTrailColor(colorTheme, seed, ex.pongR, ex.pongG, ex.pongB);
    }
    else if (ex.ballX > screenW)
    {
        ex.scoreL++; ex.ballX = screenW * 0.5f; ex.ballY = screenH * 0.5f;
        ex.ballVx = -12.0f; ex.ballVy = ((NextRand(seed) % 2U) ? 7.0f : -7.0f);
        PickTrailColor(colorTheme, seed, ex.pongR, ex.pongG, ex.pongB);
    }

    // Center net + scores
    for (float y = 24.0f; y < screenH - 24.0f; y += 36.0f)
    {
        ATG::Console::ScreenGlyph net = { screenW * 0.5f, y, 0.80f, 0xFF334455, '|' };
        out.push_back(net);
    }
    char scBuf[32]; _snprintf(scBuf, sizeof(scBuf), "%02d   :   %02d", ex.scoreL % 100, ex.scoreR % 100);
    EmitAsciiString(out, screenW * 0.5f - 95.0f, 18.0f, 18.0f, 1.15f, MakeLitColor(ex.pongR, ex.pongG, ex.pongB, 0.90f, false), scBuf);

    // Paddles
    for (float dy = -padHalf; dy <= padHalf; dy += 22.0f)
    {
        ATG::Console::ScreenGlyph pl = { leftX, ex.padLY + dy, 1.15f, 0xFF00F5FF, '#' };
        ATG::Console::ScreenGlyph pr = { rightX, ex.padRY + dy, 1.15f, 0xFFFF4DA6, '#' };
        out.push_back(pl); out.push_back(pr);
    }
    // Glowing ball trail + ball
    for (size_t i = 0; i < ex.ballTrail.size(); ++i)
    {
        ATG::Console::ScreenGlyph tg;
        tg.x = ex.ballTrail[i].x; tg.y = ex.ballTrail[i].y;
        tg.scale = 0.72f + ex.ballTrail[i].br * 0.45f;
        tg.ch = (ex.ballTrail[i].br > 0.55f) ? 'o' : '.';
        tg.color = MakeLitColor(ex.ballTrail[i].r, ex.ballTrail[i].g, ex.ballTrail[i].b, ex.ballTrail[i].br, false);
        out.push_back(tg);
    }
    ATG::Console::ScreenGlyph bg = { ex.ballX, ex.ballY, 1.25f, MakeLitColor(ex.pongR, ex.pongG, ex.pongB, 1.0f, true), 'O' };
    out.push_back(bg);
}

static void RenderSpaceShooterDemo(ExtraStylesState &ex, float screenW, float screenH, float animTime, int colorTheme, int speedMode, int densityMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    // Background scrolling stars
    for (int i = 0; i < 40 + densityMode * 12; ++i)
    {
        DWORD hs = (DWORD)(i * 2654435761U);
        float sx = fmodf((float)(hs % (DWORD)screenW) - animTime * (45.0f + (float)(i % 3) * 28.0f), screenW);
        if (sx < 0.0f) sx += screenW;
        float sy = (float)((hs >> 10) % (DWORD)screenH);
        ATG::Console::ScreenGlyph sg = { sx, sy, 0.65f, 0xFF445577, (i % 4 == 0) ? '+' : '.' };
        out.push_back(sg);
    }

    // Spawn enemies
    if ((NextRand(seed) % (DWORD)(26 - densityMode * 4)) == 0 && ex.enemies.size() < 18)
    {
        ExtraStylesState::Enemy en;
        en.x = screenW + 20.0f;
        en.y = 60.0f + (float)(NextRand(seed) % (DWORD)(screenH - 120.0f));
        en.vx = -(8.0f + (float)(NextRand(seed) % 9U));
        en.kind = (NextRand(seed) % 3U == 0) ? '@' : '<';
        PickTrailColor(colorTheme, seed, en.r, en.g, en.b);
        ex.enemies.push_back(en);
    }

    // Smart autopilot: align with nearest enemy to shoot, dodge if too close
    float targetY = screenH * 0.5f + sinf(animTime * 1.4f) * (screenH * 0.25f);
    float bestX = screenW + 100.0f;
    for (size_t i = 0; i < ex.enemies.size(); ++i)
    {
        if (ex.enemies[i].x > 110.0f && ex.enemies[i].x < bestX)
        {
            bestX = ex.enemies[i].x;
            targetY = ex.enemies[i].y;
            if (ex.enemies[i].x < 260.0f && fabsf(ex.enemies[i].y - ex.shipY) < 55.0f)
                targetY = (ex.shipY > screenH * 0.5f) ? (ex.shipY - 120.0f) : (ex.shipY + 120.0f);
        }
    }
    ex.shipY += (targetY - ex.shipY) * 0.16f * sp;
    if (ex.shipY < 48.0f) ex.shipY = 48.0f;
    if (ex.shipY > screenH - 48.0f) ex.shipY = screenH - 48.0f;

    if (--ex.fireCooldown <= 0)
    {
        ex.fireCooldown = 7;
        ExtraStylesState::Bullet b;
        b.x = 135.0f; b.y = ex.shipY;
        PickTrailColor(colorTheme, seed, b.r, b.g, b.b);
        ex.bullets.push_back(b);
    }

    // Update bullets + collisions
    for (size_t i = 0; i < ex.bullets.size(); )
    {
        ex.bullets[i].x += 28.0f * sp;
        bool hit = false;
        for (size_t e = 0; e < ex.enemies.size(); ++e)
        {
            if (fabsf(ex.bullets[i].x - ex.enemies[e].x) < 36.0f && fabsf(ex.bullets[i].y - ex.enemies[e].y) < 32.0f)
            {
                ex.shootScore += 100;
                for (int k = 0; k < 10; ++k)
                {
                    float ang = ((float)k / 10.0f) * 6.283185f;
                    ExtraStylesState::Spark spk;
                    spk.x = ex.enemies[e].x; spk.y = ex.enemies[e].y;
                    spk.vx = cosf(ang) * (6.0f + (float)(NextRand(seed) % 8U));
                    spk.vy = sinf(ang) * (6.0f + (float)(NextRand(seed) % 8U));
                    spk.br = 1.0f; spk.r = ex.enemies[e].r; spk.g = ex.enemies[e].g; spk.b = ex.enemies[e].b;
                    spk.ch = (k % 2 == 0) ? '*' : '+';
                    ex.sparks.push_back(spk);
                }
                ex.enemies.erase(ex.enemies.begin() + e);
                hit = true;
                break;
            }
        }
        if (hit || ex.bullets[i].x > screenW) { ex.bullets.erase(ex.bullets.begin() + i); continue; }
        EmitAsciiString(out, ex.bullets[i].x, ex.bullets[i].y, 12.0f, 1.00f, MakeLitColor(ex.bullets[i].r, ex.bullets[i].g, ex.bullets[i].b, 1.0f, true), "---");
        ++i;
    }

    // Update enemies
    for (size_t e = 0; e < ex.enemies.size(); )
    {
        ex.enemies[e].x += ex.enemies[e].vx * sp;
        if (ex.enemies[e].x < -40.0f) { ex.enemies.erase(ex.enemies.begin() + e); continue; }
        const char *spr = (ex.enemies[e].kind == '@') ? "(@)" : "<#>";
        EmitAsciiString(out, ex.enemies[e].x, ex.enemies[e].y, 14.0f, 1.15f, MakeLitColor(ex.enemies[e].r, ex.enemies[e].g, ex.enemies[e].b, 0.95f, false), spr);
        ++e;
    }

    // Update explosion sparks
    for (size_t s = 0; s < ex.sparks.size(); )
    {
        ex.sparks[s].x += ex.sparks[s].vx * sp;
        ex.sparks[s].y += ex.sparks[s].vy * sp;
        ex.sparks[s].br *= 0.86f;
        if (ex.sparks[s].br < 0.06f) { ex.sparks.erase(ex.sparks.begin() + s); continue; }
        ATG::Console::ScreenGlyph sg = { ex.sparks[s].x, ex.sparks[s].y, 0.95f, MakeLitColor(ex.sparks[s].r, ex.sparks[s].g, ex.sparks[s].b, ex.sparks[s].br, ex.sparks[s].br > 0.85f), ex.sparks[s].ch };
        out.push_back(sg);
        ++s;
    }

    // Player Starfighter + HUD
    EmitAsciiString(out, 72.0f, ex.shipY, 15.0f, 1.25f, 0xFF00F5FF, "==>>");
    char hud[48]; _snprintf(hud, sizeof(hud), "SCORE %06d", ex.shootScore);
    EmitAsciiString(out, screenW - 240.0f, 18.0f, 14.0f, 0.90f, 0xFFFFB800, hud);
}

static void RenderAutoRunnerDemo(ExtraStylesState &ex, float screenW, float screenH, int colorTheme, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    float groundY = screenH * 0.72f;
    ex.runDist += 14.0f * sp;
    int stepIdx = (int)(ex.runDist / 24.0f);

    // Check upcoming gap/spike to auto-jump!
    bool hazardAhead = false;
    for (int look = 2; look <= 5; ++look)
    {
        int tile = stepIdx + 8 + look;
        DWORD h = (DWORD)(tile * 73856093U);
        if ((h % 19U) == 0 || (h % 19U) == 1) hazardAhead = true;
    }
    if (hazardAhead && ex.onGround) { ex.heroVy = -22.0f; ex.onGround = false; }

    ex.heroY += ex.heroVy * sp;
    ex.heroVy += 2.2f * sp;
    if (ex.heroY >= 0.0f) { ex.heroY = 0.0f; ex.heroVy = 0.0f; ex.onGround = true; }

    unsigned char tr, tg, tb;
    DWORD cs = (DWORD)(stepIdx / 20);
    PickTrailColor(colorTheme, cs, tr, tg, tb);

    // Draw scrolling ground & spikes
    for (int c = 0; c < 56; ++c)
    {
        int tile = stepIdx + c;
        float px = (float)c * 24.0f - fmodf(ex.runDist, 24.0f);
        DWORD h = (DWORD)(tile * 73856093U);
        bool isGap = ((h % 19U) == 0);
        bool isSpike = ((h % 19U) == 1);
        if (!isGap)
        {
            ATG::Console::ScreenGlyph g1 = { px, groundY, 1.15f, MakeLitColor(tr, tg, tb, 0.85f, false), '=' };
            ATG::Console::ScreenGlyph g2 = { px, groundY + 26.0f, 1.15f, MakeLitColor(tr, tg, tb, 0.40f, false), '#' };
            out.push_back(g1); out.push_back(g2);
        }
        if (isSpike)
        {
            ATG::Console::ScreenGlyph spk = { px, groundY - 26.0f, 1.20f, 0xFFFF2424, '^' };
            out.push_back(spk);
        }
        if ((h % 13U) == 5)
        {
            float cy = groundY - 82.0f;
            if (fabsf(px - 192.0f) < 22.0f && ex.heroY < -30.0f) ex.runnerScore += 10;
            ATG::Console::ScreenGlyph cn = { px, cy, 1.10f, 0xFFFFD700, '$' };
            out.push_back(cn);
        }
    }

    // Animated ASCII runner hero
    float hx = 192.0f, hy = groundY - 52.0f + ex.heroY;
    ATG::Console::ScreenGlyph head = { hx, hy, 1.25f, 0xFFFFFFFF, 'O' };
    ATG::Console::ScreenGlyph body = { hx, hy + 24.0f, 1.25f, 0xFF00F5FF, ((stepIdx % 2) == 0) ? '/' : '\\' };
    out.push_back(head); out.push_back(body);

    char hud[48]; _snprintf(hud, sizeof(hud), "COINS %04d", ex.runnerScore);
    EmitAsciiString(out, screenW - 220.0f, 18.0f, 14.0f, 0.90f, 0xFFFFD700, hud);
}

static void RenderFireworksShow(ExtraStylesState &ex, float screenW, float screenH, int colorTheme, int speedMode, int densityMode, int fadeMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    if ((NextRand(seed) % (DWORD)(22 - densityMode * 3)) == 0 && ex.rockets.size() < 8)
    {
        ExtraStylesState::Rocket rk;
        rk.x = 120.0f + (float)(NextRand(seed) % (DWORD)(screenW - 240.0f));
        rk.y = screenH - 16.0f;
        rk.vy = -(18.0f + (float)(NextRand(seed) % 10U));
        rk.targetY = 90.0f + (float)(NextRand(seed) % (DWORD)(screenH * 0.38f));
        PickTrailColor(colorTheme, seed, rk.r, rk.g, rk.b);
        rk.active = true;
        ex.rockets.push_back(rk);
    }

    for (size_t i = 0; i < ex.rockets.size(); )
    {
        ex.rockets[i].y += ex.rockets[i].vy * sp;
        ATG::Console::ScreenGlyph rg = { ex.rockets[i].x, ex.rockets[i].y, 1.15f, MakeLitColor(ex.rockets[i].r, ex.rockets[i].g, ex.rockets[i].b, 1.0f, true), '^' };
        ATG::Console::ScreenGlyph rt = { ex.rockets[i].x, ex.rockets[i].y + 22.0f, 0.90f, MakeLitColor(ex.rockets[i].r, ex.rockets[i].g, ex.rockets[i].b, 0.60f, false), '|' };
        out.push_back(rg); out.push_back(rt);

        if (ex.rockets[i].y <= ex.rockets[i].targetY)
        {
            int burstN = 18 + densityMode * 6;
            for (int k = 0; k < burstN; ++k)
            {
                float ang = ((float)k / (float)burstN) * 6.283185f;
                float spd = 6.0f + (float)(NextRand(seed) % 10U);
                ExtraStylesState::Spark s;
                s.x = ex.rockets[i].x; s.y = ex.rockets[i].y;
                s.vx = cosf(ang) * spd; s.vy = sinf(ang) * spd * 0.85f;
                s.br = 1.0f; s.r = ex.rockets[i].r; s.g = ex.rockets[i].g; s.b = ex.rockets[i].b;
                s.ch = (k % 3 == 0) ? '*' : ((k % 3 == 1) ? '+' : 'o');
                ex.fwSparks.push_back(s);
            }
            ex.rockets.erase(ex.rockets.begin() + i);
            continue;
        }
        ++i;
    }

    float decay = 0.86f + (float)fadeMode * 0.025f;
    for (size_t i = 0; i < ex.fwSparks.size(); )
    {
        ex.fwSparks[i].x += ex.fwSparks[i].vx * sp;
        ex.fwSparks[i].y += ex.fwSparks[i].vy * sp;
        ex.fwSparks[i].vy += 0.35f * sp; // gravity arc
        ex.fwSparks[i].br *= decay;
        if (ex.fwSparks[i].br < 0.05f || ex.fwSparks[i].y > screenH)
        {
            ex.fwSparks.erase(ex.fwSparks.begin() + i);
            continue;
        }
        ATG::Console::ScreenGlyph sg;
        sg.x = ex.fwSparks[i].x; sg.y = ex.fwSparks[i].y;
        sg.scale = 0.70f + ex.fwSparks[i].br * 0.55f;
        sg.ch = (ex.fwSparks[i].br > 0.45f) ? ex.fwSparks[i].ch : '.';
        sg.color = MakeLitColor(ex.fwSparks[i].r, ex.fwSparks[i].g, ex.fwSparks[i].b, ex.fwSparks[i].br, ex.fwSparks[i].br > 0.85f);
        out.push_back(sg);
        ++i;
    }
}

static void RenderSpinningDonut(ExtraStylesState &ex, float screenW, float screenH, float animTime, int colorTheme, int speedMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.45f + (float)speedMode * 0.35f;
    ex.donutA += 0.07f * sp;
    ex.donutB += 0.035f * sp;

    const int DW = 64, DH = 28;
    char chBuf[DW * DH];
    float zBuf[DW * DH];
    float lumBuf[DW * DH];
    memset(chBuf, ' ', sizeof(chBuf));
    for (int i = 0; i < DW * DH; ++i) { zBuf[i] = 0.0f; lumBuf[i] = 0.0f; }

    float cosA = cosf(ex.donutA), sinA = sinf(ex.donutA);
    float cosB = cosf(ex.donutB), sinB = sinf(ex.donutB);
    const char *ramp = ".,-~:;=!*#$@";

    for (float j = 0.0f; j < 6.283185f; j += 0.14f)
    {
        float ct = cosf(j), st = sinf(j);
        for (float i = 0.0f; i < 6.283185f; i += 0.06f)
        {
            float sphi = sinf(i), cphi = cosf(i);
            float h = ct + 2.0f;
            float D = 1.0f / (sphi * h * sinA + st * cosA + 5.0f);
            float t = sphi * h * cosA - st * sinA;
            int x = (int)((float)DW * 0.5f + 26.0f * D * (cphi * h * cosB - t * sinB));
            int y = (int)((float)DH * 0.5f + 13.0f * D * (cphi * h * sinB + t * cosB));
            if (x >= 0 && x < DW && y >= 0 && y < DH)
            {
                int idx = y * DW + x;
                if (D > zBuf[idx])
                {
                    float L = (st * sinA - sphi * ct * cosA) * cosB - sphi * ct * sinA - st * cosA - cphi * ct * sinB;
                    int lIdx = (int)(8.0f * L);
                    if (lIdx < 0) lIdx = 0; if (lIdx > 11) lIdx = 11;
                    zBuf[idx] = D;
                    chBuf[idx] = ramp[lIdx];
                    lumBuf[idx] = (float)(lIdx + 2) / 13.0f;
                }
            }
        }
    }

    float cellW = screenW / (float)DW, cellH = screenH / (float)DH;
    for (int y = 0; y < DH; ++y)
    {
        for (int x = 0; x < DW; ++x)
        {
            int idx = y * DW + x;
            if (chBuf[idx] == ' ') continue;
            unsigned char r, g, b;
            if (colorTheme == 0) HsvToRgb(fmodf(animTime * 35.0f + lumBuf[idx] * 180.0f, 360.0f), 0.90f, 1.0f, r, g, b);
            else { DWORD cs = (DWORD)x; PickTrailColor(colorTheme, cs, r, g, b); }
            ATG::Console::ScreenGlyph sg = { (float)x * cellW, (float)y * cellH, 1.05f, MakeLitColor(r, g, b, lumBuf[idx], lumBuf[idx] > 0.90f), chBuf[idx] };
            out.push_back(sg);
        }
    }
}

static void RenderAsciiFireplace(ExtraStylesState &ex, float screenW, float screenH, int colorTheme, int densityMode, int fadeMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    int W = ex.fireW, H = ex.fireH;
    if ((int)ex.fireHeat.size() != W * H) return;

    // Seed bottom ember row
    for (int c = 0; c < W; ++c)
    {
        float hot = ((int)(NextRand(seed) % 100U) < (52 + densityMode * 10)) ? (0.85f + (float)(NextRand(seed) % 16U) * 0.01f) : 0.20f;
        ex.fireHeat[(H - 1) * W + c] = hot;
    }

    float cool = 0.095f - (float)fadeMode * 0.014f;
    if (cool < 0.025f) cool = 0.025f;
    for (int r = 0; r < H - 1; ++r)
    {
        for (int c = 0; c < W; ++c)
        {
            int cl = (c > 0) ? (c - 1) : 0;
            int cr = (c < W - 1) ? (c + 1) : (W - 1);
            float avg = (ex.fireHeat[(r + 1) * W + cl] + ex.fireHeat[(r + 1) * W + c] * 2.0f + ex.fireHeat[(r + 1) * W + cr]) * 0.25f;
            float nh = avg - cool * (0.6f + (float)(NextRand(seed) % 80U) * 0.01f);
            if (nh < 0.0f) nh = 0.0f;
            ex.fireHeat[r * W + c] = nh;
        }
    }

    const char *fRamp = " .:-=+*#%@";
    float cellW = screenW / (float)W, cellH = screenH / (float)H;
    for (int r = 0; r < H; ++r)
    {
        for (int c = 0; c < W; ++c)
        {
            float h = ex.fireHeat[r * W + c];
            if (h < 0.12f) continue;
            unsigned char fr, fg, fb;
            if (colorTheme == 0 || colorTheme == 2)
                HsvToRgb(h * 52.0f, 1.0f - h * 0.25f, 1.0f, fr, fg, fb); // Red -> Orange -> Gold -> White-hot
            else
            {
                DWORD cs = (DWORD)(c + r);
                PickTrailColor(colorTheme, cs, fr, fg, fb);
            }
            int rIdx = ClampInt((int)(h * 9.0f), 1, 9);
            ATG::Console::ScreenGlyph sg = { (float)c * cellW, (float)r * cellH, 1.02f, MakeLitColor(fr, fg, fb, h, h > 0.88f), fRamp[rIdx] };
            out.push_back(sg);
        }
    }
}

static void RenderBouncingXboxLogo(ExtraStylesState &ex, float screenW, float screenH, int colorTheme, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    static const char *kLogo[6] = {
        " __   __ ____   _____  __   __   _____   __   ___  ",
        " \\ \\ / /|  _ \\ / ___ \\ \\ \\ / /  |___ /  / /_ / _ \\ ",
        "  \\ V / | |_) | |   | | \\ V /     |_ \\ | '_ \\ | | |",
        "  / . \\ |  _ <| |___| | / . \\    ___) || (_) | |_| |",
        " /_/ \\_\\|_| \\_\\\\_____/ /_/ \\_\\  |____/  \\___/ \\___/ ",
        "               [  X B O X   3 6 0  ]               "
    };
    float sc = 0.90f, stepX = 12.0f, stepY = 24.0f;
    float boxW = 52.0f * stepX, boxH = 6.0f * stepY;
    float sp = 0.55f + (float)speedMode * 0.40f;

    ex.dvdX += ex.dvdVx * sp;
    ex.dvdY += ex.dvdVy * sp;
    bool hitX = false, hitY = false;
    if (ex.dvdX < 16.0f) { ex.dvdX = 16.0f; ex.dvdVx = fabsf(ex.dvdVx); hitX = true; }
    if (ex.dvdX + boxW > screenW - 16.0f) { ex.dvdX = screenW - 16.0f - boxW; ex.dvdVx = -fabsf(ex.dvdVx); hitX = true; }
    if (ex.dvdY < 16.0f) { ex.dvdY = 16.0f; ex.dvdVy = fabsf(ex.dvdVy); hitY = true; }
    if (ex.dvdY + boxH > screenH - 16.0f) { ex.dvdY = screenH - 16.0f - boxH; ex.dvdVy = -fabsf(ex.dvdVy); hitY = true; }
    if (hitX || hitY) PickTrailColor(colorTheme, seed, ex.dvdR, ex.dvdG, ex.dvdB);
    if (hitX && hitY) ex.dvdCornerFlash = 18;
    if (ex.dvdCornerFlash > 0) ex.dvdCornerFlash--;

    for (int r = 0; r < 6; ++r)
    {
        D3DCOLOR col = MakeLitColor(ex.dvdR, ex.dvdG, ex.dvdB, (r == 5) ? 0.85f : 1.0f, (ex.dvdCornerFlash > 0) || (r == 0));
        EmitAsciiString(out, ex.dvdX, ex.dvdY + (float)r * stepY, stepX, sc, col, kLogo[r]);
    }
}

static void RenderHypnoticTunnel(float screenW, float screenH, float animTime, int colorTheme, int densityMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float cx = screenW * 0.5f, cy = screenH * 0.5f;
    int rings = 10 + densityMode * 3;
    int ptsPerRing = 28 + densityMode * 6;
    const char *sym = ".:+*#@";

    for (int r = 0; r < rings; ++r)
    {
        float z = fmodf((float)r / (float)rings + animTime * 0.22f, 1.0f); // 0=deep -> 1=close
        float radX = 35.0f + z * z * (screenW * 0.52f);
        float radY = 25.0f + z * z * (screenH * 0.52f);
        float rot = animTime * 0.8f + (1.0f - z) * 2.5f;

        unsigned char cr, cg, cb;
        if (colorTheme == 0) HsvToRgb(fmodf(z * 300.0f + animTime * 60.0f, 360.0f), 0.92f, 1.0f, cr, cg, cb);
        else { DWORD cs = (DWORD)r; PickTrailColor(colorTheme, cs, cr, cg, cb); }

        char ch = sym[ClampInt((int)(z * 5.9f), 0, 5)];
        D3DCOLOR col = MakeLitColor(cr, cg, cb, 0.20f + z * 0.80f, z > 0.88f);
        float sc = 0.55f + z * 0.95f;

        for (int p = 0; p < ptsPerRing; ++p)
        {
            float ang = ((float)p / (float)ptsPerRing) * 6.283185f + rot;
            float px = cx + cosf(ang) * radX;
            float py = cy + sinf(ang) * radY;
            if (px < 0.0f || px >= screenW || py < 0.0f || py >= screenH) continue;
            ATG::Console::ScreenGlyph sg = { px, py, sc, col, ch };
            out.push_back(sg);
        }
    }
}

// === ANIMATED 24-BIT ASCII ART SCENES (360-DEG PANNING LANDSCAPES & SLOW-PANNING HYPERCAR) ===
static void RenderAnimatedArtScene(int sceneIdx, float screenW, float screenH, float animTime, int densityMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    const ArtSceneData &sc = kArtScenes[ClampInt(sceneIdx, 0, 3)];
    float cellW = screenW / (float)ART_SCENE_W;
    float cellH = screenH / (float)ART_SCENE_H;
    int waterRow = (int)(sc.waterSplitY * (float)ART_SCENE_H);

    // 360-degree seamless mirrored horizontal pan for landscapes (scenes 0, 1, 2)
    // Smooth slow horizontal pan for the original Gold Concept Hypercar (scene 3)
    int panCols = (sc.effectType == 2) ? 0 : ((int)(animTime * 4.5f) % (2 * ART_SCENE_W));
    float carGlideX = (sc.effectType == 2) ? (sinf(animTime * 0.35f) * (screenW * 0.10f)) : 0.0f;

    // Metallic sheen sweep position for the hypercar scene
    float sheenX = fmodf(animTime * 26.0f, (float)ART_SCENE_W + 30.0f) - 15.0f;

    for (int r = 0; r < ART_SCENE_H; ++r)
    {
        for (int c = 0; c < ART_SCENE_W; ++c)
        {
            int srcC = c;
            if (sc.effectType != 2)
            {
                srcC = (c + panCols) % (2 * ART_SCENE_W);
                if (srcC >= ART_SCENE_W) srcC = (2 * ART_SCENE_W - 1) - srcC;
            }
            int idx = r * ART_SCENE_W + srcC;
            char ch = sc.chars[idx];
            DWORD col = sc.colors[idx];
            if (ch == ' ') continue;

            float x = (float)c * cellW + carGlideX;
            float y = (float)r * cellH;
            if (x < -cellW || x > screenW) continue;
            int cr = (int)((col >> 16) & 0xFF);
            int cg = (int)((col >> 8) & 0xFF);
            int cb = (int)(col & 0xFF);

            if (r >= waterRow)
            {
                // Animated lake / glossy floor reflection shimmer
                float depth = (float)(r - waterRow + 1) / (float)(ART_SCENE_H - waterRow + 1);
                float wave = sinf(animTime * 2.8f + (float)r * 1.15f + (float)c * 0.22f);
                if (sc.effectType == 2)
                {
                    // Subtle glossy studio floor shimmer for hypercar
                    x += wave * 1.8f;
                    float gBoost = 0.92f + 0.14f * (0.5f + 0.5f * wave);
                    cr = ClampInt((int)((float)cr * gBoost), 0, 255);
                    cg = ClampInt((int)((float)cg * gBoost), 0, 255);
                    cb = ClampInt((int)((float)cb * gBoost), 0, 255);
                }
                else
                {
                    // Gentle horizontal lake ripple + subtle water sparkle
                    x += wave * (2.5f + depth * 4.5f);
                    float shimmer = 0.88f + 0.22f * (0.5f + 0.5f * wave);
                    cr = ClampInt((int)((float)cr * shimmer), 0, 255);
                    cg = ClampInt((int)((float)cg * shimmer), 0, 255);
                    cb = ClampInt((int)((float)cb * shimmer), 0, 255);
                }
            }
            else if (sc.effectType == 2)
            {
                // Gleaming metallic light sweep diagonally across the white/gold hypercar bodywork!
                float diag = fabsf(((float)c - (float)r * 0.8f) - sheenX);
                if (diag < 3.5f)
                {
                    float boost = (1.0f - diag / 3.5f) * 0.55f;
                    cr = ClampInt(cr + (int)((255 - cr) * boost), 0, 255);
                    cg = ClampInt(cg + (int)((255 - cg) * boost), 0, 255);
                    cb = ClampInt(cb + (int)((255 - cb) * boost), 0, 255);
                }
            }

            ATG::Console::ScreenGlyph sg;
            sg.x = x; sg.y = y; sg.scale = 1.00f;
            sg.ch = ch;
            sg.color = 0xFF000000U | ((DWORD)cr << 16) | ((DWORD)cg << 8) | (DWORD)cb;
            out.push_back(sg);
        }
    }

    // Extra live drifting golden autumn leaves overlay for the Misty Autumn Pine Lake scene!
    if (sc.effectType == 1)
    {
        int leafCount = 10 + densityMode * 5;
        for (int i = 0; i < leafCount; ++i)
        {
            DWORD ls = (DWORD)(i * 2654435761U);
            float lx = fmodf((float)(ls % (DWORD)screenW) + animTime * (22.0f + (float)(i % 4) * 8.0f) + sinf(animTime * 2.0f + (float)i) * 18.0f, screenW);
            float ly = fmodf((float)((ls >> 10) % (DWORD)screenH) + animTime * (16.0f + (float)(i % 3) * 7.0f), screenH);
            ATG::Console::ScreenGlyph lf;
            lf.x = lx; lf.y = ly; lf.scale = 1.25f;
            lf.ch = (i % 2 == 0) ? '*' : ',';
            lf.color = (i % 3 == 0) ? 0xFFFFD54F : ((i % 3 == 1) ? 0xFFFF9800 : 0xFFFFB300);
            out.push_back(lf);
        }
    }
    (void)seed;
}

// === DESERT CANYON & STARRY MESA (PROCEDURAL LANDSCAPE + PHASING DRIFTING MOON & RELOCATING STARS) ===
static void RenderDesertCanyon(float screenW, float screenH, float animTime, int densityMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    const int W = 88, H = 28;
    float cellW = screenW / (float)W, cellH = screenH / (float)H;
    float horizonY = screenH * 0.62f;

    // 1. Relocating twinkling desert night stars (each star teleports to a new location when faded out!)
    int starCount = 38 + densityMode * 14;
    for (int i = 0; i < starCount; ++i)
    {
        float ph = animTime * 0.55f + (float)i * 0.73f;
        DWORD epoch = (DWORD)floorf(ph / 3.141592f);
        float tw = sinf(fmodf(ph, 3.141592f));
        if (tw < 0.08f) continue;
        DWORD hs = (DWORD)((i + 1) * 1103515245U ^ (epoch * 2654435761U + 777U));
        float sx = 14.0f + (float)(hs % (DWORD)(screenW - 28.0f));
        float sy = 10.0f + (float)((hs >> 10) % (DWORD)(horizonY * 0.78f));
        ATG::Console::ScreenGlyph sg = { sx, sy, 0.65f, MakeLitColor(255, 240, 210, tw, tw > 0.9f), (tw > 0.78f) ? '*' : '.' };
        out.push_back(sg);
    }
    // Giant desert moon: slowly drifts across the sky AND cycles lunar phases!
    float mx = fmodf(screenW * 0.18f + animTime * 16.0f, screenW + 180.0f) - 90.0f;
    float my = screenH * 0.24f - sinf(ClampInt((int)((mx / screenW) * 100.0f), 0, 100) * 0.031415f) * 65.0f;
    float phaseShift = sinf(animTime * 0.24f) * 7.8f; // shadow disc offset for waxing/waning lunar phases
    for (int dy = -3; dy <= 3; ++dy)
    {
        for (int dx = -6; dx <= 6; ++dx)
        {
            float d2 = ((float)dx * dx) / 36.0f + ((float)dy * dy) / 9.0f;
            if (d2 <= 1.0f)
            {
                float sdx = (float)dx - phaseShift;
                float sd2 = (sdx * sdx) / 30.0f + ((float)dy * dy) / 8.5f;
                if (sd2 < 0.85f) continue; // lunar shadow cutout
                float px = mx + (float)dx * 13.0f;
                if (px < 0.0f || px > screenW) continue;
                ATG::Console::ScreenGlyph mg = { px, my + (float)dy * 20.0f, 0.85f, MakeLitColor(255, 224, 150, 0.95f - d2 * 0.2f, d2 < 0.45f), (d2 < 0.7f) ? '@' : 'O' };
                out.push_back(mg);
            }
        }
    }

    // 2. Layered Red-Rock Mesas & Buttes (scrolling parallax)
    for (int c = 0; c < W; ++c)
    {
        float wx = (float)c + animTime * 1.8f;
        // Flat-topped mesa profile via clamped sine harmonics
        float mRaw = sinf(wx * 0.08f) + 0.6f * sinf(wx * 0.21f + 0.9f);
        int mesaH = (mRaw > 0.45f) ? 6 : ((mRaw > -0.1f) ? 3 : 1);
        for (int r = 0; r < mesaH; ++r)
        {
            float py = horizonY - (float)(r + 1) * cellH * 0.90f;
            float frac = (float)r / (float)(mesaH + 1);
            ATG::Console::ScreenGlyph sg;
            sg.x = (float)c * cellW; sg.y = py; sg.scale = 0.95f;
            sg.ch = (r == mesaH - 1) ? '=' : '#';
            sg.color = MakeLitColor(215, 88, 42, 0.38f + frac * 0.45f, false);
            out.push_back(sg);
        }
    }

    // 3. Scrolling Desert Floor & Saguaro Cacti silhouettes (foreground)
    for (int r = (int)(horizonY / cellH); r < H; ++r)
    {
        float depth = (float)(r - (int)(horizonY / cellH) + 1) / (float)(H - (int)(horizonY / cellH) + 1);
        for (int c = 0; c < W; c += 2)
        {
            float py = (float)r * cellH;
            ATG::Console::ScreenGlyph sg = { (float)c * cellW, py, 1.00f + depth * 0.28f, MakeLitColor(195, 115, 58, 0.28f + depth * 0.40f, false), ((c + r) % 4 == 0) ? '~' : '.' };
            out.push_back(sg);
        }
    }
    float cacScroll = animTime * 5.0f;
    int firstC = (int)floorf(cacScroll / 14.0f);
    for (int k = firstC - 1; k <= firstC + 8; ++k)
    {
        float px = ((float)(k * 14) - cacScroll) * cellW;
        if (px < -30.0f || px > screenW + 10.0f) continue;
        float baseY = screenH - 36.0f;
        EmitAsciiString(out, px - 14.0f, baseY - 78.0f, 14.0f, 1.30f, 0xFF1E5E2E, " | ");
        EmitAsciiString(out, px - 14.0f, baseY - 52.0f, 14.0f, 1.30f, 0xFF1E5E2E, "\\|/");
        EmitAsciiString(out, px - 14.0f, baseY - 26.0f, 14.0f, 1.30f, 0xFF1E5E2E, " | ");
    }
}

// === OUTRUN-STYLE 3D PSEUDO-3D CAR RACING SIM (LEFT STICK = STEER, OR AUTOPILOT!) ===
static void RenderCarRacingSim(ExtraStylesState &ex, float screenW, float screenH, int colorTheme, int speedMode, int densityMode, SHORT leftStickX, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    ex.racePos += 0.42f * sp;
    ex.raceSpeedMph = 115.0f + (float)speedMode * 28.0f + sinf(ex.racePos * 0.3f) * 6.0f;

    // Smoothly changing road curvature
    if (((int)(ex.racePos * 10.0f) % 90) == 0)
        ex.raceCurveTarget = ((float)(NextRand(seed) % 200U) * 0.01f - 1.0f) * 0.85f;
    ex.raceCurve += (ex.raceCurveTarget - ex.raceCurve) * 0.035f;

    // Player steering: Left Stick manual takeover OR smart autopilot weaving around traffic!
    if (abs(leftStickX) > 5000)
    {
        ex.playerLane += ((float)leftStickX / 32768.0f) * 0.09f * sp;
    }
    else
    {
        float desiredLane = -ex.raceCurve * 0.25f;
        for (size_t i = 0; i < ex.rivals.size(); ++i)
        {
            if (ex.rivals[i].z > 0.50f && ex.rivals[i].z < 0.96f && fabsf(ex.rivals[i].lane - ex.playerLane) < 0.42f)
                desiredLane = (ex.rivals[i].lane > 0.0f) ? -0.52f : 0.52f;
        }
        ex.playerLane += (desiredLane - ex.playerLane) * 0.11f;
    }
    if (ex.playerLane < -0.78f) ex.playerLane = -0.78f;
    if (ex.playerLane > 0.78f) ex.playerLane = 0.78f;

    const float horizonY = screenH * 0.40f;
    const float roadH = screenH - horizonY;

    // 1. Sky + horizon sunset glow + distant mountains
    for (int c = 0; c < 44; ++c)
    {
        float px = (float)c * (screenW / 44.0f);
        float mh = 1.5f + 1.8f * sinf((float)c * 0.25f - ex.raceCurve * 3.0f) + cosf((float)c * 0.5f);
        for (int r = 0; r < (int)mh + 1; ++r)
        {
            ATG::Console::ScreenGlyph mg = { px, horizonY - (float)(r + 1) * 22.0f, 0.82f, 0xFF3E2B6B, '^' };
            out.push_back(mg);
        }
    }

    // 2. Pseudo-3D Perspective Highway with Red/White Rumble Strips & Center Lane Dashes
    const int roadRows = 18;
    for (int i = 0; i < roadRows; ++i)
    {
        float z = (float)(i + 1) / (float)roadRows; // 0=horizon -> 1=bottom
        float py = horizonY + z * roadH;
        float halfRoadW = 48.0f + z * z * (screenW * 0.42f);
        float curveShift = ex.raceCurve * (1.0f - z) * (1.0f - z) * 320.0f;
        float playerShift = -ex.playerLane * z * 240.0f;
        float centerX = screenW * 0.5f + curveShift + playerShift;

        int stripePhase = ((int)(ex.racePos * 6.0f + (1.0f / (z + 0.08f)) * 1.4f)) & 1;
        D3DCOLOR grassCol = stripePhase ? 0xFF145A28 : 0xFF0E421D;
        D3DCOLOR rumbleCol = stripePhase ? 0xFFFF2424 : 0xFFF0F0F0;
        D3DCOLOR roadCol = stripePhase ? 0xFF3A3E4C : 0xFF2E323E;
        float sc = 0.72f + z * 0.62f;

        // Grass shoulders
        for (float gx = 16.0f; gx < centerX - halfRoadW - 22.0f; gx += 46.0f)
        {
            ATG::Console::ScreenGlyph g = { gx, py, sc, grassCol, (stripePhase ? '.' : '_') };
            out.push_back(g);
        }
        for (float gx = centerX + halfRoadW + 28.0f; gx < screenW - 16.0f; gx += 46.0f)
        {
            ATG::Console::ScreenGlyph g = { gx, py, sc, grassCol, (stripePhase ? '.' : '_') };
            out.push_back(g);
        }

        // Left & Right rumble curbs
        ATG::Console::ScreenGlyph rl = { centerX - halfRoadW, py, sc, rumbleCol, '#' };
        ATG::Console::ScreenGlyph rr = { centerX + halfRoadW, py, sc, rumbleCol, '#' };
        out.push_back(rl); out.push_back(rr);

        // Asphalt surface dots & dashed center line
        if (stripePhase)
        {
            ATG::Console::ScreenGlyph cl = { centerX, py, sc, 0xFFFFD700, '|' };
            out.push_back(cl);
        }
        ATG::Console::ScreenGlyph al = { centerX - halfRoadW * 0.5f, py, sc, roadCol, '.' };
        ATG::Console::ScreenGlyph ar = { centerX + halfRoadW * 0.5f, py, sc, roadCol, '.' };
        out.push_back(al); out.push_back(ar);

        // Roadside posts / palm trees
        if (stripePhase && (i % 3 == 1))
        {
            float postOff = halfRoadW + 38.0f + z * 45.0f;
            ATG::Console::ScreenGlyph tl = { centerX - postOff, py - 14.0f * z, sc, 0xFF2ECC71, 'Y' };
            ATG::Console::ScreenGlyph tr = { centerX + postOff, py - 14.0f * z, sc, 0xFF2ECC71, 'Y' };
            out.push_back(tl); out.push_back(tr);
        }
    }

    // 3. Rival Traffic Cars
    for (size_t i = 0; i < ex.rivals.size(); ++i)
    {
        ex.rivals[i].z += 0.022f * sp;
        if (ex.rivals[i].z >= 1.05f)
        {
            ex.rivals[i].z = 0.06f;
            ex.rivals[i].lane = ((float)(NextRand(seed) % 120U) * 0.01f) - 0.60f;
            PickTrailColor(colorTheme == 0 ? 0 : colorTheme, seed, ex.rivals[i].r, ex.rivals[i].g, ex.rivals[i].b);
            ex.raceOvertakes++;
        }
        float z = ex.rivals[i].z;
        float py = horizonY + z * roadH - 14.0f;
        float halfRoadW = 48.0f + z * z * (screenW * 0.42f);
        float curveShift = ex.raceCurve * (1.0f - z) * (1.0f - z) * 320.0f;
        float playerShift = -ex.playerLane * z * 240.0f;
        float rx = screenW * 0.5f + curveShift + playerShift + ex.rivals[i].lane * halfRoadW * 0.85f;
        float sc = 0.55f + z * 0.78f;
        D3DCOLOR cc = MakeLitColor(ex.rivals[i].r, ex.rivals[i].g, ex.rivals[i].b, 0.95f, false);
        EmitAsciiString(out, rx - 22.0f * sc, py, 12.0f * sc, sc, cc, "[===]");
    }

    // 4. Player Supercar Sprite at Bottom Center (with glowing brake/tail lights!)
    float carX = screenW * 0.5f - 66.0f;
    float carY = screenH - 108.0f;
    EmitAsciiString(out, carX + 14.0f, carY,         14.0f, 1.25f, 0xFFF0F4FF, "  /======\\  ");
    EmitAsciiString(out, carX,         carY + 26.0f, 14.0f, 1.25f, 0xFFFFB800, "_/[==**==]\\_");
    EmitAsciiString(out, carX,         carY + 52.0f, 14.0f, 1.25f, 0xFFFF2424, "[OO======OO]");

    // 5. Racing HUD (Speedometer + Cars Passed)
    char hudL[48], hudR[48];
    _snprintf(hudL, sizeof(hudL), "%03d MPH", (int)ex.raceSpeedMph);
    _snprintf(hudR, sizeof(hudR), "PASSED %03d", ex.raceOvertakes);
    EmitAsciiString(out, screenW - 210.0f, 18.0f, 16.0f, 1.05f, 0xFF00F5FF, hudL);
    EmitAsciiString(out, screenW - 210.0f, 48.0f, 14.0f, 0.88f, 0xFFFFB800, hudR);
    (void)densityMode;
}

#endif
