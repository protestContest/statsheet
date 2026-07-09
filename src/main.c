#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"
#include "traps.h"
#include "feature.h"

int main(void)
{
  StatPage statPage;
  FeaturePage featurePage;

  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitFeatures();

  InitPageList();
  InitStatPage(&statPage);
  AddPage((View*)&statPage);
  InitFeaturePage(&featurePage);
  AddPage((View*)&featurePage);

  Run(GetPageList());
}
