#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"
#include "traps.h"
#include "hooks.h"

/*
Heroic Inspiration, registered directly until the feature system lands. The
postroll callback offers "Use Inspiration" while the toggle is set; the action
picks a die, zeroes its slot, expends the toggle, and rerolls.
*/
static void InitInspiration(void)
{
  RegisterHook("postroll",
      "_ _ Inspiration"
      " [[: ^PickDie : 0 < [_ _ _] ? \\ : ; 0 ! 0 \"Inspiration\" ^Set ^Reroll]"
      " \"Use Inspiration\"] ? 0");
}

int main(void)
{
  StatPage statPage;

  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitInspiration();

  InitPageList();
  InitStatPage(&statPage);
  AddPage((View*)&statPage);

  Run(GetPageList());
}
