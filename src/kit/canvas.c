#include "kit.h"

static PenState pen = {{0,0}, {1,1}, 0};
static u16 bgColor = WHITE;
static DrawState draw = {{0, 0}, {0, 0, SCREEN_W, SCREEN_H}};
static Rect dirty = {0, 0, 0, 0};

#define RectEmpty(r) ((r).left >= (r).right || (r).top >= (r).bottom)

void ClearScreen(void)
{
  u16 src[2] = {bgColor, bgColor};
  BlockFill((u32*)src, (u32*)VRAM, VRAM_WORDS);
}

/*
Draws a PackImage resource — u16 width, u16 height, then BGR555 pixels in
VRAM row order — at (x, y), clipped to the screen. A pixel with bit 15
set is transparent and leaves the frame's pixel in place: the display
ignores bit 15, and the packer never sets it on an opaque color. Explicit
u16 stores because VRAM ignores byte writes. The trailing Free is a no-op
when the resource was served uncompressed in place (the fetch-show-free
contract, as descriptions).
*/
void DrawImage(char *name, i16 x, i16 y)
{
  if (!HasResource(name)) return;
  u16 *img = GetResource(name);
  i32 w = img[0], h = img[1];
  u16 *pixels = img + 2;
  // honor the clip like every primitive: a partial redraw under a closing
  // dialog must not repaint the image outside the update region
  Rect r;
  SetRect(&r, x, y, (i16)(x + w), (i16)(y + h));
  SectRect(&r, &draw.clip);
  for (i32 row = r.top; row < r.bottom; row++) {
    u16 *src = pixels + (row - y)*w + (r.left - x);
    u16 *dst = VRAM + row*SCREEN_W + r.left;
    for (i32 i = 0; i < r.right - r.left; i++) {
      if (!(src[i] & 0x8000)) dst[i] = src[i];
    }
  }
  Free(img);
}

Point GetPen(void)
{
  return pen.pos;
}

void GetPenState(PenState *p)
{
  *p = pen;
}

void PenSize(u16 h, u16 v)
{
  pen.size.h = h;
  pen.size.v = v;
}

void SetColor(u16 color)
{
  pen.color = color;
}

void SetBackground(u16 color)
{
  bgColor = color;
}

void MoveTo(i16 x, i16 y)
{
  pen.pos.h = x;
  pen.pos.v = y;
}

void Move(i16 dx, i16 dy)
{
  pen.pos.h += dx;
  pen.pos.v += dy;
}

void LineTo(i16 x1, i16 y1)
{
  /* Zingl 2012 */

  i16 x0 = pen.pos.h;
  i16 y0 = pen.pos.v;

  i16 dx = Abs(x1 - x0);
  i16 dy = -Abs(y1 - y0);
  i16 step_x = (x0 < x1) ? 1 : -1;
  i16 step_y = (y0 < y1) ? 1 : -1;
  i16 err = dx + dy;
  i16 e2;

  while (true) {
    for (i16 py = 0; py < pen.size.v; py++) {
      for (i16 px = 0; px < pen.size.h; px++) {
        WritePixel(x0 + px, y0 + py, pen.color);
      }
    }
    e2 = 2*err;
    if (e2 >= dy) {
      if (x0 == x1) break;
      err += dy;
      x0 += step_x;
    }
    if (e2 <= dx) {
      if (y0 == y1) break;
      err += dx;
      y0 += step_y;
    }
  }

  MoveTo(x1, y1);
}

void Line(i16 dx, i16 dy)
{
  LineTo(pen.pos.h + dx, pen.pos.v + dy);
}

void SetRect(Rect *rect, i16 left, i16 top, i16 right, i16 bottom)
{
  rect->left = left;
  rect->top = top;
  rect->right = right;
  rect->bottom = bottom;
}

void FillRect(Rect *rect, u16 color)
{
  // translate and clip the whole rect up front instead of per pixel
  Rect r = *rect;
  OffsetRect(&r, draw.origin.h, draw.origin.v);
  SectRect(&r, &draw.clip);

  i16 x, y;
  for (y = r.top; y < r.bottom; y++) {
    for (x = r.left; x < r.right; x++) {
      PixelAt(x, y) = color;
    }
  }
}

void FrameRect(Rect *rect)
{
  MoveTo(rect->left, rect->top);
  LineTo(rect->right - pen.size.h, rect->top);
  LineTo(rect->right - pen.size.h, rect->bottom - pen.size.v);
  LineTo(rect->left, rect->bottom - pen.size.v);
  LineTo(rect->left, rect->top);
}

