#pragma once
#include "card.h"
#include "view.h"

/*
Features are the feature/effect/item family: a definition — an 'F' card in
the ROM database or scanned in — is separately granted, and each grant is a
heap-allocated instance with its own state; the granted set is a list of
instances, like the inventory. An instance is (def, version); ordinary
features are singletons (version 0).

The definition's attributes: `viewdef` (the widget row), `onuse` (run by
[A] on the features page), `onadd`/`onremove` (the grant/revoke edges),
`level`/`subclass` (the auto-grant conditions), scoped hooks, and `state`
slots. Defs are read through the card accessors (CardCode, CardInt, ...).
*/
typedef struct {
  Card *def;
  u32 version;  // (name, version) identity; 0 for a singleton
  View *view;   // the built row; nil until built at grant
  i32 *state;   // per-instance values, parallel to def->slots
} Feature;

void InitFeatures(void);
void GrantFeature(Card *def);   // creates an instance, runs onadd (version 0)
void GrantFeatureVersion(Card *def, u32 version);  // a repeatable feat's instance
void RevokeFeature(Card *def);  // runs onremove, removes the instance
Feature **GrantedFeatures(void);  // vec of instances
bool FeatureGranted(Card *def);
// restore a granted instance from a save (save.c): saved version + state,
// hooks by scope, no onadd re-run
void RestoreFeature(Card *def, u32 version, i32 *state, u32 stateLen);
void UseFeature(Feature *feat);
void EditFeature(Feature *feat);
bool FeatureHasUse(Card *def);
bool FeatureHasEdit(Card *def);

// row dep observation, driven by the features page while it's shown
void ObserveFeature(Feature *feat);
void UnobserveFeature(Feature *feat);

// the entity's named state slot when it's a granted feature; nil when the
// entity is some other card (the ^State resolution chain — see traps.c)
i32 *FeatureStateSlot(void *entity, u32 nameHash);
Feature *FeatureForEntity(void *entity);  // the entity as a grant, or nil
void RunFeatureDefDetail(Card *def);  // the card detail (card_detail.c)
