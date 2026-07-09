#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"
#include "spells.h"
#include "traps.h"
#include "feature.h"

int main(void)
{
  StatPage statPage;
  FeaturePage featurePage;
  SpellbookPage spellbookPage;

  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitSpells();
  InitFeatures();

  InitPageList();
  InitStatPage(&statPage);
  AddPage((View*)&statPage);
  InitFeaturePage(&featurePage);
  AddPage((View*)&featurePage);
  InitSpellbookPage(&spellbookPage);
  AddPage((View*)&spellbookPage);

  Run(GetPageList());
}
