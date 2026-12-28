#include "draw.h"
#include <3ds.h>
#include <citro2d.h>

static C3D_RenderTarget *targets[2];
static C2D_TextBuf textBuf;
static bool c3d, c2d;

bool drawInit(void) {
    c3d = C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    c2d = c3d && C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    if (!c2d) return false;
    C2D_Prepare();
    targets[SCREEN_TOP] = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    targets[SCREEN_BOTTOM] = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(4096);
    return targets[0] && targets[1] && textBuf;
}

void drawExit(void) {
    if (textBuf) C2D_TextBufDelete(textBuf);
    if (c2d) C2D_Fini();
    if (c3d) C3D_Fini();
}

void drawFrameBegin(void) {
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TextBufClear(textBuf);
}

void drawFrameEnd(void) { C3D_FrameEnd(0); }

void drawScreen(Screen s, uint32_t background) {
    C2D_TargetClear(targets[s], background);
    C2D_SceneBegin(targets[s]);
}

void drawRect(float x, float y, float w, float h, uint32_t color) { C2D_DrawRectSolid(x, y, 0.5f, w, h, color); }

void drawCircle(float x, float y, float radius, uint32_t color) { C2D_DrawCircleSolid(x, y, 0.5f, radius, color); }

void drawLine(float x0, float y0, float x1, float y1, float thickness, uint32_t color) {
    C2D_DrawLine(x0, y0, color, x1, y1, color, thickness, 0.5f);
}

void drawText(float x, float y, float scale, uint32_t color, const char *text) {
    C2D_Text t;
    C2D_TextParse(&t, textBuf, text);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, C2D_WithColor, x, y, 0.5f, scale, scale, color);
}

float drawCharWidth(uint32_t codePoint, float scale) {
    charWidthInfo_s *w = C2D_FontGetCharWidthInfo(NULL, C2D_FontGlyphIndexFromCodePoint(NULL, codePoint));
    return w->charWidth * scale * 30.0f / C2D_FontGetInfo(NULL)->tglp->cellHeight;
}
