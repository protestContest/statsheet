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

int main(void)
{
  StatPage statPage;
  FeaturePage featurePage;
  SpellbookPage spellbookPage;
  EffectsPage effectsPage;
  ItemsPage itemsPage;

  InitKit();
  InitUI();
  InitSpritesheet("sprites.tga");
  InitTraps();
  InitStats();
  InitCards();
  InitSpells();
  InitEffects();
  InitFeatures();
  InitItems();

  // restore a saved game if one exists (fresh carts have no valid save, so
  // the seeded loadout stands). Then force the prepared union so restored
  // (or seeded) attack spells offer their attacks immediately.
  LoadGame();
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
