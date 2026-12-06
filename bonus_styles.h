#ifndef ASCII_SCREENSAVER_BONUS_STYLES_H
#define ASCII_SCREENSAVER_BONUS_STYLES_H

// 19 Brand-New Anti-Burn-In 24-Bit ASCII / Pixel Art Screensaver Modes:
//   24: Nebula Cloud
//   25: Spiral Galaxy
//   26: 3D Wormhole
//   27: Stargate (SG-1 & Atlantis)
//   28: Legend of Zelda (Triforce)
//   29: Conway's Game of Life
//   30: Mandelbrot Fractal Zoom
//   31: Chladni Figures (Shifting Sands)
//   32: Tropical Aquarium
//   33: Prank Error / Update Screens
//   34: Soap Bubbles
//   35: Underwater Bubbles
//   36: Rolling Marbles
//   37: Lava Lamp (Metaballs)
//   38: Shifting Rainbows
//   39: Snowflake Generator
//   40: Space Voyage
//   41: Retro News Reel
//   42: Nyan Cat

struct BonusStylesState
{
    // Game of Life (88 x 28)
    std::vector<unsigned char> golCur;
    std::vector<unsigned char> golNext;
    int golW, golH, golGen, golStagnant;

    // Aquarium fish
    struct Fish { float x, y, vx, scale; unsigned char r, g, b; int kind; };
    std::vector<Fish> fish;

    // Soap / Underwater Bubbles
    struct Bubble { float x, y, vy, rad, phase; unsigned char r, g, b; int popTicks; };
    std::vector<Bubble> bubbles;

    // Rolling Marbles
    struct Marble { float x, y, vx, vy, rad; unsigned char r, g, b; };
    std::vector<Marble> marbles;

    // Lava Lamp Blobs
    struct Blob { float x, y, vx, vy, r2; unsigned char cr, cg, cb; };
    std::vector<Blob> blobs;

    // Snowflakes
    struct Flake { float x, y, vx, vy, rot, vrot, size; int pattern; unsigned char r, g, b; };
    std::vector<Flake> flakes;

    // Stargate state
    int sgMode; // 0 = SG-1 (gold/orange chevrons), 1 = Atlantis (ice-blue chevrons)
    float sgTimer;
    float sgOffX, sgOffY;

    // Mandelbrot zoom state
    float mbZoom;
    int mbTargetIdx;

    // News reel scroll
    float newsScroll;

    // Nyan Cat bob / drift
    float nyanX, nyanY, nyanVx, nyanVy;

    // Relocating twinkle stars (anti-burn-in!)
    struct RStar { float x, y, phase, speed; unsigned char r, g, b; };
    std::vector<RStar> rStars;

    void Init(float screenW, float screenH, int W, int H, int colorTheme, DWORD &seed)
    {
        // Game of Life
        golW = W; golH = H; golGen = 0; golStagnant = 0;
        golCur.assign((size_t)(W * H), 0);
        golNext.assign((size_t)(W * H), 0);
        SeedGol(seed);

        // Fish
        fish.clear();
        for (int i = 0; i < 11; ++i)
        {
            Fish f;
            f.x = (float)(NextRand(seed) % (DWORD)screenW);
            f.y = 90.0f + (float)(NextRand(seed) % (DWORD)(screenH - 210.0f));
            f.vx = ((i % 2 == 0) ? 1.0f : -1.0f) * (3.5f + (float)(NextRand(seed) % 6U));
            f.scale = 0.85f + (float)(NextRand(seed) % 50U) * 0.01f;
            f.kind = i % 3;
            PickTrailColor(0, seed, f.r, f.g, f.b);
            fish.push_back(f);
        }

        // Bubbles
        bubbles.clear();
        for (int i = 0; i < 24; ++i)
        {
            Bubble b;
            b.x = 40.0f + (float)(NextRand(seed) % (DWORD)(screenW - 80.0f));
            b.y = (float)(NextRand(seed) % (DWORD)screenH);
            b.vy = -(3.0f + (float)(NextRand(seed) % 7U));
            b.rad = 18.0f + (float)(NextRand(seed) % 36U);
            b.phase = (float)(NextRand(seed) % 628U) * 0.01f;
            b.popTicks = 0;
            PickTrailColor(0, seed, b.r, b.g, b.b);
            bubbles.push_back(b);
        }

        // Marbles
        marbles.clear();
        for (int i = 0; i < 12; ++i)
        {
            Marble m;
            m.rad = 26.0f + (float)(NextRand(seed) % 18U);
            m.x = 60.0f + (float)(NextRand(seed) % (DWORD)(screenW - 120.0f));
            m.y = 60.0f + (float)(NextRand(seed) % (DWORD)(screenH - 120.0f));
            m.vx = ((NextRand(seed) % 2U) ? 1.0f : -1.0f) * (5.0f + (float)(NextRand(seed) % 8U));
            m.vy = ((NextRand(seed) % 2U) ? 1.0f : -1.0f) * (4.0f + (float)(NextRand(seed) % 7U));
            PickTrailColor(0, seed, m.r, m.g, m.b);
            marbles.push_back(m);
        }

        // Lava Lamp Blobs
        blobs.clear();
        for (int i = 0; i < 9; ++i)
        {
            Blob bl;
            bl.x = screenW * (0.28f + (float)(NextRand(seed) % 45U) * 0.01f);
            bl.y = (float)(NextRand(seed) % (DWORD)screenH);
            bl.vx = ((float)(NextRand(seed) % 100U) * 0.01f - 0.5f) * 2.5f;
            bl.vy = ((i % 2 == 0) ? -1.0f : 1.0f) * (1.8f + (float)(NextRand(seed) % 30U) * 0.1f);
            bl.r2 = 2200.0f + (float)(NextRand(seed) % 2800U);
            PickTrailColor(colorTheme == 0 ? 2 : colorTheme, seed, bl.cr, bl.cg, bl.cb);
            blobs.push_back(bl);
        }

        // Snowflakes
        flakes.clear();
        for (int i = 0; i < 9; ++i)
        {
            Flake fl;
            fl.x = 60.0f + (float)(NextRand(seed) % (DWORD)(screenW - 120.0f));
            fl.y = (float)(NextRand(seed) % (DWORD)screenH);
            fl.vx = ((float)(NextRand(seed) % 100U) * 0.01f - 0.5f) * 3.0f;
            fl.vy = 2.0f + (float)(NextRand(seed) % 4U);
            fl.rot = (float)(NextRand(seed) % 628U) * 0.01f;
            fl.vrot = ((i % 2 == 0) ? 1.0f : -1.0f) * 0.04f;
            fl.size = 34.0f + (float)(NextRand(seed) % 38U);
            fl.pattern = (int)(NextRand(seed) % 4U);
            fl.r = 185 + (unsigned char)(NextRand(seed) % 70U);
            fl.g = 225 + (unsigned char)(NextRand(seed) % 30U);
            fl.b = 255;
            flakes.push_back(fl);
        }

        sgMode = 0; sgTimer = 0.0f; sgOffX = 0.0f; sgOffY = 0.0f;
        mbZoom = 1.0f; mbTargetIdx = 0;
        newsScroll = 0.0f;
        nyanX = screenW * 0.45f; nyanY = screenH * 0.45f; nyanVx = 3.2f; nyanVy = 2.2f;

        rStars.clear();
        for (int i = 0; i < 65; ++i)
        {
            RStar rs;
            rs.x = (float)(NextRand(seed) % (DWORD)screenW);
            rs.y = (float)(NextRand(seed) % (DWORD)screenH);
            rs.phase = (float)(NextRand(seed) % 628U) * 0.01f;
            rs.speed = 0.06f + (float)(NextRand(seed) % 10U) * 0.015f;
            PickTrailColor(0, seed, rs.r, rs.g, rs.b);
            rStars.push_back(rs);
        }
    }

