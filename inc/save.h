#pragma once

/*
The save file (design.md "Data Cards"): a magic marker + version byte, then
the non-ROM card definitions, sparse stat adjustments, and the active card
set. Held in 32KB SRAM (8-bit bus), read once at boot and written on commit.
*/
void SaveGame(void);
bool LoadGame(void);  // true if a valid save was found and restored
bool HasSave(void);   // is a valid save present? (gates the seed loadout)
