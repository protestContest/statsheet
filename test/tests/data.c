#include "harness.h"
#include "card.h"
#include "save.h"
#include "stats.h"
#include "feature.h"
#include <string.h>

/* Untrusted data: scanned card payloads and save memory */

TEST(card_self_test)
{
  CardSelfTest();
}

// a copy of a ROM card's payload, wrapped the way a tag delivers it: an
// uncompressed resource block (u32 header: size << 8), payload after
static u8 *WrappedRomPayload(u32 *len)
{
  u8 *set = GetResource("Spells");
  u32 plen = *(u32*)(set + 4);
  u8 *payload = set + 8;
  u8 *wrapped = Alloc(plen + 4);
  *(u32*)wrapped = plen << 8;
  Copy(payload, wrapped + 4, plen);
  *len = plen + 4;
  return wrapped;
}

static u32 PreviewCount(u8 *wrapped, u32 len)
{
  CardPreview p = PreviewCardPayload(wrapped, len);
  u32 n = VecCount(p.cards);
  DiscardPreview(&p);
  return n;
}

TEST(valid_payload_previews)
{
  u32 len;
  u8 *w = WrappedRomPayload(&len);
  CHECK(PreviewCount(w, len) > 0);
}

TEST(invalid_payloads_are_refused)
{
  u32 len;
  u8 *w = WrappedRomPayload(&len);
  Card *c = (Card*)(w + 8);

  u8 kind = c->type;
  c->type = 'X';                      // unknown kind
  CHECK_EQ(PreviewCount(w, len), 0);
  c->type = kind;

  w[4] = 7;                           // unknown payload version
  CHECK_EQ(PreviewCount(w, len), 0);
  w[4] = 0;

  u32 clen = c->length;
  c->length = clen + 4096;            // runs past the payload
  CHECK_EQ(PreviewCount(w, len), 0);
  c->length = clen;

  // unbalance the code: the first "]" in any code attribute becomes a space
  bool broke = false;
  CardAttr *attrs = CardAttrs(c);
  for (u32 i = 0; i < c->numAttrs && !broke; i++) {
    if (attrs[i].vtype != 2) continue;
    for (char *s = (char*)c + attrs[i].offset; *s; s++) {
      if (*s == ']') { *s = ' '; broke = true; break; }
    }
  }
  if (broke) CHECK_EQ(PreviewCount(w, len), 0);

  CHECK_EQ(PreviewCount(w, 3), 0);    // too short to hold a header
}

/*
Saves: these run their sides in separate processes sharing save memory, as
test/tests/saves.c does.
*/

static void SaveOne(void *name)
{
  Lenient(true);
  GrantCharacter();  // a built character (an empty record is built on load)
  CreateSave(name);
}

static void LoadsFirst(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(NumSaves() > 0);
  CHECK(LoadSaveAt(0));
}

static void RefusesFirst(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(NumSaves() > 0);
  CHECK(!LoadSaveAt(0));
}

TEST(damaged_record_is_refused)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveOne, "Test");
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(LoadsFirst, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
  // flip the record's last payload byte: magic (4) and an empty card pool
  // (u32 0) come first, then the record and its u16 length
  volatile u8 *sram = (volatile u8*)0x0E000000;
  u32 length = sram[8] | (sram[9] << 8);
  sram[8 + length - 1] ^= 0x5A;
  msg = Isolated(RefusesFirst, 0);
  if (msg) Fail(__FILE__, __LINE__, "after damage: %s", msg);
}

static void FillSaves(void *arg)
{
  Lenient(true);
  GrantCharacter();
  char name[16];
  for (u32 i = 0; i < 1000 && !Transcript("Save memory is full"); i++) {
    *NumToString((i32)i, name) = 0;
    CreateSave(name);
  }
  CHECK(Transcript("Save memory is full"));
}

static void AllLoad(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(NumSaves() > 10);
  CHECK(LoadSaveAt(0));
}

