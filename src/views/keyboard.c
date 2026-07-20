#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

/*
The keyboard dialog (design.md "UI Architecture"): short text entry over a
QWERTY grid, one case at a time. SHIFT (or [Select]) toggles the case and
redraws the letters; DEL (or [B]) backspaces — [B] on empty text cancels;
DONE (or [Start]) accepts with at least one character. Redraws are
targeted: moving repaints two keys, typing repaints the text line, a case
flip repaints the letter keys.
*/

#define windowPad 8
#define cellW     14
// a key box encloses the full glyph span: 1px frame + 1px pad above the
// ascent, 1px pad + 1px frame below the descent, then a 1px inter-row
// gap — the frame's bottom line clears the descenders, it doesn't sit on
// the baseline (FrameRect draws inside its rect)
#define cellH     (LineHeight() + 5)
#define keyPad    2

// special key codes (negative so positives read as characters)
enum { KEY_DEL = -1, KEY_SHIFT = -2, KEY_SPACE = -3, KEY_DONE = -4 };

typedef struct {
  i16 code;     // a character (uppercase base) or a KEY_* special
  i16 x, w;     // cell position and width within the grid
} Key;

typedef struct {
  Key *keys;
  i16 num;
} KeyRow;

// QWERTY: three letter rows (DEL closing the bottom one), then the
// specials row. Built once at first run.
static Key row0[10], row1[10], row2[9], row3[8], row4[3];
static KeyRow rows[] = {
  {row0, 10}, {row1, 10}, {row2, 9}, {row3, 8}, {row4, 3},
};
#define NUM_ROWS ((i16)ArrayCount(rows))
static bool built = false;

typedef struct {
  View asView;
  char *title;
  char *text;      // caller's buffer, NUL-kept
  u32 len;
  u32 maxLen;
  i16 row, col;
  bool lower;      // SHIFT state; auto-shifts: upper while empty (names
                   // lead upper), lower after the first character
  bool accepted;
} Keyboard;

static void BuildRow(Key *keys, char *chars, i16 x)
{
  for (i16 i = 0; chars[i]; i++) {
    keys[i].code = chars[i];
    keys[i].x = x;
    keys[i].w = cellW;
    x += cellW;
  }
}

static void BuildRows(void)
{
  if (built) return;
  built = true;
  BuildRow(row0, "1234567890", 0);
  BuildRow(row1, "QWERTYUIOP", 0);
  BuildRow(row2, "ASDFGHJKL", cellW/2);
  BuildRow(row3, "ZXCVBNM", cellW);
  // DEL closes the Z row, where backspace lives on a keyboard
  row3[7].code = KEY_DEL;
  row3[7].x = cellW + 7*cellW + 2;
  row3[7].w = 30;
  // the specials row: SHIFT, SPACE, DONE
  row4[0].code = KEY_SHIFT; row4[0].x = 0;           row4[0].w = 40;
  row4[1].code = KEY_SPACE; row4[1].x = 44;          row4[1].w = 52;
  row4[2].code = KEY_DONE;  row4[2].x = 100;         row4[2].w = 40;
}

static i16 GridTop(Keyboard *k)
{
  return k->asView.bounds.top + windowPad + 2*LineHeight() + 4;
}

static Rect KeyRect(Keyboard *k, i16 r, i16 c)
{
  Key *key = &rows[r].keys[c];
  i16 x = k->asView.bounds.left + windowPad + key->x;
  i16 y = GridTop(k) + r*cellH;
  Rect rect = { x, y, (i16)(x + key->w - 2), (i16)(y + cellH - 1) };
  return rect;
}

static char *KeyLabel(Keyboard *k, i16 code, char *buf)
{
  switch (code) {
  case KEY_DEL:   return "DEL";
  case KEY_SHIFT: return "SHIFT";
  case KEY_SPACE: return "SPACE";
  case KEY_DONE:  return "DONE";
  }
  buf[0] = (char)code;
  if (k->lower && code >= 'A' && code <= 'Z') buf[0] = (char)(code + 32);
  buf[1] = 0;
  return buf;
}

static Rect TextRect(Keyboard *k)
{
  Rect *b = &k->asView.bounds;
  // +2 below the line so descender rows erase with the rest
  Rect rect = { (i16)(b->left + windowPad), (i16)(b->top + windowPad + LineHeight()),
                (i16)(b->right - windowPad), (i16)(b->top + windowPad + 2*LineHeight() + 2) };
  return rect;
}

static void DrawKey(Keyboard *k, i16 r, i16 c)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect rect = KeyRect(k, r, c);
  FillRect(&rect, WIN_BG);
  char buf[2];
  char *label = KeyLabel(k, rows[r].keys[c].code, buf);
  SetColor(BLACK);
  // centered in the cell, baseline placed so ascent+descent sit inside
  i16 tw = (i16)TextWidth(label);
  MoveTo(rect.left + (rect.right - rect.left - tw)/2,
      rect.top + keyPad + info.ascent);
  Print(label);
  if (r == k->row && c == k->col) {
    SetColor(BLACK);
    FrameRect(&rect);
  }
}

