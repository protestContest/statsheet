#pragma once
#include "kit.h"

#define BG          RGB(128,184,128)
#define WIN_BG      RGB(200,200,200)

void InitUI(void);
void DrawWindow(Rect *bounds);
void DismissDialog(Rect *bounds);

// the shared list kit (ui.c): one cursor sprite, one truncation, one
// scrollbar, one row renderer for every row list
void PlaceListCursor(i16 x, i16 y);
void ShowListCursor(void);
void HideListCursor(void);
void PrintTruncated(char *s, i16 maxW);
void DrawListScrollbar(Rect *bar, u32 num, u32 maxVisible, u32 offset);
void DrawListRow(i16 labelX, i16 rightX, i16 baseline, char *label,
    char *detail, bool dim, bool checked);
void DrawCheckMark(i16 x, i16 baseline);  // the shared list checkmark  // erase a closed modal to the app background
void DrawButtonFrame(Rect *bounds, bool pressed);
void DrawCheckbox(Rect *box, bool on);
void DrawButtonSelect(Rect *bounds, bool selected, u16 bg);
void DrawDialogTitle(Rect *bounds, char *title);
i16 DialogTitleHeight(void);
void Alert(char *text);
