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
`levels` (the levels it's granted at), scoped hooks, and `state` slots.
Defs are read through the card accessors (CardCode, CardInt, ...). Each
instance records the level it was granted at (Instance.level).
*/
typedef Instance Feature;

void InitFeatures(void);
bool IsOriginCard(Card *def);  // category Class, Background or Species
// Granting (model.md "Granting"): idempotent per (card, variant, parent,
// level); a `levels` card gets an instance per listed level reached, the
// rest their parent's level. Each returns the last instance granted or
// already there, nil when none of its levels has come yet.
void GrantFeature(Card *def);   // variant 0, owned by Self
Feature *GrantFeatureVersion(Card *def, u32 variant);
Feature *GrantFeatureQuiet(Card *def, u32 variant);
Feature *GrantFeatureFrom(Card *def, u32 variant, u32 source);  // with that Source
Feature *GrantCharacter(void);  // the root, granted at creation
bool IsCharacterRoot(Feature *f);
// granted by the Character root, directly or down its Source chain: the core
// rules every character has (the Features page's Character section)
bool FromCharacter(Feature *f);
// category Rules: a core rule every character has (the Light property, the
// weapon masteries), never displayed; its hooks act inside the flows
bool IsRulesCard(Card *def);
// Levels: a lowered Level drops the features above it at the flow's next
// boundary; a level-up gives parentless `levels` features their new level
void RunPendingLevelChange(void);
void ForgetLevel(void);  // a new or loaded character: no level reached yet
void GrantNewLevel(i32 level);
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
bool UseFeature(Feature *feat);  // -- done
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
bool RunFeatureDefDetailChoice(Card *def, char *button);  // [button] [OK], OK the default
