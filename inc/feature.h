#pragma once
#include "card.h"
#include "view.h"
#include "instance.h"

/*
Features (model.md "Instances", "Character building"): a definition — an 'F'
card in the ROM database or scanned in — is granted as an instance in the
instance store. Re-granting a unique feature replaces it; a `policy: many`
feature (a repeatable feat, a level list) grants a new instance each time.

The definition's attributes: `viewdef` (the widget row), `onuse` (run by
[A] on the features page), `onadd`/`onremove` (the grant/revoke edges),
`level`/`subclass` (the auto-grant conditions), scoped hooks, and `state`
slots. Defs are read through the card accessors (CardCode, CardInt, ...).
*/
typedef Instance Feature;

void InitFeatures(void);
// The system grant sweep: grant every not-yet-granted feature whose
// membership axes (class/subclass/species/background + level) match the
// character's origin stats — quiet, idempotent, level <= Level. Driven by
// origin-stat changes (creation picks, subclass pick), and called
// explicitly at level-up and once on load. The creation rail calls it too.
bool IsOriginCard(Card *def);  // category Class, Background or Species
void RunGrantSweep(void);
void RunPendingSweep(void);  // the sweep, when an origin stat or Level changed
// the Level instance for level n (made when missing): the Source of what
// that level brings; LevelInstance finds it, nil when absent
u32 LevelSourceId(i32 n);
Feature *LevelInstance(i32 n);
bool IsLevelInstance(Feature *f);
i32 LevelNumberOf(Feature *level);  // a Level instance's number
Feature *LevelOf(Feature *f);  // the Level it came with, up the Source chain
// hold the sweep across a save restore: features come from the record
// (RestoreFeature), so the origin-stat restores must not grant fresh
void HoldGrantSweep(bool held);
void GrantFeature(Card *def);   // grants variant 0, runs onadd
// grants an instance (replacing a unique feature's existing one) and returns it
Feature *GrantFeatureVersion(Card *def, u32 variant);
// the grant itself; the setup checklist folds in the new instance's rows
Feature *GrantFeatureQuiet(Card *def, u32 variant);
Feature *GrantFeatureFrom(Card *def, u32 variant, u32 source);  // with that Source
// an instance's id as a source — what its own grants, learns, and effects
// tag their Source with
u32 FeatureSourceId(Feature *feat);
void RevokeFeature(Card *def);  // the oldest instance of the def
void RevokeFeatureVersion(Card *def, u32 variant);  // a specific instance
void RemoveFeatureInstance(Feature *feat);  // the kind's remover (instance.h)
u32 NumFeatures(void);  // the granted instances, in id order
Feature *FeatureAt(u32 n);
u32 FeaturesVersion(void);  // bumps on any grant, revoke or restore
bool FeatureGranted(Card *def);
// a restored instance (save.c): its row and hooks, no onadd
void RestoreFeature(Feature *feat);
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

Feature *FeatureForEntity(void *entity);  // the entity as a grant, or nil
// the live instance with that id, or nil (gone, or being removed)
Feature *FeatureById(u32 id);
void RunFeatureDefDetail(Card *def);  // the card detail (card_detail.c)
// the scan preview's presentation: the feature detail with a footer
// button; true when the button closed it
bool RunFeatureDefDetailButton(Card *def, char *button);