    void SeedGol(DWORD &seed)
    {
        for (size_t i = 0; i < golCur.size(); ++i)
            golCur[i] = ((NextRand(seed) % 100U) < 28U) ? 1 : 0;
        golGen = 0; golStagnant = 0;
    }
};

// Helper: Relocating twinkling starfield (every star moves to a NEW spot when it fades out!)
static void RenderRelocatingStars(BonusStylesState &bs, float screenW, float maxY, int count, float speedMul, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    int n = (count < (int)bs.rStars.size()) ? count : (int)bs.rStars.size();
    for (int i = 0; i < n; ++i)
    {
        BonusStylesState::RStar &s = bs.rStars[i];
        s.phase += s.speed * speedMul;
        if (s.phase >= 6.283185f)
        {
            s.phase -= 6.283185f;
            // Relocate to a brand-new position for zero burn-in!
            s.x = (float)(NextRand(seed) % (DWORD)screenW);
            s.y = (float)(NextRand(seed) % (DWORD)(maxY > 20.0f ? maxY : 20.0f));
        }
        if (s.y > maxY) s.y = fmodf(s.y, maxY);
        float tw = 0.5f - 0.5f * cosf(s.phase); // 0 -> 1 -> 0 smooth fade
        if (tw < 0.12f) continue;
        ATG::Console::ScreenGlyph sg = { s.x, s.y, 0.65f, MakeLitColor(215, 232, 255, tw, tw > 0.90f), (tw > 0.78f) ? '*' : ((tw > 0.45f) ? '+' : '.'), 0 };
        out.push_back(sg);
    }
}

// 24: NEBULA CLOUD
static void RenderNebula(BonusStylesState &bs, float screenW, float screenH, float animTime, int colorTheme, int densityMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    RenderRelocatingStars(bs, screenW, screenH, 40 + densityMode * 5, 1.0f, seed, out);
    const int W = 72, H = 28;
    float cw = screenW / (float)W, ch = screenH / (float)H;
    const char *ramp = " .,:;~+*#%@";
    for (int r = 0; r < H; ++r)
    {
        float ny = (float)r / (float)H - 0.5f;
        for (int c = 0; c < W; ++c)
        {
            float nx = (float)c / (float)W - 0.5f;
            float v = sinf(nx * 5.5f + animTime * 0.4f + cosf(ny * 4.5f - animTime * 0.3f))
                    + cosf(ny * 6.0f + animTime * 0.35f + sinf(nx * 4.0f + animTime * 0.25f))
                    + sinf((nx - ny) * 7.0f - animTime * 0.5f) * 0.6f;
            float norm = (v + 2.6f) / 5.2f;
            if (norm < 0.42f) continue;
            float br = (norm - 0.42f) / 0.58f;
            unsigned char nr, ng, nb;
            if (colorTheme == 0 || colorTheme == 1)
                HsvToRgb(fmodf(250.0f + norm * 165.0f + animTime * 10.0f, 360.0f), 0.85f, 1.0f, nr, ng, nb);
            else { DWORD cs = (DWORD)(norm * 255.0f); PickTrailColor(colorTheme, cs, nr, ng, nb); }
            ATG::Console::ScreenGlyph sg = { (float)c * cw, (float)r * ch, 1.02f, MakeLitColor(nr, ng, nb, br * 0.92f, br > 0.92f), ramp[ClampInt((int)(br * 10.0f), 1, 10)], 0 };
            out.push_back(sg);
        }
    }
}

// 25: SPIRAL GALAXY
static void RenderSpiralGalaxy(BonusStylesState &bs, float screenW, float screenH, float animTime, int colorTheme, int densityMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    RenderRelocatingStars(bs, screenW, screenH, 35, 0.8f, seed, out);
    // Gently orbit galaxy center so core never burns in
    float cx = screenW * 0.5f + sinf(animTime * 0.3f) * 140.0f;
    float cy = screenH * 0.5f + cosf(animTime * 0.23f) * 80.0f;
    int arms = 4;
    int starsPerArm = 52 + densityMode * 16;
    for (int a = 0; a < arms; ++a)
    {
        float armOff = ((float)a / (float)arms) * 6.283185f;
        for (int s = 1; s <= starsPerArm; ++s)
        {
            float f = (float)s / (float)starsPerArm; // 0=core -> 1=rim
            float rad = f * 330.0f;
            float ang = armOff + f * 4.4f - animTime * 0.65f;
            float jit = sinf((float)(s * 13 + a * 7)) * (14.0f + f * 32.0f);
            float px = cx + cosf(ang) * rad + jit;
            float py = cy + sinf(ang) * (rad * 0.56f) + cosf((float)s * 11.0f) * 14.0f;
            if (px < 0.0f || px >= screenW || py < 0.0f || py >= screenH) continue;
            unsigned char gr, gg, gb;
            if (colorTheme == 0) HsvToRgb(fmodf(45.0f + f * 220.0f + animTime * 12.0f, 360.0f), 0.75f + f * 0.2f, 1.0f, gr, gg, gb);
            else { DWORD cs = (DWORD)s; PickTrailColor(colorTheme, cs, gr, gg, gb); }
            float br = 1.0f - f * 0.65f;
            char ch = (f < 0.16f) ? '@' : ((f < 0.45f) ? '*' : ((s % 2 == 0) ? '+' : '.'));
            ATG::Console::ScreenGlyph sg = { px, py, 0.65f + (1.0f - f) * 0.60f, MakeLitColor(gr, gg, gb, br, f < 0.14f), ch, 0 };
            out.push_back(sg);
        }
    }
}

