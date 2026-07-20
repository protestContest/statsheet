#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"
#include "spells.h"
#include "traps.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "save.h"
#include "card.h"

// the boot splash holds the screen — transparent areas show the cleared
// background — while the rest of boot (card registration, the shared
// def-pool load) runs below; the splash view draws over it once boot ends
static void DrawSplash(void)
{
  DrawImage("wiz.gif", 0, 0);
}

/*
The splash view (design.md "Character Creation"): the boot flow's
full-screen root. It owns the title image and the start options drawn
over its lower third — stacked vertically, the shared cursor sprite
marking the selection — so any dialog run over it (the save picker, an
alert) repaints cleanly on close. [Up]/[Down] move, [A]/[Start] choose:
Continue loads a save and reports loaded; New Game hands off to the
create-character view (main's loop).
*/
#define SPLASH_OPTS_Y 122

typedef struct {
  View asView;
  char *labels[2];
  i16 x[2], y[2];
  u32 num;
  u32 sel;
  bool loaded;  // a character loaded: run the page list
} SplashView;

static void PlaceSplashCursor(SplashView *sv)
{
  PlaceListCursor(sv->x[sv->sel] - 12, sv->y[sv->sel] + 2);
}

// (re)build the option strip against the save directory — Continue only
// while records exist; deleting the last one rebuilds without it
static void BuildSplashStrip(SplashView *sv)
{
  u32 n = 0;
  if (NumSaves() > 0) sv->labels[n++] = "Continue";
  sv->labels[n++] = "New Game";
  sv->num = n;

  i16 rowH = (i16)(LineHeight() + 4);
  for (u32 i = 0; i < n; i++) {
    sv->x[i] = (i16)((SCREEN_W - (i16)TextWidth(sv->labels[i]))/2 + 40);
    sv->y[i] = (i16)(SPLASH_OPTS_Y + (i16)i*rowH);
  }
  if (sv->sel >= n) sv->sel = 0;
}

static void DrawSplashView(View *view)
{
  SplashView *sv = (SplashView*)view;
  FontInfo info;
  GetFontInfo(&info);
  DrawSplash();
  SetColor(BLACK);
  for (u32 i = 0; i < sv->num; i++) {
    MoveTo(sv->x[i], sv->y[i] + info.ascent);
    Print(sv->labels[i]);
  }
}

// [Select] on a save entry: Delete behind a confirm (destruction with no
// correction affordance — the drop-item rule). Deleting dismisses the
// picker back to the splash, which reopens it against the compacted
// directory on the next Continue.
static void SavePickSelect(Menu *menu, i32 index)
{
  static char prompt[28];
  prompt[0] = 0;
  char *cur = StrCat(prompt, "Delete ");
  *cur = 0;
  cur = StrCat(cur, SaveNameAt((u32)index));
  *cur++ = '?';
  *cur = 0;
  if (RunConfirm(prompt, "Delete", "Keep")) {
    DeleteSaveAt((u32)index);
    menu->close = true;
  }
}

// the save slot selector: pick by name; true when a character loaded
static bool RunSavePicker(void)
{
  u32 count = NumSaves();
  MenuItem *items = Alloc(count * sizeof(MenuItem));
  char *names = Alloc(count * 16);  // owned copies: a delete inside the
                                    // menu compacts the directory under
                                    // SaveNameAt's pointers
  for (u32 i = 0; i < count; i++) {
    char *dst = names + i*16;
    char *src = SaveNameAt(i);
    u32 n = 0;
    for (; src[n] && n < 15; n++) dst[n] = src[n];
    dst[n] = 0;
    items[i].label = dst;
    items[i].handler = nil;
    items[i].detail = nil;
    items[i].disabled = false;
  }
  Menu menu;
  InitMenu(&menu, items, count);
  menu.onSelect = SavePickSelect;
  i32 pick = RunMenu(&menu);
  Free(items);
  Free(names);
  if (pick < 0) return false;
  if (LoadSaveAt((u32)pick)) return true;
  Alert("This save can't be loaded");
  return false;
}

static bool ContinueGame(void)
{
  // guards the delete-them-all case: the option strip was built when
  // records still existed
  if (NumSaves() == 0) return false;
  return RunSavePicker();
}

static bool SplashInput(View *view, u16 input)
{
  SplashView *sv = (SplashView*)view;

  if (KeyFired(BTN_UP) && sv->num > 1) {
    sv->sel = (sv->sel + sv->num - 1) % sv->num;
    PlaceSplashCursor(sv);
  }
  if (KeyFired(BTN_DOWN) && sv->num > 1) {
    sv->sel = (sv->sel + 1) % sv->num;
    PlaceSplashCursor(sv);
  }
  if (KeyPressed(BTN_A) || KeyPressed(BTN_START)) {
    bool isContinue = sv->num > 1 && sv->sel == 0;
    if (isContinue) {
      if (ContinueGame()) {
        sv->loaded = true;
        return true;
      }
      if (NumSaves() == 0) {  // the last record was deleted in the picker
        BuildSplashStrip(sv);
        DrawSplashView(view);
        PlaceSplashCursor(sv);
      }
      return false;
    }
    // a new record needs headroom for a starting character
    if (SaveSpaceFree() < 1024) {
      Alert("Save memory is full - delete a character first");
      return false;
    }
    return true;  // New Game: hand off to the create-character view
  }
  return false;
}

static void SplashActivate(View *view, bool active)
{
  SplashView *sv = (SplashView*)view;
  if (!active) {
    HideListCursor();
    return;
  }
  PlaceSplashCursor(sv);
  ShowListCursor();
}

// runs the splash; true when a character loaded, false for New Game
static bool RunSplash(void)
{
  SplashView sv = {0};
  BuildSplashStrip(&sv);

  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&sv.asView, &bounds, DrawSplashView, SplashInput,
      SplashActivate, nil);
  Run(&sv.asView);
  return sv.loaded;
}

int main(void)
{
  StatPage statPage;
  FeaturePage featurePage;
  SpellbookPage spellbookPage;
  EffectsPage effectsPage;
  ItemsPage itemsPage;

  InitKit();
  InitUI();
  DrawSplash();

  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitCards();
  InitSpells();
  InitEffects();
  InitFeatures();
  InitItems();

  // the shared card-def pool joins the def index before the splash menu,
  // so the Continue picker and any character load resolve against it
  InitSaves();

  // the boot flow: the splash and the create-character view trade the
  // screen until a character is loaded or created
  for (;;) {
    if (RunSplash()) break;
    if (RunCreateCharacter()) break;
  }
  EnsurePrepared();

  InitPageList();
  InitFeaturePage(&featurePage);
  AddPage((View*)&featurePage);
  InitEffectsPage(&effectsPage);
  AddPage((View*)&effectsPage);
  InitItemsPage(&itemsPage);
  AddPage((View*)&itemsPage);
  InitSpellbookPage(&spellbookPage);
  AddPage((View*)&spellbookPage);
  InitStatPage(&statPage);
  AddPage((View*)&statPage);

  Run(GetPageList());
}
