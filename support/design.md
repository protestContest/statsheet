# Design

> This document is the source of truth, and it leads the implementation: where the code and this design diverge, the implementation is incomplete — not the design. Read intent from here; never infer a contract from whatever the code happens to do yet. A hook whose callbacks all do one thing today does not make that the hook's definition.

StatSheet is a GBA app intended to replace a player's D&D character sheet. It keeps track of all of a player's stats, and allows easily performing common actions and responding to events.

A session consists of many elements of play, not all of which affect a player's stats. StatSheet is only intended to track stats, so much of a session is irrelevant. However, stats can change when an *event* occurs, whether that's something the DM says occurs or it's an action the player takes. The app allows the player to take relevant actions or to record relevant events that may affect the player's stats.

While the app has the ability to perform common actions and record common events, sometimes something will happen that could affect a player's stats in an arbitrary way. The app supports adjusting stats arbitrarily, and dependant stats recalculate automatically.

In general, the app responds to a player's actions or game events. For example, the player can choose to perform these actions or respond to these events:

- Make an attack
- Cast a spell
- Activate a feature
- Short/long rest
- Change prepared spells
- Take damage or heal
- Add or remove a condition
- Make a skill/ability check
- Make a saving throw or death save
- Roll initiative

A player can also arbitrarily adjust any stat or make any arbitrary dice roll.

## Stats

Stats are the core of the app. Any numeric value is stored as a stat. Stats have a "calc expression" from which they are calculated - this can be a constant, or an expression that depends on other stat values. Each stat also has an "adjustment" that can be arbitrarily changed. The stat's value is the calculated value plus the adjustment. When a stat is adjusted, it is recalculated, and any dependent stat is recursively recalculated. Thus, stats form a DAG. A stat's value can be referenced in many places. A curated, player-facing list of stats appears on the stats page (chosen at pack time), where they can be manually adjusted at any time — the correction surface for table events the app can't otherwise express. Internal stats — skill and save proficiency/expertise flags, the counter stats, formula intermediates — stay off-page on purpose: cards maintain them, and correcting a desync is re-equip or re-add, not a stat edit. Saving throws mirror skills here: each folds a `Save<Ability>Prof` flag into its formula (`SaveCON = ModCON SaveCONProf PB * +`), so the base class proficiencies are seeded flags rather than a hardcoded `PB +`, and a granted save proficiency (Resilient) is a flag write in onadd/onremove — exactly Scholar's expertise pattern, not a bespoke mechanism.

## Cards

Features, effects, items, and spells are one kind of thing — a *card* — differing only in which lifecycle transitions exist and what the metadata is. A card definition carries:

- a name and a description
- kind-specific metadata (an item's flags; a spell's level, school, time, range, duration, attributes)
- lifecycle expressions, run at the card's transitions
- any number of top-level hook expressions
- optionally, a widget row (viewDef) and private state slots

Every kind has an **assignment** — the membership the player holds: granted features, active effects, items in inventory, learned spells. Entering assignment runs `onadd` and leaving runs `onremove`, for every kind. The definition's top-level hooks register at onadd and unregister at onremove: assigned means hooked.

The kinds keep their narrower transitions: items have onequip/onunequip and onattune/onunattune; spells have onprepare/onunprepare and onunconcentrate. Every kind shares two invocations, deliberately distinct. **onuse** is the card's *verb* — play, with a per-kind contract: an item's Use action (returning whether a unit is consumed), a feature's activation, an effect's Use entry on its row menu (a true verb there is rare; see "Effects"), a spell's cast (receiving the effective cast level, and run by *every* cast path — the spellbook page, the spell detail, a scroll — so a spell's behavior can't be skipped by entering from the wrong menu). **onedit** is the card's *correction affordance* — bookkeeping, never rules-mechanical: mistakes at the table always need correcting, and card state is deliberately off the stats page, so a stateful card authors the editor its slots need. It is always authored, never a generated raw-slot editor, and the split keeps use and correction from sharing one expression (Magic Initiate's claim menu is an edit, not a use). Every kind surfaces the pair the same way: **Use** appears among the kind's card actions when the definition declares onuse, **Edit** when it declares onedit — the effect row menu and the item menu gain an Edit entry, and a spell's actions menu would too, should a spell ever keep state. Where [A] invokes the card directly — a feature row — it runs the sole declared expression, presents a two-entry Use / Edit menu when both exist, and does nothing when neither does ([Select] already reads the card). Behavior scoped to one of these windows is **declared with a scope**, not registered by hand: every hook a card carries names the window it lives for — `assigned` (the whole membership, onadd to onremove), `equipped`, `attuned`, or `prepared` — and the runtime registers it, owned by the instance, when that window opens and drops it when the window closes. A spell's attack offer is `prepared`-scoped, armor's stealth-disadvantage preroll `equipped`-scoped; neither writes code to register itself, and the lifecycle expressions carry only imperative work (deltas, state writes, alerts), never registration. Because the live hook list is thus a pure function of a card's definition and its current state, a save can restore it from data alone (see "Hooks", "Data Cards"). Per-fire gating on a predicate like `^Equipped` is for one-off decisions inside code that runs anyway, not for gating whole callbacks — with one sanctioned exception: behavior that needs *two* windows at once (worn *and* attuned) scopes to one window and checks the other's predicate in the expression, a deliberate choice over compound scopes (see "Inventory").

Lifecycle expressions, hook callbacks, offer actions, and widget bindings all run with the card as the **current entity**, which is what `^State`/`^SetState`, `^Equipped`/`^Attuned`, and `^Hook`/`^Unhook` resolve against.

**Private state** is every kind's working memory: named slots declared in the definition, initialized per instance at assignment, read and written only by the card's own code — cross-card influence flows through hooks, offers, and core stats, never another card's state. (Spell records don't carry slots at runtime yet — durable spell state lives on a companion effect until they do.) Card state must remain **user-editable** — mistakes at the table always need correcting — and the vehicle is **onedit**, or, for a card whose choices are setup offers, the **edit menu**: the feature row's Edit presents the setup rows — plus any "editoffers" extras, edit-only rows for state the setup never asked about (Magic Initiate's free-cast toggle) — as a PLAIN MENU with the remembered values in the dimmed column: random access, no check state, no Done row, [B] leaves (editing is revisiting, not completing; the CHECKLIST presentation belongs to the grant-time setup flow). Cards with non-choice state author an onedit (Exhaustion's rank adjuster, The Third Eye's toggle-and-choice reset, Arcane Recovery's used toggle). A flow is never authored under both keys — both entries of the Use / Edit menu doing the same thing is exactly the muddle the split removes. When a card's only interaction is maintaining its record, that flow is simply its onedit, and the single-expression dispatch makes [A] feel no different from a use (Exhaustion). The one omission is a card whose onuse already reaches every slot — Heroic Inspiration's two-way toggle corrects itself. The stats page edits the sheet; card state corrections live on the card.

**Every non-flavor rule an effect or feature carries must reach the player through code**, not sit as prose the player is trusted to remember — a held effect's details are exactly what gets forgotten mid-play. The bar is met three ways, in preference order: *implement* the mechanic (a delta, a roll modifier, a resistance); *remind* — an `^Alert` fired from the hook that runs when the rule is relevant (Blinded's auto-fail on a sight-based ability check, Hidden's reveal on a Verbal cast); or *gate* with a `^Confirm` at that moment (Spell Resistance's "spell damage — resist?", condition immunity's "apply anyway?"). Pure flavor is exempt, and so is a rule the app has no event to fire at — but those carve-outs are deliberate and bounded (see "Design Boundaries"), not a default. This applies to effects and features specifically, the kinds the player holds and forgets; a spell's cast is a deliberate act, not a standing rule.

Definition and assignment are separate: the ROM defines every wizard spell and every feature the app knows, inert until assigned — exactly like items the player doesn't hold. Scanning a physical card previews it and commits nothing on its own; a footer button defines it (if new) and optionally assigns it, while [B] discards the scan, defining nothing (see "Data Cards"). Both a non-ROM definition and an assignment are save-tracked. ROM defs and scanned cards share one structure — the same record shape, the same expression and description references, resolved against whichever block holds them.

**[Select] reads the card.** Anywhere a card surfaces in the UI — a row, a menu entry, an offer button — [Select] opens its definition in the card detail view (see "Descriptions"). The gesture is universal by design: if it came from a card, the player can always ask what it is.

## Effects

An effect is any ongoing state, such as a condition or an active spell. Effects are the card kind whose assignment changes constantly during play: a definition carries a name, description, optional widget row, hook behaviors, private state slots, and optionally an onuse (a true verb, rare for effects) and an onedit — the correction affordance a stateful condition needs, surfaced as Use and Edit entries on the row's menu when declared (see "Cards"). Maintaining a condition's record is editing, even when it's the row's only interaction: Exhaustion's rank menu is onedit alone, and the single-expression dispatch keeps it one press. Instances are added and removed all session. State is instance-scoped, so stateful instances coexist freely — the old rule that stat-owning effects must be singletons died with owned stats. Active effects appear on the effects page as name rows — same-name instances collapse to one row (see "Dependent effects") — and [A] opens the row's menu: Use and Edit (each present when the definition declares it) and "Remove Effect", which targets an exact instance (the menu lists them by source when several share the name). The action menu's "Add Effect" adds any defined effect manually (conditions, mostly); when the chosen effect is already active, it opens the existing row's menu instead of silently no-op'ing — landing the player where the row's entries live, which is how a DM-announced Exhaustion level gets recorded (Edit → "Add a level"). Manual adds are always version 0 — one manual instance per name; coexisting same-name instances come only from card-sourced adds (spell effects versioned by their source, dependents by theirs). Nothing mechanical is lost — same-label offers collapse anyway — and the rare bookkeeping case (a second ally's Bless outlasting the first) stays with the table. Adding registers the definition's hooks; removing unregisters them. Because an effect may remove itself from inside its own hook (Concentration failing its save), hook firing snapshots the callback list before running it.

An instance is identified by (name, version). The name identifies the definition; the version disambiguates instances. Singleton effects (Poisoned) always use version 0, and re-adding an existing instance is a no-op — AddEffect is idempotent, and the instance keeps its state (re-adding Exhaustion must not reset its rank). Effects that can coexist derive their version from their source: two castings of Bless from different casters are two instances, which is rules-correct bookkeeping — "the effects of the same spell cast multiple times don't combine. Instead, the most potent effect ... applies while their durations overlap", so when one caster's concentration breaks, the other casting continues. The benefit applying only once per roll is encoded in the roll flow: hook offers with the same label collapse to one (see "Rolling Dice").

**Condition immunity** rides the same shape as damage resistance, one level up. Before it creates a *new* instance, `AddEffect` fires a **"preadd"** hook with the name being added; a handler on any active card may inspect it and, after confirming with the player, veto the add with `^Prevent` — the effect-add analogue of a "predamage" callback cutting `Damage`. Immunity is therefore *behavior, not a declaration*: Petrified carries `preadd: "Poisoned" = [ … ^Confirm … ^Prevent ] ?` exactly as it carries `predamage: … ^Resist` — no immunities list, no new state, the name check is the filter. The confirm is deliberate: the player can always answer "I'm immune, no effect" *or* "the table says I take it anyway," so immunity surfaces rather than silently swallowing an add (the case the design used to leave entirely to the table). It fires on *every* gameplay add — the manual Add Effect flow, `^AddEffect`, `^AddDependent`, `^AddSpellEffect`, `^Concentrate` — because it lives in `AddEffect` itself; the only path that skips it is save-restore, which rebuilds instances directly (re-prompting immunity on reload would be wrong). Idempotence comes first: the exact-(name, version) no-op above precedes the hook, so "preadd" sees only a genuinely new instance — a new name, or the same condition from a *new source* — and an immune condition prompts once per distinct source, never on a same-source refresh. A vetoed add creates nothing: no instance, no hooks, no onadd.

Removal comes in two granularities: by exact instance (the effects page) and by name, any version (^Concentrate, longrest self-removal). Either way, removal cascades to the removed instance's dependents (see "Dependent effects").

Stat-touching effects apply deltas in onAdd and reverse them in onRemove — never absolute values. A delta lands in the stat's adjustment (that's what the calc/adjustment split is for; no intermediary "mod" stats), and deltas commute: any combination of effects on the same stat composes, removes in any order, and preserves the player's own adjustments underneath (Mage Armor's +3 to AC alongside a future +2 from Shield of Faith).

A binary state that several sources can impose at once — a zeroed speed, a stopped tongue — is not a delta on the target stat but a **counter stat folded into the formula**: each source deltas the counter (+1 on, −1 off; deltas commute, so any number of sources compose and unwind in any order), and the core formula reads "positive = imposed". Speed's formula yields 0 while `CantWalk` is positive, and a Verbal-component cast asks Cast / Don't Cast while `CantSpeak` is positive (see "The Spellbook"). The same pattern gives cards world-state they can't otherwise see: armor and shields bump `WearingArmor` / `WieldingShield` in their equip edges, so Bracers of Defense can ask "am I unarmored?" (see "Inventory").

**A spell leaves an effect when it sets the E attribute**: on an E-attr cast the flow calls `^AddSpellEffect`, adding the effect def matching the spell's name when one exists (authored mechanics apply) or a generic "Spell (Name)" reminder row otherwise, versioned by the source spell. E is the one-letter opt-in — invisible in the UI — that replaces an `onuse: _ "<Name>" ^AddSpellEffect` line; a spell whose ongoing row is differently named (a cast-time variant, a condition) simply omits E and adds its own row, with no auto-row to collide with. A concentration spell that also sets E gets its row alongside the automatic Concentration instance, and the runtime keeps the pair in sync from either direction — removing Concentration removes the spell's row, and removing the spell's row removes Concentration, version-checked so a stale row can never end a later, unrelated concentration. Removal of an absent effect is a no-op, so the cycle converges: whichever row goes first takes the other with it. Card code participates only off the beaten path: onunconcentrate is the spell's custom cleanup for casts that added more than their own row, and `^NoConcentration` is the per-cast opt-out for spells whose upcast sheds concentration (Bestow Curse at 5+). The cast also **seeds the new instance's cast level**: when the effect declares a conventional `CastLevel` state slot, `^AddSpellEffect` writes the effective level into it, so an upcast-scaling ongoing effect (Magic Weapon's +2/+3, a leveled buff) can read `"CastLevel" ^State` — the level its `E`-attr companion otherwise can't see, since the row is added by the flow, not the spell's onuse. Seeding never *lowers* the slot: a recast at a lower level keeps the higher seed — "the most potent effect … applies while their durations overlap" — and the slot resets only when the instance is removed and re-added fresh.

