#include "kit.h"
#include "save.h"
#include "sprite.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

/*
The death save screen (design.md "Action Menu"): takes over when Take
Damage drops HP to 0. One d20 per press of the Roll button — 10+ marks a
success, 9 or less a failure. Three failures alert "You died!", three
successes "You live!", and dismissing either alert closes the screen.
The tallies live in the DeathFails/DeathPasses stats so a mid-death Save
records them; both reset when the screen resolves. [Start] offers
Save / Exit — Exit also clears the tallies (the table took over), so a
later visit starts fresh.
*/

#define bgColor RGB(168, 40, 40)

// the roll dialog's die tile block, borrowed while this screen is up: the
// dialog reloads its art on every visit (dieLoaded = -1), so clobbering
// the tiles here is safe
#define dieBaseTile 576
#define dieFrames   4
#define dieTiles    64
#define animTicks   60

static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, dieFrames,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles,
   dieBaseTile + 3*dieTiles},
};

typedef struct {
  View asView;
  bool pressed;
  bool animating;
  bool rolled;
  i32 result;
  u32 animEnd;
} DeathSave;

static u32 dieSprite;
static bool spriteMade = false;
static bool seeded = false;

// DrawCharges fills from the left; the fail tally grows from the right,
// so this variant flips which end the filled cells anchor to
static void DrawTally(i16 left, i16 top, i32 total, i32 used, bool fromRight)
{
  i16 sz = ChargeCellSize();

  Rect frame;
  SetRect(&frame, left, top, left + ChargesWidth(total), top + sz);
  SetColor(WHITE);  // the whole screen draws white on the dark red
  EraseRect(&frame);
  FrameRect(&frame);

  for (i32 i = 0; i < total; i++) {
    i16 x = left + (i16)i*(sz - 1);
    if (i > 0) {
      Rect divider;
      SetRect(&divider, x, top, x + 1, top + sz);
      FillRect(&divider, WHITE);
    }
    bool filled = fromRight ? i >= total - used : i < used;
    if (filled) {
      Rect fill;
      SetRect(&fill, x + 2, top + 2, x + sz - 2, top + sz - 2);
      FillRect(&fill, WHITE);
    }
  }
}

// the result number's patch, sized for two digits
static void ResultRect(Rect *r)
{
  SetRect(r, 155, 90, 174, 100);
}

static void DrawResult(DeathSave *ds)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect r;
  ResultRect(&r);
  SetBackground(bgColor);
  EraseRect(&r);
  if (ds->rolled) {
    static char buf[4];
    *NumToString(ds->result, buf) = 0;
    u32 w = TextWidth(buf);
    SetColor(WHITE);
    MoveTo(165 - w/2, 99);
    Print(buf);
  }
}

static void RollButtonRect(Rect *r)
{
  i16 w = (i16)TextWidth("Roll") + 16;
  i16 x = 165 - w/2;
  SetRect(r, x, 124, x + w, 124 + 18);
}

static void DrawRollButton(DeathSave *ds)
{
  FontInfo info;
  GetFontInfo(&info);

  Rect r;
  RollButtonRect(&r);
  DrawButtonFrame(&r, ds->pressed);
  MoveTo((r.left + r.right)/2 - (i16)TextWidth("Roll")/2,
      (r.top + r.bottom)/2 - LineHeight()/2 + info.ascent);
  if (ds->pressed) Move(0, -1);
  SetColor(WHITE);
  Print("Roll");
}

static void DeathSaveDraw(View *view)
{
  DeathSave *ds = (DeathSave*)view;
  FontInfo info;
  GetFontInfo(&info);

  FillRect(&view->bounds, bgColor);
  DrawImage("skull.gif", 0, 15);
  DrawImage("death-save.gif", 107, 12);

  SetBackground(bgColor);
  DrawTally(116, 91, 3, StatValue("DeathFails"), true);
  DrawTally(185, 91, 3, StatValue("DeathPasses"), false);

  SetColor(WHITE);
  MoveTo(123, 110);
  Print("Fail");
  MoveTo(190, 110);
  Print("Pass");

  DrawResult(ds);
  DrawRollButton(ds);
}

