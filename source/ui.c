// DSi Open Camera - UI toolkit implementation (own drawing code)
#include "ui.h"
#include "font8x8.h"

static int g_bgMain = 0;
static int g_bgSub = 0;
static u16 *g_fb = NULL;
static u16 *g_fbPreview = NULL;
static int g_frame = 0;
static char g_toast[64] = {0};
static int g_toastUntil = 0;

void uiInit(void)
{
    // Top screen (main engine): full-size live preview / large photo view
    vramSetBankA(VRAM_A_MAIN_BG);
    videoSetMode(MODE_5_2D);
    g_bgMain = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 1, 0);
    g_fbPreview = (u16 *)bgGetGfxPtr(g_bgMain);

    // Bottom screen (sub engine): touch UI
    vramSetBankC(VRAM_C_SUB_BG_0x06200000);
    videoSetModeSub(MODE_5_2D);
    g_bgSub = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 1, 0);
    g_fb = (u16 *)bgGetGfxPtr(g_bgSub);

    uiFillRect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
    uiFillTop(0, 0, SCREEN_W, SCREEN_H, COL_BG);
}

static void fillRectOn(u16 *fb, int x, int y, int w, int h, u16 col)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    if (w <= 0 || h <= 0) return;
    u16 *dst = fb + y * SCREEN_W + x;
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) dst[i] = col;
        dst += SCREEN_W;
    }
}

void uiFillTop(int x, int y, int w, int h, u16 col)
{
    fillRectOn(g_fbPreview, x, y, w, h, col);
}

u16 *uiFramebuffer(void) { return g_fb; }
u16 *uiTopFramebuffer(void) { return g_fbPreview; }
void uiBeginFrame(void) { g_frame++; }

void uiEndFrame(void)
{
    swiWaitForVBlank();
}

// ---------- primitives ----------

void uiFillRect(int x, int y, int w, int h, u16 col)
{
    fillRectOn(g_fb, x, y, w, h, col);
}

void uiDrawRect(int x, int y, int w, int h, u16 col)
{
    uiFillRect(x, y, w, 1, col);
    uiFillRect(x, y + h - 1, w, 1, col);
    uiFillRect(x, y, 1, h, col);
    uiFillRect(x + w - 1, y, 1, h, col);
}

void uiRoundRect(int x, int y, int w, int h, int r, u16 col, bool filled)
{
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (filled) {
        uiFillRect(x + r, y, w - 2 * r, h, col);
        uiFillRect(x, y + r, w, h - 2 * r, col);
        // corners
        for (int j = 0; j < r; j++) {
            int span = r - (int)(sqrtf((float)(r * r - (r - 1 - j) * (r - 1 - j))) + 0.5f);
            uiFillRect(x + r - span, y + r - 1 - j, 2 * span, 1, col);
            uiFillRect(x + r - span, y + h - r + j, 2 * span, 1, col);
        }
    } else {
        uiFillRect(x + r, y, w - 2 * r, 1, col);
        uiFillRect(x + r, y + h - 1, w - 2 * r, 1, col);
        uiFillRect(x, y + r, 1, h - 2 * r, col);
        uiFillRect(x + w - 1, y + r, 1, h - 2 * r, col);
    }
}

void uiCircle(int cx, int cy, int r, u16 col, bool filled)
{
    for (int dy = -r; dy <= r; dy++) {
        int dx = (int)(sqrtf((float)(r * r - dy * dy)) + 0.5f);
        if (filled) uiFillRect(cx - dx, cy + dy, 2 * dx + 1, 1, col);
        else { uiFillRect(cx - dx, cy + dy, 1, 1, col); uiFillRect(cx + dx, cy + dy, 1, 1, col); }
    }
}

// ---------- text ----------

int uiTextWidth(const char *s, int scale)
{
    return (int)strlen(s) * 8 * scale;
}

void uiText(int x, int y, const char *s, u16 col, int scale)
{
    if (scale < 1) scale = 1;
    for (int c = 0; s[c]; c++) {
        unsigned char ch = (unsigned char)s[c];
        if (ch < 32 || ch > 126) ch = '?';
        const uint8_t *glyph = (const uint8_t *)font8x8_basic[ch];
        for (int gy = 0; gy < 8; gy++) {
            uint8_t row = glyph[gy];
            for (int gx = 0; gx < 8; gx++) {
                if (row & (1 << gx)) {
                    uiFillRect(x + gx * scale, y + gy * scale, scale, scale, col);
                }
            }
        }
        x += 8 * scale;
    }
}

void uiTextCentered(int cx, int y, const char *s, u16 col, int scale)
{
    uiText(cx - uiTextWidth(s, scale) / 2, y, s, col, scale);
}