// 26: 3D WORMHOLE (ORBITING VANISHING POINT)
static void RenderWormhole(float screenW, float screenH, float animTime, int colorTheme, int densityMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    int rings = 14 + densityMode * 3;
    int pts = 26 + densityMode * 4;
    const char *sym = ".:;=+*#@";
    for (int r = 0; r < rings; ++r)
    {
        float z = fmodf((float)r / (float)rings + animTime * 0.30f, 1.0f);
        float bend = (1.0f - z) * (1.0f - z);
        float cx = screenW * 0.5f + sinf(animTime * 0.9f + z * 2.0f) * 260.0f * bend;
        float cy = screenH * 0.5f + cosf(animTime * 0.7f + z * 1.8f) * 150.0f * bend;
        float rx = 24.0f + z * z * (screenW * 0.55f);
        float ry = 18.0f + z * z * (screenH * 0.55f);
        unsigned char wr, wg, wb;
        if (colorTheme == 0) HsvToRgb(fmodf(190.0f + z * 170.0f + animTime * 50.0f, 360.0f), 0.95f, 1.0f, wr, wg, wb);
        else { DWORD cs = (DWORD)r; PickTrailColor(colorTheme, cs, wr, wg, wb); }
        D3DCOLOR col = MakeLitColor(wr, wg, wb, 0.22f + z * 0.78f, z > 0.90f);
        char ch = sym[ClampInt((int)(z * 7.5f), 0, 7)];
        float sc = 0.55f + z * 0.95f;
        for (int p = 0; p < pts; ++p)
        {
            float ang = ((float)p / (float)pts) * 6.283185f + animTime * 1.4f - z * 3.2f;
            float px = cx + cosf(ang) * rx, py = cy + sinf(ang) * ry;
            if (px < 0.0f || px >= screenW || py < 0.0f || py >= screenH) continue;
            ATG::Console::ScreenGlyph sg = { px, py, sc, col, ch, 0 };
            out.push_back(sg);
        }
    }
}

// 27/28: STARGATE (SG-1 MILKY WAY & ATLANTIS PEGASUS AS SEPARATE MODES, NO TEXT LABELS!)
static void RenderStargate(BonusStylesState &bs, float screenW, float screenH, float animTime, int speedMode, bool isAtlantis, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float dt = 0.045f * (0.6f + (float)speedMode * 0.35f);
    bs.sgTimer += dt;
    if (bs.sgTimer >= 16.0f)
    {
        bs.sgTimer = 0.0f;
        // Shift gate position slightly between dials for anti-burn-in
        bs.sgOffX = ((float)(NextRand(seed) % 240U) - 120.0f);
        bs.sgOffY = ((float)(NextRand(seed) % 100U) - 50.0f);
    }

    float cx = screenW * 0.5f + bs.sgOffX + sinf(animTime * 0.25f) * 40.0f;
    float cy = screenH * 0.5f + bs.sgOffY + cosf(animTime * 0.20f) * 20.0f;
    float radX = 245.0f, radY = 225.0f;
    int lockedChevrons = ClampInt((int)(bs.sgTimer * 1.4f), 0, 7);
    bool kawoosh = (bs.sgTimer >= 5.2f && bs.sgTimer < 6.4f);
    bool wormholeOpen = (bs.sgTimer >= 6.4f && bs.sgTimer < 14.8f);

    // Inner Event Horizon (shimmering liquid blue puddle or kawoosh!)
    if (kawoosh || wormholeOpen)
    {
        float kFactor = kawoosh ? (1.0f + sinf((bs.sgTimer - 5.2f) * 2.6f) * 0.45f) : 0.92f;
        for (int r = -9; r <= 9; ++r)
        {
            for (int c = -14; c <= 14; ++c)
            {
                float nx = (float)c / 14.0f, ny = (float)r / 9.0f;
                float d = sqrtf(nx * nx + ny * ny);
                if (d > kFactor) continue;
                float ripple = 0.5f + 0.5f * sinf(d * 14.0f - animTime * 7.5f + sinf(nx * 5.0f + ny * 5.0f));
                unsigned char er = isAtlantis ? 30 : 20, eg = isAtlantis ? 210 : 165, eb = 255;
                float br = kawoosh ? 1.0f : (0.45f + ripple * 0.55f);
                char ch = kawoosh ? ((ripple > 0.5f) ? '@' : '*') : ((ripple > 0.65f) ? '~' : ((ripple > 0.35f) ? ':' : '.'));
                ATG::Console::ScreenGlyph sg = { cx + nx * radX * 0.86f, cy + ny * radY * 0.86f, 0.92f, MakeLitColor(er, eg, eb, br, kawoosh || br > 0.90f), ch, 0 };
                out.push_back(sg);
            }
        }
    }

    // Outer Stargate Ring + Rotating Inner Glyph Track
    const char *glyphs = "A^V*#@+<>=~|O";
    for (int i = 0; i < 64; ++i)
    {
        float ang = ((float)i / 64.0f) * 6.283185f;
        float spin = (lockedChevrons < 7) ? (animTime * 1.8f * ((lockedChevrons % 2 == 0) ? 1.0f : -1.0f)) : 0.0f;
        ATG::Console::ScreenGlyph outer = { cx + cosf(ang) * radX, cy + sinf(ang) * radY, 1.05f, isAtlantis ? 0xFF557799 : 0xFF6B737E, 'O', 0 };
        ATG::Console::ScreenGlyph inner = { cx + cosf(ang + spin) * radX * 0.90f, cy + sinf(ang + spin) * radY * 0.90f, 0.82f, isAtlantis ? 0xFF33B5FF : 0xFF9AA3AD, glyphs[i % 13], 0 };
        out.push_back(outer); out.push_back(inner);
    }

    // 7 Chevrons around the ring (Gold/Orange for SG-1, Glowing Cyan-Blue for Atlantis!)
    for (int chv = 0; chv < 7; ++chv)
    {
        float ang = -1.570796f + ((float)chv / 7.0f) * 6.283185f;
        bool lit = (chv < lockedChevrons);
        D3DCOLOR cCol = lit ? (isAtlantis ? 0xFF00F5FF : 0xFFFF7A00) : 0xFF333842;
        ATG::Console::ScreenGlyph cg = { cx + cosf(ang) * (radX + 14.0f), cy + sinf(ang) * (radY + 14.0f), 1.32f, cCol, (chv == 0) ? 'V' : '#', 0 };
        out.push_back(cg);
    }
}