**A buff that can land on another creature gates its self-tracking.** A spell whose beneficial effect targets "a willing creature" — self *or* an ally (Mage Armor, Haste, Protection from Energy) — must not silently apply its row and deltas to the caster: cast on an ally, the caster would hold a buff they don't have; auto-applied only on self, a self-cast ally-buff goes untracked. So the spell asks at cast — `"Apply to yourself?" "You" "Ally" ^Confirm` in onuse — and adds the effect only on *You* (a cast on an ally tracks nothing on this sheet, beyond an optional reminder). These spells omit the auto-`E` attribute and add conditionally in onuse, the way a cast-time variant does (Fire Shield). Self-range buffs (Shield, Blur) need no gate; enemy effects never track on self at all. This covers roughly two dozen spells — the ones already coded (Haste, Mage Armor, Invisibility, …) currently mis-apply on an ally and the gate is a bug fix, while the prose ones (Stoneskin, Fly, True Seeing, …) gain the self-effect and the gate together.

### Dependent effects

A condition often arrives as the consequence of something else: Petrified means Incapacitated; a spell may impose Restrained. A card adds such a consequence as a **dependent**: `"Incapacitated" ^AddDependent` adds the named effect versioned by the *adding instance's identity* (name and version combined), so consequences from independent sources coexist as instances — Petrified's Incapacitated and a spell's Incapacitated are two instances of one definition. Removal cascades **one way**: removing an instance also removes every instance versioned by it, recursively (removing Petrified removes its Incapacitated; removing the spell that petrified removes both), while removing a dependent never touches its source. The player stays Incapacitated until the last source goes, with no counting anywhere — it falls out of instance identity. Symmetry costs the author nothing: the onadd line has no onremove partner, because the cascade is the automatic reverse.

Display collapses what identity keeps apart: the effects page shows same-name instances as one row, its widgets bound to the oldest live instance (in practice a non-event: stateful effects are singletons, so a stateful row almost always has exactly one), and the row's menu lists the instances by source, for inspection and exact removal. The collapse rule is also what distinguishes the kinds' duplicates: a feature's version is *identity* — which variant it is, "Magic Initiate (Wizard)" — so features list individually; an effect's version is *provenance* — which source caused it — so effects collapse, and the sources become inspection material. (Items dedupe by quantity; see "Inventory".) Hook behavior needs no special casing — same-label offers already collapse (see "Rolling Dice") — but stat work in a multi-source-capable condition must follow the counter convention above: each instance's ±1 composes, while absolute sets and direct target-stat deltas are for singletons only.

The source needn't be an effect. A **feature** adds a dependent the same way — The Third Eye's activation adds a generic **Darkvision** effect versioned by the feature's identity — so a reusable effect (Darkvision is granted by races, items, and spells alike) lives as *one shared definition*, and each grantor's instance is told apart by its source. This is the general shape for a **shared** effect — one more than one source grants (a condition, a sense): its own definition, added by name (`^AddDependent "Darkvision"`, `^AddEffect "Blinded"`). An effect *unique* to one card is the opposite case: it rides inline as that card's companion, delivered by name-match (a spell's own row via the `E` attribute) — see "Data Cards" for the one-logical-card-per-file rule and how physical cards differ.

A source can also remove its own dependent **early**, before the cascade would — The Third Eye clears its granted sense on either rest hook while the feature itself stays granted. This is a **source-scoped removal**: remove the instance *this* entity added, by (name, my identity). It is the proper inverse of the dependent add, and distinct from plain `^RemoveEffect`, which removes *every* instance of a name and would take an unrelated Darkvision (a racial trait's) with it. So the two pairs are: `^AddDependent`/`^RemoveDependent`, keyed on the current entity; and `^AddEffect` (explicit version) / `^RemoveEffect` (all instances of a name), keyed on neither. A feature that grants a dependent and is itself revoked mid-effect relies on the same cascade — revoking the source removes what it sourced — which for a feature source runs at its revoke edge.

The Concentration↔spell-row linkage (below) is this cascade's specialized, *bidirectional* sibling — removal from either side removes the other — and it stays its own mechanism.

### Concentration

A singleton effect, installed automatically: Spellcasting's "spellcast" hook checks the cast spell's Concentration attribute and calls `^Concentrate`, which removes any existing Concentration instance and adds a new one with the spell's id as the version — one concentration at a time, and the instance knows its spell. Because that replacement is the classic table loss, a Concentration cast made while concentration is in force confirms at the cast gate first, naming what breaks ("Breaks concentration on Witch Bolt" — Cast / Don't Cast); declining cancels the cast before anything expends, exactly like the Verbal-component gate. It removes itself on "longrest" (sleep drops it).

Its "damage" hook rolls the CON save: DC = max(10, half the damage), rolled through the roll dialog like every other roll — so Portent and Heroic Inspiration offers apply to concentration saves with no additional design. It parks `CurSave` and `ConcSave` in the flow before rolling, so riders that care about the save's ability or about concentration specifically (War Caster) can gate on them (see "Roll context"). The callback compares the dialog's returned total against the DC and removes the effect itself on failure (alerting the player); a dismissed dialog changes nothing. The dialog's info line carries the provenance: "Concentration: CON save DC 14 on damage".

Removing a Concentration instance — the failed save, a replacement cast, longrest, the effects page — fires the version spell's **onunconcentrate** (custom cleanup: Witch Bolt's arc), then the runtime removes the spell's own effect row. The linkage runs the other way too: removing an effect row that belongs to the concentrated spell — the authored def bearing its name, or the generic row versioned by it — removes Concentration, and only then; the version check means a leftover row from an earlier cast can't break a later concentration. Dropping either row from the effects page keeps the state in sync, with no card code involved. The per-cast opt-out, `^NoConcentration`, quietly drops the just-installed Concentration instance without the cleanup cascade — the spell's row stays, for upcasts that shed concentration while the spell persists.

## Features

Features are capabilities a player holds — class features, feats, racial traits. A feature may keep private state, may draw itself as a widget row on the features page, and may be used by the player.

A feature is defined by its name, description, private state slots, view expression, onuse and onedit expressions ([A] on the features page dispatches between them — see "Cards"), optional onadd/onremove lifecycle expressions, and scoped hook behaviors — all expressible in the data card format. Definition and membership are separate, exactly as for items and effects: the ROM (and scanned cards) *define* features, inert until *granted*. Granting runs onadd and revoking runs onremove — grant and revoke are the assignment transitions — and the definition's `assigned`-scope hooks register for exactly that window. The granted set is an ordered list of instances, mirroring the inventory; a feature is no longer a definition that "is" its own single grant. The features page shows the granted set in **descending `viewpriority`** — a generic integer attribute, 0 when unspecified — with ties keeping grant order, so a card can pin itself toward the top of the page without the grant sequence dictating the layout.

Every instance also records **who granted it**: its `source` is the granting entity's source id (the effect-source formula, `def->id ^ version`), stamped from the current entity at grant time — 0 for player/system grants (creation picks, scans, the level kit). Learned spells carry the same tag (the learner's source id), and applied effects always have. One id therefore ties an instance's whole footprint together, and **revokes cascade**: removing a feature removes the effects it applied, forgets the spells it learned, and revokes the features it granted — recursively (Sage → its Magic Initiate → its claims). Cards never hand-track what they granted; the only card-side unwinding left is what the engine can't see (stat deltas — `^RevertBumps`, proficiency flags). The save format (v4) persists both source tags, so a restored character cascades identically; older records refuse to load per the no-migration rule.

An instance is identified by (name, version), the same shape effects use, and an instance reads its own version with `^Version` (features and effects both — a card reading its flags-state, just as items read `^Equipped`/`^Attuned`). Ordinary class features and feats are singletons (version 0). Version carries the repeatable case — one feat held more than once as several instances of one definition. Magic Initiate (taken twice here) folds into a single definition this way: each grant's version is the hash of its class list ("Wizard", "Cleric"), so the two coexist, display as "Magic Initiate (Wizard)" / "(Cleric)" through the same "Name (Version)" label effects use, and the one definition's code reads `^Version` to know which list to claim from. That is the first planned use; the identity, the `^Version` read, and the save format already account for it.

A feature's state lives in its private slots (see "Cards"): toggles, counters, foretold dice, spell claims — initialized per instance at grant, so a regrant starts fresh, and freed at revoke. State keeps the card self-contained (a scanned card brings its slots, colliding with nothing) and instance-scoped: both Magic Initiates use the same slot names, each reading its own instance's. Widget bindings read state through the current entity, and a `^SetState` write **rebuilds the row** — the view is a pure function of the card's state (see "Feature Views"), so a state-bound label refreshes, not only binding widgets — then the page relayouts and repaints; viewDefs that reference core stats (the slot charges) still repaint on those stats' observers.

A feature carries **level** and **subclass** attributes — the level it is automatically granted at, and the subclass it belongs to (empty for base-class features). Leveling up adjusts the `Level` stat (so every Level-derived stat recomputes) and then scans the defined features, granting any whose level matches and whose subclass is empty or matches the character's `Subclass` stat and isn't already held (see "Stats"). A "Wizard Subclass" feature sets the `Subclass` stat and displays it. (The Level Up flow and its checklist are planned; the attributes are the settled part.)

### Feature Views

Features must be expressible on a data card, so a feature's view can't be custom code. Instead, a feature's view is a Statlang expression that builds the feature's row on the features page out of widget primitives. The expression runs when the row is built, and **re-runs whenever the instance's state changes through `^SetState`**, so the row is a pure function of the card's state (the same principle the hook list follows): each primitive is a trap that pops its arguments, creates a view, and pushes it. The views left on the stack when the expression finishes become the row's widgets, laid out left to right. This is what lets a widget built *from* state at build time — a `^Label` reading a state slot — refresh on edit; the binding widgets below re-read their quote on every redraw as well, two paths to the same currency. This is uniform across the kinds: item and effect rows rebuild on `^SetState` the same way.

A widget argument that reflects a value — a stat or the card's state — is a quoted expression: the widget keeps the quote as a live binding and re-evaluates it whenever it redraws (with the card as the current entity, so `^State` reads resolve). A quote can push more than one value, so one quote can bind a widget's whole value shape:

- `^Label`: a string, literal (`"Portent" ^Label`) or read from state (`"ScrollSpell" ^State ^Label` shows the held spell's name, refreshed when the row rebuilds); an unset slot (hash 0) is an empty label
- `^Spacing`: blank space between widgets
- `^Value`: a number: `[expr] ^Value`
- `^Check`: a checkbox: `[toggle] ^Check`
- `^Charges`: charge slots against a total — a rectangle divided into checkbox-sized squares, one per charge; a spent charge draws a filled square inside its slot, leaving 1px of space: `[L1Slots L1SlotsUsed] ^Charges`
- `^Fraction`: the same used/total binding drawn as "3/15", for pools too large for pips
- `^Spent`: a number paired with a toggle, struck through when the toggle is set: `["Portent1" ^State "Portent1Used" ^State] ^Spent`
- `^Options`: a string chosen from a list by a stat value (e.g. The Third Eye's active effect)

For example:

```
"Heroic Inspiration" ^Label ^Spacing ["Inspiration" ^State] ^Check
"Lucky" ^Label ^Spacing [PB PB "luck" ^State -] ^Charges
```

These widgets are the same view types used in the rest of the UI, not parallel "dynamic" types. A control view reads its value through a "get value" callback; a widget built by a trap is the same view with its callback bound to the quote, evaluated in a fresh calc state on each draw. Dynamic construction is the only difference: trap-built views are heap-allocated and owned by the feature row, which releases them through the view's destroy callback, while statically-defined views leave it unset.

Widgets are not editable — they only reflect values. The features page owns the cursor: the D-pad selects a feature row, and [A] dispatches to the feature's onuse / onedit — the sole declared expression directly, a two-entry Use / Edit menu when both exist, nothing when neither does (see "Cards"). Either expression can update stats or state directly, or call traps that run arbitrary dialog flows (choosing a spell to cast, picking an effect to add). Corrections follow the per-card rule (see "Cards"): core stats on the stats page, card state through onedit.

Rows stay current through two channels: a granted feature observes the core stats its view expression references — found by scanning for symbol references — and invalidates its row when one changes, while state-bound widgets repaint through `^SetState`'s notification. Either way the row is right no matter what changed the value: the feature's own use, a hook fired by some flow, or a manual adjustment.

### Spellcasting

The Spellcasting feature owns the prepared-spells list and the slot machinery. It has **no onuse** — deliberate casting lives on the spellbook page, and an attack spell's cast rides its attack flow (its `{"spell" <name>}` listattacks record) — so [A] on its row opens its EDIT MENU: the setup rows (Cantrips / Spellbook / Prepared Spells), random access. Among them:

- **Prepared Spells** runs one Choose-N dialog (see "UI Architecture") over the book's leveled spells against PreparedSpells, pre-checked with the current prepared set; committing syncs the user list to the checks. Cantrips never appear: 2024 cantrips are **known, not prepared** ("You know three Wizard cantrips of your choice"), so every known cantrip is always ready — Spellcasting's `^PreparedList` claims them alongside the user list. Feature-claimed spells stay out too: they're prepared regardless and don't count against the maximum.

Casting a spell — from the spellbook page's actions menu or its spell detail — collects the cast offers (see the "castoffers" hook); a single enabled offer runs directly, otherwise a menu shows every row — the upcast choice among slot levels, a ritual, a free cast. A row with an expendable pool draws its charges strip (declared in the offer as used/total; the shared squares) beside the label, and a spent pool's row shows disabled — dim, unchoosable — instead of vanishing, so the upcast choice is made against what remains.

The list the player edits here is Spellcasting's answer to the "preparedspells" hook; features with always-prepared spells answer with their own (see "The Spellbook").

On "castoffers", Spellcasting carries ten separate hook entries — one per slot level plus a cantrip entry (hook names repeat freely; each entry is an independent callback). A level entry gates on the spell being in the book or claim-prepared (`^SpellPrepared`/`^SpellKnown`), castable from that level, and the level unlocked (its slots stat nonzero), then offers "Level N" with the level's used/total pool — action `[N ^ExpendCast]` while a slot remains, action 0 (a disabled row, strip filled) when spent. The cantrip entry offers a bare "Cast". The enumeration lives in card statlang — no trap owns it, so a scanned class card could offer differently. On "longrest", Spellcasting does two things: it clears all nine used-slot counters ("You regain all expended slots when you finish a Long Rest") — slot lifecycle belongs here — and it offers **Change Prepared Spells**, a checklist item opening the same Prepare picker as its activation menu. Preparing spells is available at any time, so the offer gates nothing; the long rest is simply where the app *prompts* the choice.

The PreparedSpells maximum and the KnownCantrips count (the learn caps at levels 1, 4, and 10 — cantrips are known, never prepared) are semantically Spellcasting's, but they're formulas over Level, so they stay in the core sheet until dynamic stats support calc expressions. Cantrip replacement ("Whenever you finish a Long Rest, you can replace one of your cantrips from this feature") is not yet built.

### Ritual Adept

Offers "Ritual" on the "castoffers" hook for any spell in the book with the Ritual attribute — prepared or not ("You needn't have the spell prepared"). The action expends nothing; the cast fires "spellcast" with slot level 0.

### Scholar

Expertise in one chosen skill. Each skill folds proficiency and expertise flag stats into its formula (`Arcana = ModINT ArcanaProf PB * + ArcanaExp PB * +`), so the bonus tracks PB as it grows. Scholar records the chosen skill's expertise-flag id in a state slot; since `^Set` pops its target hash from the stack, the claimed flag sets indirectly. Changing the choice clears the old flag and sets the new one — and never touches proficiency, which isn't Scholar's to manage.

The skill is chosen in **onedit** — a claim, not a verb — from a menu of the six options via `^Menu`, a generic chooser trap taking a list of labels and pushing the chosen index (the quote indexes a parallel list of flag ids with `@`); with no onuse, [A] opens the editor directly. Eligibility — "in which you have proficiency" — is left to the player.

### Magic Initiate (Wizard, Cleric)

One feature per spell list — the feat is repeatable, and this character has both. Each claims three spells in state slots: two cantrips and one level-1 spell, chosen through its two setup rows ("Two Cantrips", "Level 1 Spell" — `^ChooseSpells`, which picks ids without touching the book) at grant and corrected later through the edit menu. The claims answer the "preparedspells" hook, so the spells are always prepared, don't count against the maximums, and can't be accidentally swapped out. Both instances use identical slot names — instance scoping, not name mangling, keeps them apart.

The level-1 spell gets one free cast per long rest: a "castoffers" offer carrying a one-cell pool (0/1; the action sets the used toggle, "longrest" clears it) — spent, it offers the disabled row with its cell filled.

The edit menu carries an **"editoffers" extra row** the first-run setup never shows: **Free Cast**, toggling the used flag (value column reads Used/Ready) — the table correction for a mis-tapped cast. The feature's verb lives in its castoffers offer, not onuse, so [A] opens the edit menu directly.

### Heroic Inspiration

A toggle in state, flipped by onuse (the DM grants it; the player flips it on — and off again for corrections). Its "postroll" hook offers rerolling any one die of any roll, expending the toggle. (The 2024 rule is per-die, not per-roll: with advantage the player rerolls one of the two d20s, and a single damage die can be rerolled out of a pool.)

### The slot-recovery dialog

A reusable chooser for restoring expended slots, shared by Arcane Recovery and Expert Divination. It's driven by a budget and rows of (label, total, used, cost); a trap (`rows budget info ^PickSlots`) runs it and pushes the resulting used counts plus a confirmed flag (0 on cancel, the counts unchanged), and the caller applies them with `^Set`, gated on the flag — the dialog chooses, the feature spends.

Each row mirrors the features-page charges element: all of that level's slots as squares, spent ones marked by the inner fill. [Up]/[Down] select a row; [Left]/[Right] adjust its used count. Decreasing recovers a slot — its inner fill clears — when the row's cost fits the remaining budget; increasing undoes a recovery, refunding the budget. Used never rises above where it started: the dialog only restores. A footer shows the remaining budget live.

### Arcane Recovery

Offers itself on the "shortrest" hook while its used toggle (state) is clear. The action opens the slot-recovery dialog with a budget of half the wizard's level rounded up, one row per slot level from 1 to 5, and cost equal to each row's level, then sets the toggle; "longrest" clears it. **onedit** flips the used toggle — the table correction, mirrored live by the row's check widget.

### Portent

Two foretold-die values and two used toggles in state, rerolled and cleared on the "longrest" hook. On the "preroll" hook, it offers an alternative roll action on any D20 Test (including death saves), substituting a portent die for the test die (see "Mode traps").

Portent also applies to D20 Tests "made by you or a creature that you can see" — rolls that never touch the app. Activating the feature covers those: a trap runs an inline selection over the row's own Spent widgets, so the cursor moves between the two foretold values right on the features page, [A] toggles a value's used state, and [B] ends.

### Memorize Spell

Offers itself on the "shortrest" hook; the action is the prepare flow restricted to a single swap of a level-1+ spell. No state — the once-per-rest shape is the offer itself.

### Expert Divination

A "spellcast" consumer: when the cast expended a level 2+ slot and the spell's school is Divination (`^SpellSchool` reads the record), it opens the slot-recovery dialog with a budget of 1, cost 1, and rows limited to expended slots below the cast's level and no higher than 5. No state — it isn't rest-limited; it fires on every qualifying cast, and silently skips when no slot qualifies.

### The Third Eye

A used toggle and the active choice in state. Activation — **onuse**, refused while used — picks Darkvision, Greater Comprehension, or See Invisibility (free cast) via `^Menu`, adds the chosen effect, records the choice (the row's `^Options` widget displays it), and sets the toggle. **onedit** is the fix-up the rest-gate would otherwise lock in: set or clear the used toggle, change or remove the recorded choice. Both rest hooks ("shortrest", "longrest") remove the active effect and clear both slots — the benefit lasts until a rest, and the feature can't be used again until one.

### Spell Mastery

Two claim slots — a level-1 and a level-2 spell — answered to "preparedspells", each with an at-will free-cast offer on "castoffers" (no charge tracking; it's at will). The claims edit through their setup rows, like Magic Initiate; with no onuse, [A] opens the edit menu directly.

### Signature Spells

Two claim slots for level-3 spells, answered to "preparedspells"; each gets a free-cast offer gated on its own used toggle, cleared on both rest hooks. The claims — and a stuck used toggle — edit in **onedit**, like Spell Mastery.

## Leveling Up

Leveling up is a flow the player runs from the action menu's **Level Up** entry. It confirms first ("Level up to 8?") — choosing it cascades every Level-derived stat and ends in a save checkpoint, so an accident is expensive — then does three things, in order.

First, it raises the **Level stat** by one and recalculates. New vitality arrives as current HP too: whatever Max HP the whole flow gains — the level's own points, a checklist CON bump, Tough's +2 — heals the character by the same amount when the checklist closes. Most of a level's mechanical effect is already formulas over Level — proficiency bonus, hit-point maximum, spell slots, cantrip dice, the prepared maximums — so those move on their own the moment Level changes; the flow exists to drive the *choices* a level brings, not the arithmetic. (Level is an ordinary stat, so a table can also just edit it on the stats page; Level Up is the guided version that runs the choice flows too.)

Second, it fires the **"levelup" hook**, collecting each assigned card's offered actions (action, label) the way a short rest collects its offers, and presents them in a **checklist**. The hook is offer-*or*-work, like "longrest": a callback may instead do its automatic per-level bookkeeping silently and leave nothing — Tough adding its +2 hit points — while choices become checklist items. These are the per-level choices a card the player *already holds* makes: a feat that grants an ability score increase, Spellcasting offering to learn new spells, a class feature with a per-level pick. An offer can be as small as an alert reminding the player of something the app can't automate.

Feature grants ride the hook too — **the class card is the grant engine** (decision 2026-07-22, third revision: first the checklist granted, then grants ran inline after the hook, then a C scan granted before it; the scan now lives in data). The Wizard card's "levelup" callback fires `"Wizard" ^GrantClassFeatures`: a quiet **catch-up** grant of every defined feature of that category whose `level` attribute has *arrived* (level ≤ Level, `subclass` empty or matching the `Subclass` stat, not already granted). Catch-up rather than exact-level is the load-bearing choice — the trap is idempotent, so the class card also fires it from `onadd` (a class card added to a leveled character pulls in everything owed — the save-migration path), and the **subclass card fires it from its own pick**: "each of your subclass's features that are of your Wizard level or lower" arrive the moment the choice is made, however late. Grants stay **silent** — a gain that needs no decision never sits in a menu, a missed press must never cost a feature, and nothing interactive is sprung on the player. `onadd` carries mechanics only (deltas, flags, registrations, at most a one-line alert); a feature's *choices* belong on the **checklist**: the flow pushes newly granted features' pending **setup rows to the checklist's front** (first-assignment choices before the recurring offers), and when a checklist item itself widens the grants (the level-3 subclass pick), the newcomers' setup rows **join the open checklist immediately** — appended ahead of Done, the window regrowing in place — so the subclass's features are picked up in the same sitting. One honest limitation: a feature granted during the hook's own firing answers "levelup" from the *next* level on (the collection snapshot preceded it) — its same-level interaction is its setup rows, which is where first-assignment choices belong anyway. A per-level offer distinguishes gained-level work from later-level work by reading `Level`.

The **checklist** is a menu variant for walking a set of one-time steps (see "UI Architecture"). Like a menu, the D-pad moves a cursor and [A] runs the selected item, which runs to completion and returns to the checklist; unlike a menu, a run item then draws with a checkmark and the cursor advances to the next unrun item, so the player sees what remains and works down the list. [B] leaves. The title reflects the new level ("Level 8").

The offer checklist's full contract, then. The "levelup" hook carries only the RECURRING per-level offers of already-assigned cards (Spellcasting's two-spell growth, a savant's new-slot-level pick); a card's **first-assignment choices live on the "setup" hook**, named for the card's benefit headings (Spellcasting's Cantrips/Spellbook/Prepared Spells, Magic Initiate's Two Cantrips/Level 1 Spell). **The flow runs setup itself, after onadd**: a *standalone* grant (the creation kit's, a grant from a menu) opens the card's setup checklist inline, titled with its name. A grant made from *within a running checklist* — Versatile picking a feat, a background granting its origin feat — does **not** nest: the granted card's setup appears as a new row appended to the open checklist (offers.c `AppendPendingSetup`), so the player picks the feat and then works its setup as another item in the same list, never a dialog-within-a-dialog. Re-granting an already-granted card is a no-op on the grant; its setup row is already present for editing.

Setup items are **editors, not one-shot steps**: every item REMEMBERS its choice in the card's state, applies it immediately (no pending state), and re-running it pre-checks the remembered choice for changing — the slot-remembered spell picks (`^ChooseSpells` for claims, `^LearnPicks` for learned spells, which unlearns removed picks), the remembered bump distribution (`^AbilityBumps` slots, reversed by `^RevertBumps`), the pre-selected `^Choose` menus. **Completed items never vanish**: an offer's third stack value seeds its row checked with the remembered choice in the dimmed column (a string; 1 for a bare check), and an action's returned value updates it live, the list re-laying-out around it. Removal cascades: revoking a card unwinds its remembered choices (a background reverts its bumps and revokes the feat it granted, whose claims vanish with its instance).

Short and long rests use the same checklist. A rest's effects divide in two: the **automatic** — applied with no decision, in C or by recharge callbacks (hit points to maximum, spell slots restored) — and the **interactive** — what the player chooses or must act on. A Long Rest confirms before anything applies ("Take a Long Rest?"): its automatic half fires the moment it's chosen and the completed rest saves, so an accidental press would be the most destructive in the app; a Short Rest applies nothing automatic and needs no gate. Only the interactive half becomes checklist items: card offers through the rest hook, plus the rest flow's own built-in steps. A short rest's built-in steps are **Spend Hit Dice**, present when Hit Dice remain and HP is below maximum, and **Attune**, present when an unattuned attunable item exists and an attunement slot is free. An action being freely available otherwise does not exclude it — the rest is where the app *prompts* the choice, just as Level Up prompts a level's choices though Level itself edits freely on the stats page. Re-preparing spells is the canonical long-rest item on exactly this basis.

## Character Creation

The boot flow is two full-screen root views trading the screen — the **splash view** and the **create-character view**. Each sits at the bottom of the run stack while its dialogs run nested over it, so every dialog's hole repaints on close: the containers play the page-list role before the page list exists (see "UI Architecture" on the update region).

The **splash view** owns the title image (the PackImage wizard) and the **save slots** in a window over its lower third — left-aligned, single-spaced rows in the standard window chrome; the save menu lives right on the splash, no Continue hop. The window shows each record by its character's **name** (the one place a character's name appears) plus ONE **New Game** row while a slot remains free — never a stack of empties. [A] on an occupied slot loads that character and launches the page list; on an empty slot it starts character creation (refused with an alert when SRAM can't fit a minimal new record). [Select] on an occupied slot offers **Delete** behind a confirm (destruction with no correction affordance — the drop-item rule); deletion compacts the records and the slot rows rebuild in place. Three slots is the fixed capacity: with all three occupied there is no New Game row, and a fresh cartridge shows just the one.

New Game hands off to the **create-character view**: the onboarding rail. The screen splits into a 50px left column (window gray) holding a vertically centered checklist of the creation steps — **Name**, **Base Stats**, **Species**, **Background**, **Skills**, **Spellcasting**, **Done** — and a right column of the ordinary field where each step's dialogs run. Creation is **not a level-up** — Level is set to 1 directly and the **Wizard class card** granted quietly when the view opens (its `onadd` runs `^GrantClassFeatures`, pulling in the level-1 features); no levelup hook fires.

The rail navigates freely: [Up]/[Down] move, [A] runs the selected step, and completing a step through its own Done **auto-launches the next**, so a straight run walks Name → Done without touching the rail; finished steps draw checked. **[B] inside a step returns to the rail** — never costing a choice: every step is sticky and remembers its state (the keyboard resumes the name, the point-buy reopens on the committed scores, Spellcasting/species/background setup checklists reopen with their remembered picks, and a pick is only unwound by choosing a *different* card, cascading through everything its choices granted). [B] on the rail leaves for the splash behind an abandon confirm; abandoning scrubs the half-built character (all grants revoked with their cascades, spellbook reset, Level 0). Nothing persists until the final **Done**, which requires a name, sets HP whole, and writes the record — then the page list launches.

The steps themselves: **Name** is the keyboard dialog (up to 15 characters, the save record's label); **Base Stats** the "Choose Base Stats" point-buy picker; **Species** and **Background** the marker-attribute pick menus ([Select] reads the card, the standing pick preselected) followed by the picked card's setup checklist (Human's Skillful/Versatile, a background's Ability Scores — a granted origin feat surfaces as its own row on that same checklist, not a nested dialog); **Skills** opens the Wizard class card's **Choose-2** skill-proficiency multi-select (`^ChooseProfs`, the "Skills" dialog — the same one the feature's Edit re-opens); **Spellcasting** — last, so lineage and feat spells are already in place — the kit's setup checklist (Cantrips — learn 3, Spellbook — learn 6 level-1 spells, Prepared Spells — choose 4). Starting equipment needs no step: the class and background cards grant their option-A gear (and gold) from `onadd` via `^AddItem`.

Creation owns seeding: the kind inits are pure registration, the old fixed dev loadout is gone, and a fresh character is assembled by the same level attributes and hooks that drive every later level.

## Rolling Dice

Dice rolls are common. A roll is described by a spec: a list holding the roll type (which includes options such as advantage or crit damage) followed by any number of dice groups. Each dice group is a (num, die, mod) list, so a spec is a nested list, e.g. `{type {1 20 0} {1 4 2}}`. Putting the type in the spec list means hooks can read it (`spec 0 @`) and traps can change it.

A group may carry an optional fourth element, its **source** — the name hash of the card whose trap contributed it. Card code never writes it: `^AddGroup` stamps rider groups with the current entity, and a roll's ENTRY stamps the primary group with the initiating card (rider continuations never restamp it); player-added groups have none; readers index 0–2 as ever. The rows draw no source label — there's no room — but [Select] on any group row answers "where did this come from?" with the source card's detail (alongside Remove, in the row's menu): the primary row opens the casting card itself, a rider row its contributor. Who set an advantage bit is deliberately *not* tracked — the mode bits are set-only ORs, anonymous and order-free by design (see "Design Boundaries").

A group's num may be 0: a modifier-only group with no result slots, for flat contributions like Unarmed Strike's 1 + STR damage — the roll's total is just the modifiers, and the dialog still runs so riders can add real dice. Group sign lives in num, so a zero-dice group is always positive; a negative flat contribution is a negative mod.

Roll type is a bitmask, with one bit for each of:

- Bit 0: Ability check
- Bit 1: Saving throw
- Bit 2: Attack roll
- Bit 3: Damage roll
- Bit 4: Healing roll
- Bit 5: Hit dice roll
- Bit 6: Death save
- Bit 8-9: advantage:
  - 0: normal
  - 1: with advantage
  - 2: with disadvantage
  - 3: normal
- Bit 10: with crit damage (double dice result)

When bits 0-7 are all zero, the roll is a generic roll.

The "roll dice" flow begins with a spec:

- The "preroll" hook fires. Each handler is given (spec, results) and can transform the roll arbitrarily — writing group slots directly, or reshaping through traps. Each handler can also offer an alternative roll action.
- The roll dialog is shown. It allows the player to edit each group spec and options. Each roll action is shown as a button. The default action is simply "Roll".
- If the "Roll" action is chosen, the dice are rolled. If exactly one of the advantage bits is set, and the first dice group is 1d20, 2d20 are included in the results. If crit is set, the dice are rolled twice and all are included. So for (1d20, 1d4+2, advantage), the results might be (8, 17, 3). For (2d8+4, crit), the results might be (2, 4, 8, 5). The results are a flat list, in order of the spec's groups; its length comes from the list itself, but the spec is needed to interpret positions (which slot is the test die, where groups begin, what die a slot rerolls as).
- The "postroll" hook fires. Each handler is given (spec, results). The handler can modify the results, and can offer post-roll actions.
- The roll results are shown, along with each post-roll action as a button. The default action is "OK". It returns the result sum. If exactly one of the advantage bits is set, it only includes the higher/lower of the first two d20 results.

The results list exists from the start of the flow, sized by the spec with every slot 0 (unrolled). Every mutation of the roll maintains this invariant: the results list always matches the spec. The roll dialog maintains it in C — toggling advantage or editing a group's dice inserts or removes 0 slots — and statlang code maintains it through traps: since `!` can't reshape a list, the invariant can only be changed through the shape-changing traps, which do the bookkeeping (see "Mode traps" below).

Hook offers with the same label collapse to one (first wins). This encodes the non-stacking rules — two Bless instances offer one "Bless" button, matching "the target gains the spell's benefit only once" — and identical buttons were never right UI. Offers whose benefits differ should differ in label.

A postroll consumer that needs the roll's value uses `spec results ^RollTotal`, which sums the results (kept die, group signs, modifiers) the way the dialog does — the Gulthias Staff's "regain hit points equal to the damage dealt" reads it in its offer action.

Two builders keep card code out of the spec-and-zeros bookkeeping, which is where authored roll code breeds silent bugs (a miscounted results list). `num die mod type ^DamageRoll` builds and runs a one-group damage-category roll — num clamped at 0, the current card's name as the title, "&lt;Type&gt; damage" as the info line — and returns the total; only multi-type damage still builds a spec by hand. `name num die mod type ^SpellAttack` builds the standard spell-attack record ({4 {1 20 SpellAttackMod}} to hit, one damage group) and runs `^Attack`. And `mask ^RollIs` tests the current roll's category bits, the common offer gate. Both builders stamp their group's source with the current card, as `^AddGroup` does.

Pre-roll and post-roll actions have the same contract: each is given (spec, results) and runs over the open roll dialog, so any dialog the action shows (e.g. a die picker) stacks above it and [B] backs out one level at a time. An action that cancels simply returns, leaving nothing on the stack and the dialog intact. An action that proceeds dismisses the dialog with `^DismissModal` and starts a new flow with `^Roll` or `^Reroll`, after mutating the roll as needed: reroll a die by zeroing its slot, add a die through a group-adding trap, or transform result values. Pre-roll actions see all-zero results — "Roll" is just the default one.

Between hook callbacks and actions, the flow claims the spec and results back from each evaluation context and re-adds them to the next (see "Lists"), so each callback sees all mutations before it.

### Rerolling

Anything rolled after a roll completes is a new flow, started by an action that has dismissed the dialog with `^DismissModal`. `^Roll` starts a flow from the top — the preroll hook fires and the edit state shows. `^Reroll` takes (spec, results), claims or copies them into the new flow's own storage (so an action may pass either the roll it was given or lists it built itself), and enters the flow at the roll step, skipping the preroll hook and the roll dialog: every result slot equal to 0 is rolled, and nonzero slots are kept (die results are always at least 1, so 0 marks a slot as unrolled). The flow then proceeds normally — the postroll hook fires on the new results, and the result state is shown with whatever actions the hooks offer.

This one primitive covers the reroll cases:

- The "Roll" action is `^Reroll` with an all-zero results list.
- Heroic Inspiration rerolls one die: zero the chosen die's slot and `^Reroll`.
- Bardic Inspiration adds a die to a failed test: add a (1, d6, 0) group through the group-adding trap (which appends the group and its 0 slot together) and `^Reroll`.

`^Reopen` is the third continuation, for pre-roll offers that modify the roll rather than commit it: it enters at the edit state — results zeroed, the mutated spec visible, the flow's identity (title, dc, info) carried over, and the preroll offers re-collected so other effects can stack. Bless adds its d4 group and `^Reopen`s. The split: `^Roll` starts a roll (fresh identity), `^Reopen` reshapes one (spec preserved), `^Reroll` finishes one (results preserved, no preroll — a results-carrying continuation must not re-offer).

Because the new flow's postroll hook re-fires against the new results, offers recompute naturally: a feature that expended itself no longer offers its action, and value-triggered offers (e.g. a reroll landing on a 1) appear.

### Mode traps

The advantage bits partly define how many results are present, so setting a mode bit may add or remove result slots. Statlang code changes mode through traps that take (spec, results) and keep them consistent:

- `^SetAdv` / `^SetDisadv`: ORs the advantage/disadvantage bit into the spec's type. When the effective mode changes between one and two test dice, a 0 slot is inserted at index 1, or slot 1 is removed (never slot 0).
- `^SetCrit`: ORs the crit bit in; each pool group gains 0 slots adjacent to its own. (In practice crit is known when a damage roll starts, so this may never occur mid-flow.)
- `^AddGroup`: appends a (num, die, mod) group to the spec and its 0 slots to the results (num may be negative: a subtracting group), stamping the group's source with the current card.

All three peek (spec, results) rather than consuming them, so the traps chain (`^SetAdv ^SetDisadv`) and the lists remain on the stack for the action's continuation to consume.

Because the traps are ORs, they are order-independent and follow the set-only convention: hooks and actions may set mode bits but never clear them. Both advantage bits set reads as an effective-normal roll everywhere, including the roll step, which rolls a single test die.

Portent's pre-roll action shows how these compose: `^SetAdv ^SetDisadv` forces an effective-normal roll with a single test slot from any starting mode, the foretold value is written into the test die's slot, and `^Reroll` rolls the rest — other dice (e.g. a Bless d4) still roll, and group modifiers apply as usual. Since the foretold value occupies a nonzero slot, `^Reroll` never rerolls it; not choosing it in a later reroll picker is left to the player, who knows which die they foretold.

Post-roll advantage falls out of the same primitives: an action that grants advantage after seeing the roll (e.g. the Lucky feat) is `^SetAdv` — inserting a 0 slot — then `^Reroll`, and the sum takes the higher test die.

### Roll context

The type bits say what *category* a roll is; flow variables carry the rest of the machine-checkable context (see "Flow contexts and variables"), parked by the flow that starts the roll and read by riders through the defaulting `^Var`:

- `CurSkill` — the skill's name hash, parked by the skill-check flow ("Initiative" for initiative rolls). Cloak of Elvenkind gates its offer on Stealth checks with it.
- `CurSave` — the ability's name hash ("DEX"), parked by every saving-throw flow — including saves a hook starts (Concentration parks it too). Dodging's DEX-save gate and the paralysis-family reminders read it.
- `CurDamageType` — the type hash, parked by the attack flow's damage step and by `^DamageRoll`. Elemental Adept's treat-1s-as-2s rewrite gates on it.
- `ConcSave` — set to 1 by Concentration around its save, for riders that apply to concentration specifically (War Caster).

The variables die with the flow, like all flow variables; a rider reads them with `0 "CurSave" ^Var`, so a roll that never parked one reads 0. Category gates come first (`^RollIs`), context second. What the variables can't say — "against undead", "from a trap" — stays with the table (see "Design Boundaries").

### Dialog info text

The title says *what* is being rolled (CON Save, Acrobatics, Damage); an optional info line under it says *who's asking and why* — the answer to "why did this pop up?" when a dialog appears unprompted from a hook. "Concentration: CON save DC 14 on damage." Player-initiated dialogs pass no info. The info is a display string built with `^Format` (see "Strings"), whose lifetime the evaluation context owns; every use nests inside the evaluation that built it. Fresh flow entries (RunRoll from C, `^Roll`) always set the info — nil when there is none — and the continuations (`^Reroll`, `^Reopen`) preserve it, so an Inspiration reroll of a concentration save keeps showing the concentration info, and a stale pointer can never survive into an unrelated flow. The slot-recovery dialog takes the same parameter (Expert Divination's dialog also appears unprompted). Info strings should stay to a line or two — the dialog wraps them greedily.

`^Roll` therefore takes (spec, results, dc, title, info). With dc 0 it returns the flow's total (or -1 if dismissed without rolling). With a nonzero dc the roll is *judged*: the result state offers Fail and Pass in place of OK, with the total-vs-DC suggestion pre-selected, and the return is the player's verdict (1/0, -1 for walking away) — the app suggests, the human judges, so table rules about naturals stay with the table. Concentration drops itself on a Fail verdict. Nat 20/1 overrides are attack-roll-only in the 2024 rules; where they matter mechanically (attacks, death saves), the consumer reads the full results through the postroll hook or the player decides via offers. The attack flow's attack roll uses the same verdict machinery with Hit/Miss buttons and no DC — the nat drives the pre-selection there (see "Make an attack"). `^Reroll` remains a flow continuation: it takes (spec, results) and returns nothing.

### The roll dialog

One dialog serves every roll; the type bits select its options. The top is two columns: the die sprite on the left, with space below it for a [NAT 20]/[NAT 1] badge (shown for test rolls whose first group is 1d20), and the dice groups with option checkboxes on the right. Test rolls show Advantage/Disadvantage checkboxes; other rolls show a Crit checkbox. The checkboxes map directly to the mode bits — the player may check or clear either, including both at once (an effective-normal roll). For d20 tests the 1d20 group is an ordinary editable row; if the player edits it away from 1d20, advantage handling and the NAT badge simply don't apply.

Below the columns is a single results row: each die result with space between, the kept test die boxed, "..." when they don't all fit, and the total as "= N" at the far right. Results are in spec order, so the test dice lead the row and are never truncated. The results row can be selected; activating it opens the results grid — a scrollable dialog showing every result. A group that carries a source shows it as its row's label in the dice grid, which is how "what's this extra d4?" answers itself. The same grid doubles as a die picker: a trap (`results ^PickDie`) runs it in picking mode and returns the chosen slot index (or -1 on dismiss), which is how Heroic Inspiration's action selects the die to reroll.

The bottom row holds the action buttons, right-aligned: "Roll" plus any alternative pre-roll actions before rolling; "OK" (Fail/Pass for a judged roll, Hit/Miss for an attack flow's attack roll) plus post-roll offers after. When the offers don't fit beside the primary buttons, they collapse into a single "Use Feature" button that presents them as a menu — the primaries always stay direct. Typed rolls end at their verdict — the result state offers no way to roll again except what postroll offers provide; anything rolled after completion is a new flow started by an offer's action. A **generic** roll (no category bits — the player-initiated Roll Dice convenience) keeps a "Reroll" button in its result state, re-rolling the dice in place: postroll re-fires on the new results, no preroll — a bare dice roll has nothing for riders to re-offer. The dialog resizes when the spec changes shape.

### Make an attack

The action menu's Attack builds its list by firing "listattacks" inside a freshly-opened flow context — so offer descriptions built with `^Format` survive through the menu, and the chosen offer runs in the context the flow continues in. Offers are **(record, label, description)**: weapons answer from their `assigned`-scope hooks (live while possessed), prepared attack spells from their `prepared`-scope hooks, and a hardcoded Unarmed Strike appends last. Same-label offers collapse, as everywhere. The description column is what lets the player choose: an attack shows its damage with live modifier values ("1d4+4 Piercing"), a spell may include its level.

The record is **data, not an action** — a typed description the runner interprets, tagged by its first element (decision 2026-07-22: data offers make attacks introspectable, so a spell like True Strike can borrow a weapon's dice; opaque actions couldn't be reshaped):

- `{"weapon" <kind> {num die mod} <type>}` — kind `"melee"` or `"ranged"`, one damage group, the damage type. There is **no authored to-hit**: the runner derives it as the damage group's mod + PB, the identity that holds across the weapon table (Finesse, ranged, flat magic bonuses alike) — one authored mod, so the FinesseAttackMod/FinesseMod mismatched-pair bug class can't be written. The attack's name is the offer's label (so a versatile grip reads "Quarterstaff (2H)" in `CurAttack` too).
- `{"spell" <name>}` — the runner sends the spell through the cast-offers flow (slot menu, expenditure, "spellcast" so Concentration composes). The spell's attack lives in its **onuse** — run by every cast, so casting Witch Bolt from Cast Spell reaches the same attack (and effect adds) as choosing it from the Attack menu. A slot expends before the attack rolls — the cast happened; dismissing the attack dialog doesn't refund it.
- `{"other" [action]}` — the escape hatch: an opaque quote, run as before, for attacks that fit neither shape (a spell effect's repeat attack whose to-hit is the spell mod, not damage+PB; Dragon's Breath's save-based exhale).

Specs stay plain lists with stat references resolving when the record is built — hook-time answering plus run-time building keeps everything live. Entry points that already know their attack skip the list: the items page's Attack fires only that item's listattacks entries.

**`<type> ^PickAttack`** is the chooser as a primitive: it collects the offers of one type (`"weapon"` for True Strike), presents the same label + description menu (a single match auto-picks, like the attack list), and returns the chosen record's *value* — for a weapon, `{kind {num die mod} type}` — without running anything, so the caller can reshape it (True Strike swaps in the spell attack mod and its Radiant dice, and can offer the weapon's own damage type, which is now readable). 0 when cancelled or nothing offers.

`^Attack` runs the flow in the shared context, parking the attack's name hash in a `CurAttack` variable for riders to gate on:

- The attack roll runs through the roll dialog as an attack-category roll — preroll offers apply as usual (Bless's mask already includes attacks).
- The result state's primary buttons are **Hit** and **Miss**: the AC is the DM's, so the verdict is decided at the table. A nat 20 pre-selects Hit and checks Crit; a nat 1 pre-selects Miss; otherwise Hit is pre-selected — all overridable, so house rules stay possible. Postroll offers join beside the buttons. Miss or dismissal ends the flow.
- Hit rolls the damage spec in the same flow, with the attack roll's crit state carried into the spec's crit bit — the dialog doubles each group's dice, and the checkbox stays editable for table corrections. The title is the attack's name; the info line is the damage type: "Cold damage".
- The total is read to the table. Nothing applies: the target is another creature (see Design Boundaries). `^Damage` and "predamage" remain the damage-*taken* path.

Flat damage (Unarmed Strike's 1 + STR) rides the same dialog through zero-dice groups, so a rider that adds dice — an Enlarged wizard's fists — still gets its preroll shot at it.

## The Spellbook

Spells are cards: the ROM carries a spell database, scanned cards add more, and *learning* is the assignment — known spells are to defined spells as granted features are to defined features, all the wizard spells sitting inert in ROM until learned. Each spell record holds what code dispatches on — everything else is prose in its description:

- name (the record's ID is its hash)
- school (an interned string, so cards can carry any school)
- level (0 for cantrips)
- casting time, range, and duration, as interned strings
- attributes: a bitmask of Verbal, Somatic, Concentration, Ritual, Effect (leaves an ongoing row on cast; UI-invisible), Material later. Verbal is lightly mechanical: casting a V-attr spell while the `CantSpeak` counter is positive (mute conditions delta it — see "Effects") presents a confirm — **Cast / Don't Cast**, the safe out pre-selected — and declining cancels the cast before anything expends: the gate sits ahead of the slot, the "spellcast" hook, and onuse, and every entry point returns the player where they were. Somatic is informational
- optional lifecycle expressions — onadd/onremove at learn/forget, onprepare/onunprepare, onunconcentrate when concentration on the spell ends (see "Concentration"), and onuse, the cast's behavior, run by every cast with the effective level (never below the spell's level; a free cast arrives at spell level), and onedit, the correction affordance should a spell ever keep state — none does today; durable spell state lives on companion effects — surfaced in the spell's actions menu when authored (see "Cards") — and scoped hook behaviors: a spell's hooks are almost always `prepared`-scoped, so they go live exactly while the spell is prepared and never while it merely sits learned in the book (`assigned`-scope would be wrong for a spell)
- a description (see "Descriptions")

The database carries every wizard spell, plus the handful of off-list spells that species lineages claim (Druidcraft, Faerie Fire, Hellish Rebuke, Pass without Trace, Speak with Animals, Thaumaturgy); the character's actual book is the known list — a separate, saved list of spell ids. Learning a spell adds to it: scanning a spell card is the runtime path (scan it, learn it — level-up picks, Divination Savant's free spells, and copied scrolls all arrive this way), and since wizard spells are already in ROM, learning one costs only its id. The prepare flows and Ritual Adept ("the spell is in your spellbook") are known-scoped. Feature claims are not: Magic Initiate's spells come from a CLASS LIST, not the book — its pickers filter by the instance's class (`^Version`) against hard-coded XPHB class lists (spell_lists.c: Cleric and Druid at Magic Initiate's reach, the full Wizard list), and Spellcasting's learn dialogs filter to the Wizard list the same way, so the off-list species-lineage spells never leak into the book.

The prepared set is the union of every answer to the "preparedspells" hook. Spellcasting answers with the user-edited list (held in RAM, pushed by a trap); features with always-prepared spells — Magic Initiate, Spell Mastery, Signature Spells — answer with lists built from their claim slots. A spell in the union but not the user list is locked: it can't be unprepared, because it was never in the editable list, and can't be redundantly prepared, and it doesn't count against the maximums, which measure the user list alone. The union is collected once and cached, invalidated by prepare/unprepare, grant/revoke, and any `^SetState` (claims live in card state; a redundant invalidation just recollects lazily).

The recompute also drives the prepare lifecycle: it diffs the new union against the old and fires onunprepare for spells leaving and onprepare for spells entering, and opens/closes the `prepared` hook scope alongside. Membership is boolean, so a spell prepared by both the user list and a feature claim gets one window and no double-fire — only real transitions fire. An attack spell's "listattacks" offer is simply a `prepared`-scoped hook: live exactly while the spell is prepared, with no registration code (see "Cards").

The spellbook page leads with a **slots header** above the list: every slot level the character has, laid out horizontally — an "L1"-style label beside that level's charges strip (the shared squares element; spent slots fill from the left), a gap between groups, wrapping to further rows as levels accumulate; a 1px full-width rule under the header separates it from the scrolling list. The header redraws with the list, so casting from the page shows the expended slot immediately.

The spellbook page is a reference: it lists every known spell PLUS every feature-claimed one (Magic Initiate's picks, Fey Touched's Misty Step — anything in the prepared union), sorted by level, so everything the character can cast is on the page even when it isn't in the book. Ready spells (prepared or claimed, and known cantrips) render in black; unprepared ones in gray — no marks. A prepared-only filter lives in the page's action-menu extras. [A] on a spell opens its actions menu: Cast, which collects cast offers like every other entry point — the whole book gets slot offers, with an UNPREPARED spell's cast confirmed at the gate ("X isn't prepared!") rather than blocked, the table judgment call allowed; rituals stay exempt (legitimately unprepared, level-0) — and Prepare or Unprepare, the same swap flow as Spellcasting's Prepare Spell — disabled for cantrips (always ready) and locked spells (claimed). [Select] opens the spell's card — the structured fields as a header, the description as wrapped, scrollable text — where [Start] reaches the same actions. Prepare here is deliberately hardcoded rather than hooked — Spellcasting is always granted, and a "spellactions" hook can wait for a second consumer (Spell Mastery's claim editing is the likely one).

Prepared spells can change at any time, for flexibility. Preparing past the maximum (the PreparedSpells stat; cantrips aren't prepared at all) offers a swap: choose a prepared spell to unprepare in its place.

## Descriptions

Cards carry long prose that's only ever read one at a time, so descriptions are **always a compressed blob when stored** — an LZSS resource in ROM (named under a suffix so "Fireball" the description can't collide with another resource), and compressed inside a scanned card's resident block too, which keeps the card arena small. The detail view fetches the text for display — GetDescription decompresses into the heap — and frees it on close. A ROM def whose description is still an inline C string rides the same contract: freeing a pointer outside the allocator's domain is defined to be a no-op, so the view's fetch-show-free never varies.

The **card detail view** is the universal reader: pressing [Select] on any UI element that comes from a card — a page row, an entry in a card-listing menu, an offer button in the roll dialog, a cast or short-rest offer — opens its definition. One dialog serves every kind: title, up to two compact metadata lines (a spell's level/school and time/range/duration/attributes; an item's flags), a rule, and the description as wrapped, scrollable text. Offers resolve their owner through the kind chain (item, feature, effect, spell — the same verification `^State` uses), so "why is this Bless button here?" answers itself. Instances of the generic "Spell" tracker route to their spell's card; authored effects show their own. A scanned card's references — description, expressions — resolve relative to its own block, the same shape as the ROM resource's offsets.

## Inventory

An item definition (from ROM or a card) carries a name, description, flags, lifecycle expressions, hooks, private state slots, and an optional widget row (viewDef, as for features and effects) — a wand shows its charges as pips right on its inventory row, the binding reading private state through the current-entity ambient. Items are cards (see "Cards") whose assignment is possession.

**Flags** (the full set; more reserve bits later — cursed is the known candidate):

- `wearable`: the item can be equipped/unequipped (armor, shields, rings)
- `attunable`: the item can be attuned (see Attunement)
- `container`: the item holds other inventory entries — a chest, a bag, a pouch (see Containers)

**Lifecycle expressions** — per-item statlang, run at that item's transitions (like an effect's onAdd/onRemove, not global hooks):

- `onAdd` / `onRemove`: entering and leaving possession — the assignment transitions.
- `onEquip` / `onUnequip`: worn state, for wearables. Armor deltas AC here, under the same delta convention as effects, and bumps the `WearingArmor` counter (+1/−1); shields bump `WieldingShield` — the convention stats that let another card ask "am I unarmored?" (Bracers of Defense; see "Effects"). Exclusivity (one suit of armor) is player-managed for now; equip categories are a refinement if it bites.
- `onAttune` / `onUnattune`: attunement transitions, for attunables.
- `onUse`: arbitrary behavior, offered when present. Its return value signals consumption: leave 1 to consume (decrementing quantity), 0 to keep. A spell scroll's use is `"<spell>" 0 ^ExpendCast 1` — a free cast through the normal machinery (spellcast hook, Concentration, Expert Divination, the ongoing-effect row all fire), deliberately outside the Cast Spell picker.
- `onEdit`: the correction affordance for a stateful item — a wand fixing a miscounted charge (see "Cards"); offered as **Edit** on the item menu when present, with no consumption semantics.

**Attacks** — weapons offer theirs through `assigned`-scope "listattacks" hooks, so the offer lives exactly while possessed — possession is enough to attack; nobody "equips" a dagger at a paper table. A versatile weapon carries two entries ("Longsword", "Longsword (2H)"). The offer's action builds the attack record with stat references resolving live and calls `^Attack` — see "Make an attack".

**Quantity.** Every inventory entry has one. Stateless items stack (three Potions of Healing are one entry, ×3) — but only when they also share a container (see Containers); items with private state never stack — each acquisition is its own entry with its own state, which is what lets two Wands of Magic Missiles coexist. Use-consumption and Drop decrement; at zero the entry leaves and onRemove runs. Dropping a stateful or attuned item confirms first ("Drop Wand of Magic Missiles?") — charges and attunement can't be rebuilt; a stackable drops without ceremony.

**Attunement.** The limit is a stat (`MaxAttuned = 3`) so the table can adjust it; the equipment page shows the live count against it. Attuning happens from the item menu and is refused at the limit; a short rest also offers **Attune** as a checklist item whenever an unattuned attunable item and a free slot exist. The item menu keeps attunement available at any time — the rest simply prompts it (availability and prompting are distinct; see "Leveling Up"). An item's `assigned`-scope hooks are live while possessed; behavior that should only apply while worn or attuned is declared `equipped`- or `attuned`-scoped, and the runtime holds it live only across that window (see "Cards"). The `^Equipped`/`^Attuned` predicates (which read the current entity's status) are for one-off checks inside code that runs anyway, not for gating whole callbacks — except for the **worn-and-attuned** case (an Amulet of Health works only worn *and* attuned): there is deliberately no compound scope, so such behavior scopes to one window — `attuned`, conventionally — and checks the other predicate in the expression, and stat work runs on both windows' edges against an applied-toggle in state (the idiom is in card authoring.md, Items).

**Gold** is hardcoded: a stat, shown as a directly-editable row at the top of the equipment page.

**Private state** — the card family's state mechanism (see "Cards"; features and effects migrated onto it, retiring owned stats): a fixed-size array of statlang values per instance, with named slots declared in the definition (StatDef-shaped, but private). `"charges" ^State` reads and `value "charges" ^SetState` writes, targeting the **current entity** — an ambient the runner establishes when evaluating an entity's lifecycle expressions, hook callbacks, offer actions, and widget bindings (the hook registry records each callback's owner so firing and offer flows can set it; `^State` resolves the entity through the per-kind chain). `^SetState` pushes an entity-changed notification so pages repaint rows — private state bypasses stat observers — and invalidates the prepared-spell cache, since claims live here. Instance state saves in the active-card record — its state array alongside its flags (see "Data Cards"). Corrections follow the per-card rule in "Cards".

**Containers.** A container item holds other items, but holding is a *view*, not a store: a contained item is an ordinary inventory entry that stays fully in inventory — usable, equippable, countable — and merely records which container it sits in. Every entry carries a `containedIn` back-reference — the entry-id of its parent, or 0 for top level — and that back-reference is the single source of truth; a container's contents are the entries pointing at it, computed, never a list the container maintains. That is what keeps containment honest: "contained" is a field *on* the entry, so a contained item cannot fail to be in inventory, and a consumed or dropped item takes its membership with it — no parent-side list to resync, no dangling reference. Entries therefore need identity past their name: each acquisition gets a **stable entry-id**, assigned on add and saved, which `containedIn` and the container traps reference (name alone can't tell two wands apart, nor which of five torches went into the chest).

Containment splits otherwise-identical stacks, so the stacking rule gains a term — stateless items stack only when they share a name *and* a container (three torches in the chest and two loose are two entries; see Quantity). Nesting is free: a container's own `containedIn` can point at another container, so contents form a tree.

`contains:` is the authoring seed. A definition may declare `contains: {"Torch" 5 "Rope" "Potion of Healing" 2}` — a manifest of name/quantity pairs the engine expands when the container enters possession: each is added to inventory with its `containedIn` set to the container, exactly as a spell's `E` attribute auto-adds its companion effect (see "Cards"). The manifest is spent at expansion; the back-references are the truth thereafter. An unknown name seeds a behaviorless custom item (the Add Item affordance), so a manifest can carry flavor loot with no card behind it.

Two traps back all of it. `^AddItem` (`name qty -- entryId`) is the code-level Add Item — a plain, un-sourced acquisition (loot outlives whatever delivered it, unlike a `^GrantFeature` grant that cascades on revoke), returning the new or quantity-bumped entry's id. `^PutItemIn` (`entryId containerId --`, 0 to lift back to top level) sets an entry's `containedIn`, refusing a target not flagged `container`. Manifest expansion is these two composed; so are the item menu's move actions and a scan committed into a container.

Dropping a container drops its contents — a chest is a unit, so Drop removes the container entry and, recursively, every entry beneath it (each running its onRemove); a stateful or attuned item among them still raises its own drop confirm, so charges and attunement aren't lost silently.

**The page**: everything scrolls together — gold on row 0 (its number right-aligned and editable), then one row per **top-level** entry: name leading, the definition's widgets, and right-aligned trailers (worn/attuned markers, then the quantity — or, for a container, its content count — at the edge). [A] on an ordinary entry opens the item menu: Attack (when the item has listattacks offers) / Use / Edit / Equip or Unequip / Attune or Unattune / Put Into (when a container exists to receive it) / Drop, each shown only when applicable. [A] on a **container** entry instead opens its **contents dialog**: the container's own actions at its head, then a row per entry whose `containedIn` is this container — the same rows and item menu as the page, one level down, a nested container opening its own dialog in turn (the tree walked one dialog at a time), with a **Take Out** action on each row to lift it back a level. The page itself stays flat, top-level only. Items arrive by card scan, or from the page's "Add Item" action; a custom item can be added by name alone, carrying no behavior — its meaning is tracked at the table.

## Design Boundaries

Lines drawn on purpose, confirmed against the exotic-item corpus:

- **Other creatures.** Familiars, summons, simulacra, mounts: each wants a second sheet, and this is a one-character app. The nearest aid is the ongoing-spell effect row and a couple of hand-tracked stats. If it ever matters, "creature cards" are a new subsystem, not an extension of this one.
- **Table judgment.** Conditional riders split into machine-checkable (charges, CurAttack, CurSkill/CurSave, damage type as entered) and table-checkable ("against spells", "from undead", positioning, whether that damage was magical). The design *automates* exactly the first set; the second the app can't decide — but it doesn't stay silent either. Per the reminder rule (see "Cards"), a table-checkable rule the app has an *event* for still fires a reminder or a confirm at that moment: "resistance to the damage of spells" is a `predamage` confirm ("Spell damage — resist?") whenever the effect is active, not a tracked damage source. A `CurDamageSource` dimension entered on every damage — the alternative — is deferred: it burdens all damage entry for the rare card, so it waits until enough cards want it (a revisit trigger, not a permanent no). Only rules with *no* event to fire at fall through to pure prose (next bullet).
- **No trigger, no reminder.** The reminder rule exempts what the app has no moment to fire at: **movement and positioning** (Frightened's "can't move closer", a Grappled end-condition, Incapacitated's lost Move), the **action economy** (Incapacitated's lost Action/Bonus Action/Reaction, casting as an Opportunity Attack), **passive senses and at-will capabilities** with no invocation event (Darkvision, "read any language", somatic-with-a-weapon-in-hand), and **riders on another creature's roll** (a charmer's social Advantage). These stay prose. Some are really *missing hooks* — a learn-spell event (Savants' half-cost copy) or a cantrip-cast event (Improved Illusions) would convert them — but adding a hook for one card isn't worth it yet; same revisit posture as the damage source.
- **Time.** Durations and round counts are never tracked; rows persist until removed.
- **Set-with-restore.** "Your Strength becomes 21" items stash the old value in private state on equip and restore it on unequip. Absolute sets don't compose like deltas — nor do they in the rules.
- **Stat values are formulas plus adjustments — nothing else.** There are no post-computation filter hooks (minimums, caps) on stats: recalculation stays a pure function of stats, evaluated in a bare context. "Becomes N" is set-with-restore; multi-source binary states are counter stats folded into formulas (see "Effects"); everything else is a delta.
- **No compound hook scopes.** Behavior needing two windows at once (worn and attuned) scopes to one and checks the other's predicate in its expression — a second scope dimension isn't worth the three cards that want it.
- **Packs are bundles, not containers.** An equipment pack (Scholar's Pack, Explorer's Pack) is authored with a `contents` code attribute — a run of `^AddItem` calls — and adding the pack *expands* to those items rather than keeping a pack entry; the Backpack a pack lists is one of its contents. This composes with the grant path: the Wizard card's `^AddItem "Scholar's Pack"` yields the individual gear, each usable and countable on its own. An unauthored content name alerts (like `^GrantFeature`) instead of crashing.

- **Containers hold entries.** An item of category **Containers** (a Backpack) is a *container*: an entry whose `container` link is nil is top-level; setting it to a container's instance places it inside. A container carries an **open/closed** state and never stacks (each is its own entry). On the items page a container's menu leads with **Open**/**Close**, and — when there are non-contained entries to move — offers **Put item in** (above Drop), which lists the top-level entries not the container or its own ancestors (a cycle guard); a contained entry's menu offers **Take out**. While a container is **open**, its contents list beneath it, indented; an empty container shows **(Empty)** by its name. Containment is per-entry (a whole stack goes in at once), and dropping a container takes its contents (and their contents, for nesting) with it — a non-empty container confirms first. The link and open bit persist in the save (a container reference stored as a list index, resolved on load).

- **No item versions.** Effects and features disambiguate instances by version; items don't — their flags word is quantity and wear/attune bits. What would be a version is instead **private state**: a Spell Scroll is one definition that holds the contained spell *and its written level* in two state slots (`ScrollSpell`/`ScrollLevel`), so the ~400 spells cost one card, not one per spell. Because a stateful item never stacks, every scroll is its own inventory entry with its own slots — a character can carry any number of different scrolls, each independently edited. `onedit` is the inscriber: `^PickSpell` chooses the spell (a level-grouped picker over the whole database), `^PickLevel` chooses the written level (the spell's own level up to 9, for a scribed upcast); an unset `ScrollSpell` is a blank scroll. `onuse` reads both and free-casts through the normal machinery — `"ScrollSpell" ^State 0 "ScrollLevel" ^State - ^ExpendCast`, the negative level telling `CastSpell` to expend nothing yet manifest at the written level — so Concentration and every cast-consumer compose, an interrupted cast (checked via `^CastCancelled`) leaves the scroll intact, and the save DC / attack bonus derive from the written level. A scroll written above the caster's own slots gates the cast on the rules' spellcasting-ability check (DC 10 + the written level), run as a DC'd `^Roll` in `onuse` against **`MaxSpellLevel`** — a formula stat, the count of slot levels with any slots (contiguous progression makes the count the maximum), so it moves with Level like every other slot stat and nothing updates it imperatively. A Fail consumes the scroll with no cast, per the rule; a dismissed check dialog leaves it intact, like an interrupted cast. That is state, not a version, which is what keeps it within this boundary. A variant with genuinely different *behavior* is still its own definition, not a parameter flag: Shield +1 and Wand of Web are separate cards.
- **Roll attribution stops at groups.** A dice group records the card that added it; who set advantage is not tracked — the mode bits are set-only ORs, anonymous so they stay order-free.
- **Card capacity is a real budget** for table-heavy items (a Wand of Wonder's d100 table): verbose statlang plus outcome text can push past NTAG216 toward the Classic 4K card. A random-table trap is possible future sugar.

## Data Cards

Items, spells, features, and effects can be scanned in from physical cards. Scanning is the runtime path for acquisition generally — learning a spell in particular is scanning its card into the spellbook. There is no bare-stat card: a stat arrives owned by a feature or effect, which carries its lifecycle and any behavior around it.

Cards are NFC tags (stickers on ordinary card stock) read by a custom reader on the link cable — see `../hardware/DESIGN.md` for the device, tags, and link protocol. What reaches the game is the card's payload verbatim: a single resource data block (res archive v0); descriptions compress individually inside it, so the write-station tool stores the outer block uncompressed or LZSS-compressed, whichever is smaller. All display text — names, string literals, descriptions — transcodes **UTF-8 → MacRoman at pack time** (the ROM font's encoding; decision 2026-07-22): sources stay UTF-8 for editors and diffs, hashes are computed over the stored MacRoman bytes so pack- and runtime agree, and a character with no MacRoman form fails the build by name (lintcards flags it earlier). Capacities bound a card's size: ~870 bytes usable on NTAG216 (the default tag), up to ~3.4KB on MIFARE Classic 4K for the rare big card.

The payload's content is game-defined: the type (item, spell, feature, effect), name, description, and other data depending on the type. A physical card primarily defines one card, and may embed companions — a spell card is primarily the spell, with the effect it leaves up embedded within it. Embedding makes a physical card **self-contained**: it can't assume the target device already defines the effect it references, so it carries it. The game's own card sources (`res/`) mirror this: a file holds one **logical card** — a spell plus the effect(s) *unique* to it, its own row authored inline as a same-named companion so the cast's `E` attribute auto-adds it by name — authored **only when the companion carries hooks**: a hook-less row is the generic "Spell (Name)" reminder's job, which shows the live duration an authored replacement would lose. Only a **shared** effect — a condition, a sense more than one source grants — is a separate file, referenced by name (the write station bundles a physical tag's companions from these same sources). The parser files every companion into its kind's index regardless of the file it rode in, so inline and standalone resolve identically; definition lookup returns the first match and ROM defs register first, so a shared ROM effect shadows any card copy of the same name.

The **scan flow** is a "Scan Card" action-menu entry. It opens a scan dialog reflecting the reader's state (no reader, sleeping, scanning, data ready — mirroring the link protocol's STATUS values; see `../hardware/DESIGN.md`) and commands the reader to open a scan window, **re-commanding one whenever the reader's window has timed out back to sleep** — so it scans continuously until a tag arrives or the player dismisses the dialog. On a tag it reads the payload (CRC-checked) and acknowledges it, which returns the reader to sleep on its own, and shows the result in the card detail view as a **preview**; closing the detail presents the commit menu. Dismissing the scan dialog stops the re-commanding and sends SLEEP, so the reader's field powers off at once rather than waiting out its window. Nothing is committed until the player chooses from the menu. The type-appropriate entry — **Learn Spell / Add Item / Grant Feature / Add Effect** — defines the card (if it isn't already defined in ROM or a prior scan) *and* assigns it; **Keep Reference** defines it without assigning; **View Card** reopens the detail; **[B]** discards the scan, defining nothing. A commit is a save checkpoint, and the flow then returns to scanning for the next card. Committing defines everything the card carries — the primary and its embedded companions — but assigns only the primary (a companion effect is defined but inert until play adds it). Most cards carry statlang code — the card shape's lifecycle and scoped hook declarations; a weapon carries an `assigned`-scope "listattacks" hook, an attack spell a `prepared`-scope one.

**SRAM holds one shared card-def pool and any number of characters.** The layout: the magic ("BSQ2"), then a length-prefixed **card-def pool** — every scanned, non-ROM definition, compressed as one block, stored **once** — then the character records, walked sequentially. Each record is `u16 length` (the whole record, so the walk needs no version), `u8 version` (per record; an unknown version is skipped by length — the no-migration rule, per character), `char name[16]` (up to 15 characters, the Continue menu's label), then the payload: the sparse stat adjustments (id/value pairs, non-zero only) and the active card set — for each kind, its instances as (name hash, flags, state array). The records are their own directory; the terminator is an erased or zero length. A write rewrites from the changed record to the end — compact-on-write, acceptable because SRAM is touched only at checkpoints — and deletion is the same compaction with the record omitted.

**Scanned definitions are global; assignments are per-character.** A card scanned by any character joins the pool — defined for everyone, stored once, deduped by the resident index — but the commit's *assignment* lands only on the scanning character's record. At boot the pool decompresses into resident heap copies and joins the ROM defs in the name→definition map *before* the splash menu, so the scan flow's dedup and any character's load resolve against ROM and pool alike.

The **flags** word carries each instance's kind-specific identity: an effect's or feature's version, an item's quantity (high half) and equipped/attuned bits, a spell's prepared bit — so known-and-prepared spells need no separate lists, a known spell being simply an active spell instance and prepared a flag on it. Loading a character restores stat adjustments and recalculates, then rebuilds each active instance by looking its definition up in the map and restoring its flags and state. No lifecycle expression re-runs on load — the restored adjustments already hold every card's deltas, and the live hooks re-register from the declared scopes against the restored flags (see "Hooks"). The save writes at **checkpoints**: completing character creation (the record's birth), completing a rest, completing a Level Up, committing a scan — the moments play naturally pauses — plus the action menu's explicit **Save** entry, for saving before powering off mid-scene. The 8-bit SRAM bus is touched at boot and at these commit points, never on a hot path.

## System Limits

- **ROM: 32MB.** The packed resources — spell database, descriptions, strings, stats, sprites — live here; effectively unconstrained at our scale.
- **Save: 32KB SRAM** (byte-wide bus, declared by marker string, universally supported by flashcarts and emulators), shared by the card-def pool and every character record. The pool is stored **once** for all characters (~20KB+ of headroom; at NTAG-bounded card sizes 30+ scans worst case, realistically 50–70); each character costs ~2–4KB of variable data (adjustments + active sets), so several characters and a healthy pool coexist comfortably. If the collection ever outgrows it, FLASH1M (128KB) is a storage-layer swap, not a format change — kept easy by the length-walked, append-friendly records rather than a fixed layout.
- **EWRAM: 256KB.** The heap. ROM cards are read in place (see "card format.md") and cost only their index entries here; the scanned-card pool's resident copies and all runtime state share the rest.

## Stat Calculation

Stats are written in a DSL called Statlang. The stat calculation DAG is defined in ROM, and includes each stat's ID, calculation expression, and a list of stat IDs that depend on it. At startup, a hashmap is created mapping each ID to its ROM address. An array of each stat's calculated value and adjustment value is also allocated and computed.

Stats in the DAG aren't the only symbols in the namespace, though. Other objects, like spells and effects, can also have Statlang expression, which can reference DAG stats by name. However, these symbols don't have computed/adjustment values, and aren't included in the recalculation DAG. Their expressions are executed based on some external trigger. Another hashmap is created at startup that maps the IDs of all Statlang symbols to their expressions in ROM.

### Strings

A quoted string in Statlang compiles to the string's 32-bit hash, pushed on the stack like any other value. The strings themselves live wherever their bytes are resident, and a single interned-string map (hash → address) finds them: the resource packer dedupes the ROM's strings into a packed blob of NUL-terminated strings, which is walked and hashed into the map at startup; a loaded card's strings are registered the same way, pointing into the card's data in save RAM; and the interpreter interns inline strings automatically when it executes them, so source-authored expressions need no separate registration. Traps that display or match strings look up the address by hash.

Because a string value is its hash, it's stable regardless of where the string came from: it can be stored in a stat and persisted in the save file, compared for equality against strings from other sources, and passed between ROM and card expressions. The packer fails on a hash collision between ROM strings; a collision with a card string is statistically negligible at this scale.

Display strings are the second string kind: `^Format` takes a format hash with `%d` (number) and `%s` (string hash, resolved to its text) placeholders plus their values (the ^Alert mechanism, shared) and pushes the *address* of the formatted text. Display-taking parameters (dialog info) take addresses; everything else takes hashes. A format with no placeholders allocates nothing — it resolves the hash and pushes the interned text's address — so static info strings go through the same trap. Formatted strings live in a strings arena on the evaluation context, freed with it; every use of the string nests inside the evaluation that built it (a dialog shown by a trap runs synchronously within the eval), so the lifetime is safe by construction. ^Alert remains a convenience that formats, shows, and frees in one step.

### Lists

A list is created with `{ <items> }`: each item is evaluated and appended to a vec. The vec's address is stored in the evaluation context's list table, and the list's ID — its index in the table — is pushed on the stack. Lists nest: an element can be another list's ID. Three ops work on lists:

- `<list> #`: pushes the list's length
- `<list> <index> @`: pushes the value at an index
- `<list> <index> <value> !`: sets the value at an index

Both `@` and `!` assert that the ID and index are in range. `!` can only set an existing slot — it can't change a list's shape — so reshaping is only possible through traps, which can maintain invariants between related lists. Since `!` no longer stores stats, stats are written through a trap instead (e.g. `0 "Inspiration" ^Set`). This keeps a clean split: ops act on the interpreter's own data (the stack, quotes, lists), and traps act on the host environment.

Lists live in an evaluation context, created per evaluation. Lists made with `{}` are owned by the context: when evaluation completes, the caller reads its results off the stack and destroys the context, which frees every list still in its table. List IDs are transient — valid only within their context, never stored in a stat (the same contract as quote addresses).

A caller passes lists in by transferring ownership: it builds a vec, adds it to the context with AddList (receiving an ID), and pushes the ID. For nested lists, children are added first and their IDs become the parent's elements. Adding is a transfer — the caller must not use the vec's address afterwards. After evaluation, the caller takes data back with ClaimList, which removes a list from the table without copying; for nested lists it claims recursively, replacing each child ID with the claimed child's address. Anything left unclaimed — including list nodes a callback orphaned by replacing them — is freed with the context.

When a sequence of evaluations shares data (a hook firing several handlers), the caller claims the lists after each evaluation, destroys the context, and re-adds them to the next one. This is a move, not a copy — only the nested IDs are rewritten — and it means each handler sees its predecessors' mutations.

### Recursion and the auxiliary stack

Statlang has no loop op; iteration is recursion. `$` resets the program counter to the start of the enclosing quote — a backward jump the interpreter finds at run time by scanning the code for the matching `[`. It is a jump, not a call: the call stack is untouched, so a `$` loop runs in constant call-stack depth, and a guard's abandon still unwinds to the quote's original caller rather than to a `$` iteration. `$` is a tail-recursive loop-back, not a growing recursion.

The **auxiliary stack** is a second value stack with two ops — `(` moves the top of the data stack onto it, `)` moves it back — per-evaluation and LIFO, the same lifetime as the value stack. It exists so a combinator can park its bookkeeping (a counter, the quote it re-invokes) off the data stack while a called quote runs on the untouched data beneath it. Because nesting is LIFO, one aux stack composes across nested combinators as long as each pops only what it pushed. Together `$` and `( )` let control combinators — `times`, `while`, `dip` — be written in Statlang itself, with no variables and no dynamic allocation, rather than as host traps. A garbage-collected heap and a stack-of-stacks were both weighed and set aside: the first for the reasons below, the second because LIFO nesting needs only the one aux stack. The linter checks that every `$` sits inside a quote. Full op semantics: statlang.md "Recursion and the auxiliary stack".

### Flow contexts and variables

Shared state between executions keeps recurring — a roll's spec across its callbacks, offers carrying data to their later actions, an attack spanning two rolls. The model (details in statlang.md): flows open a shared evaluation context that every callback inside them attaches to, nested flows inherit rather than nest (one context per chain, freed at the outermost close), and **variables** (`^Let`) give named, context-scoped working memory alongside the persistent stat namespace — read like stats, resolved variables-first, legal to shadow, never observed or saved. Stat recalculation always runs in a bare stats-only context, so formulas stay pure functions of stats. This replaces the claim/re-add protocol, gives closures-within-a-flow for free, and solves "current attack" as a variable holding a flow-lived list.

Two alternatives were considered and deferred: a garbage-collected persistent heap (root discovery is hostile in an untyped-value language — tagging, conservative scans over C-held state, and a save-file boundary problem — for benefits flow scoping already delivers at our lifetimes; revisit if cards build long-lived structures), and explicit closure records (`{args [quote]}` with `^Wrap`/`^Unwrap`, scalars-only capture — sound, but flow contexts subsume the known consumers).

The concept split, for orientation: **stats** are the sheet (persistent, observable, adjustable, saved); **card state** is a card's private slots, living and saving with its assignment; **variables** are working memory scoped to an evaluation or flow; **adjustments** are how outside influences modify stats they don't own.

Built. Bless gates itself per roll (`^Let BlessApplied` in its action; the reopened flow's preroll reads it through the inherited context, and "once per roll" falls out of the variable dying with the flow), Expert Divination's cap is a `^Let` instead of a scratch stat, and the attack flow's CurAttack has its mechanism ready.

## UI Architecture

In this UI framework, the central object is a "view". A view has a boundary rectangle and methods to draw itself, to handle input, and callbacks for when it's activated and destroyed. At any time, one view is the "active view" - an input loop runs, calling the view's input method. The active view can choose to delegate input to child views, to activate any other view, or to give up control of input.

Active views form a stack. When a view is activated, it's pushed onto the stack. Its activate method is called, then its draw method, then the input loop runs until the view releases control. The view's activate callback is called again (with a deactivate flag), the view is popped off the stack, and control returns to the previous view.

There are three basic types of views: pages, dialogs, and menus. A page is a view that controls most of the screen. The root view is the "page list", which manages a list of page views and delegates the screen to the selected page; each page draws its own title bar through the shared page shell (DrawPageShell), so a page controls its title text. The [L] and [R] buttons cycle between pages — Features, Effects, Items, Spellbook, Stats. The [Start] button pulls up the action menu. All other input is delegated to the page view. Each page draws and handles input differently. Page rows are one line height tall throughout.

**Death saves.** When Take Damage drops HP to 0, the **death save screen** takes over: a full-screen view (dark red, the skull and title art) with the d20, a Roll button, and two three-cell tallies — failures filling from the right, successes from the left. Each press rolls one d20 through the dialog's spin animation (the die tile block is shared; the dialog reloads its art per visit): 10+ marks a success, 9 or less a failure. Three failures alert "You died!", three successes "You live!"; dismissing either alert closes the screen and resets both tallies. The tallies are the `DeathFails`/`DeathPasses` stats, so [Start] → Save checkpoints mid-death; [Start] → Exit leaves the screen with the tallies standing, and the next Take Damage at 0 HP resumes them. Nat-1/nat-20 special handling and the stabilized state stay with the table for now.

The action menu is page-aware, and its hierarchy is STACKED with a leaf/branch split: a GROUP submenu runs while its parent stays on the run stack, so [B] walks back one level at a time (submenu → groups → page) — while choosing a LEAF action (Save, Attack, a page extra) closes the whole menu chain first and runs over the main screen, so finishing the action (or backing out of it) lands on the page, never back in the menus. Four grouped entries everywhere, one submenu each — **Dice Check** (Skill Check / Saving Throw / Roll Dice), **Health** (Take Damage / Heal / Short Rest / Long Rest), **Battle** (Attack / Initiative), **System** (Save — the manual commit point, see "Data Cards" — / Level Up, see "Leveling Up" / Scan Card, see "Data Cards") — with the current page's extras appended below, registered by each page at init: Add Feature, Add Effect, Add Item, Learn Spell. Casting has no top-level entry: spells are cast from the spellbook page (its rows' Cast action, under the slot header); the Spellcasting feature's row is the prepared-list editor.

[Select] is the read gesture: on any card-sourced element it opens the card detail (see "Descriptions"); the roll dialog's dice grid keeps its own [Select] (Remove) inside the grid, where the selection is a dice group, not a card.

Dialogs that run in a flow with no page beneath them (character creation, the checklists) erase themselves on close — **DismissDialog** clears the dialog's rect to the app background and resets the background state DrawWindow set — so the next dialog draws on a clean field; the flow clears the screen once before its first dialog. Dialogs over a page still rely on the page's repaint (the action menu repaints its page when it closes).

A dialog is a popup that appears over a page. It's shown in a window of a custom size. The [B] button dismisses the dialog. The D-pad moves between different controls in the dialog. [A] activates a control. Usually a dialog will include one or more buttons that, when activated, dismiss the dialog.

A menu is a kind of dialog that shows a vertical list of options. [Up] and [Down] move through the options — in a scrolling menu [Left]/[Right] move by a full page — and [A] selects one. [B] dismisses the menu. Each option has some behavior associated with it when activated. Menus and checklists scroll by BLITTING the surviving rows (ScrollRect) and repainting only the exposed strip, the scroll view's pattern — a scroll step never re-renders the whole list.

A **confirm** is a two-button dialog: a message over a yes and a no button, the no button rightmost and pre-selected as the safe out — a reflexive [A] never commits the risky path; [B] declines. Confirms guard actions that are machine-checkably surprising or destructive without a correction affordance, and *only* those — everything reversible stays one press: casting a Verbal spell while unable to speak, casting over active concentration (naming what breaks), Long Rest and Level Up (each applies immediately and ends in a save checkpoint), and dropping a stateful or attuned item. Card code asks through `^Confirm` — ^Alert tells, ^Menu chooses, ^Confirm asks (a potion at full HP, Dodging at Speed 0).

A **checklist** is a menu variant for a set of one-time steps (leveling up, resting — see "Leveling Up"). It behaves like a menu, but running an option ([A]) returns to the checklist with that option marked by a checkmark and the cursor advanced to the next unrun option, so the player works down the list once and can see what remains. [B] leaves; a scrolling checklist pages with [Left]/[Right] like a menu. A checklist can carry a title reflecting its occasion ("Level 8").

A **keyboard** is a dialog for short text entry: a QWERTY grid (digits row, three letter rows, a specials row) under a line showing the text so far, one case at a time. The D-pad moves, [A] presses; **SHIFT** (or [Select]) toggles the case and redraws the letters — and the case auto-shifts: entry starts uppercase, drops to lowercase after the first character, and returns to uppercase when the text empties (names lead upper), **DEL** (or [B]) backspaces — [B] on empty text cancels — **SPACE** types a space, and **DONE** (or [Start]) accepts with at least one character. Its customer is the save name (15 characters); anything later needing a short name reuses it.

The **ability picker** ("Choose Base Stats") is character creation's point-buy dialog: six HOT rows of adjustable number views — [Left]/[Right] adjust the selected row directly, no activation step, clamped to 8–15 and to what the budget affords — [Up]/[Down] moving between them, the remaining budget (27, at the 2024 costs) live above the rows, and a spaced **Done** row committing the base scores. It opens from the committed scores when they fit the budget (creation stepping back in), from 8s otherwise.

Row lists — menus, checklists, the creation rail, the pickers — draw and navigate through a **shared list kit** (ui.c): one cursor sprite (lists are modal or exclusive, so only one cursor is ever visible), one label-truncation, one scrollbar, one row renderer (check, label, dimmed right detail), one checkmark. Views keep their own chrome and input contracts; the shared pieces are exactly the ones that drifted apart when they were copies. The redraw rule that goes with it: **covered pixels are the run stack's job** (a closing dialog invalidates its rect and the stack repaints), and a view redraws itself **only when its own state changed** — never as hole repair.

A **multi-select list** is a checklist in toggle mode: [A] flips a checkmark on the selected row (the change handler may refuse — a full pick list), and a Done row commits. The spell **Choose-N dialog** is built on it: a meaningful title, a live "Choose N" line under it counting down the remaining picks, a widened gutter (check and cursor don't collide), a minimum width, a scrollbar when the list scrolls, and [Select] opening the spell's detail; when 0 picks remain the cursor jumps to Done. The caller seeds the checks (a prepare list opens pre-checked with the current set) and reads the result back; [B] commits like Done. Customers: the learn dialog (`^LearnSpells`) and the prepare flow.

Shown/hidden vs activate: views carry two transitions. The shown callback fires on visibility changes — Run notifies a view shown on push and hidden on pop, the page list forwards to its current page, and SelectPage fires both sides — while activate keeps its focus meaning (a deactivated view may still be visible under a child modal). Pages attach their observer lifecycles to shown/hidden directly, which replaced the PageIsCurrent reconstruction they used to do inside activate. Sprite policy stays per-view knowledge, since sprites are hardware overlays that draw over stacked windows: pages hide cursors on focus loss (modals are centered over them), and the roll dialog keeps its die through its inline field controls (which it knows don't overlap) but hides it under anything else — that per-launch knowledge is the inlineEdit flag.

Control views are small views that can take over input in a standard way. In general, a control can be "selected" (usually by moving a cursor to it) or not, and "activated" (in the usual view sense) or not. An active control should draw a box around itself and show some hints on what input is acceptable; for example, arrows indicating how it can change.

A common control view is the adjustable number view. It shows a number. When selected, a box is drawn around the view. When activated, arrows appear (either on the left/right or top/bottom), and pressing the corresponding D-pad buttons change the number value. [A] accepts the new value, and [B] cancels. The number shown in the active state may differ from the inactive state. Number views are often used for showing and editing stats - the inactive state shows the stat total value, while the active state may show the same or show just the adjustment value, with a +/- sign. The number view thus has "get value" and "set value" callbacks, and a "show sign" option.

Another view is the scroll view. A scroll view can operate horizontally or vertically. When a scroll view is drawn, it draws its child view at some offset. Pressing the D-pad buttons corresponding to the scroll view's axis changes the offset and redraws the child view. The scroll view shows a small scroll bar on the right or bottom - it's simply a white box, 3px wide, with a 1px gray track inside, and a 1px dark gray thumb whose size is proportional to the scrollable area, and position reflects the scroll position. The child view is clipped to the scroll view's bounds. Usually, a scroll view will scroll one line of text at a time.

One important view is the text view. This simply contains a block of text, drawing it in the view's bounds, wrapping words in a greedy fashion. Text is clipped to the bounding rectangle.

Sprites are a separate UI object. Sprites use the GBA's object system to render. A sprite is instantiated from a "sprite definition". The sprite def includes the sprite size, palette number, animation speed, and a list of frames, each simply the base tile of the frame. In the input loop, active sprites are advanced by one frame based on their speed. Sprites are drawn on top of all other UI elements. A sprite's tiles are not bound to its def; they are loaded into the sprite's frame region at runtime from a compressed tile resource, and can be swapped for a different resource later - for example, the dice sprite loads the art for the currently selected die type. The tile resource includes its size, palette, frame count, and pixel data in tilesheet format, and the loaded resource sets the sprite's live frame count. Because tiles are only resident while needed, the static sprite sheet loads only its used tiles, leaving the rest of object VRAM free for dynamically loaded tiles.

## Hooks

Hooks are certain events that components can register a callback for. A callback is a statlang expression. Some hooks expect the callback to return some data.

Firing snapshots the registered callback list first, so a callback may register or unregister hooks — an effect removing itself — without corrupting the iteration.

Registration is declarative and scoped. Each hook a card declares carries a **scope** — `assigned`, `equipped`, `attuned`, or `prepared` — and the runtime registers it, owned by the instance, while that scope's window is open, dropping it when the window closes: `assigned` spans the whole membership (onadd to onremove), the others their named windows (equip/attune for items, prepare for spells). So which callbacks are live is a pure function of a card's definition and its current state — the same instance flags a save records — never something an expression installs or tears down. That is exactly what lets a restore rebuild the hook set from data, registering each declared hook whose scope-flag is set, without re-running a single lifecycle expression (see "Data Cards"). The low-level primitives `[code] "name" ^Hook` and `"name" ^Unhook` (add a callback owned by the current entity; remove every callback of that name the entity owns) remain for the rare hook whose *code* must be built at runtime; such a callback isn't scope-declared, so it doesn't survive a save — the declared form does.

When a hook fires, each registered expression runs in its own fresh calc state and evaluation context: the hook's list inputs are added to the context, the inputs are pushed, the expression is evaluated, and its results are read off the stack; then the lists are claimed back and the context destroyed (see "Lists"). Callbacks are isolated from each other — a misbehaving expression can't corrupt the other callbacks — and when a hook allows results of different shapes, the shape is determined by the stack depth after the run. Shared lists move from context to context between callbacks, so each callback sees its predecessors' mutations.

Because quotes don't capture their environment, a callback that needs context beyond the hook's inputs must reach it through the symbol namespace — a flow variable, or a stat (for example, the attack flow parking `CurAttack` before its rolls; see "Flow contexts and variables" in statlang.md).

### "preroll"

```
spec results -- action label
spec results -- 0
```

Fired before the roll dialog shows, with the results list all zeros. A callback may mutate the roll in place (write slots, add groups, set mode bits) and may offer an alternative-action button by leaving an action callback and a label, or 0 for neither.

### "postroll"

```
spec results -- action label
spec results -- 0
```

The "postroll" hook fires with the roll spec and results lists on the stack. It expects the callback to place an action callback and a label on the stack. The label is used to show a button in the roll dialog, which executes the action when pressed. A hook callback can instead return 0 on the stack to not offer a button.

An action takes the same arguments as the hook, so it has the full roll context available, and leaves nothing on the stack:

```
spec results --
```

### "listattacks"

```
-- action label description
-- 0
```

Fired to build the attack list, inside the attack flow's freshly-opened context — so descriptions built with `^Format` (display addresses) survive through the menu, and the chosen action runs in the context the flow continues in. The description shows in the menu's detail column and should say what the attack does, with live values — "1d4+4 Piercing", a spell adding its level — or 0 for none. Same-label offers collapse. The action performs its own consumption (a slot, a charge) and calls `^Attack`, or simply returns to cancel. Weapons answer from `assigned`-scope hooks (live while possessed); attack spells from `prepared`-scope hooks (see "Cards"). The list builder appends hardcoded Unarmed Strike after the offers. See "Make an attack".

### "preparedspells"

```
-- ids
```

Fired to collect the prepared-spell set. Each callback returns a list of spell ids: Spellcasting pushes the user-edited list through a trap, and claim features build theirs from their claim stats. The union is cached (see "The Spellbook").

### "castoffers"

```
spellId -- offers
spellId -- 0
```

Fired when the player chooses to cast a spell, from any entry point (the spellbook page, the spell detail, an attack spell's flow). Each callback returns a list of **(action, label, used, total) quads** — its ways of casting this spell. The chosen action runs with spellId on its stack and performs its own expenditure and the cast, which fires "spellcast" — consumption stays with the feature that offered it. An **action of 0 marks the row disabled**: shown dim and unchoosable rather than omitted — how a spent slot level or an expended free cast stays visible. **used/total declare the offer's expendable pool**: total 0 draws nothing (an at-will ritual), otherwise the row draws the shared charges strip with used cells filled — Spellcasting's slot levels, a free cast's single cell. The pool is display data, declared by the author; no label or data conventions are sniffed. A single ENABLED offer with no other rows runs directly; any other non-empty collection shows the menu (so a spent lower level makes the would-be-silent upcast visible); no offers at all means the spell can't currently be cast (entry points dim accordingly).

The `spellId ^Cast` trap runs this collection as a helper for expressions that need a cast mid-flow (an attack spell's listattacks action), pushing the slot level cast — 0 for a free cast — or -1 on cancel.

### "spellcast"

```
spellId slotLevel --
```

Fired when a spell is cast, after the offer's expenditure. slotLevel is the slot expended — 0 when none was (a cantrip, a ritual, a free cast). Callbacks take the spell's id and the slot level and leave nothing.

### "shortrest"

```
-- action label
-- 0
```

Fired when the player takes a short rest. The rest's own steps — spending Hit Dice, attuning an item — are part of the flow itself, shown conditionally, not card offers (see "Leveling Up"). Callbacks may offer additional actions — Arcane Recovery's dialog, Memorize Spell's swap — shown in the same checklist the player works through.

### "damage"

```
amount --
```

Fired by the Damage action after hit points are applied (temporary hit points absorb first; the hook carries the full amount taken). Concentration's CON save lives here. Healing fires no hook until something listens.

### "predamage"

```
amount type --
```

The Damage action prompts the amount and then the damage type (a menu of the thirteen types, defaulting to "None"), opens a flow context with the amount parked in a `Damage` variable, and fires "predamage" with (amount, type-hash) before anything applies. Callbacks adjust the variable directly. The `Resisted` (and `Vulnerable`) flow variables are the no-stacking convention: the first matching instance sets the flag, later ones see it — "multiple instances ... count as only one instance", enforced by the variable's per-event lifetime. `"Fire" ^Resist` is the whole protocol in one trap (match the type, honor-and-set the flag, halve `Damage`; `^Vulnerable` doubles by the same pattern; `^Immune` zeroes `Damage` on a type match — the third member, Mind Blank's Psychic); a callback with its own arithmetic works the variables directly. The adjusted amount then applies normally, and the "damage" hook fires with the final figure, keeping Concentration's DC keyed to damage actually taken. Halving rounds down for free (integer division).

Statlang applies hit-point changes through the `^Damage` and `^Heal` traps, which share the action's implementation — so an item or effect that deals damage fires this hook (Concentration keeps its contract) and healing respects the caps and temp-HP ordering, instead of poking HP with ^Set.

### "preadd"

```
name --
```

Fired by `AddEffect` before it creates a new instance, with the hash of the effect being added. A handler vetoes the add by calling `^Prevent` (a flag `AddEffect` reads back and clears); leaving it unset lets the add proceed — the effect-add analogue of a "predamage" callback adjusting `Damage`. Condition immunity is authored here: filter by name, `^Confirm` with the player, `^Prevent` on decline (see "Effects"). It fires on every add path except save-restore, and only for a genuinely new instance — the exact-(name, version) idempotence no-op precedes it. Runs with the handler's card as the current entity, like every hook. The callback must leave the stack empty on **every** branch, the pushed name included — hook firing asserts it, and the guard idiom's early exits make a leaked name an easy mistake.

### "longrest"

```
-- action label
--
```

Fired when the player takes a long rest, after the standard rulebook effects are applied in C (regain all HP and spent hit dice, temporary hit points end). Long-rest card behaviors split two ways (see "Leveling Up"): **automatic recharges** do their work and leave nothing — Portent rerolling its foretold dice, Spellcasting restoring every spell slot — while **player choices** leave `(action, label)` to add a checklist item, collected exactly as a short rest collects its offers — Spellcasting offering Change Prepared Spells. Both kinds coexist on this one hook; a callback that isn't offering just leaves the stack empty (or `0`, as on "shortrest"). Ability score and HP-maximum restoration belong to the effects system, since reductions will be effects.

### "levelup"

```
-- action label
--
-- 0
```

Fired by the Level Up action after the Level stat is raised. Callbacks may offer a per-level action — an ability-score increase, a spell to learn, a class pick, or just an alert — collected and worked through as a checklist; or, exactly as recharges do on "longrest", do silent per-level work and leave nothing — Tough's +2 maximum hit points, and the **class card's `^GrantClassFeatures`**, which is where feature grants live (see "Leveling Up"). A feature granted during the firing answers this hook from the next level on (the snapshot preceded it); its first-assignment choices arrive as pending setup rows leading the same checklist. A per-level offer distinguishes gained-level from later-level work by reading `Level`.