void EraseRect(Rect *rect)
{
  FillRect(rect, bgColor);
}

void SectRect(Rect *rect, Rect *obj)
{
  rect->left = Max(rect->left, obj->left);
  rect->right = Min(rect->right, obj->right);
  rect->top = Max(rect->top, obj->top);
  rect->bottom = Min(rect->bottom, obj->bottom);
}

void UnionRect(Rect *rect, Rect *obj)
{
  rect->left = Min(rect->left, obj->left);
  rect->right = Max(rect->right, obj->right);
  rect->top = Min(rect->top, obj->top);
  rect->bottom = Max(rect->bottom, obj->bottom);
}

void OffsetRect(Rect *rect, i16 x, i16 y)
{
  rect->left += x;
  rect->right += x;
  rect->top += y;
  rect->bottom += y;
}

void InsetRect(Rect *rect, i16 x, i16 y)
{
  rect->left += x;
  rect->right -= x;
  rect->top += y;
  rect->bottom -= y;
}

bool PtInRect(Rect *rect, Point p)
{
  return p.h >= rect->left && p.h < rect->right && p.v >= rect->top && p.v < rect->bottom;
}

i16 PtToAngle(Rect *r, Point pt)
{
  return 0;
}

void FrameArc(Rect *rect, i16 startAngle, i16 arcAngle)
{
}

void FillArc(Rect *rect, i16 startAngle, i16 arcAngle, u16 color)
{
}

// A rectangle with rounded corners. ovalWidth is the corner oval's diameter, as
// in QuickDraw; each corner is one quadrant, scan-converted with the midpoint
// circle algorithm so the arc steps the fast axis and stays gap-free. The frame
// is pen.size.v thick, drawn as concentric 1px outlines growing inward (the
// canvas pen grows down-right, so it can't thicken the frame symmetrically).
void FrameRoundRect(Rect *rect, i16 ovalWidth, i16 ovalHeight)
{
  (void)ovalHeight;
  i16 thick = Max((i16)1, pen.size.v);

  for (i16 i = 0; i < thick; i++) {
    i16 l = rect->left + i, t = rect->top + i;
    i16 rt = rect->right - 1 - i, b = rect->bottom - 1 - i;
    if (rt < l || b < t) break;
    i16 r = ovalWidth/2 - i;
    if (r < 0) r = 0;

    Rect e;
    SetRect(&e, l + r, t, rt - r + 1, t + 1);  FillRect(&e, pen.color);  // top
    SetRect(&e, l + r, b, rt - r + 1, b + 1);  FillRect(&e, pen.color);  // bottom
    SetRect(&e, l, t + r, l + 1, b - r + 1);   FillRect(&e, pen.color);  // left
    SetRect(&e, rt, t + r, rt + 1, b - r + 1); FillRect(&e, pen.color);  // right

    i16 cl = l + r, cr = rt - r, ct = t + r, cb = b - r;
    i16 x = r, y = 0, err = 1 - r;
    while (x >= y) {
      WritePixel(cl - x, ct - y, pen.color); WritePixel(cr + x, ct - y, pen.color);
      WritePixel(cl - y, ct - x, pen.color); WritePixel(cr + y, ct - x, pen.color);
      WritePixel(cl - x, cb + y, pen.color); WritePixel(cr + x, cb + y, pen.color);
      WritePixel(cl - y, cb + x, pen.color); WritePixel(cr + y, cb + x, pen.color);
      y++;
      if (err < 0) err += 2*y + 1;
      else { x--; err += 2*(y - x) + 1; }
    }
  }
}

void FillRoundRect(Rect *rect, i16 ovalWidth, i16 ovalHeight, u16 color)
{
}

void GetDrawState(DrawState *state)
{
  *state = draw;
}

void SetDrawState(DrawState *state)
{
  draw = *state;
}

void OffsetOrigin(i16 dx, i16 dy)
{
  draw.origin.h += dx;
  draw.origin.v += dy;
}

void ClipRect(Rect *rect)
{
  Rect r = *rect;
  OffsetRect(&r, draw.origin.h, draw.origin.v);
  SectRect(&draw.clip, &r);
}

void WritePixel(i16 x, i16 y, u16 color)
{
  x += draw.origin.h;
  y += draw.origin.v;
  if (x < draw.clip.left || x >= draw.clip.right ||
      y < draw.clip.top || y >= draw.clip.bottom) return;
  PixelAt(x, y) = color;
}

