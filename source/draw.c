#include "draw.h"
#include <3ds.h>
#include <citro2d.h>

#define MAX_SHEETS 8

static C3D_RenderTarget *targets[2];
static C2D_TextBuf textBuf;
static C2D_SpriteSheet sheets[MAX_SHEETS];
static int sheetCount;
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
    for (int i = 0; i < sheetCount; i++) C2D_SpriteSheetFree(sheets[i]);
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

bool drawAddIconSheet(const void *data, size_t size) {
    if (sheetCount == MAX_SHEETS) return false;
    C2D_SpriteSheet s = C2D_SpriteSheetLoadFromMem(data, size);
    if (!s) return false;
    if (!C2D_SpriteSheetCount(s)) {
        C2D_SpriteSheetFree(s);
        return false;
    }
    C3D_TexSetFilter(C2D_SpriteSheetGetImage(s, 0).tex, GPU_LINEAR, GPU_LINEAR);
    sheets[sheetCount++] = s;
    return true;
}

int drawIconCount(void) {
    int n = 0;
    for (int i = 0; i < sheetCount; i++) n += (int)C2D_SpriteSheetCount(sheets[i]);
    return n;
}

bool drawIcon(int index, float x, float y, float scale) {
    if (index < 0) return false;
    for (int i = 0; i < sheetCount; i++) {
        int n = (int)C2D_SpriteSheetCount(sheets[i]);
        if (index < n) return C2D_DrawImageAt(C2D_SpriteSheetGetImage(sheets[i], index), x, y, 0.5f, NULL, scale, scale);
        index -= n;
    }
    return false;
}
