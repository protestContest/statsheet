#pragma once
#include "view.h"

typedef struct {
  char *name;
  char *action;
} HookDef;

typedef struct {
  char *name;
  char *description;
  char *viewDef;
  char *onActivate;
  u32 numHooks;
  HookDef *hooks;
  View *view;
} Feature;