static void ApplyResult(DeathSave *ds)
{
  i32 amt = (ds->result == 1) ? 2 : 1;
  char *stat = ds->result >= 10 ? "DeathPasses" : "DeathFails";
  UpdateStat(GetStat(stat), StatValue(stat) + amt);
}

static void DeathSaveActivate(View *view, bool active)
{
  if (active) {
    SetSpriteTiles(dieSprite, "d20.gif");
    SetSpriteFrame(dieSprite, 0);
    PlaceSprite(dieSprite, 141, 37);
    ShowSprite(dieSprite);
  } else {
    HideSprite(dieSprite);
  }
}

static bool DeathSaveInput(View *view, u16 input)
{
  DeathSave *ds = (DeathSave*)view;

  if (ds->animating) {
    AdvanceSprite(dieSprite);
    if (TickCount() >= ds->animEnd) {
      ds->animating = false;
      SetSpriteFrame(dieSprite, 0);  // settle on the resting face
      ds->result = 1 + (i32)(Random() % 20);
      ds->rolled = true;
      ApplyResult(ds);
      // only the result patch and the one tally change — repaint those,
      // not the whole screen (the images are expensive and don't move)
      DrawResult(ds);
      SetBackground(bgColor);
      if (ds->result >= 10) DrawTally(185, 91, 3, StatValue("DeathPasses"), false);
      else DrawTally(116, 91, 3, StatValue("DeathFails"), true);

      if (ds->result == 20) {
        UpdateStat(GetStat("HP"), 1);
        UpdateStat(GetStat("DeathFails"), 0);
        UpdateStat(GetStat("DeathPasses"), 0);
        Alert("You live!");
        return true;
      }

      if (StatValue("DeathFails") >= 3 || StatValue("DeathPasses") >= 3) {
        bool died = StatValue("DeathFails") >= 3;
        UpdateStat(GetStat("DeathFails"), 0);
        UpdateStat(GetStat("DeathPasses"), 0);
        Alert(died ? "You died!" : "You live!");
        return true;  // the alert's dismissal closes the screen
      }
    }
    return false;  // ignore input mid-roll
  }

  if (KeyPressed(BTN_A)) {
    ds->pressed = true;
    DrawRollButton(ds);
  }
  if (KeyReleased(BTN_A) && ds->pressed) {
    ds->pressed = false;
    DrawRollButton(ds);  // lift the button; nothing else repaints it now
    if (!seeded) {
      SeedRandom(TickCount());
      seeded = true;
    }
    ds->rolled = false;  // clear the last result during the spin
    DrawResult(ds);
    ds->animating = true;
    ds->animEnd = TickCount() + animTicks;
  }

  if (KeyPressed(BTN_START)) {
    MenuItem items[2] = {0};
    items[0].label = "Save";
    items[1].label = "Exit";
    Menu menu;
    InitMenu(&menu, items, 2);
    i32 choice = RunMenu(&menu);
    if (choice == 0) SaveGame();
    if (choice == 1) {
      // leaving clears the tallies — an exit is the table taking over
      // (stabilized, healed, dead by its own ruling), so a later visit
      // starts fresh
      UpdateStat(GetStat("DeathFails"), 0);
      UpdateStat(GetStat("DeathPasses"), 0);
      return true;
    }
  }
  return false;
}

void RunDeathSave(void)
{
  if (!spriteMade) {
    dieSprite = NewSprite(&dieDef);
    spriteMade = true;
  }

  // the Dying stat marks the screen as up for the whole visit, so a
  // mid-death Save checkpoints it and a load resumes here (main.c); any
  // close — a resolution or Exit — clears it
  UpdateStat(GetStat("Dying"), 1);

  DeathSave ds = {0};
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&ds.asView, &bounds, DeathSaveDraw, DeathSaveInput,
      DeathSaveActivate, nil);
  Run(&ds.asView);

  UpdateStat(GetStat("Dying"), 0);
}
