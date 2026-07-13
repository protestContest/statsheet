#pragma once
#include "view.h"

// hook scopes: the window a hook is live for. The runtime registers a hook
// when its scope's window opens and unregisters when it closes (design.md
// "Hooks"). `assigned` spans the whole membership; the others are per-kind
// windows. 0 (assigned) when omitted.
enum {
  SCOPE_ASSIGNED = 0,  // onadd..onremove — all kinds
  SCOPE_EQUIPPED,      // onequip..onunequip — items
  SCOPE_ATTUNED,       // onattune..onunattune — items
  SCOPE_PREPARED,      // onprepare..onunprepare — spells
};

typedef struct {
  char *name;
  char *action;
  u8 scope;    // SCOPE_*; 0 (assigned) when omitted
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
  u16 level;      // auto-granted at this level on Level Up (0 = not auto-granted)
  char *subclass; // the subclass it belongs to, or nil for a base-class feature
} FeatureDef;

/*
Features are the feature/effect/item family: a definition (ROM or scanned)
is separately granted, and each grant is a heap-allocated instance with its
own state — the granted set is a list of instances, like the inventory.
An instance is (def, version); ordinary features are singletons (version 0).
*/
typedef struct {
  FeatureDef *def;
  u32 version;  // (name, version) identity; 0 for a singleton
  View *view;   // the built row; nil until built at grant
  i32 *state;   // per-instance values, parallel to def->stateDefs
} Feature;

void InitFeatures(void);
void DefineFeature(FeatureDef *def);
void GrantFeature(FeatureDef *def);   // creates an instance
void RevokeFeature(FeatureDef *def);  // removes the def's instance
Feature **GrantedFeatures(void);  // vec of instances
u32 NumFeatureDefs(void);
FeatureDef *GetFeatureDefAt(u32 n);
FeatureDef *FindFeatureDef(u32 nameHash);
bool FeatureGranted(FeatureDef *def);
// restore a granted instance from a save (save.c): saved version + state, no onadd
void RestoreFeature(FeatureDef *def, u32 version, i32 *state, u32 stateLen);
void UseFeature(Feature *feat);

// row dep observation, driven by the features page while it's shown
void ObserveFeature(Feature *feat);
void UnobserveFeature(Feature *feat);

// the entity's named state slot when it's a granted feature; nil when the
// entity is some other card (the ^State resolution chain — see traps.c)
i32 *FeatureStateSlot(void *entity, u32 nameHash);
Feature *FeatureForEntity(void *entity);  // the entity as a grant, or nil
void RunFeatureDefDetail(FeatureDef *def);  // the card detail (card_detail.c)
