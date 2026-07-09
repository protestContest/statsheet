#pragma once

// Collected description texts, emitted as one LZSS resource each (the
// analogue of strings.c for long prose). Name is the full resource name.
void AddDescription(char *name, char *text, u32 len);
u32 NumDescriptions(void);
void GetDescriptionInfo(u32 n, char **name, char **text, u32 *len);
