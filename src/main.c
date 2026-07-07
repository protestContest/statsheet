#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"

int main(void)
{
  StatPage statPage;

  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitStats();

  InitPageList();
  InitStatPage(&statPage);
  AddPage((View*)&statPage);

  Run(GetPageList());
}
