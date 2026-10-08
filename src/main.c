#include "damage.h"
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
#include "instance.h"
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
full-screen root. It owns the title image and THREE SAVE SLOTS drawn
over its lower third — stacked vertically, the shared cursor sprite
marking the selection — so any dialog run over it (a confirm, an alert)
repaints cleanly on close. An occupied slot shows its character's name,
an empty one "New Game". [Up]/[Down] move; [A]/[Start] load the slot's
character (reported loaded) or hand an empty slot to the
create-character view (main's loop); [Select] on an occupied slot
offers Delete behind a confirm, rebuilding the rows in place.
*/
#define NUM_SLOTS 3

#define slotWindowPad 6
#define slotGutter    12  // cursor room left of the labels

typedef struct {
  View asView;
  char names[NUM_SLOTS][16];  // owned copies: a delete compacts the
                              // directory under SaveNameAt's pointers
  char *labels[NUM_SLOTS];
  Rect window;                // the slot menu's window frame
  u32 num;                    // rows shown: the records + one New Game
  u32 sel;
  bool loaded;  // a character loaded: run the page list
} SplashView;

static i16 SlotRowY(SplashView *sv, u32 row)
{
  return (i16)(sv->window.top + slotWindowPad + (i16)row*LineHeight());
}

static void PlaceSplashCursor(SplashView *sv)
{
  PlaceListCursor(sv->window.left + slotWindowPad,
      SlotRowY(sv, sv->sel) + (LineHeight() - 8)/2 + 1);
}

// (re)build the slot rows against the save directory: the records, then
// ONE New Game row while a slot remains free (a full directory shows no
// New Game). The window fits the widest label, single-spaced rows,
// bottom-anchored over the art's lower third.
static void BuildSplashStrip(SplashView *sv)
{
  u32 saves = Min(NumSaves(), NUM_SLOTS);
  sv->num = Min(saves + 1, NUM_SLOTS);
  i16 labelW = 0;
  for (u32 i = 0; i < sv->num; i++) {
    if (i < saves) {
      char *src = SaveNameAt(i);
      u32 n = 0;
      for (; src[n] && n < 15; n++) sv->names[i][n] = src[n];
      sv->names[i][n] = 0;
      sv->labels[i] = sv->names[i];
    } else {
      sv->labels[i] = "New Game";
    }
    labelW = Max(labelW, (i16)TextWidth(sv->labels[i]));
  }
  if (sv->sel >= sv->num) sv->sel = sv->num - 1;

  i16 w = (i16)(2*slotWindowPad + slotGutter + labelW);
  i16 h = (i16)(2*slotWindowPad + (i16)sv->num*LineHeight());
  sv->window.left = (i16)((SCREEN_W - w)/2 + 40);
  sv->window.bottom = SCREEN_H - 9;
  sv->window.right = (i16)(sv->window.left + w);
  sv->window.top = (i16)(sv->window.bottom - h);
}

static void DrawSplashView(View *view)
{
  SplashView *sv = (SplashView*)view;
  FontInfo info;
  GetFontInfo(&info);
  DrawSplash();
  DrawWindow(&sv->window);
  SetColor(BLACK);
  for (u32 i = 0; i < sv->num; i++) {
    MoveTo(sv->window.left + slotWindowPad + slotGutter,
        SlotRowY(sv, i) + info.ascent);
    Print(sv->labels[i]);
  }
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
    if (sv->sel < NumSaves()) {  // an occupied slot: load its character
      if (LoadSaveAt(sv->sel)) {
        sv->loaded = true;
        return true;
      }
      Alert("This save can't be loaded");
      return false;
    }
    // an empty slot: a new record needs headroom for a starting character
    if (SaveSpaceFree() < 1024) {
      Alert("Save memory is full - delete a character first");
      return false;
    }
    return true;  // New Game: hand off to the create-character view
  }
  if (KeyPressed(BTN_SELECT) && sv->sel < NumSaves()) {
    // Delete behind a confirm (destruction with no correction affordance
    // — the drop-item rule); the compacted rows rebuild in place
    static char prompt[28];
    prompt[0] = 0;
    char *cur = StrCat(prompt, "Delete ");
    *cur = 0;
    cur = StrCat(cur, sv->labels[sv->sel]);
    *cur++ = '?';
    *cur = 0;
    if (RunConfirm(prompt, "Delete", "Keep")) {
      DeleteSaveAt(sv->sel);
      BuildSplashStrip(sv);
    }
    DrawSplashView(view);
    PlaceSplashCursor(sv);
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
  InitInstances();
  InitSpells();
  InitEffects();
  InitFeatures();
  InitItems();
  InitDamage();

  // the shared card-def pool joins the def index before the splash menu,
  // so the Continue picker and any character load resolve against it
  InitSaves();
  FreezeStrings(256);  // boot's strings packed; room for play's without regrowing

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

  // a character saved mid-death (the Dying stat) resumes on the death
  // save screen, tallies standing, before the pages take over
  if (StatValue("Dying")) RunDeathSave();

  Run(GetPageList());
}
