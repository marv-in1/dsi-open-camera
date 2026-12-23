// DSi Open Camera - UI toolkit (dark theme, touch widgets)
#ifndef UI_H
#define UI_H

#include "app.h"

// App modes (top-bar tabs)
typedef enum {
    MODE_CAMERA = 0,
    MODE_VIDEO  = 1,
    MODE_ALBUM  = 2,
    MODE_COUNT
} AppMode;

void uiInit(void);
u16 *uiFramebuffer(void);          // 256x192 RGB565, bottom (touch) screen - the UI
u16 *uiTopFramebuffer(void);       // 256x192 RGB565, top screen - large live preview
void uiBeginFrame(void);          // marks frame start (for animations)
void uiEndFrame(void);            // vsync + page handling

// primitives
void uiFillRect(int x, int y, int w, int h, u16 col);
void uiDrawRect(int x, int y, int w, int h, u16 col);
void uiRoundRect(int x, int y, int w, int h, int r, u16 col, bool filled);
void uiCircle(int cx, int cy, int r, u16 col, bool filled);
void uiText(int x, int y, const char *s, u16 col, int scale);
void uiTextCentered(int cx, int y, const char *s, u16 col, int scale);
int  uiTextWidth(const char *s, int scale);

// widgets
void uiTopBar(AppMode active);
void uiBottomBar(bool recording);
void uiFillTop(int x, int y, int w, int h, u16 col); // fill on the top screen
void uiToast(const char *msg);    // transient message, bottom-center above bar
void uiDrawToast(void);           // draw pending toast (call after content)
void uiFlash(void);               // white flash (shutter feedback)

// simple button hit-test helper
bool uiHit(int x, int y, int w, int h, touchPosition *t);

#endif // UI_H