// 28: LEGEND OF ZELDA (ROTATING GOLDEN TRIFORCE + FAIRY + RUPEES)
static void RenderZeldaTriforce(BonusStylesState &bs, float screenW, float screenH, float animTime, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    RenderRelocatingStars(bs, screenW, screenH, 45, 0.9f, seed, out);
    float cx = screenW * 0.5f + sinf(animTime * 0.35f) * 140.0f;
    float cy = screenH * 0.5f + cosf(animTime * 0.27f) * 70.0f;
    float spinX = cosf(animTime * 1.1f); // 3D Y-axis rotation foreshortening!
    float absSpin = fabsf(spinX);
    if (absSpin < 0.14f) absSpin = 0.14f;

    // 3 Golden Triforce Triangles (Top: Power, Bottom-Left: Wisdom, Bottom-Right: Courage)
    float triOffX[3] = { 0.0f, -86.0f, 86.0f };
    float triOffY[3] = { -115.0f, 18.0f, 18.0f };
    for (int t = 0; t < 3; ++t)
    {
        float shimmer = 0.78f + 0.22f * sinf(animTime * 3.5f + (float)t * 2.1f);
        for (int row = 0; row < 6; ++row)
        {
            int half = row;
            for (int col = -half; col <= half; ++col)
            {
                float px = cx + (triOffX[t] + (float)col * 15.0f) * absSpin;
                float py = cy + triOffY[t] + (float)row * 22.0f;
                bool edge = (col == -half || col == half || row == 5);
                ATG::Console::ScreenGlyph sg = { px, py, 1.05f, MakeLitColor(255, 212, 24, shimmer, edge && shimmer > 0.90f), edge ? '#' : '*', 0 };
                out.push_back(sg);
            }
        }
    }

    // Orbiting Navi Fairy (glowing cyan light + wing sparkles)
    float fx = cx + cosf(animTime * 2.1f) * 230.0f;
    float fy = cy + sinf(animTime * 3.2f) * 140.0f;
    ATG::Console::ScreenGlyph fCore = { fx, fy, 1.25f, 0xFFFFFFFF, 'O', 0 };
    ATG::Console::ScreenGlyph fW1   = { fx - 18.0f, fy - 8.0f, 0.90f, 0xFF66FFFF, '~', 0 };
    ATG::Console::ScreenGlyph fW2   = { fx + 18.0f, fy - 8.0f, 0.90f, 0xFF66FFFF, '~', 0 };
    out.push_back(fCore); out.push_back(fW1); out.push_back(fW2);

    // Floating Rupees (Green / Blue / Red)
    const D3DCOLOR rupCols[3] = { 0xFF39FF14, 0xFF2EA8FF, 0xFFFF2424 };
    for (int i = 0; i < 6; ++i)
    {
        float rx = fmodf((float)(i * 215) + animTime * 32.0f, screenW);
        float ry = 80.0f + fmodf((float)(i * 113) + sinf(animTime * 1.8f + (float)i) * 45.0f, screenH - 160.0f);
        ATG::Console::ScreenGlyph rg = { rx, ry, 1.15f, rupCols[i % 3], '<', 0 };
        ATG::Console::ScreenGlyph rg2 = { rx + 12.0f, ry, 1.15f, rupCols[i % 3], '>', 0 };
        out.push_back(rg); out.push_back(rg2);
    }
}

// 29: CONWAY'S GAME OF LIFE
static void RenderGameOfLife(BonusStylesState &bs, float screenW, float screenH, int colorTheme, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    int W = bs.golW, H = bs.golH;
    int alive = 0, changed = 0;
    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            int n = 0;
            for (int dy = -1; dy <= 1; ++dy)
            {
                int ny = (y + dy + H) % H;
                for (int dx = -1; dx <= 1; ++dx)
                {
                    if (dx == 0 && dy == 0) continue;
                    int nx = (x + dx + W) % W;
                    if (bs.golCur[ny * W + nx] > 0) n++;
                }
            }
            unsigned char cur = bs.golCur[y * W + x];
            unsigned char nxt = 0;
            if (cur > 0) nxt = (n == 2 || n == 3) ? (cur < 250 ? (unsigned char)(cur + 1) : 250) : 0;
            else         nxt = (n == 3) ? 1 : 0;
            bs.golNext[y * W + x] = nxt;
            if (nxt > 0) alive++;
            if ((nxt > 0) != (cur > 0)) changed++;
        }
    }
    bs.golCur.swap(bs.golNext);
    bs.golGen++;
    if (changed < 14 || alive < 25 || bs.golGen > 260) { bs.golStagnant++; } else bs.golStagnant = 0;
    if (bs.golStagnant > 18) bs.SeedGol(seed);

    float cw = screenW / (float)W, ch = screenH / (float)H;
    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            unsigned char age = bs.golCur[y * W + x];
            if (age == 0) continue;
            unsigned char r, g, b;
            if (colorTheme == 0) HsvToRgb(fmodf(130.0f + (float)age * 14.0f, 360.0f), 0.90f, 1.0f, r, g, b);
            else { DWORD cs = (DWORD)age; PickTrailColor(colorTheme, cs, r, g, b); }
            char sym = (age == 1) ? '@' : ((age < 6) ? '#' : ((age < 15) ? 'O' : 'o'));
            ATG::Console::ScreenGlyph sg = { (float)x * cw, (float)y * ch, 1.00f, MakeLitColor(r, g, b, (age == 1) ? 1.0f : 0.85f, age == 1), sym, 0 };
            out.push_back(sg);
        }
    }
}

// 30: MANDELBROT FRACTAL ZOOM
static void RenderMandelbrotZoom(BonusStylesState &bs, float screenW, float screenH, float animTime, int colorTheme, int speedMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    static const float kTargets[4][2] = {
        { -0.7436438f,  0.1318259f }, // Seahorse valley
        { -0.1607013f,  1.0375665f }, // Antenna spiral
        { -1.2506600f,  0.0201200f }, // Period-2 bulb
        {  0.2817179f,  0.5771052f }  // Elephant valley
    };
    bs.mbZoom *= (1.035f + (float)speedMode * 0.015f);
    if (bs.mbZoom > 420.0f) { bs.mbZoom = 1.0f; bs.mbTargetIdx = (bs.mbTargetIdx + 1) % 4; }

    float tx = kTargets[bs.mbTargetIdx][0], ty = kTargets[bs.mbTargetIdx][1];
    float scaleX = 3.2f / bs.mbZoom, scaleY = 2.0f / bs.mbZoom;
    const int W = 72, H = 28;
    float cw = screenW / (float)W, ch = screenH / (float)H;
    const char *ramp = " .:-=+*#%@";

    for (int r = 0; r < H; ++r)
    {
        float cy = ty + ((float)r / (float)H - 0.5f) * scaleY;
        for (int c = 0; c < W; ++c)
        {
            float cx = tx + ((float)c / (float)W - 0.5f) * scaleX;
            float zx = 0.0f, zy = 0.0f;
            int it = 0;
            const int maxIt = 32;
            while (zx * zx + zy * zy <= 4.0f && it < maxIt)
            {
                float nx = zx * zx - zy * zy + cx;
                zy = 2.0f * zx * zy + cy;
                zx = nx;
                it++;
            }
            if (it >= maxIt) continue; // Interior stays pure black
            float f = (float)it / (float)maxIt;
            unsigned char mr, mg, mb;
            if (colorTheme == 0) HsvToRgb(fmodf(f * 360.0f * 2.0f + animTime * 25.0f, 360.0f), 0.92f, 1.0f, mr, mg, mb);
            else { DWORD cs = (DWORD)it; PickTrailColor(colorTheme, cs, mr, mg, mb); }
            ATG::Console::ScreenGlyph sg = { (float)c * cw, (float)r * ch, 1.02f, MakeLitColor(mr, mg, mb, 0.35f + f * 0.65f, f > 0.85f), ramp[ClampInt((int)(f * 9.0f), 1, 9)], 0 };
            out.push_back(sg);
        }
    }
}

