#include "combat.h"
#include "damage.h"
#include "kit.h"
#include "save.h"
#include "sprite.h"
#include "stats.h"
#include "ui.h"
#include "views.h"

/*
The death-save screen (model.md "Death saves"): the dying state's hub, up
while the Dying stat is set (damage.c sets it at 0 HP; a save made here
resumes here). Roll opens a normal roll dialog over it (damage.c's
RollDeathSave), so the riders apply; the screen reads the tallies back.
Three successes show it stable, three failures dead: the screen is the dead
state, and Exit (the table's correction, for a revival) clears it. Regaining
HP ends the dying state and closes it. [Start] offers Stabilize (an ally's
Medicine check, Spare the Dying), Save and Exit.
*/

#define bgColor RGB(168, 40, 40)

// the roll dialog's die tile block, borrowed for the screen's d20: the
// dialog reloads its art on every visit, so clobbering the tiles is safe
#define dieBaseTile 576
#define dieTiles    64

static SpriteDef dieDef = {
  SpriteSize64x64, 1, 5, 4,
  {dieBaseTile, dieBaseTile + dieTiles, dieBaseTile + 2*dieTiles,
   dieBaseTile + 3*dieTiles},
};

typedef struct {
  View asView;
  bool pressed;
  i32 result;  // the last natural d20, 0 before the first
} DeathSave;

static u32 dieSprite;
static bool spriteMade = false;
static bool screenUp = false;

static bool Stable(void) { return StatValue("DeathPasses") >= 3; }
static bool Dead(void) { return StatValue("DeathFails") >= 3; }
static bool CanRoll(void) { return !Stable() && !Dead(); }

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
  SetRect(r, 146, 90, 184, 100);
}

// the last d20, or the state once it's settled
static void DrawResult(DeathSave *ds)
{
  Rect r;
  ResultRect(&r);
  SetBackground(bgColor);
  EraseRect(&r);
  static char buf[4];
  char *text = Dead() ? "Dead" : Stable() ? "Stable" : buf;
  *NumToString(ds->result, buf) = 0;
  if (!ds->result && CanRoll()) return;
  SetColor(WHITE);
  MoveTo(165 - (i16)TextWidth(text)/2, 99);
  Print(text);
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
  if (!CanRoll()) {
    SetBackground(bgColor);
    EraseRect(&r);
    return;
  }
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

static void DeathSaveActivate(View *view, bool active)
{
  (void)view;
  if (active) {
    SetSpriteTiles(dieSprite, "d20.gif");
    SetSpriteFrame(dieSprite, 0);
    PlaceSprite(dieSprite, 141, 37);
    ShowSprite(dieSprite);
  } else {
    HideSprite(dieSprite);
  }
}

// in combat, Roll is your turn (the rules roll the save at its start): it
// ends the open turn, starts a new one (Aura of Life's 1 HP may end dying
// there), then rolls if you're still dying
static void RollOnce(DeathSave *ds)
{
  if (InCombat()) {
    if (TurnOpen()) EndTurn();
    StartTurnIfFresh();
    if (!StatValue("Dying") || !CanRoll()) {
      if (!StatValue("Dying")) Alert("You're no longer dying");
      return;
    }
  }
  i32 nat = RollDeathSave();
  if (nat < 0) return;
  ds->result = nat;
  if (!StatValue("Dying")) {
    Alert("You regain 1 HP!");
  } else if (Dead()) {
    Alert("You died.");
  } else if (Stable()) {
    Alert("You're stable.");
  }
}

static bool DeathSaveInput(View *view, u16 input)
{
  (void)input;
  DeathSave *ds = (DeathSave*)view;

  if (KeyPressed(BTN_A) && CanRoll()) {
    ds->pressed = true;
    DrawRollButton(ds);
  }
  if (KeyReleased(BTN_A) && ds->pressed) {
    ds->pressed = false;
    RollOnce(ds);
    if (!StatValue("Dying")) return true;
    InvalRect(&view->bounds);
  }

  if (KeyPressed(BTN_START)) {
    MenuItem items[3] = {0};
    items[0].label = "Stabilize";
    items[0].disabled = !CanRoll();
    items[1].label = "Save";
    items[2].label = "Exit";
    Menu menu;
    InitMenu(&menu, items, 3);
    i32 choice = RunMenu(&menu);
    if (choice == 0) {
      Stabilize();
      InvalRect(&view->bounds);
    }
    if (choice == 1) SaveGame();
    if (choice == 2) {
      UpdateStat(GetStat("DeathFails"), 0);
      UpdateStat(GetStat("DeathPasses"), 0);
      UpdateStat(GetStat("Dying"), 0);
      return true;
    }
  }
  return false;
}

// the screen while the Dying stat is set; does nothing while it's up
void RunDeathSave(void)
{
  if (screenUp || !StatValue("Dying")) return;
  if (!spriteMade) {
    dieSprite = NewSprite(&dieDef);
    spriteMade = true;
  }
  screenUp = true;
  DeathSave ds = {0};
  Rect bounds = {0, 0, SCREEN_W, SCREEN_H};
  InitView(&ds.asView, &bounds, DeathSaveDraw, DeathSaveInput,
      DeathSaveActivate, nil);
  Run(&ds.asView);
  screenUp = false;
}
