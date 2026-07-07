#include "kit/init.h"
#include "kit/sprite.h"
#include "kit/text.h"
#include "pages/overview_page.h"
#include "ui.h"
#include "views/page_list.h"

int main(void)
{
  InitKit();
  InitSprites("sprites.tga");
  InitUI();
  SetFont("Geneva");

  // InitStats();
  // InitSpells();

  // InitPageList();

  // Page overviewPage;
  // InitOverviewPage(&overviewPage);
  // AddPage(&overviewPage);

/*
  Page skillsPage;
  InitSkillsPage(&skillsPage);
  AddPage(&skillsPage);

  Page spellsPage;
  InitSpellListPage(&spellsPage);
  AddPage(&spellsPage);
*/

  // Run(GetPageList());
}
