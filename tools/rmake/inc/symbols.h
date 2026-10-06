#pragma once
#include "manifest.h"

/*
The symbol table ("card format.md", "The symbol table"): every trap, stat and
string known at build time, numbered. Its source of truth is res/symbols.txt,
one entry per line, "trap Name", "stat Name" or "string text" (UTF-8), the
line's position among the entries being its number. The packer reads it,
appends what a build adds (never renumbering), writes it back, and packs it
as the ROM resource "Symbols". External tools read the same file.
*/

void LoadSymbols(char *path);
// the entry's number, or -1; `add` appends a missing entry (text is the
// packed MacRoman bytes)
i32 SymbolIndex(u8 kind, char *text, u32 len, bool add);
// when true, a missing entry is never added (single-card packing for tags)
void FreezeSymbols(bool frozen);
void SaveSymbols(void);  // rewrites the file when entries were appended
ResInfo SymbolsResource(void);
