#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Small drawing layer, so the screens in ui.c do not depend on the 3DS GPU code. */
typedef enum { SCREEN_TOP, SCREEN_BOTTOM } Screen; /* 400x240 and 320x240 */

#define RGB(r, g, b) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | 0xFF000000u)

bool drawInit(void);
void drawExit(void);
void drawFrameBegin(void);
void drawFrameEnd(void);
void drawScreen(Screen s, uint32_t background);
void drawRect(float x, float y, float w, float h, uint32_t color);
void drawCircle(float x, float y, float radius, uint32_t color); /* x, y is the center */
void drawLine(float x0, float y0, float x1, float y1, float thickness, uint32_t color);
void drawText(float x, float y, float scale, uint32_t color, const char *text); /* line height is 30 * scale */
float drawCharWidth(uint32_t codePoint, float scale);

/* Icons come in numbered sheets that share one running index. */
bool drawAddIconSheet(const void *data, size_t size);
int drawIconCount(void);
bool drawIcon(int index, float x, float y, float scale); /* false if there is no such icon */
