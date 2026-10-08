#include "harness.h"
#include "card.h"
#include "effect.h"
#include "feature.h"
#include "instance.h"
#include "item.h"
#include "save.h"
#include "spells.h"
#include "stats.h"
#include "views.h"
#include <stdio.h>

/*
Played characters, built the way the app builds them (creation's origin
picks and Features checklist, then the level-ups), every checklist filled
by AutoPlay, with effects, prepared spells and items in various states:
how big a level 20 Wizard's save record is (raw and LZSS'd; it fails only
if it no longer fits), and the starter saves bundled beside the ROM for
Statpack's Test in mGBA (dist/saves/, one character each).
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

// creation's rail without the screens (create_character.c)
static void Create(char *name)
{
  UpdateStat(GetStat("Level"), 1);
  RunPendingLevelChange();
  GrantCharacter();
  UpdateStat(GetStat("Gold"), 0);
  UpdateStat(GetStat("LangCommon"), 1);
  UpdateStat(GetStat("LangElvish"), 1);
  UpdateStat(GetStat("LangDraconic"), 1);
  char *origins[][2] = {{"Class", "Wizard"}, {"Background", "Sage"}, {"Species", "Human"}};
  for (u32 i = 0; i < ArrayCount(origins); i++) {
    Card *pick = Need('F', origins[i][1]);
    UpdateStat(GetStat(origins[i][0]), (i32)pick->id);
    GrantFeatureFrom(pick, 0, 0);
  }
  OfferReset();
  PushLevelTree(1, false);
  RunOfferChecklist("Features");
  UpdateStat(GetStat("HP"), StatValue("MaxHP"));
  CreateSave(name);
}

static u32 ItemNamed(char *name)
{
  for (u32 n = 0; n < NumItems(); n++) {
    if (ItemAt(n)->def->id == HashStr(name)) return n;
  }
  Fail(__FILE__, __LINE__, "no item %s", name);
  return 0;
}

// a Wizard of that level; mid-adventure adds effects, a full prepared
// list and magic items
static void Played(char *name, i32 level, bool midAdventure)
{
  EraseSaveMemory();
  AutoPlay(true);
  Create(name);
  for (i32 n = 2; n <= level; n++) CHECK(RunLevelUp());
  CHECK_EQ(StatOf("Level"), level);
  if (!midAdventure) { SaveGame(); return; }

  // the prepared list, full
  i32 room = StatOf("PreparedSpells");
  for (u32 i = 0; i < NumKnown() && room > 0; i++) {
    u32 id = KnownSpellAt(i);
    Card *spell = FindCard('S', id);
    if (CardInt(spell, HashStr("level"), 0) == 0 || SpellPrepared(id)) continue;
    PrepareSpell(id);
    room--;
  }

  // effects: conditions, a variant, stacks, a concentration spell's rows
  AddEffect(Need('E', "Exhaustion")->id, 0, 0);
  AddEffect(Need('E', "Exhaustion")->id, 0, 0);
  AddEffect(Need('E', "Cover")->id, HashStr("Half"), 0);
  AddEffect(Need('E', "Resistance")->id, HashStr("Fire"), 0);
  AddEffect(Need('E', "Poisoned")->id, 0, 0);
  EvalCode("\"Mage Armor\" 1 ^CastAt _");
  EvalCode("\"Bless\" 1 ^CastAt _");

  // items: variants, stacks, charges, attuned and equipped, a container
  AddItem(Need('I', "Quarterstaff")->id, 1, HashStr("+1"));
  AddItem(Need('I', "Potion of Healing")->id, 3, 0);
  AddItem(Need('I', "Dart")->id, 10, 0);
  AddItem(Need('I', "Wand of Magic Missiles")->id, 1, 0);
  AddItem(Need('I', "Cloak of Protection")->id, 1, 0);
  AddItem(Need('I', "Ring of Protection")->id, 1, 0);
  AddItem(Need('I', "Headband of Intellect")->id, 1, 0);
  u32 bag = AddItem(Need('I', "Bag of Holding")->id, 1, 0);
  char *worn[] = {"Cloak of Protection", "Ring of Protection", "Headband of Intellect"};
  for (u32 i = 0; i < ArrayCount(worn); i++) {
    SetItemEquipped(ItemNamed(worn[i]), true);
    SetItemAttuned(ItemNamed(worn[i]), true);
  }
  SetItemEquipped(ItemNamed("Wand of Magic Missiles"), true);
  PutItemIn(ItemAt(ItemNamed("Potion of Healing"))->id, bag);
  PutItemIn(ItemAt(ItemNamed("Dart"))->id, bag);
  UpdateStat(GetStat("Gold"), 2750);
  UpdateStat(GetStat("HP"), StatValue("MaxHP") - 17);

  SaveGame();
}

static void WriteSave(char *file)
{
  char path[64];
  snprintf(path, sizeof path, "dist/saves/%s", file);
  FILE *f = fopen(path, "wb");
  if (!f) Fail(__FILE__, __LINE__, "can't write %s", path);
  for (u32 i = 0; i < 0x8000; i++) fputc(SAVE_DATA[i], f);
  fclose(f);
}

TEST(starter_save_level_1)
{
  Played("Wizard 1", 1, false);
  WriteSave("Wizard 1.sav");
}

TEST(starter_save_level_4)
{
  Played("Wizard 4", 4, false);
  WriteSave("Wizard 4.sav");
}

// the starter, and the size measured
TEST(level20_save_size)
{
  Played("Wizard 20", 20, true);
  WriteSave("Wizard 20.sav");

  // the record follows the empty pool: magic, numBlocks
  u32 at = 8;
  u32 len = SAVE_DATA[at] | (SAVE_DATA[at + 1] << 8);
  u8 *raw = Alloc(len);
  for (u32 i = 0; i < len; i++) raw[i] = SAVE_DATA[at + i];
  u8 *comp = Alloc(LZSSCompBound(len));
  u32 compLen = LZSSComp(raw, len, comp);

  u32 kinds[4] = {0};
  char *kindNames = "FESI";
  for (u32 i = 0; i < NumInstances(); i++) {
    for (u32 k = 0; k < 4; k++) kinds[k] += InstanceAt(i)->def->type == kindNames[k];
  }
  fprintf(stderr, "    level 20 Wizard: record %u bytes raw, %u LZSS'd; instances: "
      "%u features, %u effects, %u spells, %u items; %u known spells; SRAM free %u\n",
      len, compLen, kinds[0], kinds[1], kinds[2], kinds[3], NumKnown(), SaveSpaceFree());
  CHECK(len > 0 && len < 0x8000);
}

// the heap a level 20 Wizard needs, loaded with its pages built: the GBA's
// heap is 256 KB, which the harness's matches
TEST(level20_heap)
{
  Played("Wizard 20", 20, true);
  u32 booted = HeapUsed();
  ResetCharacter();
  u32 empty = HeapUsed();
  CHECK(LoadSaveAt(0));
  u32 loaded = HeapUsed();
  static StatPage stat;
  static FeaturePage feat;
  InitStatPage(&stat);
  u32 stats = HeapUsed();
  InitFeaturePage(&feat);
  fprintf(stderr, "    heap: played %u, empty %u, loaded %u, stats page %u (+%u), features page %u\n",
      booted, empty, loaded, stats, stats - loaded, HeapUsed());
}