// 31: CHLADNI FIGURES (SHIFTING RESONANCE SANDS)
static void RenderChladniSands(float screenW, float screenH, float animTime, int colorTheme, std::vector<ATG::Console::ScreenGlyph> &out)
{
    // Smoothly morph harmonic frequencies (n, m) so sand constantly shifts into new geometric patterns!
    float n = 2.5f + 2.2f * sinf(animTime * 0.28f);
    float m = 3.5f + 2.4f * cosf(animTime * 0.21f);
    float shiftX = sinf(animTime * 0.17f) * 0.18f;
    float shiftY = cosf(animTime * 0.13f) * 0.14f;
    const int W = 76, H = 28;
    float cw = screenW / (float)W, ch = screenH / (float)H;

    for (int r = 0; r < H; ++r)
    {
        float y = ((float)r / (float)H - 0.5f) * 2.0f + shiftY;
        for (int c = 0; c < W; ++c)
        {
            float x = ((float)c / (float)W - 0.5f) * 2.0f + shiftX;
            float val = cosf(n * 3.14159f * x) * cosf(m * 3.14159f * y)
                      - cosf(m * 3.14159f * x) * cosf(n * 3.14159f * y);
            float nodal = 1.0f - fabsf(val) * 1.45f; // Brightest where sand settles (val ~ 0)
            if (nodal < 0.25f) continue;
            unsigned char sr, sgC, sb;
            if (colorTheme == 0 || colorTheme == 19) HsvToRgb(38.0f + nodal * 18.0f, 0.65f, 1.0f, sr, sgC, sb); // Golden shifting sand
            else { DWORD cs = (DWORD)(c + r); PickTrailColor(colorTheme, cs, sr, sgC, sb); }
            char chSym = (nodal > 0.85f) ? '#' : ((nodal > 0.62f) ? '*' : ((nodal > 0.42f) ? ':' : '.'));
            ATG::Console::ScreenGlyph sg = { (float)c * cw, (float)r * ch, 0.98f, MakeLitColor(sr, sgC, sb, nodal, nodal > 0.92f), chSym, 0 };
            out.push_back(sg);
        }
    }
}

// 32: TROPICAL AQUARIUM
static void RenderAquarium(BonusStylesState &bs, float screenW, float screenH, float animTime, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    // Swaying green kelp/seaweed along bottom
    for (int k = 0; k < 14; ++k)
    {
        float baseX = 50.0f + (float)k * (screenW / 14.0f);
        int kh = 5 + (k * 3) % 5;
        for (int r = 0; r < kh; ++r)
        {
            float sway = sinf(animTime * 2.2f + (float)k + (float)r * 0.6f) * 12.0f;
            ATG::Console::ScreenGlyph sg = { baseX + sway, screenH - 28.0f - (float)r * 24.0f, 1.05f, (r == kh - 1) ? 0xFF39FF14 : 0xFF15803D, (r % 2 == 0) ? '(' : ')', 0 };
            out.push_back(sg);
        }
    }
    // Rising air bubbles
    for (size_t i = 0; i < bs.bubbles.size() && i < 14; ++i)
    {
        bs.bubbles[i].y += bs.bubbles[i].vy * sp * 0.8f;
        if (bs.bubbles[i].y < 10.0f) { bs.bubbles[i].y = screenH - 20.0f; bs.bubbles[i].x = 40.0f + (float)(NextRand(seed) % (DWORD)(screenW - 80.0f)); }
        float wx = bs.bubbles[i].x + sinf(animTime * 3.0f + bs.bubbles[i].phase) * 10.0f;
        ATG::Console::ScreenGlyph bg = { wx, bs.bubbles[i].y, 0.78f, 0xFF88EEFF, (i % 2 == 0) ? 'o' : '.', 0 };
        out.push_back(bg);
    }
    // Colorful swimming fish!
    for (size_t i = 0; i < bs.fish.size(); ++i)
    {
        BonusStylesState::Fish &f = bs.fish[i];
        f.x += f.vx * sp;
        float bob = sinf(animTime * 2.4f + (float)i) * 12.0f;
        if (f.vx > 0.0f && f.x > screenW + 60.0f) { f.x = -80.0f; f.y = 70.0f + (float)(NextRand(seed) % (DWORD)(screenH - 200.0f)); PickTrailColor(0, seed, f.r, f.g, f.b); }
        if (f.vx < 0.0f && f.x < -90.0f) { f.x = screenW + 60.0f; f.y = 70.0f + (float)(NextRand(seed) % (DWORD)(screenH - 200.0f)); PickTrailColor(0, seed, f.r, f.g, f.b); }
        const char *spr = (f.vx > 0.0f) ? ((f.kind == 0) ? "><((('>" : ((f.kind == 1) ? ">===>" : "><>"))
                                        : ((f.kind == 0) ? "<')))><" : ((f.kind == 1) ? "<===<" : "<><"));
        EmitAsciiString(out, f.x, f.y + bob, 14.0f * f.scale, f.scale, MakeLitColor(f.r, f.g, f.b, 1.0f, false), spr);
    }
}

// 33: PRANK SOFTWARE / UPDATE / ERROR SCREENS (SHIFTS POSITION FOR ZERO BURN-IN!)
static void RenderPrankScreens(float screenW, float screenH, float animTime, std::vector<ATG::Console::ScreenGlyph> &out)
{
    int which = ((int)(animTime * 0.12f)) % 4;
    float ox = 110.0f + sinf(animTime * 0.45f) * 90.0f;
    float oy = 110.0f + cosf(animTime * 0.35f) * 70.0f;
    int pct = ((int)(animTime * 7.0f)) % 100;

    if (which == 0)
    {
        EmitAsciiString(out, ox, oy,        15.0f, 1.10f, 0xFF39FF14, "[ XBOX 360 SYSTEM UPDATE ]");
        EmitAsciiString(out, ox, oy + 44.0f, 14.0f, 0.95f, 0xFFFFFFFF, "Downloading More RAM (64 GB)... Please do not unplug!");
        char bar[64]; _snprintf(bar, sizeof(bar), "[##################  ]  %02d%%  (Just Kidding!)", pct);
        EmitAsciiString(out, ox, oy + 92.0f, 14.0f, 1.00f, 0xFF00F5FF, bar);
        EmitAsciiString(out, ox, oy + 148.0f, 13.0f, 0.85f, 0xFFFFB800, "Installing Blast Processing Driver v9000.1...");
    }
    else if (which == 1)
    {
        EmitAsciiString(out, ox, oy,        15.0f, 1.15f, 0xFF2EA8FF, ":(  FATAL ERROR 0xDEADBEEF");
        EmitAsciiString(out, ox, oy + 46.0f, 14.0f, 0.95f, 0xFFFFFFFF, "Your Xbox 360 ran into too much nostalgia and needs a break.");
        EmitAsciiString(out, ox, oy + 92.0f, 14.0f, 0.95f, 0xFF66FFFF, "Collecting gamer tears... 99% complete");
        EmitAsciiString(out, ox, oy + 144.0f, 13.0f, 0.85f, 0xFF9EA8B8, "STOP CODE: TOO_MANY_COOL_SCREENSAVERS");
    }
    else if (which == 2)
    {
        EmitAsciiString(out, ox, oy,        15.0f, 1.15f, 0xFFFF2424, "[!] RED RING DIAGNOSTIC SUITE [!]");
        EmitAsciiString(out, ox, oy + 46.0f, 14.0f, 0.95f, 0xFFFFB800, "Checking GPU solder balls... 100% MINT CONDITION!");
        EmitAsciiString(out, ox, oy + 92.0f, 14.0f, 0.95f, 0xFF39FF14, "Towel wrap NOT required. Relax, it's just a screensaver!");
        char tmp[64]; _snprintf(tmp, sizeof(tmp), "Core Temp: %d C (Ice Cold)", 36 + (pct % 5));
        EmitAsciiString(out, ox, oy + 142.0f, 14.0f, 0.90f, 0xFF00F5FF, tmp);
    }
    else
    {
        EmitAsciiString(out, ox, oy,        15.0f, 1.10f, 0xFF39FF14, "C:\\> FORMAT HDD1: /U /AUTOTEST");
        char fmt[64]; _snprintf(fmt, sizeof(fmt), "Formatting 1000 GB Hard Drive... %02d%%", pct);
        EmitAsciiString(out, ox, oy + 46.0f, 14.0f, 0.98f, 0xFFFF4DA6, fmt);
        EmitAsciiString(out, ox, oy + 96.0f, 14.0f, 0.92f, 0xFFFFFFFF, "Ha! Gotcha — zero bytes touched. Press any key to wake.");
    }
    (void)screenW; (void)screenH;
}

