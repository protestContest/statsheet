#pragma once
#include "manifest.h"

// Packs a folder of card files (=S/=F/=I/=E definitions; see "support/card
// authoring.md") into a card database resource: a sequence of card-format v0
// payloads (see "support/card format.md"), one per file, framed as
// u32 count, then per payload u32 byteLen + payload bytes, 4-byte aligned.
// Descriptions are LZSS-compressed inside each card record.
void PackCards(ResInfo *info);

// one card file as a single payload (rmake -c); caller frees
u8 *PackCardFile(char *path, u32 *len);
// each packed payload's size, largest first, and a total
void WriteCardSizes(char *path);
