#include "ui.h"
#include "sprite.h"
#include "view.h"

void InitUI(void)
{
  SetBackground(BG);
  ClearScreen();
  SetFont("Geneva");
}

// close a modal's screen presence: erase its rect to the app background
// and leave the background state there (DrawWindow sets WIN_BG and every
// later ClearScreen would otherwise flood gray)
/*
The shared list kit: every row list — menus, checklists, the creation
rail, the pickers — draws and navigates through these, so cursor, check,
truncation, and scrollbar can't drift apart per view (the widget-core
consolidation; design.md "UI Architecture").
*/

// One cursor sprite serves every list: lists are modal or exclusive, so
// only one cursor is ever visible, and each view places it on activate.
#define listCursorTile 512
static SpriteDef listCursorDef = { SpriteSize8x8, 0, 0, 1, {listCursorTile} };
static u32 listCursor;
static bool listCursorMade = false;

void PlaceListCursor(i16 x, i16 y)
{
  if (!listCursorMade) {
    listCursor = NewSprite(&listCursorDef);
    listCursorMade = true;
  }
  PlaceSprite(listCursor, x, y);
}

void ShowListCursor(void)
{
  if (!listCursorMade) {
    listCursor = NewSprite(&listCursorDef);
    listCursorMade = true;
  }
  ShowSprite(listCursor);
}

void HideListCursor(void)
{
  if (listCursorMade) HideSprite(listCursor);
}

// print s, truncated with "..." when wider than maxW
void PrintTruncated(char *s, i16 maxW)
{
  if ((i16)TextWidth(s) <= maxW) {
    Print(s);
    return;
  }
  char buf[40];
  i16 dots = (i16)TextWidth("...");
  u32 n = 0;
  while (s[n] && n < sizeof(buf) - 4) {
    buf[n] = s[n];
    buf[n + 1] = 0;
    if ((i16)TextWidth(buf) + dots > maxW) break;
    n++;
  }
  buf[n] = 0;
  *StrCat(buf, "...") = 0;  // StrCat doesn't terminate; it returns the end
  Print(buf);
}

// the scrollbar inside `bar`: dark track, light thumb sized to the
// visible fraction
void DrawListScrollbar(Rect *bar, u32 num, u32 maxVisible, u32 offset)
{
  FillRect(bar, BLACK);
  Rect track;
  SetRect(&track, bar->left + 1, bar->top + 1, bar->left + 2, bar->bottom - 1);
  i16 trackH = track.bottom - track.top;
  i16 thumbH = Max(1, trackH * (i16)maxVisible / (i16)num);
  i16 maxOff = num - maxVisible;
  i16 thumbTop = track.top + (trackH - thumbH) * (i16)offset / maxOff;
  Rect thumb;
  SetRect(&thumb, track.left, thumbTop, track.right, thumbTop + thumbH);
  FillRect(&thumb, LT_GRAY);
}

/*
One list row: an optional check hanging in the gutter (11px left of the
label), the label truncated to the space remaining before the
right-aligned dimmed detail. `dim` grays the label (done, disabled).
*/
void DrawListRow(i16 labelX, i16 rightX, i16 baseline, char *label,
    char *detail, bool dim, bool checked)
{
  if (checked) DrawCheckMark(labelX - 11, baseline);
  i16 labelEnd = rightX;
  if (detail) {
    i16 dw = (i16)TextWidth(detail);
    SetColor(GRAY);
    MoveTo(rightX - dw, baseline);
    Print(detail);
    labelEnd -= dw + 10;
  }
  SetColor(dim ? GRAY : BLACK);
  MoveTo(labelX, baseline);
  PrintTruncated(label, (i16)(labelEnd - labelX));
}

// the small checkmark, drawn hanging from a text baseline — checklists,
// the creation rail; one shape so every list matches
void DrawCheckMark(i16 x, i16 baseline)
{
  SetColor(BLACK);
  MoveTo(x, baseline - 4);
  LineTo(x + 2, baseline - 1);
  LineTo(x + 6, baseline - 8);
}

void DismissDialog(Rect *bounds)
{
  SetBackground(BG);
  EraseRect(bounds);
}

void DrawWindow(Rect *bounds)
{
  Rect r = *bounds;
  SetColor(RGB(48,48,48));
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  SetColor(RGB(90,90,90));
  FrameRect(&r);
  InsetRect(&r, 1, 1);
  SetBackground(WIN_BG);
  EraseRect(&r);
}

// The classic beveled button: rounded corners, highlight/shadow bevel that
// inverts when pressed, dark gray face. The caller draws the label (white,
// centered, nudged up 1px when pressed).
static void DrawButtonUp(Rect *bounds)
{
  Rect r = *bounds;
  SetColor(RGB(48, 48, 48));
  MoveTo(r.left, r.bottom-3);
  LineTo(r.left, r.top+2);
  LineTo(r.left+2, r.top);
  LineTo(r.right-3, r.top);
  LineTo(r.right-1, r.top+2);
  LineTo(r.right-1, r.bottom-3);
  SetColor(BLACK);
  LineTo(r.right-3, r.bottom-1);
  LineTo(r.left+2, r.bottom-1);
  InsetRect(&r, 1, 1);
  SetColor(RGB(128, 128, 128));
  MoveTo(r.left, r.bottom-2);
  LineTo(r.left, r.top+1);
  LineTo(r.left+1, r.top);
  LineTo(r.right-2, r.top);
  SetColor(RGB(48, 48, 48));
  LineTo(r.right-1, r.top+1);
  LineTo(r.right-1, r.bottom-2);
  LineTo(r.right-2, r.bottom-1);
  LineTo(r.left, r.bottom-1);
  InsetRect(&r, 1, 1);
  FillRect(&r, RGB(90, 90, 90));
}

