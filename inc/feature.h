#pragma once
#include "view.h"

typedef struct {
  char *name;
  char *action;
} HookDef;

// a stat a feature owns: registered at grant, removed at revoke
typedef struct {
  char *name;
  i32 value;
} StatDef;

typedef struct {
  char *name;
  char *description;
  char *viewDef;
  char *onActivate;
  u32 numHooks;
  HookDef *hooks;
  u32 numStats;
  StatDef *stats;
  View *view;  // the built row; nil until granted
} Feature;

/*
Features are defined (from ROM, or later from a scanned card) and separately
granted. Granting builds the feature's row view and registers its hooks;
revoking unregisters them and destroys the row. The features page shows the
granted list.
*/
void InitFeatures(void);
void DefineFeature(Feature *feat);
void GrantFeature(Feature *feat);
void RevokeFeature(Feature *feat);
Feature **GrantedFeatures(void);  // vec
u32 NumFeatureDefs(void);
Feature *GetFeatureDefAt(u32 n);
bool FeatureGranted(Feature *feat);
void ActivateFeature(Feature *feat);

// row dep observation, driven by the features page while it's shown
void ObserveFeature(Feature *feat);
void UnobserveFeature(Feature *feat);