static void InvalScreen(Rect *rect)
{
  Rect screen = {0, 0, SCREEN_W, SCREEN_H};
  Rect r = *rect;
  SectRect(&r, &screen);
  if (RectEmpty(r)) return;

  if (RectEmpty(dirty)) {
    dirty = r;
  } else {
    UnionRect(&dirty, &r);
  }
}

void InvalRect(Rect *rect)
{
  Rect r = *rect;
  OffsetRect(&r, draw.origin.h, draw.origin.v);
  InvalScreen(&r);
}

bool RectVisible(Rect *rect)
{
  Rect r = *rect;
  OffsetRect(&r, draw.origin.h, draw.origin.v);
  SectRect(&r, &draw.clip);
  return !RectEmpty(r);
}

bool GetInvalRect(Rect *rect)
{
  *rect = dirty;
  return !RectEmpty(dirty);
}

void ClearInvalRect(void)
{
  SetRect(&dirty, 0, 0, 0, 0);
}

/*
Shifts rect's pixels by (dx, dy) within the framebuffer and invalidates the
area the shift exposed. The rect is in current local coordinates, and only
the part inside the clip participates. Row copy order follows the shift
direction so overlapping regions move safely.
*/
void ScrollRect(Rect *rect, i16 dx, i16 dy)
{
  Rect r = *rect;
  OffsetRect(&r, draw.origin.h, draw.origin.v);
  SectRect(&r, &draw.clip);
  if (RectEmpty(r)) return;

  Rect dst = r;
  OffsetRect(&dst, dx, dy);
  SectRect(&dst, &r);

  if (RectEmpty(dst)) {
    // shifted completely out; everything is exposed
    InvalScreen(&r);
    return;
  }

  // Copy pixels as 16-bit halfwords: VRAM ignores 8-bit writes (a byte write is
  // duplicated across the halfword), so a byte-granular copy would corrupt the
  // odd tail pixel of each row. Row order follows dy and within-row order
  // follows dx so overlapping regions move without clobbering their source.
  i16 w = dst.right - dst.left;
  i16 yStart = dy <= 0 ? dst.top : dst.bottom - 1;
  i16 yEnd   = dy <= 0 ? dst.bottom : dst.top - 1;
  i16 yStep  = dy <= 0 ? 1 : -1;
  for (i16 y = yStart; y != yEnd; y += yStep) {
    u16 *src = &PixelAt(dst.left - dx, y - dy);
    u16 *d = &PixelAt(dst.left, y);
    if (dx == 0) {
      // a vertical scroll's rows never self-overlap, so the aligned middle
      // can go through CpuFastSet (in its required 8-word chunks), with
      // halfword copies at the edges — this is what makes scrolling fast
      i16 x = 0;
      if (((u32)d & 2) && x < w) { d[x] = src[x]; x++; }
      i16 blockWords = ((w - x)/2) & ~7;
      if (blockWords > 0) {
        BlockCopy(src + x, d + x, blockWords);
        x += blockWords*2;
      }
      for (; x < w; x++) d[x] = src[x];
    } else if (dx > 0) {
      for (i16 x = w - 1; x >= 0; x--) d[x] = src[x];
    } else {
      for (i16 x = 0; x < w; x++) d[x] = src[x];
    }
  }

  if (dy > 0) {
    Rect s = {r.left, r.top, r.right, dst.top};
    InvalScreen(&s);
  } else if (dy < 0) {
    Rect s = {r.left, dst.bottom, r.right, r.bottom};
    InvalScreen(&s);
  }
  if (dx > 0) {
    Rect s = {r.left, r.top, dst.left, r.bottom};
    InvalScreen(&s);
  } else if (dx < 0) {
    Rect s = {dst.right, r.top, r.right, r.bottom};
    InvalScreen(&s);
  }
}

void ShowImage(TGA *image, i16 x, i16 y)
{
  if (!image) return;

  for (u32 i = 0; i < image->height; i++) {
    for (u32 j = 0; j < image->width; j++) {
      u16 pixel = image->data[i * image->width + j];
      if (!(pixel & 0x8000)) continue;
      pixel = ((pixel & 0x1F) << 10) | (pixel & (0x1F << 5)) | ((pixel >> 10) & 0x1F);
      WritePixel(x + j, y + i, pixel);
    }
  }
}
