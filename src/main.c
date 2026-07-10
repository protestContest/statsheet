#include "kit.h"
#include "sprite.h"
#include "ui.h"
#include "views.h"
#include "stats.h"
#include "spells.h"
#include "traps.h"
#include "feature.h"
#include "effect.h"

int main(void)
{
  StatPage statPage;
  FeaturePage featurePage;
  SpellbookPage spellbookPage;
  EffectsPage effectsPage;

  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitSpells();
  InitEffects();
  InitFeatures();

  InitPageList();
  InitStatPage(&statPage);
  AddPage((View*)&statPage);
  InitFeaturePage(&featurePage);
  AddPage((View*)&featurePage);
  InitSpellbookPage(&spellbookPage);
  AddPage((View*)&spellbookPage);
  InitEffectsPage(&effectsPage);
  AddPage((View*)&effectsPage);

  Run(GetPageList());
}