static void DrawText(Keyboard *k)
{
  FontInfo info;
  GetFontInfo(&info);
  Rect rect = TextRect(k);
  FillRect(&rect, WIN_BG);
  SetColor(BLACK);
  MoveTo(rect.left, rect.top + info.ascent);
  Print(k->text);
  if (k->len < k->maxLen) Print("_");
}

static void DrawKeyboard(View *view)
{
  Keyboard *k = (Keyboard*)view;
  Rect *b = &view->bounds;
  FontInfo info;
  GetFontInfo(&info);
  DrawWindow(b);

  SetColor(BLACK);
  MoveTo(b->left + windowPad, b->top + windowPad + info.ascent);
  Print(k->title);

  DrawText(k);
  for (i16 r = 0; r < NUM_ROWS; r++) {
    for (i16 c = 0; c < rows[r].num; c++) DrawKey(k, r, c);
  }
}

static void RedrawLetters(Keyboard *k)
{
  for (i16 r = 0; r < NUM_ROWS; r++) {
    for (i16 c = 0; c < rows[r].num; c++) {
      i16 code = rows[r].keys[c].code;
      if (code >= 'A' && code <= 'Z') DrawKey(k, r, c);
    }
  }
}

static void MoveCursorTo(Keyboard *k, i16 row, i16 col)
{
  i16 oldRow = k->row, oldCol = k->col;
  if (col < 0) col = rows[row].num - 1;
  if (col >= rows[row].num) col = 0;
  k->row = row;
  k->col = col;
  DrawKey(k, oldRow, oldCol);
  DrawKey(k, row, col);
}

static void Backspace(Keyboard *k)
{
  if (k->len == 0) return;
  k->text[--k->len] = 0;
  DrawText(k);
  if (k->len == 0 && k->lower) {
    k->lower = false;
    RedrawLetters(k);
  }
}

static void PressKey(Keyboard *k)
{
  i16 code = rows[k->row].keys[k->col].code;
  switch (code) {
  case KEY_DEL:
    Backspace(k);
    return;
  case KEY_SHIFT:
    k->lower = !k->lower;
    RedrawLetters(k);
    return;
  case KEY_SPACE:
    code = ' ';
    break;
  case KEY_DONE:
    if (k->len > 0) k->accepted = true;
    return;
  default:
    if (k->lower && code >= 'A' && code <= 'Z') code += 32;
    break;
  }
  if (k->len < k->maxLen) {
    k->text[k->len++] = (char)code;
    k->text[k->len] = 0;
    DrawText(k);
    // auto-shift: the leading capital is typed, the rest follow lower
    if (k->len == 1 && !k->lower) {
      k->lower = true;
      RedrawLetters(k);
    }
  }
}

static bool KeyboardInput(View *view, u16 input)
{
  Keyboard *k = (Keyboard*)view;

  if (KeyFired(BTN_LEFT))  MoveCursorTo(k, k->row, (i16)(k->col - 1));
  if (KeyFired(BTN_RIGHT)) MoveCursorTo(k, k->row, (i16)(k->col + 1));
  if (KeyFired(BTN_UP)) {
    i16 r = (i16)((k->row + NUM_ROWS - 1) % NUM_ROWS);
    MoveCursorTo(k, r, (i16)Min(k->col, rows[r].num - 1));
  }
  if (KeyFired(BTN_DOWN)) {
    i16 r = (i16)((k->row + 1) % NUM_ROWS);
    MoveCursorTo(k, r, (i16)Min(k->col, rows[r].num - 1));
  }

  if (KeyPressed(BTN_A)) {
    PressKey(k);
    if (k->accepted) return true;
  }
  if (KeyPressed(BTN_SELECT)) {
    k->lower = !k->lower;
    RedrawLetters(k);
  }
  if (KeyPressed(BTN_B)) {
    if (k->len == 0) return true;  // cancel
    Backspace(k);
  }
  if (KeyPressed(BTN_START) && k->len > 0) {
    k->accepted = true;
    return true;
  }
  return false;
}

bool RunKeyboard(char *title, char *text, u32 maxLen)
{
  BuildRows();
  Keyboard k = {0};
  k.title = title;
  k.text = text;
  // resume from the caller's text — creation stepping back into the name
  // dialog; delete to empty and [B] to cancel out
  k.len = StrLen(text);
  if (k.len > maxLen) k.len = maxLen;
  k.text[k.len] = 0;
  k.maxLen = maxLen;
  k.lower = k.len > 0;  // resuming mid-name: the capital is already there
  k.accepted = false;

  i16 w = 2*windowPad + 10*cellW;
  i16 h = 2*windowPad + 2*LineHeight() + 4 + NUM_ROWS*cellH;
  Rect bounds;
  SetRect(&bounds, (i16)((SCREEN_W - w)/2), (i16)((SCREEN_H - h)/2),
      (i16)((SCREEN_W - w)/2 + w), (i16)((SCREEN_H - h)/2 + h));
  InitView(&k.asView, &bounds, DrawKeyboard, KeyboardInput, nil, nil);
  Run(&k.asView);
  return k.accepted;
}