// 34 & 35: SOAP BUBBLES (isUnderwater=false) & UNDERWATER BUBBLES (isUnderwater=true)
static void RenderBubblesScene(BonusStylesState &bs, float screenW, float screenH, float animTime, int speedMode, bool isUnderwater, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    if (isUnderwater)
    {
        // Soft shimmering underwater sunbeams descending from top
        for (int ray = 0; ray < 6; ++ray)
        {
            float rx = fmodf((float)(ray * 220) + sinf(animTime * 0.4f + (float)ray) * 70.0f, screenW);
            for (int y = 0; y < 12; ++y)
            {
                float br = (1.0f - (float)y / 12.0f) * 0.45f;
                ATG::Console::ScreenGlyph sg = { rx + (float)y * 10.0f, (float)y * 42.0f, 0.90f, MakeLitColor(40, 210, 240, br, false), '/', 0 };
                out.push_back(sg);
            }
        }
    }

    for (size_t i = 0; i < bs.bubbles.size(); ++i)
    {
        BonusStylesState::Bubble &b = bs.bubbles[i];
        b.y += b.vy * sp;
        b.x += sinf(animTime * 2.0f + b.phase) * 2.2f;
        if (b.y < -50.0f)
        {
            b.y = screenH + 40.0f;
            b.x = 50.0f + (float)(NextRand(seed) % (DWORD)(screenW - 100.0f));
            b.rad = isUnderwater ? (10.0f + (float)(NextRand(seed) % 24U)) : (22.0f + (float)(NextRand(seed) % 36U));
            PickTrailColor(isUnderwater ? 8 : 0, seed, b.r, b.g, b.b);
        }

        int ringPts = isUnderwater ? 10 : 14;
        for (int p = 0; p < ringPts; ++p)
        {
            float ang = ((float)p / (float)ringPts) * 6.283185f;
            float px = b.x + cosf(ang) * b.rad;
            float py = b.y + sinf(ang) * b.rad * 0.85f;
            if (px < 0.0f || px >= screenW || py < 0.0f || py >= screenH) continue;
            bool shine = (p == 1 || p == 2);
            unsigned char cr = b.r, cg = b.g, cb = b.b;
            if (!isUnderwater) HsvToRgb(fmodf(ang * 57.3f + animTime * 45.0f + (float)i * 35.0f, 360.0f), 0.72f, 1.0f, cr, cg, cb);
            ATG::Console::ScreenGlyph sg = { px, py, 0.85f, MakeLitColor(cr, cg, cb, shine ? 1.0f : 0.78f, shine), shine ? '*' : 'o', 0 };
            out.push_back(sg);
        }
    }
}

// 36: ROLLING MARBLES (ELASTIC 2D COLLISIONS)
static void RenderRollingMarbles(BonusStylesState &bs, float screenW, float screenH, int speedMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.65f + (float)speedMode * 0.35f;
    for (size_t i = 0; i < bs.marbles.size(); ++i)
    {
        BonusStylesState::Marble &m = bs.marbles[i];
        m.x += m.vx * sp; m.y += m.vy * sp;
        if (m.x < m.rad + 12.0f) { m.x = m.rad + 12.0f; m.vx = fabsf(m.vx); }
        if (m.x > screenW - m.rad - 12.0f) { m.x = screenW - m.rad - 12.0f; m.vx = -fabsf(m.vx); }
        if (m.y < m.rad + 12.0f) { m.y = m.rad + 12.0f; m.vy = fabsf(m.vy); }
        if (m.y > screenH - m.rad - 12.0f) { m.y = screenH - m.rad - 12.0f; m.vy = -fabsf(m.vy); }
    }
    // Marble-to-marble elastic bounce
    for (size_t i = 0; i < bs.marbles.size(); ++i)
    {
        for (size_t j = i + 1; j < bs.marbles.size(); ++j)
        {
            float dx = bs.marbles[j].x - bs.marbles[i].x, dy = bs.marbles[j].y - bs.marbles[i].y;
            float minD = bs.marbles[i].rad + bs.marbles[j].rad;
            float d2 = dx * dx + dy * dy;
            if (d2 > 1.0f && d2 < minD * minD)
            {
                float tvx = bs.marbles[i].vx; bs.marbles[i].vx = bs.marbles[j].vx; bs.marbles[j].vx = tvx;
                float tvy = bs.marbles[i].vy; bs.marbles[i].vy = bs.marbles[j].vy; bs.marbles[j].vy = tvy;
            }
        }
    }
    for (size_t i = 0; i < bs.marbles.size(); ++i)
    {
        const BonusStylesState::Marble &m = bs.marbles[i];
        for (int dy = -2; dy <= 2; ++dy)
        {
            for (int dx = -2; dx <= 2; ++dx)
            {
                float d = sqrtf((float)(dx * dx + dy * dy));
                if (d > 2.25f) continue;
                bool spec = (dx == -1 && dy == -1);
                float br = spec ? 1.0f : (1.0f - d * 0.28f);
                ATG::Console::ScreenGlyph sg = { m.x + (float)dx * (m.rad * 0.42f), m.y + (float)dy * (m.rad * 0.42f), 0.95f,
                    MakeLitColor(m.r, m.g, m.b, br, spec), spec ? '@' : ((d < 1.3f) ? '#' : 'O'), 0 };
                out.push_back(sg);
            }
        }
    }
}

