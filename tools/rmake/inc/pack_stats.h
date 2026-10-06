#pragma once
#include "manifest.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

void PackStats(ResInfo *info);
// whether a name is a stat this build packed (card code may only read stats)
bool KnownStat(char *name, u32 len);