static void DrawButtonDown(Rect *bounds)
{
  Rect r = *bounds;
  InsetRect(&r, 2, 2);
  FillRect(&r, RGB(90,90,90));
  InsetRect(&r, -2, -2);

  SetColor(BLACK);
  MoveTo(r.left, r.bottom-3);
  LineTo(r.left, r.top+2);
  LineTo(r.left+2, r.top);
  LineTo(r.right-3, r.top);

  SetColor(RGB(48,48,48));
  MoveTo(r.left+1, r.bottom-2);
  LineTo(r.left+1, r.top+2);
  LineTo(r.left+2, r.top+2);
  LineTo(r.left+2, r.top+1);
  LineTo(r.right-2, r.top+1);
  LineTo(r.right-1, r.top+2);
  LineTo(r.right-1, r.bottom-3);
  LineTo(r.right-3, r.bottom-1);
  LineTo(r.left+2, r.bottom-1);
  LineTo(r.left+2, r.bottom-2);

  SetColor(RGB(128,128,128));
  MoveTo(r.right-2, r.top+2);
  LineTo(r.right-2, r.bottom-3);
  LineTo(r.right-3, r.bottom-2);
  LineTo(r.left+3, r.bottom-2);
}

void DrawButtonFrame(Rect *bounds, bool pressed)
{
  if (pressed) {
    DrawButtonDown(bounds);
  } else {
    DrawButtonUp(bounds);
  }
}

// A checkbox: a framed square with an X when checked
void DrawCheckbox(Rect *box, bool on)
{
  SetColor(BLACK);
  FrameRect(box);
  if (on) {
    MoveTo(box->left + 1, box->top + 1); LineTo(box->right - 2, box->bottom - 2);
    MoveTo(box->right - 2, box->top + 1); LineTo(box->left + 1, box->bottom - 2);
  }
}

// A button's selection ring: drawn black to select, or repainted in the
// surrounding background color (modal or page) to unselect — so selection
// changes touch only the ring's pixels.
void DrawButtonSelect(Rect *bounds, bool selected, u16 bg)
{
  Rect ring = *bounds;
  InsetRect(&ring, -3, -3);
  SetColor(selected ? BLACK : bg);
  PenSize(1, 2);
  FrameRoundRect(&ring, 6, 6);
  PenSize(1, 1);
}

// The height a dialog title bar occupies below the top border.
i16 DialogTitleHeight(void)
{
  return LineHeight() + 3;
}

// A centered title bar across the top interior of a dialog window, styled like
// the page title bar: dark gray fill, white text, a divider line below.
void DrawDialogTitle(Rect *bounds, char *title)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect bar;
  SetRect(&bar, bounds->left + 3, bounds->top + 3,
      bounds->right - 3, bounds->top + 3 + DialogTitleHeight());
  FillRect(&bar, DK_GRAY);

  PenSize(1, 1);
  SetColor(RGB(56, 64, 56));
  MoveTo(bar.left, bar.bottom - 1);
  LineTo(bar.right - 1, bar.bottom - 1);

  SetColor(WHITE);
  MoveTo((bar.left + bar.right)/2 - (i16)TextWidth(title)/2, bar.top + info.ascent);
  Print(title);
}

#define alertMaxW 200

// Alert wraps: the text breaks greedily at word boundaries against the
// maximum width, so a long rules reminder never runs off screen
void Alert(char *text)
{
  FontInfo info;
  GetFontInfo(&info);

  // split a local copy into lines with NULs at the break points
  char buf[256];
  u32 len = 0;
  for (char *s = text; *s && len < sizeof(buf) - 1; s++) buf[len++] = *s;
  buf[len] = 0;

  char *lines[8];
  u32 numLines = 0;
  char *lineStart = buf;
  char *lastSpace = nil;
  for (char *s = buf; numLines < 7; s++) {
    if (*s == ' ') lastSpace = s;
    bool end = *s == 0;
    bool brk = *s == '\n';
    if (!end && !brk) {
      char saved = s[1];
      s[1] = 0;
      bool over = TextWidth(lineStart) > alertMaxW;
      s[1] = saved;
      if (over && lastSpace && lastSpace > lineStart) {
        *lastSpace = 0;
        lines[numLines++] = lineStart;
        lineStart = lastSpace + 1;
        lastSpace = nil;
        continue;
      }
    }
    if (brk) *s = 0;
    if (end || brk) {
      lines[numLines++] = lineStart;
      if (end) break;
      lineStart = s + 1;
      lastSpace = nil;
    }
  }

  i16 textW = 0;
  for (u32 i = 0; i < numLines; i++) {
    textW = Max(textW, (i16)TextWidth(lines[i]));
  }
  i16 lh = LineHeight();
  i16 width = textW + 16;
  i16 height = (i16)(numLines*lh + 16);

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left+width;
  bounds.bottom = bounds.top+height;

  // an alert draws outside the run stack, so a just-closed modal's hole
  // (repaint coalesces into the next UpdateScreen — view.c Run) would
  // still be on screen beneath it: a leaf action's menus. Flush first so
  // the alert appears alone.
  UpdateScreen();

  DrawWindow(&bounds);
  for (u32 i = 0; i < numLines; i++) {
    i16 baseline = (i16)(bounds.top + 8 + (i16)i*lh + info.ascent);
    SetColor(BLACK);
    MoveTo(bounds.left + 8, baseline);
    Print(lines[i]);
  }

  WaitForInput();
  InvalRect(&bounds);
}