// 37: LAVA LAMP (METABALLS)
static void RenderLavaLamp(BonusStylesState &bs, float screenW, float screenH, int colorTheme, int speedMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.55f + (float)speedMode * 0.35f;
    for (size_t i = 0; i < bs.blobs.size(); ++i)
    {
        bs.blobs[i].x += bs.blobs[i].vx * sp;
        bs.blobs[i].y += bs.blobs[i].vy * sp;
        if (bs.blobs[i].x < screenW * 0.14f) { bs.blobs[i].x = screenW * 0.14f; bs.blobs[i].vx = fabsf(bs.blobs[i].vx); }
        if (bs.blobs[i].x > screenW * 0.86f) { bs.blobs[i].x = screenW * 0.86f; bs.blobs[i].vx = -fabsf(bs.blobs[i].vx); }
        if (bs.blobs[i].y < 55.0f) { bs.blobs[i].y = 55.0f; bs.blobs[i].vy = fabsf(bs.blobs[i].vy); }
        if (bs.blobs[i].y > screenH - 55.0f) { bs.blobs[i].y = screenH - 55.0f; bs.blobs[i].vy = -fabsf(bs.blobs[i].vy); }
    }
    const int W = 68, H = 28;
    float cw = screenW / (float)W, ch = screenH / (float)H;
    const char *ramp = " .:-=+*#%@";
    for (int r = 0; r < H; ++r)
    {
        float py = (float)r * ch;
        for (int c = 0; c < W; ++c)
        {
            float px = (float)c * cw;
            float sum = 0.0f;
            for (size_t i = 0; i < bs.blobs.size(); ++i)
            {
                float dx = px - bs.blobs[i].x, dy = py - bs.blobs[i].y;
                sum += bs.blobs[i].r2 / (dx * dx + dy * dy + 120.0f);
            }
            if (sum < 0.72f) continue;
            float br = (sum - 0.72f) * 1.15f; if (br > 1.0f) br = 1.0f;
            unsigned char lr, lg, lb;
            if (colorTheme == 0 || colorTheme == 2) HsvToRgb(340.0f + br * 68.0f, 0.92f, 1.0f, lr, lg, lb); // Hot pink -> Orange -> Gold wax
            else { DWORD cs = (DWORD)r; PickTrailColor(colorTheme, cs, lr, lg, lb); }
            ATG::Console::ScreenGlyph sg = { px, py, 1.04f, MakeLitColor(lr, lg, lb, 0.45f + br * 0.55f, br > 0.88f), ramp[ClampInt((int)(br * 9.0f), 1, 9)], 0 };
            out.push_back(sg);
        }
    }
}

// 38: SHIFTING RAINBOWS
static void RenderShiftingRainbows(BonusStylesState &bs, float screenW, float screenH, float animTime, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    RenderRelocatingStars(bs, screenW, screenH, 32, 0.8f, seed, out);
    const int W = 80;
    float cw = screenW / (float)W;
    for (int band = 0; band < 7; ++band)
    {
        unsigned char r, g, b;
        HsvToRgb(fmodf((float)band * 48.0f + animTime * 28.0f, 360.0f), 0.95f, 1.0f, r, g, b);
        for (int c = 0; c < W; ++c)
        {
            float nx = (float)c / (float)W;
            float arcY = screenH * 0.55f - sinf(nx * 3.14159f) * (220.0f + 70.0f * sinf(animTime * 0.6f))
                       + sinf(nx * 6.0f + animTime * 1.5f) * 28.0f
                       + (float)(band - 3) * 26.0f;
            if (arcY < 10.0f || arcY >= screenH - 18.0f) continue;
            ATG::Console::ScreenGlyph sg = { (float)c * cw, arcY, 1.08f, MakeLitColor(r, g, b, 0.92f, band == 3), (band % 2 == 0) ? '=' : '~', 0 };
            out.push_back(sg);
        }
    }
}

// 39: SNOWFLAKE GENERATOR (6-FOLD SYMMETRICAL CRYSTALS)
static void RenderSnowflakes(BonusStylesState &bs, float screenW, float screenH, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    float sp = 0.6f + (float)speedMode * 0.35f;
    for (size_t i = 0; i < bs.flakes.size(); ++i)
    {
        BonusStylesState::Flake &fl = bs.flakes[i];
        fl.x += fl.vx * sp; fl.y += fl.vy * sp; fl.rot += fl.vrot * sp;
        if (fl.y > screenH + 70.0f)
        {
            fl.y = -60.0f;
            fl.x = 60.0f + (float)(NextRand(seed) % (DWORD)(screenW - 120.0f));
            fl.size = 34.0f + (float)(NextRand(seed) % 42U);
            fl.pattern = (int)(NextRand(seed) % 4U);
        }
        if (fl.x < -60.0f) fl.x = screenW + 50.0f;
        if (fl.x > screenW + 60.0f) fl.x = -50.0f;

        // Draw 6 symmetrical crystal arms
        ATG::Console::ScreenGlyph hub = { fl.x, fl.y, 1.05f, 0xFFFFFFFF, '*', 0 };
        out.push_back(hub);
        for (int arm = 0; arm < 6; ++arm)
        {
            float ang = fl.rot + ((float)arm / 6.0f) * 6.283185f;
            for (int step = 1; step <= 3; ++step)
            {
                float d = ((float)step / 3.0f) * fl.size;
                float px = fl.x + cosf(ang) * d, py = fl.y + sinf(ang) * d * 0.85f;
                if (px >= 0.0f && px < screenW && py >= 0.0f && py < screenH)
                {
                    char ch = (step == 3) ? '*' : ((fl.pattern % 2 == 0) ? '+' : 'x');
                    ATG::Console::ScreenGlyph sg = { px, py, 0.88f, MakeLitColor(fl.r, fl.g, fl.b, 0.95f - (float)step * 0.12f, step == 3), ch, 0 };
                    out.push_back(sg);
                }
            }
        }
    }
}

