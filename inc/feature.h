#pragma once
#include "view.h"

typedef struct {
  char *name;
  char *action;
} HookDef;

// a named private state slot with its initial value (every card kind's
// state declaration shape; see design.md "Cards")
typedef struct {
  char *name;
  i32 value;
} StatDef;

typedef struct {
  char *name;
  char *description;
  char *viewDef;
  char *onUse;
  u32 numHooks;
  HookDef *hooks;
  u32 numState;
  StatDef *stateDefs;  // named private slots with initial values
  View *view;   // the built row; nil until granted
  i32 *state;   // per-grant values, parallel to stateDefs; nil until granted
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
void UseFeature(Feature *feat);

// row dep observation, driven by the features page while it's shown
void ObserveFeature(Feature *feat);
void UnobserveFeature(Feature *feat);

// the entity's named state slot when it's a granted feature; nil when the
// entity is some other card (the ^State resolution chain — see traps.c)
i32 *FeatureStateSlot(void *entity, u32 nameHash);
Feature *FeatureForEntity(void *entity);  // the entity as a grant, or nil
void RunFeatureDetail(Feature *feat);  // the card detail (card_detail.c)
