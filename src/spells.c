#include "spells.h"
#include "hooks.h"
#include "kit.h"
#include "stats.h"

// records point directly into the packed resource
static Spell *spellList = 0;
static u32 numSpells = 0;

// a starter loadout, until prepared spells persist in the save
static char *seedPrepared[] = {
  "Mage Hand", "Guidance", "Mending",
  "Detect Magic", "Shield", "Sleep", "Augury", "Hold Person",
  "Invisibility", "Counterspell", "Dimension Door",
};

void InitSpells(void)
{
  u8 *data = GetResource("Spells");
  numSpells = *((u32*)data);
  spellList = (Spell*)(data + sizeof(u32));

  for (u32 i = 0; i < ArrayCount(seedPrepared); i++) {
    PrepareSpell(HashStr(seedPrepared[i]));
  }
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

// prepared spells -------------------------------------------------------

static u32 *prepared = 0;  // vec of spell ids
static u32 preparedVersion = 0;

u32 PreparedVersion(void)
{
  return preparedVersion;
}

bool SpellPrepared(u32 id)
{
  for (u32 i = 0; i < VecCount(prepared); i++) {
    if (prepared[i] == id) return true;
  }
  return false;
}

void PrepareSpell(u32 id)
{
  if (SpellPrepared(id)) return;
  VecPush(prepared, id);
  preparedVersion++;
}

void UnprepareSpell(u32 id)
{
  for (u32 i = 0; i < VecCount(prepared); i++) {
    if (prepared[i] == id) {
      VecDelete(prepared, i);
      preparedVersion++;
      return;
    }
  }
}

u32 NumPreparedOfKind(bool cantrips)
{
  u32 count = 0;
  for (u32 i = 0; i < VecCount(prepared); i++) {
    Spell *spell = GetSpell(prepared[i]);
    if (cantrips == (spell->level == 0)) count++;
  }
  return count;
}

// slots and casting -----------------------------------------------------

static char *SlotStatName(i16 level, bool used)
{
  static char name[16];
  char *cur = name;
  *cur++ = 'L';
  *cur++ = '0' + level;
  *cur = 0;  // StrCat appends at the terminator
  cur = StrCat(cur, used ? "SlotsUsed" : "Slots");
  *cur = 0;
  return name;
}

i32 SlotsAvailable(i16 level)
{
  if (!StatExists(SlotStatName(level, false))) return 0;
  if (!StatExists(SlotStatName(level, true))) return 0;
  i32 total = StatValue(SlotStatName(level, false));
  i32 usedCount = StatValue(SlotStatName(level, true));
  return Max(0, total - usedCount);
}

i16 MaxSlotLevel(void)
{
  i16 level = 0;
  while (level < 9 && StatExists(SlotStatName(level + 1, false))) level++;
  return level;
}

bool SpellCastable(Spell *spell)
{
  if (spell->level == 0) return true;
  for (i16 n = spell->level; n <= MaxSlotLevel(); n++) {
    if (SlotsAvailable(n) > 0) return true;
  }
  return false;
}

void CastSpell(Spell *spell, i16 slotLevel)
{
  if (spell->level > 0) {
    Assert(slotLevel >= (i16)spell->level && SlotsAvailable(slotLevel) > 0);
    Stat *usedStat = GetStat(SlotStatName(slotLevel, true));
    UpdateStat(usedStat, usedStat->value + usedStat->adj + 1);
  }
  FireHook2("spellcast", spell->id, slotLevel);
}