// 40: SPACE VOYAGE (PASSING RINGED PLANETS + CRUISING STARSHIP)
static void RenderSpaceVoyage(BonusStylesState &bs, float screenW, float screenH, float animTime, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    RenderRelocatingStars(bs, screenW, screenH, 55, 1.2f + (float)speedMode * 0.25f, seed, out);
    // Passing Ringed Planet
    float px = screenW + 180.0f - fmodf(animTime * 42.0f, screenW + 420.0f);
    float py = screenH * 0.34f + sinf(animTime * 0.4f) * 70.0f;
    for (int dy = -4; dy <= 4; ++dy)
    {
        for (int dx = -6; dx <= 6; ++dx)
        {
            float d2 = ((float)dx * dx) / 36.0f + ((float)dy * dy) / 16.0f;
            if (d2 <= 1.0f)
            {
                ATG::Console::ScreenGlyph pg = { px + (float)dx * 14.0f, py + (float)dy * 18.0f, 0.95f,
                    MakeLitColor(225, 155, 75, 0.95f - d2 * 0.35f, dx < -2), (dy % 2 == 0) ? '=' : '#', 0 };
                out.push_back(pg);
            }
        }
    }
    // Tilted planetary rings
    for (int k = -11; k <= 11; ++k)
    {
        if (abs(k) < 6) continue;
        ATG::Console::ScreenGlyph rg = { px + (float)k * 14.0f, py + (float)k * 4.0f, 0.90f, 0xFFFFD88A, '~', 0 };
        out.push_back(rg);
    }
    // Exploring Starship cruising across gently
    float sx = screenW * 0.25f + sinf(animTime * 0.5f) * 160.0f;
    float sy = screenH * 0.65f + cosf(animTime * 0.7f) * 90.0f;
    EmitAsciiString(out, sx, sy,        14.0f, 1.15f, 0xFF00F5FF, "   __/==\\__   ");
    EmitAsciiString(out, sx, sy + 24.0f, 14.0f, 1.15f, 0xFFFFFFFF, "<==[======]==>");
    EmitAsciiString(out, sx - 26.0f, sy + 24.0f, 12.0f, 1.00f, 0xFFFF6A00, ((int)(animTime * 8.0f) % 2 == 0) ? "**" : "++");
}

// 41: RETRO NEWS REEL (SCROLLING MULTI-BAND HEADLINES + CLOCK)
static void RenderNewsReel(BonusStylesState &bs, float screenW, float screenH, float animTime, int speedMode, std::vector<ATG::Console::ScreenGlyph> &out)
{
    static const char *kHeadlines[4] = {
        "+++ BREAKING: XBOX 360 HOMEBREW SCENE HITS WARP SPEED WITH 44 LIVE SCREENSAVERS +++  ",
        "+++ WEATHER FORECAST: 100% CHANCE OF 24-BIT COLOR RAIN SLIDING DOWN GLASS +++  ",
        "+++ TECH NEWS: DIRECT SINGLE-PASS ZIP-TO-GOD STREAMING SAVES 7.3 GB PER GAME +++  ",
        "+++ SPORTS: AI PONG CHAMPIONSHIP ENTERS OVERTIME — OUTRUN HIGHWAY CLEAR AHEAD +++  "
    };
    bs.newsScroll += (4.5f + (float)speedMode * 2.5f);
    SYSTEMTIME st; GetLocalTime(&st);
    char clk[32]; _snprintf(clk, sizeof(clk), "[LIVE %02d:%02d:%02d]", (int)st.wHour, (int)st.wMinute, (int)st.wSecond);
    float hdrX = 40.0f + sinf(animTime * 0.4f) * 35.0f;
    EmitAsciiString(out, hdrX, 26.0f + cosf(animTime * 0.3f) * 10.0f, 15.0f, 1.05f, 0xFFFF2424, "LIVE ASCII NEWS NETWORK");
    EmitAsciiString(out, screenW - 280.0f, 26.0f + cosf(animTime * 0.3f) * 10.0f, 14.0f, 0.95f, 0xFFFFD700, clk);

    const D3DCOLOR bandCols[4] = { 0xFF00F5FF, 0xFF39FF14, 0xFFFFB800, 0xFFFF4DA6 };
    for (int b = 0; b < 4; ++b)
    {
        const char *msg = kHeadlines[b];
        int len = (int)strlen(msg);
        float y = 135.0f + (float)b * 135.0f + sinf(animTime * 0.5f + (float)b) * 24.0f;
        float speedF = 1.0f + (float)(b % 2) * 0.35f;
        int charOff = (int)(bs.newsScroll * speedF / 16.0f);
        float subX = fmodf(bs.newsScroll * speedF, 16.0f);
        for (int c = 0; c < 82; ++c)
        {
            char ch = msg[(charOff + c) % len];
            if (ch == ' ') continue;
            ATG::Console::ScreenGlyph sg = { (float)c * 16.0f - subX, y, 1.05f, bandCols[b], ch, 0 };
            out.push_back(sg);
        }
    }
}

// 42: NYAN CAT (DRIFTING + UNDULATING 6-BAND RAINBOW TRAIL!)
static void RenderNyanCat(BonusStylesState &bs, float screenW, float screenH, float animTime, int speedMode, DWORD &seed, std::vector<ATG::Console::ScreenGlyph> &out)
{
    RenderRelocatingStars(bs, screenW, screenH, 50, 1.1f, seed, out);
    float sp = 0.65f + (float)speedMode * 0.35f;
    bs.nyanX += bs.nyanVx * sp;
    bs.nyanY += bs.nyanVy * sp;
    if (bs.nyanX < 340.0f) { bs.nyanX = 340.0f; bs.nyanVx = fabsf(bs.nyanVx); }
    if (bs.nyanX > screenW - 220.0f) { bs.nyanX = screenW - 220.0f; bs.nyanVx = -fabsf(bs.nyanVx); }
    if (bs.nyanY < 130.0f) { bs.nyanY = 130.0f; bs.nyanVy = fabsf(bs.nyanVy); }
    if (bs.nyanY > screenH - 180.0f) { bs.nyanY = screenH - 180.0f; bs.nyanVy = -fabsf(bs.nyanVy); }

    // 6-band undulating rainbow trail behind Nyan Cat
    const D3DCOLOR rCols[6] = { 0xFFFF2424, 0xFFFF8800, 0xFFFFEE00, 0xFF39FF14, 0xFF2EA8FF, 0xFFB84DFF };
    for (int seg = 1; seg <= 26; ++seg)
    {
        float rx = bs.nyanX - (float)seg * 16.0f;
        if (rx < -16.0f) break;
        float wave = sinf(animTime * 6.0f - (float)seg * 0.55f) * 14.0f;
        for (int b = 0; b < 6; ++b)
        {
            ATG::Console::ScreenGlyph sg = { rx, bs.nyanY + (float)(b - 2) * 16.0f + wave, 0.96f, rCols[b], '=', 0 };
            out.push_back(sg);
        }
    }

    // Pop-Tart Nyan Cat sprite (animated paws!)
    bool pawFrame = (((int)(animTime * 8.0f)) % 2 == 0);
    float cx = bs.nyanX, cy = bs.nyanY - 38.0f;
    EmitAsciiString(out, cx, cy,        14.0f, 1.05f, 0xFFFF99CC, "+--------+  /\\_/\\ ");
    EmitAsciiString(out, cx, cy + 22.0f, 14.0f, 1.05f, 0xFFFF4DA6, "|.*..*..*| ( ^.^ )");
    EmitAsciiString(out, cx, cy + 44.0f, 14.0f, 1.05f, 0xFFFF99CC, "|..*..*..|=(  w  )");
    EmitAsciiString(out, cx, cy + 66.0f, 14.0f, 1.05f, 0xFFD8D8D8, pawFrame ? " u   u   u   u    " : "  u   u   u   u   ");
}

#endif
