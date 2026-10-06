#pragma once
#include "manifest.h"

/*
The symbol table ("card format.md", "The symbol table"): the model's traps and
stats and the strings three or more cards share, numbered. Its source of
truth is res/symbols.txt, one entry per line, "trap Name", "stat Name" or
"string text" (UTF-8), the line's position among the entries being its
number. The table is fixed for a card format version (tools/gensymbols.py
made it): the packer only reads it, and packs it as the ROM resource
"Symbols". External tools read the same file.
*/

void LoadSymbols(char *path);
// the entry's number, or -1 (text is the packed MacRoman bytes)
i32 SymbolIndex(u8 kind, char *text, u32 len);
ResInfo SymbolsResource(void);
