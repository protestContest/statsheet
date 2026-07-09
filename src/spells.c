#include "spells.h"
#include "kit.h"

// records point directly into the packed resource
static Spell *spellList = 0;
static u32 numSpells = 0;

void InitSpells(void)
{
  u8 *data = GetResource("Spells");
  numSpells = *((u32*)data);
  spellList = (Spell*)(data + sizeof(u32));
}

u32 NumSpells(void)
{
  return numSpells;
}

Spell *GetSpellAt(u32 n)
{
  Assert(n < numSpells);
  return &spellList[n];
}

Spell *GetSpell(u32 id)
{
  for (u32 i = 0; i < numSpells; i++) {
    if (spellList[i].id == id) return &spellList[i];
  }
  Assert(false);
  return 0;
}
