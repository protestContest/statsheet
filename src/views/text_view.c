#include "kit.h"
#include "views.h"

/*
A block of text, wrapped greedily at word boundaries within the view's
width; newlines force line breaks (paragraphs). The line starts are computed
once at init and cached, so drawing touches only the visible lines — a
scroll repaints a one-line strip in one line's work.
*/

#define maxWord 32

// computes the offset of each line's first character for the view's width
static void LayoutText(TextView *tv)
{
  i16 width = tv->asView.bounds.right - tv->asView.bounds.left;
  i16 spaceW = (i16)TextWidth(" ");
  char *text = tv->text;

  tv->lineStarts = 0;
  VecPush(tv->lineStarts, 0);

  i16 x = 0;
  u32 cur = 0;
  while (text[cur]) {
    if (text[cur] == '\n') {
      x = 0;
      cur++;
      VecPush(tv->lineStarts, cur);
      continue;
    }
    if (text[cur] == ' ') {
      x += spaceW;
      cur++;
      continue;
    }

    u32 wordStart = cur;
    char word[maxWord + 1];
    i16 len = 0;
    while (text[cur] && text[cur] != ' ' && text[cur] != '\n' && len < maxWord) {
      word[len++] = text[cur++];
    }
    word[len] = 0;

    i16 w = (i16)TextWidth(word);
    if (x > 0 && x + w > width) {
      VecPush(tv->lineStarts, wordStart);
      x = 0;
    }
    x += w;
  }
}

i16 TextViewHeight(TextView *tv)
{
  return VecCount(tv->lineStarts)*LineHeight();
}

static void TextViewDraw(View *view)
{
  TextView *tv = (TextView*)view;
  FontInfo info;
  GetFontInfo(&info);
  i16 lh = LineHeight();
  u32 numLines = VecCount(tv->lineStarts);
  u32 textLen = StrLen(tv->text);

  SetColor(BLACK);
  for (u32 i = 0; i < numLines; i++) {
    i16 y = i*lh;
    Rect line;
    SetRect(&line, view->bounds.left, view->bounds.top + y,
        view->bounds.right, view->bounds.top + y + lh);
    if (!RectVisible(&line)) continue;

    u32 start = tv->lineStarts[i];
    u32 end = i + 1 < numLines ? tv->lineStarts[i + 1] : textLen;
    MoveTo(view->bounds.left, view->bounds.top + y + info.ascent);
    for (u32 c = start; c < end; c++) {
      if (tv->text[c] != '\n') DrawChar(tv->text[c]);
    }
  }
}

// Computes the line layout for the bounds' width; FreeTextView releases it.
void InitTextView(TextView *tv, Rect *bounds, char *text)
{
  InitView((View*)tv, bounds, TextViewDraw, nil, nil, nil);
  tv->text = text;
  LayoutText(tv);
}

void FreeTextView(TextView *tv)
{
  FreeVec(tv->lineStarts);
  tv->lineStarts = 0;
}
