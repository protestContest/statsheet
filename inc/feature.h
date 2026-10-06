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
typedef struct Feature {
  Card *def;
  u32 id;       // the instance id: the shared per-character counter value,
                // never derived from name/version (design.md "The instance
                // model"). Identity lives here; grants/learns/effects made
                // from this instance's code tag their Source with it
  u32 version;  // (name, version) identity; 0 for a singleton
  u32 source;   // the granting instance's id (0 = player/system); revoking
                // that instance cascades here (design.md "The instance model")
  View *view;   // the built row; nil until built at grant
  i32 *state;   // per-instance values, parallel to def->slots
  bool removing;  // its onremove is running: lookups and hooks skip it
                  // (support/model.md "Execution rules")
} Feature;

void InitFeatures(void);
// The system grant sweep: grant every not-yet-granted feature whose
// membership axes (class/subclass/species/background + level) match the
// character's origin stats — quiet, idempotent, level <= Level. Driven by
// origin-stat changes (creation picks, subclass pick), and called
// explicitly at level-up and once on load. The creation rail calls it too.
void RunGrantSweep(void);
// hold the sweep across a save restore: features come from the record
// (RestoreFeature), so the origin-stat restores must not grant fresh
void HoldGrantSweep(bool held);
void GrantFeature(Card *def);   // creates an instance, runs onadd (version 0)
// a repeatable feat's instance; returns it (existing when already granted)
Feature *GrantFeatureVersion(Card *def, u32 version);
// the grant without its setup checklist — silent paths present setup
// rows instead (the creation kit, a level's auto-grants)
Feature *GrantFeatureQuiet(Card *def, u32 version);
// an instance's id AS A SOURCE — what its own grants, learns, and effects
// tag their Source with (design.md "The instance model")
u32 FeatureSourceId(Feature *feat);
// the current entity's instance id across all kinds, 0 when it has none (a
// manual action, a spell card mid-cast) — stamped onto grants and learns
// made from its code
u32 CurrentSourceId(void);
void RevokeBySource(u32 source);  // revoke every feature a source granted
void RevokeFeature(Card *def);  // runs onremove, removes the instance
void RevokeFeatureVersion(Card *def, u32 version);  // a specific instance
Feature **GrantedFeatures(void);  // vec of instances
u32 FeaturesVersion(void);  // bumps on any grant, revoke or restore
bool FeatureGranted(Card *def);
// restore a granted instance from a save (save.c): saved id + version +
// source + state, hooks by scope, no onadd re-run
void RestoreFeature(Card *def, u32 id, u32 version, u32 source, i32 *state,
    u32 stateLen);
void UseFeature(Feature *feat);
void EditFeature(Feature *feat);
bool FeatureHasUse(Card *def);
bool FeatureHasEdit(Card *def);

// row dep observation, driven by the features page while it's shown
void ObserveFeature(Feature *feat);
void UnobserveFeature(Feature *feat);
void RebuildFeatureView(Feature *feat);  // ^SetState: viewdef follows state

// The open checklist observes grant/revoke to add or remove a mid-sitting
// feature's setup rows (design.md "Leveling Up", the OnFeatureChange
// observer): a picked feat's rows join, a revoked card's rows leave. One
// observer — the offer engine sets it once and gates on its own live flag.
typedef void (*FeatureChangeFn)(Feature *feat, bool granted);
void SetFeatureChangeObserver(FeatureChangeFn fn);

// the sitting-order axis: 0 background, 1 species, 2 class, 3 other — the
// checklist sorts a level's pending setup rows background → species →
// class (design.md "Leveling Up")
int FeatureAxisOrder(Feature *feat);

// the entity's named state slot when it's a granted feature; nil when the
// entity is some other card (the ^State resolution chain — see traps.c)
i32 *FeatureStateSlot(void *entity, u32 nameHash);
Feature *FeatureForEntity(void *entity);  // the entity as a grant, or nil
// the live instance with that id, or nil (gone, or being removed)
Feature *FeatureById(u32 id);
void RunFeatureDefDetail(Card *def);  // the card detail (card_detail.c)
// the scan preview's presentation: the feature detail with a footer
// button; true when the button closed it
bool RunFeatureDefDetailButton(Card *def, char *button);
