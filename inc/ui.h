#pragma once
#include "kit.h"

#define BG          RGB(128,184,128)
#define WIN_BG      RGB(200,200,200)

void InitUI(void);
void DrawWindow(Rect *bounds);
void DrawButtonFrame(Rect *bounds, bool pressed);
void DrawCheckbox(Rect *box, bool on);
void DrawButtonSelect(Rect *bounds, bool selected, u16 bg);
void DrawDialogTitle(Rect *bounds, char *title);
i16 DialogTitleHeight(void);
void Alert(char *text);