// ---------- widgets ----------

static const char *kTabNames[MODE_COUNT] = { "FOTO", "VIDEO", "ALBUM" };

void uiTopBar(AppMode active)
{
    uiFillRect(0, 0, SCREEN_W, TOPBAR_H, COL_PANEL);
    uiFillRect(0, TOPBAR_H - 1, SCREEN_W, 1, COL_PANEL_HI);
    uiText(8, 9, "DSi Open Camera", COL_MUTED, 1);

    // three tabs, centered as a group
    int tabW = 62, gap = 6;
    int total = MODE_COUNT * tabW + (MODE_COUNT - 1) * gap;
    int x = (SCREEN_W - total) / 2;
    // shift group left a bit so it does not collide with the title on small screens
    if (x < 96) x = 96;
    for (int i = 0; i < MODE_COUNT; i++) {
        u16 col = (i == active) ? COL_ACCENT : COL_PANEL;
        u16 txt = (i == active) ? COL_BG : COL_MUTED;
        uiRoundRect(x, 4, tabW, TOPBAR_H - 8, 6, col, true);
        uiTextCentered(x + tabW / 2, 10, kTabNames[i], txt, 1);
        x += tabW + gap;
    }
}

void uiBottomBar(bool recording)
{
    int y0 = SCREEN_H - BOTTOMBAR_H;
    uiFillRect(0, y0, SCREEN_W, BOTTOMBAR_H, COL_PANEL);
    uiFillRect(0, y0, SCREEN_W, 1, COL_PANEL_HI);

    // left: camera switch (two arrows in a rounded square)
    int bx = 14, by = y0 + 8, bs = 24;
    uiRoundRect(bx, by, bs, bs, 6, COL_PANEL_HI, true);
    // draw a simple "swap" glyph: two horizontal arrows
    uiFillRect(bx + 5, by + 7, 14, 2, COL_TEXT);
    uiFillRect(bx + 16, by + 5, 3, 2, COL_TEXT); uiFillRect(bx + 16, by + 7, 2, 2, COL_TEXT); uiFillRect(bx + 17, by + 8, 2, 1, COL_TEXT);
    uiFillRect(bx + 5, by + 15, 14, 2, COL_TEXT);
    uiFillRect(bx + 4, by + 13, 3, 2, COL_TEXT); uiFillRect(bx + 4, by + 15, 2, 2, COL_TEXT); uiFillRect(bx + 5, by + 16, 2, 1, COL_TEXT);

    // center: shutter / record button
    int cx = SCREEN_W / 2, cy = y0 + BOTTOMBAR_H / 2;
    if (recording) {
        uiCircle(cx, cy, 14, COL_DANGER, false);
        uiRoundRect(cx - 5, cy - 5, 10, 10, 2, COL_DANGER, true);
    } else {
        uiCircle(cx, cy, 14, COL_SHUTTER, false);
        uiCircle(cx, cy, 10, COL_ACCENT, true);
    }

    // right: filter button (droplet-ish diamond)
    int fx = SCREEN_W - 14 - 24, fy = y0 + 8;
    uiRoundRect(fx, fy, bs, bs, 6, COL_PANEL_HI, true);
    int mx = fx + 12, my = fy + 12;
    for (int i = 0; i < 6; i++) {
        uiFillRect(mx - (6 - i), my - i, 2 * (6 - i) + 1, 1, COL_TEXT);
    }
    uiFillRect(mx - 2, my + 6, 5, 2, COL_TEXT);
}

void uiToast(const char *msg)
{
    strncpy(g_toast, msg, sizeof(g_toast) - 1);
    g_toast[sizeof(g_toast) - 1] = 0;
    g_toastUntil = g_frame + 90; // ~1.5s
}

// toast is drawn by the caller (needs to be over content); helper draws it now
void uiDrawToast(void)
{
    if (g_frame >= g_toastUntil || g_toast[0] == 0) return;
    int w = uiTextWidth(g_toast, 1) + 16;
    int x = (SCREEN_W - w) / 2;
    int y = SCREEN_H - BOTTOMBAR_H - 22;
    uiRoundRect(x, y, w, 16, 8, COL_PANEL, true);
    uiDrawRect(x, y, w, 16, COL_PANEL_HI);
    uiTextCentered(SCREEN_W / 2, y + 4, g_toast, COL_TEXT, 1);
}

void uiFlash(void)
{
    uiFillRect(0, 0, SCREEN_W, SCREEN_H, COL_SHUTTER);
}

bool uiHit(int x, int y, int w, int h, touchPosition *t)
{
    return t->px >= x && t->px < x + w && t->py >= y && t->py < y + h;
}