// a full chip refuses the next save instead of wrapping over the records
TEST(full_save_memory_refuses)
{
  EraseSaveMemory();
  char *msg = Isolated(FillSaves, 0);
  if (msg) Fail(__FILE__, __LINE__, "filling: %s", msg);
  msg = Isolated(AllLoad, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

/* The save's card pool: scanned definitions, stored once */

#define SCANNED_ID 0x5CA77ED1u

// commits a scanned copy of a ROM spell under a new id, then saves
static void SaveWithScan(void *arg)
{
  Lenient(true);
  GrantCharacter();
  u32 len;
  u8 *w = WrappedRomPayload(&len);
  ((Card*)(w + 8))->id = SCANNED_ID;
  CardPreview p = PreviewCardPayload(w, len);
  CHECK(VecCount(p.cards) > 0);
  CommitPreview(&p);
  CHECK(FindCard('S', SCANNED_ID) != 0);
  CreateSave("Test");
}

static void PoolLoads(void *arg)
{
  Lenient(true);
  u32 spells = NumCardsOfType('S');
  InitSaves();
  CHECK(FindCard('S', SCANNED_ID) != 0);
  CHECK_EQ(NumCardsOfType('S'), spells + 1);  // the new one, no duplicates
  CHECK(LoadSaveAt(0));
}

static void PoolEmptyRecordsLoad(void *arg)
{
  Lenient(true);
  InitSaves();
  CHECK(FindCard('S', SCANNED_ID) == 0);
  CHECK_EQ(NumSaves(), 1);
  CHECK(LoadSaveAt(0));
}

TEST(card_pool_round_trip)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveWithScan, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  msg = Isolated(PoolLoads, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

// a damaged pool loads as empty, and the characters after it still load
TEST(damaged_card_pool_loads_empty)
{
  EraseSaveMemory();
  char *msg = Isolated(SaveWithScan, 0);
  if (msg) Fail(__FILE__, __LINE__, "saving: %s", msg);
  volatile u8 *sram = (volatile u8*)0x0E000000;
  sram[4 + 16 + 20] ^= 0x5A;  // inside the compressed pool data
  msg = Isolated(PoolEmptyRecordsLoad, 0);
  if (msg) Fail(__FILE__, __LINE__, "loading: %s", msg);
}

// a card packed alone for a tag (rmake -c, by make test) previews like the
// ROM's own copy
#include <stdio.h>
#include "instance.h"
#include "effect.h"
TEST(tag_payload_previews)
{
  FILE *f = fopen("build/test/tag-lucky.bin", "rb");
  CHECK(f != 0);
  static u8 payload[4096];
  u32 len = (u32)fread(payload, 1, sizeof payload, f);
  fclose(f);
  CHECK(len > 16);
  u8 *wrapped = Alloc(len + 4);
  *(u32*)wrapped = len << 8;
  Copy(payload, wrapped + 4, len);
  CardPreview p = PreviewCardPayload(wrapped, len + 4);
  CHECK_EQ(VecCount(p.cards), 1);
  Card *tag = p.cards[0], *rom = FindCard('F', HashStr("Lucky"));
  CHECK(tag->id == rom->id && tag->length == rom->length);
  CHECK(memcmp(tag, rom, tag->length) == 0);
  CHECK_EQ(CardHookId(tag, 0), CardHookId(rom, 0));
  DiscardPreview(&p);
}

// a tag card can carry its variant: a scanned "Resistance (Fire)" commits
// as the ROM's Resistance and is assigned as Fire
TEST(tag_card_carries_its_variant)
{
  Lenient(true);
  FILE *f = fopen("build/test/tag-resistance-fire.bin", "rb");
  CHECK(f != 0);
  static u8 payload[4096];
  u32 len = (u32)fread(payload, 1, sizeof payload, f);
  fclose(f);
  u8 *wrapped = Alloc(len + 4);
  *(u32*)wrapped = len << 8;
  Copy(payload, wrapped + 4, len);
  CardPreview p = PreviewCardPayload(wrapped, len + 4);
  CHECK_EQ(VecCount(p.cards), 1);
  Card *tag = p.cards[0];
  u32 variant = CardVariant(tag);
  CHECK_EQ(variant, HashStr("Fire"));
  CHECK(StrEq(VariantLabel(tag->id, variant), "Resistance (Fire)"));
  CommitPreview(&p);
  CHECK_EQ(CardVariant(FindCard('E', HashStr("Resistance"))), 0);  // the ROM's copy
  Effect *e = AddEffect(HashStr("Resistance"), variant, 0);
  CHECK(StrEq(InstanceLabel(e), "Resistance (Fire)"));
}
