#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"

#define cursorTile  512
#define gutterWidth 12  // room for the cursor left of the labels
#define windowPad   6

static SpriteDef cursorDef = {
  SpriteSize8x8,
  0,  // static sheet palette bank
  0,  // no animation
  1,
  {cursorTile}
};

// menus are modal, so every menu shares one cursor sprite
static u32 cursor;
static bool cursorMade = false;

static void PlaceMenuCursor(Menu *menu)
{
  Rect *b = &menu->asView.bounds;
  i16 lineHeight = LineHeight();
  i16 y = b->top + windowPad + menu->selected*lineHeight + (lineHeight - 8)/2 + 1;
  PlaceSprite(cursor, b->left + windowPad, y);
}

static void MenuDraw(View *view)
{
  Menu *menu = (Menu*)view;
  FontInfo info;
  GetFontInfo(&info);
  i16 lineHeight = LineHeight();

  DrawWindow(&view->bounds);
  SetColor(BLACK);
  for (u32 i = 0; i < menu->numItems; i++) {
    MoveTo(view->bounds.left + windowPad + gutterWidth,
        view->bounds.top + windowPad + i*lineHeight + info.ascent);
    Print(menu->items[i].label);
  }
}

static bool MenuInput(View *view, u16 input)
{
  Menu *menu = (Menu*)view;

  // autokey stops at the ends; wrapping around takes a fresh press
  if (KeyFired(BTN_UP)) {
    if (menu->selected > 0) {
      menu->selected--;
    } else if (KeyPressed(BTN_UP)) {
      menu->selected = menu->numItems - 1;
    }
    PlaceMenuCursor(menu);
  }
  if (KeyFired(BTN_DOWN)) {
    if (menu->selected < menu->numItems - 1) {
      menu->selected++;
    } else if (KeyPressed(BTN_DOWN)) {
      menu->selected = 0;
    }
    PlaceMenuCursor(menu);
  }
  if (KeyPressed(BTN_A)) {
    menu->chosen = true;
    return true;
  }
  if (KeyPressed(BTN_B)) {
    return true;
  }
  return false;
}

static void MenuActivate(View *view, bool active)
{
  Menu *menu = (Menu*)view;

  if (!active) {
    if (cursorMade) HideSprite(cursor);
    return;
  }

  if (!cursorMade) {
    cursor = NewSprite(&cursorDef);
    cursorMade = true;
  }
  menu->chosen = false;
  PlaceMenuCursor(menu);
  ShowSprite(cursor);
}

void InitMenu(Menu *menu, MenuItem *items, u32 numItems)
{
  Assert(numItems > 0);

  i16 lineHeight = LineHeight();
  i16 labelWidth = 0;
  for (u32 i = 0; i < numItems; i++) {
    labelWidth = Max(labelWidth, (i16)TextWidth(items[i].label));
  }

  i16 width = labelWidth + gutterWidth + 2*windowPad;
  i16 height = numItems*lineHeight + 2*windowPad;

  Rect bounds;
  bounds.left = SCREEN_W/2 - width/2;
  bounds.top = SCREEN_H/2 - height/2;
  bounds.right = bounds.left + width;
  bounds.bottom = bounds.top + height;

  InitView((View*)menu, &bounds, MenuDraw, MenuInput, MenuActivate, nil);
  menu->items = items;
  menu->numItems = numItems;
  menu->selected = 0;
  menu->chosen = false;
}

// The selection persists between runs, so reopening a menu starts on the
// last-chosen item.
i32 RunMenu(Menu *menu)
{
  Run((View*)menu);
  return menu->chosen ? (i32)menu->selected : -1;
}
