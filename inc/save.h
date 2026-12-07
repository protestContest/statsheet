#pragma once
#include "kit.h"

/*
Saves (design.md "Character Creation" / "Data Cards"): SRAM holds one
shared card-def pool plus any number of named character records, walked
as a length-prefixed sequence. Read once at boot; written whole at
checkpoints (compact-on-write).
*/
void InitSaves(void);        // verify magic, load the pool, walk the directory
u32  NumSaves(void);
char *SaveNameAt(u32 n);     // the Continue menu's labels
char *CharacterName(void);   // the loaded character's name, or "" (creating)
void RenameCharacter(char *name);  // the loaded character's, saved now
bool LoadSaveAt(u32 n);      // restore that character; false on version mismatch
void DeleteSaveAt(u32 n);    // remove + compact (not the loaded character)
void CreateSave(char *name); // register the finished new character + first write
void SaveGame(void);         // checkpoint: rewrite pool + records
void AutoSave(void);         // saves when 30 seconds have passed since the last
bool JustSaved(void);        // a save was written in the last second (the title bar's icon)
void RestoreCheckpoint(void); // reload the loaded character as last saved
u32  SaveSpaceFree(void);    // free SRAM bytes (gates New Game)
void ResetCharacter(void);   // no instances, adjustments or spellbook
