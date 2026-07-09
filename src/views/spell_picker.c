#include "kit.h"
#include "spells.h"
#include "ui.h"
#include "views.h"

/*
The spell picker: the main casting flow, built on Menu. It lists the
prepared spells with their levels, dimming (disabling) any the remaining
slots can't cast. Choosing one casts it — via a slot menu when more than one
slot level could serve — and [Select] opens the spell detail, for browsing.
A level feature runs the picker pinned to its slot level ("cast with an L2
slot"): only leveled spells of that level or lower show, and the slot choice
is implied.
*/

static Spell **pickerSpells = 0;  // vec, parallel to the menu items
static MenuItem *pickerItems = 0; // vec
static i16 pickerPinned = 0;

static char *levelStrs[] = {"-", "1", "2", "3", "4", "5", "6", "7", "8", "9"};

static bool PickerCastable(Spell *spell)
{
  if (pickerPinned > 0) return SlotsAvailable(pickerPinned) > 0;
  return SpellCastable(spell);
}

// the slot choice: a menu when several slot levels could cast the spell.
// Returns whether a cast happened.
static bool CastWithSlotChoice(Spell *spell)
{
  if (spell->level == 0) {
    CastSpell(spell, 0);
    return true;
  }

  i16 levels[9];
  i16 numLevels = 0;
  for (i16 n = spell->level; n <= MaxSlotLevel(); n++) {
    if (SlotsAvailable(n) > 0) levels[numLevels++] = n;
  }
  Assert(numLevels > 0);

  if (numLevels == 1) {
    CastSpell(spell, levels[0]);
    return true;
  }

  MenuItem items[9];
  for (i16 i = 0; i < numLevels; i++) {
    items[i].label = "Level";
    items[i].detail = levelStrs[levels[i]];
    items[i].handler = nil;
    items[i].disabled = false;
  }

  Menu menu;
  InitMenu(&menu, items, numLevels);
  i32 choice = RunMenu(&menu);
  if (choice < 0) return false;
  CastSpell(spell, levels[choice]);
  return true;
}

static int CompareSpellPtrs(Spell *a, Spell *b)
{
  if (a->level != b->level) return a->level - b->level;
  return CompareStr(GetString(a->id), GetString(b->id));
}

// insertion sort; the prepared list is small
static void SortPickerSpells(void)
{
  for (u32 i = 1; i < VecCount(pickerSpells); i++) {
    Spell *key = pickerSpells[i];
    u32 j = i;
    while (j > 0 && CompareSpellPtrs(pickerSpells[j-1], key) > 0) {
      pickerSpells[j] = pickerSpells[j-1];
      j--;
    }
    pickerSpells[j] = key;
  }
}

// [Select]: browse the spell's detail; slots may change (casting from the
// detail is legal), so the dim states refresh afterward
static void PickerSelect(Menu *menu, i32 index)
{
  RunSpellDetail(pickerSpells[index]);
  for (u32 i = 0; i < VecCount(pickerSpells); i++) {
    menu->items[i].disabled = !PickerCastable(pickerSpells[i]);
  }
}

/*
Runs the picker over the prepared spells. pinnedLevel 0 is the main flow:
every prepared spell listed, the slot chosen after the spell. A positive
pinnedLevel is a level feature's flow: leveled spells of that level or
lower, cast with that slot.
*/
void RunSpellPicker(i16 pinnedLevel)
{
  pickerPinned = pinnedLevel;
  pickerSpells = 0;
  pickerItems = 0;

  for (u32 i = 0; i < NumSpells(); i++) {
    Spell *spell = GetSpellAt(i);
    if (!SpellPrepared(spell->id)) continue;
    if (pinnedLevel > 0 && (spell->level == 0 || (i16)spell->level > pinnedLevel)) continue;
    VecPush(pickerSpells, spell);
  }
  SortPickerSpells();

  for (u32 i = 0; i < VecCount(pickerSpells); i++) {
    Spell *spell = pickerSpells[i];
    MenuItem item;
    item.label = GetString(spell->id);
    item.handler = nil;
    item.detail = levelStrs[spell->level];
    item.disabled = !PickerCastable(spell);
    VecPush(pickerItems, item);
  }

  if (VecCount(pickerItems) > 0) {
    Menu menu;
    InitMenu(&menu, pickerItems, VecCount(pickerItems));
    menu.onSelect = PickerSelect;

    // a cancelled slot choice returns to the picker, selection intact
    while (true) {
      i32 choice = RunMenu(&menu);
      if (choice < 0) break;
      Spell *spell = pickerSpells[choice];
      bool cast;
      if (pinnedLevel > 0) {
        CastSpell(spell, spell->level == 0 ? 0 : pinnedLevel);
        cast = true;
      } else {
        cast = CastWithSlotChoice(spell);
      }
      if (cast) break;
    }
  }

  FreeVec(pickerSpells);
  FreeVec(pickerItems);
  pickerSpells = 0;
  pickerItems = 0;
}

// traps -------------------------------------------------------------------

// ^CastSpell: the main casting flow
void TrapCastSpell(CalcState *state)
{
  RunSpellPicker(0);
}

// <level> ^CastLevel: a level feature's flow
void TrapCastLevel(CalcState *state)
{
  Assert(state->top >= 1);
  i16 level = state->stack[--state->top];
  RunSpellPicker(level);
}
