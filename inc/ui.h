#pragma once
#include "kit.h"

#define BG          RGB(128,184,128)
#define WIN_BG      RGB(200,200,200)

void InitUI(void);
void DrawWindow(Rect *bounds);
void Alert(char *text);
