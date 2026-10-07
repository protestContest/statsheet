#include "harness.h"
#include "card.h"
#include "save.h"
#include <stdio.h>

/*
Sideloading (card format.md "Sideloading"): the block Statpack's Test in
mGBA appends after the ROM. Its cards replace ROM cards of the same kind
and name, add the rest, and stay out of the save's card pool.
*/

// the block around one payload: magic, version, count, then length and
// the wrapped payload (a scan's form)
static u8 *Block(char *magic, u32 version)
{
  FILE *f = fopen("build/test/tag-sideload.bin", "rb");
  if (!f) Fail(__FILE__, __LINE__, "no tag-sideload.bin");
  static u8 payload[4096];
  u32 len = (u32)fread(payload, 1, sizeof payload, f);
  fclose(f);
  u8 *block = Alloc(16 + 4 + 4 + Align(len, 4));
  for (u32 i = 0; i < 8; i++) block[i] = (u8)magic[i];
  *(u32*)(block + 8) = version;
  *(u32*)(block + 12) = 1;
  *(u32*)(block + 16) = len + 4;
  *(u32*)(block + 20) = len << 8;  // uncompressed
  Copy(payload, block + 24, len);
  return block;
}

TEST(sideload_replaces_and_adds)
{
  u32 spells = NumCardsOfType('S'), feats = NumCardsOfType('F');
  LoadSideloadBlock(Block("SPSIDELD", 1));
  Card *shield = FindCard('S', HashStr("Shield"));
  CHECK_EQ(CardInt(shield, HashStr("level"), 0), 2);
  CHECK_EQ(NumCardsOfType('S'), spells + 1);  // Aardvark Ward; Shield in place
  u32 listed = 0;
  for (u32 i = 0; i < NumCardsOfType('S'); i++) listed += CardOfTypeAt('S', i) == shield;
  CHECK_EQ(listed, 1);
  CHECK(FindCard('F', HashStr("Sideloaded Feat")));
  CHECK_EQ(CardOfTypeAt('S', NumCardsOfType('S') - 1)->id, HashStr("Aardvark Ward"));
  CHECK_EQ(NumCardsOfType('F'), feats + 1);
  CHECK_EQ(NumCardBlocks(), 0);  // never saved
  CHECK_EQ(FindCard('E', HashStr("Shield")) != 0, 1);  // the ROM's effect stays
}

TEST(sideload_needs_magic_and_version)
{
  LoadSideloadBlock(Block("SPSIDELX", 1));
  LoadSideloadBlock(Block("SPSIDELD", 2));
  CHECK_EQ(CardInt(FindCard('S', HashStr("Shield")), HashStr("level"), 0), 1);
  CHECK(!FindCard('F', HashStr("Sideloaded Feat")));
}
