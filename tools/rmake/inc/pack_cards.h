#pragma once
#include "manifest.h"

// Packs a folder of card files (=S/=F/=I/=E definitions; see "support/card
// authoring.md") into a card database resource: a sequence of card-format v0
// payloads (see "support/card format.md"), one per file, framed as
// u32 count, then per payload u32 byteLen + payload bytes, 4-byte aligned.
// Descriptions are LZSS-compressed inside each card record.
void PackCards(ResInfo *info);
