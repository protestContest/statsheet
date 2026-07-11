# Design

StatSheet is a GBA app intended to replace a player's D&D character sheet. It keeps track of all of a player's stats, and allows easily performing common actions and responding to events.

A session consists of many elements of play, not all of which affect a player's stats. StatSheet is only intended to track stats, so much of a session is irrelevant. However, stats can change when an *event* occurs, whether that's something the DM says occurs or it's an action the player takes. The app allows the player to take relevant actions or to record relevant events that may affect the player's stats.

While the app has the ability to perform common actions and record common events, sometimes something will happen that could affect a player's stats in an arbitrary way. The app supports adjusting stats arbitrarily, and dependant stats recalculate automatically.

In general, the app responds to a player's actions or game events. The player can choose to perform these actions:

- Make an attack
- Cast a spell
- Activate a feature
- Short/long rest
- Change prepared spells

The player can also respond to these events:

- Take damage or heal
- Add or remove a condition
- Make a skill/ability check
- Make a saving throw or death save
- Roll initiative

A player can also arbitrarily adjust any stat or make any arbitrary dice roll.

## Stats

Stats are the core of the app. Any numeric value is stored as a stat. Stats have a "calc expression" from which they are calculated - this can be a constant, or an expression that depends on other stat values. Each stat also has an "adjustment" that can be arbitrarily changed. The stat's value is the calculated value plus the adjustment. When a stat is adjusted, it is recalculated, and any dependent stat is recursively recalculated. A stat's value can be referenced in many places. All stats are listed on the stats page, where they can be manually adjusted by the player at any time.

## Effects

An effect is any ongoing state, such as a condition or an active spell. Effects are essentially features with a different lifecycle: a definition carries a name, description, and hook behaviors (no widgets, stats, or activation), and instances are added and removed constantly during play. Active effects appear on the effects page as name rows; [A] opens a menu with "Remove Effect". The action menu's "Add Effect" adds any defined effect manually (conditions, mostly). Adding registers the definition's hooks; removing unregisters them. Because an effect may remove itself from inside its own hook (Concentration failing its save), hook firing snapshots the callback list before running it.

An instance is identified by (name, version). The name identifies the definition; the version disambiguates instances. Singleton effects (Poisoned) always use version 0, so re-adding replaces the existing instance — AddEffect is idempotent. Effects that can coexist derive their version from their source: two castings of Bless from different casters are two instances, which is rules-correct bookkeeping — "the effects of the same spell cast multiple times don't combine. Instead, the most potent effect ... applies while their durations overlap", so when one caster's concentration breaks, the other casting continues. The benefit applying only once per roll is encoded in the roll flow: hook offers with the same label collapse to one (see "Rolling Dice").

Removal comes in two granularities: by exact instance (the effects page) and by name, any version (^Concentrate, longrest self-removal).

Stat-touching effects apply deltas in onAdd and reverse them in onRemove — never absolute values. A delta lands in the stat's adjustment (that's what the calc/adjustment split is for; no intermediary "mod" stats), and deltas commute: any combination of effects on the same stat composes, removes in any order, and preserves the player's own adjustments underneath (Mage Armor's +3 to AC alongside a future +2 from Shield of Faith).

Many spells add an effect equivalent to the spell; the effect needs no mechanics of its own — it's a reminder that the spell is up, with the version pointing back at the source spell.

### Concentration

A singleton effect, installed automatically: Spellcasting's "spellcast" hook checks the cast spell's Concentration attribute and calls `^Concentrate`, which removes any existing Concentration instance and adds a new one with the spell's id as the version — one concentration at a time, and the instance knows its spell. It removes itself on "longrest" (sleep drops it).

Its "damage" hook rolls the CON save: DC = max(10, half the damage), rolled through the roll dialog like every other roll — so Portent and Heroic Inspiration offers apply to concentration saves with no additional design. The callback compares the dialog's returned total against the DC and removes the effect itself on failure (alerting the player); a dismissed dialog changes nothing. The dialog's info line carries the provenance: "Concentration: CON save DC 14 on damage".

## Features

Features are permanant capabilities a player has. A feature may control one or more stats, may draw itself as a widget on the features page, and may be activated by the player.

A feature is defined by its name, description, the stats it owns, view expression, activate expression, and hook behaviors — all expressible in the data card format.

A feature's state lives in the stats it owns: granting a feature registers them (as constants — state holders like toggles, counters, and foretold dice), and revoking it removes them, so a regrant starts fresh. This keeps features self-contained — a scanned card brings its stats with it — and keeps feature state on the same rails as everything else: observers, ^Set, and the save file. A dynamic stat with a calc expression depending on other stats would need runtime extension of the ROM-packed dependency lists; nothing needs that yet.

### Feature Views

Features must be expressible on a data card, so a feature's view can't be custom code. Instead, a feature's view is a Statlang expression that builds the feature's row on the features page out of widget primitives. The expression is executed once, when the row is built: each primitive is a trap that pops its arguments, creates a view, and pushes it. The views left on the stack when the expression finishes become the row's widgets, laid out left to right.

A widget argument that reflects stat values is a quoted expression, not a value: the widget keeps the quote as a live binding and re-evaluates it whenever it redraws. A quote can push more than one value, so one quote can bind a widget's whole value shape:

- `^Label`: a static string
- `^Spacing`: blank space between widgets
- `^Value`: a number: `[expr] ^Value`
- `^Check`: a checkbox: `[toggle] ^Check`
- `^Charges`: charge slots against a total — a rectangle divided into checkbox-sized squares, one per charge; a spent charge draws a filled square inside its slot, leaving 1px of space: `[L1Slots L1SlotsUsed] ^Charges`
- `^Fraction`: the same used/total binding drawn as "3/15", for pools too large for pips
- `^Spent`: a number paired with a toggle, struck through when the toggle is set: `[Portent1 Portent1Used] ^Spent`
- `^Options`: a string chosen from a list by a stat value (e.g. The Third Eye's active effect)

For example:

```
"Heroic Inspiration" ^Label ^Spacing [Inspiration] ^Check
"Portent" ^Label ^Spacing [Portent1 Portent1Used] ^Spent [Portent2 Portent2Used] ^Spent
```

These widgets are the same view types used in the rest of the UI, not parallel "dynamic" types. A control view reads its value through a "get value" callback; a widget built by a trap is the same view with its callback bound to the quote, evaluated in a fresh calc state on each draw. Dynamic construction is the only difference: trap-built views are heap-allocated and owned by the feature row, which releases them through the view's destroy callback, while statically-defined views leave it unset.

Widgets are not editable — they only reflect stat values. The features page owns the cursor: the D-pad selects a feature row, and [A] runs the selected feature's activate expression. An activate expression can update stats directly, or call traps that run arbitrary dialog flows (choosing a spell to cast, picking an effect to add). To correct a value manually, the player adjusts the underlying stat on the stats page.

A granted feature observes the stats its view expression references — found by scanning the expression for symbol references — and invalidates its row when one changes. Widgets therefore stay current no matter what changed the stat: the feature's own activation, a hook fired by some flow, or a manual adjustment.

### Spellcasting

The Spellcasting feature owns the prepared-spells list and the main casting flow. Activating it offers a two-item menu:

- **Cast Spell** opens the spell picker: the prepared spells with their levels, dimming any that no offer can cast. Choosing one collects its cast offers (see the "castoffers" hook); a single offer runs directly, several show a menu — the upcast choice among slot levels, a ritual, a free cast. For "is there a good spell I can cast here?", [Select] in the picker opens a spell's detail, so the player can browse before committing.
- **Prepare Spell** opens the prepare picker: every spell in the book, prepared ones marked, feature-claimed ones dimmed. Selecting a spell toggles it, with the swap flow past the maximum.

The list the player edits here is Spellcasting's answer to the "preparedspells" hook; features with always-prepared spells answer with their own (see "The Spellbook").

On "castoffers", Spellcasting offers each castable slot level — "Level N" for each level at or above the spell's level with slots remaining, enumerated by a trap; a cantrip gets a single free offer. The offer's action expends the slot. On "longrest", Spellcasting clears all nine used-slot counters ("You regain all expended slots when you finish a Long Rest") — slot lifecycle belongs here, not to the level features.

Each spell level also has a feature ("L1 Spells"), showing its slots as a charges widget. These are display and shortcut only: activating one is the upcast shortcut — the picker pinned to that slot level, listing prepared leveled spells of that level or lower.

The PreparedSpells and PreparedCantrips maximums are semantically Spellcasting's, but they're formulas over Level, so they stay in the core sheet until dynamic stats support calc expressions.

### Ritual Adept

Offers "Ritual" on the "castoffers" hook for any spell in the book with the Ritual attribute — prepared or not ("You needn't have the spell prepared"). The action expends nothing; the cast fires "spellcast" with slot level 0.

### Scholar

Expertise in one chosen skill. Each skill folds proficiency and expertise flag stats into its formula (`Arcana = ModINT ArcanaProf PB * + ArcanaExp PB * +`), so the bonus tracks PB as it grows. Scholar owns a claim stat holding the chosen skill's expertise-flag id; since `^Set` pops its target hash from the stack, `1 ScholarSkill ^Set` sets whichever flag is claimed. Changing the choice clears the old flag and sets the new one — and never touches proficiency, which isn't Scholar's to manage.

Activation picks the skill from a menu of the six options via `^Menu`, a generic chooser trap taking a list of labels and pushing the chosen index (the quote indexes a parallel list of flag ids with `@`). Eligibility — "in which you have proficiency" — is left to the player.

### Magic Initiate (Wizard, Cleric)

One feature per spell list — the feat is repeatable, and this character has both. Each claims three spells in owned stats: two cantrips and one level-1 spell. The claims answer the "preparedspells" hook, so the spells are always prepared, don't count against the maximums, and can't be accidentally swapped out.

The level-1 spell gets one free cast per long rest: a "castoffers" offer gated on a used toggle, which its action sets and "longrest" clears.

Activating the feature corrects a mistaken claim: a menu of the three claim slots, each opening the spell picker to store a new id in the claim stat.

### Heroic Inspiration

This controls a toggle stat, which can be cleared under certain conditions. It adds a "postroll" hook, allowing the player to reroll any one die of any roll, expending the toggle. (The 2024 rule is per-die, not per-roll: with advantage the player rerolls one of the two d20s, and a single damage die can be rerolled out of a pool.)

### The slot-recovery dialog

A reusable chooser for restoring expended slots, shared by Arcane Recovery and Expert Divination. It's driven by a budget and rows of (label, total, used, cost); a trap (`rows budget ^PickSlots`) runs it and pushes the resulting used counts (or nothing on cancel), and the caller applies them with `^Set` — the dialog chooses, the feature spends.

Each row mirrors the features-page charges element: all of that level's slots as squares, spent ones marked by the inner fill. [Up]/[Down] select a row; [Left]/[Right] adjust its used count. Decreasing recovers a slot — its inner fill clears — when the row's cost fits the remaining budget; increasing undoes a recovery, refunding the budget. Used never rises above where it started: the dialog only restores. A footer shows the remaining budget live.

### Arcane Recovery

Offers itself on the "shortrest" hook while its `ArcaneRecoveryUsed` toggle is clear. The action opens the slot-recovery dialog with a budget of half the wizard's level rounded up, one row per slot level from 1 to 5, and cost equal to each row's level, then sets the toggle; "longrest" clears it.

### Portent

This controls two "portent die" stats, which are rerolled on a "long rest" hook. It also controls two "portent used" toggles, which are cleared on "long rest". On the "preroll" hook, it offers an alternative roll action on any D20 Test (including death saves), substituting a portent die for the test die (see "Mode traps").

Portent also applies to D20 Tests "made by you or a creature that you can see" — rolls that never touch the app. Activating the feature covers those: a trap runs an inline selection over the row's own Spent widgets, so the cursor moves between the two foretold values right on the features page, [A] toggles a value's used state, and [B] ends.

### Memorize Spell

Offers itself on the "shortrest" hook; the action is the prepare flow restricted to a single swap of a level-1+ spell. No owned stats — the once-per-rest shape is the offer itself.

### Expert Divination

A "spellcast" consumer: when the cast expended a level 2+ slot and the spell's school is Divination (`^SpellSchool` reads the record), it opens the slot-recovery dialog with a budget of 1, cost 1, and rows limited to expended slots below the cast's level and no higher than 5. No owned stats — it isn't rest-limited; it fires on every qualifying cast, and silently skips when no slot qualifies.

### The Third Eye

This can be activated to allow the player to choose an effect to add. On a "long rest" or "short rest" hook, the effect is removed and the toggle cleared. The effects available are "darkvision", "greater comprehension", and "see invisibility free cast".

### Spell Mastery

Two claim stats — a level-1 and a level-2 spell — answered to "preparedspells", each with an at-will free-cast offer on "castoffers" (no charge tracking; it's at will). Activation edits the claims, like Magic Initiate.

### Signature Spells

Two claim stats for level-3 spells, answered to "preparedspells"; each gets a free-cast offer gated on its own used toggle, cleared on both rest hooks.

## Rolling Dice

Dice rolls are common. A roll is described by a spec: a list holding the roll type (which includes options such as advantage or crit damage) followed by any number of dice groups. Each dice group is a (num, die, mod) list, so a spec is a nested list, e.g. `{type {1 20 0} {1 4 2}}`. Putting the type in the spec list means hooks can read it (`spec 0 @`) and traps can change it.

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
- `^AddGroup`: appends a (num, die, mod) group to the spec and its 0 slots to the results.

Because the traps are ORs, they are order-independent and follow the set-only convention: hooks and actions may set mode bits but never clear them. Both advantage bits set reads as an effective-normal roll everywhere, including the roll step, which rolls a single test die.

Portent's pre-roll action shows how these compose: `^SetAdv ^SetDisadv` forces an effective-normal roll with a single test slot from any starting mode, the foretold value is written into the test die's slot, and `^Reroll` rolls the rest — other dice (e.g. a Bless d4) still roll, and group modifiers apply as usual. Since the foretold value occupies a nonzero slot, `^Reroll` never rerolls it; not choosing it in a later reroll picker is left to the player, who knows which die they foretold.

Post-roll advantage falls out of the same primitives: an action that grants advantage after seeing the roll (e.g. the Lucky feat) is `^SetAdv` — inserting a 0 slot — then `^Reroll`, and the sum takes the higher test die.

### Dialog info text

The title says *what* is being rolled (CON Save, Acrobatics, Damage); an optional info line under it says *who's asking and why* — the answer to "why did this pop up?" when a dialog appears unprompted from a hook. "Concentration: CON save DC 14 on damage." Player-initiated dialogs pass no info. The info is a display string built with `^Format` (see "Strings"), whose lifetime the evaluation context owns; every use nests inside the evaluation that built it. Fresh flow entries (RunRoll from C, `^Roll`) always set the info — nil when there is none — and only `^Reroll` preserves it, so an Inspiration reroll of a concentration save keeps showing the concentration info, and a stale pointer can never survive into an unrelated flow. The slot-recovery dialog takes the same parameter (Expert Divination's dialog also appears unprompted). Info strings should stay to a line or two — the dialog wraps them greedily.

`^Roll` therefore takes (spec, results, dc, title, info). With dc 0 it returns the flow's total (or -1 if dismissed without rolling). With a nonzero dc the roll is *judged*: the result state offers Fail and Pass in place of OK, with the total-vs-DC suggestion pre-selected, and the return is the player's verdict (1/0, -1 for walking away) — the app suggests, the human judges, so table rules about naturals stay with the table. Concentration drops itself on a Fail verdict. Nat 20/1 overrides are attack-roll-only in the 2024 rules; where they matter mechanically (attacks, death saves), the consumer reads the full results through the postroll hook or the player decides via offers. `^Reroll` remains a flow continuation: it takes (spec, results) and returns nothing.

### The roll dialog

One dialog serves every roll; the type bits select its options. The top is two columns: the die sprite on the left, with space below it for a [NAT 20]/[NAT 1] badge (shown for test rolls whose first group is 1d20), and the dice groups with option checkboxes on the right. Test rolls show Advantage/Disadvantage checkboxes; other rolls show a Crit checkbox. The checkboxes map directly to the mode bits — the player may check or clear either, including both at once (an effective-normal roll). For d20 tests the 1d20 group is an ordinary editable row; if the player edits it away from 1d20, advantage handling and the NAT badge simply don't apply.

Below the columns is a single results row: each die result with space between, the kept test die boxed, "..." when they don't all fit, and the total as "= N" at the far right. Results are in spec order, so the test dice lead the row and are never truncated. The results row can be selected; activating it opens the results grid — a scrollable dialog showing every result. The same grid doubles as a die picker: a trap (`results ^PickDie`) runs it in picking mode and returns the chosen slot index (or -1 on dismiss), which is how Heroic Inspiration's action selects the die to reroll.

The bottom row holds the action buttons, right-aligned: "Roll" plus any alternative pre-roll actions before rolling; "OK" (or Fail/Pass for a judged roll) plus post-roll offers after. When the offers don't fit beside the primary buttons, they collapse into a single "Use Feature" button that presents them as a menu — the primaries always stay direct. "Roll" remains available in the result state — pressing it starts a new flow with the current spec, re-firing the preroll hook. The dialog resizes when the spec changes shape.

### Make an attack

A player can choose "Attack" from the action menu. The player chooses an attack - usually a weapon or spell, or a generic attack. Some weapons allow the player to choose an option, e.g. two-handed. Each attack has a roll spec for attack and damage rolls. The attack flow:

- A "postroll" hook is added to allow the user to advance from the attack roll.
- The attack roll is done with the attack spec (almost always including a head roll).
- The earlier hook added the "Hit" and "Miss" actions. The player selects which based on the target.
- On "Hit", the damage roll is done with the damage spec. If the player rolled a nat 20, the crit flag is enabled.
- The player announces the damage result.

## The Spellbook

Spells are data, defined like features are: the ROM carries a spell database, and scanned cards can add more. Prepared spells are to defined spells as granted features are to defined features. Each spell record holds what code dispatches on — everything else is prose in its description:

- name (the record's ID is its hash)
- school (an interned string, so cards can carry any school)
- level (0 for cantrips)
- casting time, range, and duration, as interned strings
- attributes: a bitmask of Verbal, Somatic, Concentration, Ritual (Material later)
- an activate expression, run when the spell is cast (deferred until casting lands)
- a description (see "Descriptions")

The database carries every wizard spell; the character's actual book is the known list — a separate, saved list of spell ids. Learning a spell adds to it: scanning a spell card is the runtime path (scan it, learn it — level-up picks, Divination Savant's free spells, and copied scrolls all arrive this way), and since wizard spells are already in ROM, learning one costs only its id. The spellbook page, the prepare flows, and Ritual Adept ("the spell is in your spellbook") are known-scoped. Feature claims are not: Magic Initiate's spells come from a class list, not the book, so its picker spans the whole database.

The prepared set is the union of every answer to the "preparedspells" hook. Spellcasting answers with the user-edited list (held in RAM, pushed by a trap); features with always-prepared spells — Magic Initiate, Spell Mastery, Signature Spells — answer with lists built from their claim stats. A spell in the union but not the user list is locked: it can't be unprepared, because it was never in the editable list, and can't be redundantly prepared, and it doesn't count against the maximums, which measure the user list alone. The union is collected once and cached, invalidated by prepare/unprepare, grant/revoke, and claim-stat changes.

The spellbook page is a reference: it lists every known spell, sorted by level, with a "*" marking prepared ones and a distinct mark for locked ones; [Select] toggles a prepared-only filter. Selecting a spell opens the spell detail — the structured fields as a header, the description as wrapped, scrollable text — and [Start] there offers the spell's actions: Cast, which collects cast offers like every other entry point (an unprepared ritual spell shows just the Ritual offer), and Prepare or Unprepare, the same swap flow as Spellcasting's Prepare Spell. Prepare here is deliberately hardcoded rather than hooked — Spellcasting is always granted, and a "spellactions" hook can wait for a second consumer (Spell Mastery's claim editing is the likely one).

Prepared spells can change at any time, for flexibility. Preparing past the maximum (the PreparedSpells and PreparedCantrips stats — cantrips count separately) offers a swap: choose a prepared spell of the same kind to unprepare in its place.

## Descriptions

Spells, features, items, and effects all carry long prose that's only ever read one at a time, so descriptions are stored individually, compressed, and fetched on demand. This is the resource system doing what it already does: the packer emits one LZSS-compressed resource per description (named under a suffix so "Fireball" the description can't collide with another resource), and GetDescription decompresses one into the heap for display; the caller frees it when the dialog closes. A scanned card's description lives in the card's resident unpacked block (see "Data Cards") and is returned directly — freeing a pointer outside the allocator's domain is defined to be a no-op, so the caller's contract doesn't change.

## Inventory

An item definition (from ROM or a card) carries a name, description, flags, lifecycle expressions, hooks, private state slots, and an optional widget row (viewDef, as for features and effects) — a wand shows its charges as pips right on its inventory row, the binding reading private state through the current-entity ambient. Items are the third member of the feature/effect family, with a lifecycle keyed to possession.

**Flags** (the full set; more reserve bits later — cursed is the known candidate):

- `wearable`: the item can be equipped/unequipped (armor, shields, rings)
- `attunable`: the item can be attuned (see Attunement)

**Lifecycle expressions** — per-item statlang, run at that item's transitions (like an effect's onAdd/onRemove, not global hooks):

- `onAdd` / `onRemove`: entering and leaving possession. Weapons contribute their attack records here — possession is enough to attack; nobody "equips" a dagger at a paper table. A versatile weapon simply adds a second record ("Longsword (2H)").
- `onEquip` / `onUnequip`: worn state, for wearables. Armor deltas AC here, under the same delta convention as effects. Exclusivity (one suit of armor) is player-managed for now; equip categories are a refinement if it bites.
- `onAttune` / `onUnattune`: attunement transitions, for attunables.
- `onUse`: arbitrary behavior, offered when present. Its return value signals consumption: leave 1 to consume (decrementing quantity), 0 to keep. A spell scroll's use is `"<spell>" 0 ^ExpendCast 1` — a free cast through the normal machinery (spellcast hook, Concentration, Expert Divination, the ongoing-effect row all fire), deliberately outside the Cast Spell picker.

**Attack records** — the structure the attack flow consumes: a name plus two spec-builder quotes (attack roll, damage roll), registered by `^AddAttack` and removed by `^RemoveAttack`. The builders are quotes, not values, so stat references (MeleeAttackMod) stay live: they evaluate fresh each time the attack is made.

**Quantity.** Every inventory entry has one. Stateless items stack (three Potions of Healing are one entry, ×3); items with private state never stack — each acquisition is its own entry with its own state, which is what lets two Wands of Magic Missiles coexist. Use-consumption and Drop decrement; at zero the entry leaves and onRemove runs.

**Attunement.** The limit is a stat (`MaxAttuned = 3`) so the table can adjust it; the equipment page shows the live count against it. Attuning happens from the item menu (the short-rest timing is the table's business) and is refused at the limit. An item's hooks are registered while possessed; behavior that should only apply while worn or attuned gates itself on the `^Equipped`/`^Attuned` predicates (which read the current entity's status).

**Gold** is hardcoded: a stat, shown as a directly-editable row at the top of the equipment page.

**Private state** — instance-scoped storage for items (and eventually features and effects, migrated case-by-case once this proves out): a fixed-size array of statlang values per instance, with named slots declared in the definition (StatDef-shaped, but private). `"charges" ^State` reads and `value "charges" ^SetState` writes, targeting the **current entity** — an ambient the runner establishes when evaluating an entity's lifecycle expressions, hook callbacks, and widget bindings (the `^SpellDuration` pattern; the hook registry records each callback's owner so firing can set it). `^SetState` pushes an entity-changed notification so pages can repaint the row — private state bypasses stat observers. Instance state is saved with the inventory. Versus owned stats this trades the global namespace (and its name-mangling and singleton constraints) for instance scoping; the stats-page escape hatch doesn't reach it, so stateful items should offer their own correction affordances where it matters.

**The page**: one row per entry — name, quantity, markers for worn/attuned, and the definition's widgets when it has them — with the gold row on top. [A] opens the item menu: Use / Equip or Unequip / Attune or Unattune / Drop, each shown only when applicable (flags and expressions). Items arrive by card scan, or from an "Add item" menu over the defined items; a custom item can be added by name alone, carrying no behavior — its meaning is tracked at the table.

## Design Boundaries

Lines drawn on purpose, confirmed against the exotic-item corpus:

- **Other creatures.** Familiars, summons, simulacra, mounts: each wants a second sheet, and this is a one-character app. The nearest aid is the ongoing-spell effect row and a couple of hand-tracked stats. If it ever matters, "creature cards" are a new subsystem, not an extension of this one.
- **Table judgment.** Conditional riders split into machine-checkable (charges, CurAttack, CurSkill/CurSave, damage type as entered) and table-checkable ("against spells", "from undead", positioning, whether that damage was magical). The design automates exactly the first set; the second belongs to the human, reached through checkboxes, offers, and verdict buttons.
- **Time.** Durations and round counts are never tracked; rows persist until removed.
- **Set-with-restore.** "Your Strength becomes 21" items stash the old value in private state on equip and restore it on unequip. Absolute sets don't compose like deltas — nor do they in the rules.
- **Card capacity is a real budget** for table-heavy items (a Wand of Wonder's d100 table): verbose statlang plus outcome text can push past NTAG216 toward DESFire. A random-table trap is possible future sugar.

## Data Cards

Items, spells, features, effects, and stats can be scanned in from physical cards. Scanning is the runtime path for acquisition generally — learning a spell in particular is scanning its card into the spellbook.

Cards are NFC tags (stickers on ordinary card stock) read by a custom reader on the link cable — see `../card-reader/DESIGN.md` for the device, tags, and link protocol. What reaches the game is the card's payload verbatim: a single resource data block (res archive v0), LZSS-compressed by the write-station tool. Capacities bound a card's size: ~870 bytes usable on NTAG216 (the default tag), up to ~3.8KB on DESFire EV3 for the rare big card.

The payload's content is game-defined: the type (item, spell, feature, effect, stat), name, description, and other data depending on the type. Most will include some statlang code — for example, an item might have "equip" and "unequip" expressions; a weapon would add/remove an attack in these.

Storage follows "save the wire bytes": a scanned card's payload is appended to the save-file card archive exactly as received, so its save cost equals its tag cost and re-scanning the card is always a valid recovery for a corrupted record. At boot (and on scan), each archived block decompresses into a resident card arena in EWRAM; strings register into the interned map pointing at the resident copy, and descriptions are served from it directly. Save RAM is read once at boot and appended on scan — its 8-bit bus never sits on a hot path.

## System Limits

- **ROM: 32MB.** The packed resources — spell database, descriptions, strings, stats, sprites — live here; effectively unconstrained at our scale.
- **Save: 32KB SRAM** (byte-wide bus, declared by marker string, universally supported by flashcarts and emulators). Budget: ~2–4KB of variable data — stat adjustments as sparse id/value pairs, the known and user prepared spell lists, feature grants and claim stats — leaving ~28KB for the card archive. At NTAG-bounded card sizes that's 30+ cards worst case, realistically 50–70. If the collection ever outgrows it, FLASH1M (128KB) is a storage-layer swap, not a format change — kept easy by making the archive append-friendly records rather than a fixed layout.
- **EWRAM: 256KB.** The resident card arena unpacks here; dozens of cards cost tens of KB against it.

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

### Flow contexts and variables

Shared state between executions keeps recurring — a roll's spec across its callbacks, offers carrying data to their later actions, an attack spanning two rolls. The model (details in statlang.md): flows open a shared evaluation context that every callback inside them attaches to, nested flows inherit rather than nest (one context per chain, freed at the outermost close), and **variables** (`^Let`) give named, context-scoped working memory alongside the persistent stat namespace — read like stats, resolved variables-first, legal to shadow, never observed or saved. Stat recalculation always runs in a bare stats-only context, so formulas stay pure functions of stats. This replaces the claim/re-add protocol, gives closures-within-a-flow for free, and solves "current attack" as a variable holding a flow-lived list.

Two alternatives were considered and deferred: a garbage-collected persistent heap (root discovery is hostile in an untyped-value language — tagging, conservative scans over C-held state, and a save-file boundary problem — for benefits flow scoping already delivers at our lifetimes; revisit if cards build long-lived structures), and explicit closure records (`{args [quote]}` with `^Wrap`/`^Unwrap`, scalars-only capture — sound, but flow contexts subsume the known consumers).

The concept split, for orientation: **stats** are the sheet (persistent, observable, adjustable, saved); **owned stats** are sheet-shaped state a feature or effect contributes while it exists; **variables** are working memory scoped to an evaluation or flow; **adjustments** are how outside influences modify stats they don't own.

Built. Bless gates itself per roll (`^Let BlessApplied` in its action; the reopened flow's preroll reads it through the inherited context, and "once per roll" falls out of the variable dying with the flow), Expert Divination's cap is a `^Let` instead of a scratch stat, and the attack flow's CurAttack has its mechanism ready.

## UI Architecture

In this UI framework, the central object is a "view". A view has a boundary rectangle and methods to draw itself, to handle input, and callbacks for when it's activated and destroyed. At any time, one view is the "active view" - an input loop runs, calling the view's input method. The active view can choose to delegate input to child views, to activate any other view, or to give up control of input.

Active views form a stack. When a view is activated, it's pushed onto the stack. Its activate method is called, then its draw method, then the input loop runs until the view releases control. The view's activate callback is called again (with a deactivate flag), the view is popped off the stack, and control returns to the previous view.

There are three basic types of views: pages, dialogs, and menus. A page is a view that controls most of the screen. The root view is the "page list", which manages a list of page views. The page list draws the title bar and delegates the rest of the screen to the selected page. The [L] and [R] buttons cycle between pages. The [Start] button pulls up the action menu. All other input is delegated to the page view. Each page draws and handles input differently.

A dialog is a popup that appears over a page. It's shown in a window of a custom size. The [B] button dismisses the dialog. The D-pad moves between different controls in the dialog. [A] activates a control. Usually a dialog will include one or more buttons that, when activated, dismiss the dialog.

A menu is a kind of dialog that shows a vertical list of options. [Up] and [Down] move through the options, and [A] selects one. [B] dismisses the menu. Each option has some behavior associated with it when activated.

Shown/hidden vs activate: views carry two transitions. The shown callback fires on visibility changes — Run notifies a view shown on push and hidden on pop, the page list forwards to its current page, and SelectPage fires both sides — while activate keeps its focus meaning (a deactivated view may still be visible under a child modal). Pages attach their observer lifecycles to shown/hidden directly, which replaced the PageIsCurrent reconstruction they used to do inside activate. Sprite policy stays per-view knowledge, since sprites are hardware overlays that draw over stacked windows: pages hide cursors on focus loss (modals are centered over them), and the roll dialog keeps its die through its inline field controls (which it knows don't overlap) but hides it under anything else — that per-launch knowledge is the inlineEdit flag.

Control views are small views that can take over input in a standard way. In general, a control can be "selected" (usually by moving a cursor to it) or not, and "activated" (in the usual view sense) or not. An active control should draw a box around itself and show some hints on what input is acceptable; for example, arrows indicating how it can change.

A common control view is the adjustable number view. It shows a number. When selected, a box is drawn around the view. When activated, arrows appear (either on the left/right or top/bottom), and pressing the corresponding D-pad buttons change the number value. [A] accepts the new value, and [B] cancels. The number shown in the active state may differ from the inactive state. Number views are often used for showing and editing stats - the inactive state shows the stat total value, while the active state may show the same or show just the adjustment value, with a +/- sign. The number view thus has "get value" and "set value" callbacks, and a "show sign" option.

Another view is the scroll view. A scroll view can operate horizontally or vertically. When a scroll view is drawn, it draws its child view at some offset. Pressing the D-pad buttons corresponding to the scroll view's axis changes the offset and redraws the child view. The scroll view shows a small scroll bar on the right or bottom - it's simply a white box, 3px wide, with a 1px gray track inside, and a 1px dark gray thumb whose size is proportional to the scrollable area, and position reflects the scroll position. The child view is clipped to the scroll view's bounds. Usually, a scroll view will scroll one line of text at a time.

One important view is the text view. This simply contains a block of text, drawing it in the view's bounds, wrapping words in a greedy fashion. Text is clipped to the bounding rectangle.

Sprites are a separate UI object. Sprites use the GBA's object system to render. A sprite is instantiated from a "sprite definition". The sprite def includes the sprite size, palette number, animation speed, and a list of frames, each simply the base tile of the frame. In the input loop, active sprites are advanced by one frame based on their speed. Sprites are drawn on top of all other UI elements. A sprite's tiles are not bound to its def; they are loaded into the sprite's frame region at runtime from a compressed tile resource, and can be swapped for a different resource later - for example, the dice sprite loads the art for the currently selected die type. The tile resource includes its size, palette, frame count, and pixel data in tilesheet format, and the loaded resource sets the sprite's live frame count. Because tiles are only resident while needed, the static sprite sheet loads only its used tiles, leaving the rest of object VRAM free for dynamically loaded tiles.

## Hooks

Hooks are certain events that components can register a callback for. A callback is a statlang expression. Some hooks expect the callback to return some data.

Firing snapshots the registered callback list first, so a callback may register or unregister hooks — an effect removing itself — without corrupting the iteration.

When a hook fires, each registered expression runs in its own fresh calc state and evaluation context: the hook's list inputs are added to the context, the inputs are pushed, the expression is evaluated, and its results are read off the stack; then the lists are claimed back and the context destroyed (see "Lists"). Callbacks are isolated from each other — a misbehaving expression can't corrupt the other callbacks — and when a hook allows results of different shapes, the shape is determined by the stack depth after the run. Shared lists move from context to context between callbacks, so each callback sees its predecessors' mutations.

Because quotes don't capture their environment, a callback that needs context beyond the hook's inputs must reach it through the symbol namespace — a flow variable, or a stat (for example, the attack flow parking `CurAttack` before its rolls; see "Flow contexts and variables" in statlang.md).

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

Fired when the player chooses to cast a spell, from any entry point (the picker, a pinned level feature, the spell detail). Each callback returns a list of (action, label) pairs — its ways of casting this spell — or 0 for none. One offer in total runs directly; several show a menu; none means the spell can't currently be cast (entry points dim accordingly). Each action performs its own expenditure and the cast, which fires "spellcast" — consumption stays with the feature that offered it.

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

Fired when the player takes a short rest (hit-dice spending is part of the rest flow itself, not an offer). Callbacks may offer actions — Arcane Recovery's dialog, Memorize Spell's swap — shown as a menu the player can run any of before dismissing it.

### "damage"

```
amount --
```

Fired by the Damage action after hit points are applied (temporary hit points absorb first; the hook carries the full amount taken). Concentration's CON save lives here. Healing fires no hook until something listens.

### "predamage"

```
amount type --
```

The Damage action prompts the amount and then the damage type (a menu of the thirteen types, defaulting to "None"), opens a flow context with the amount parked in a `Damage` variable, and fires "predamage" with (amount, type-hash) before anything applies. Callbacks adjust the variable directly — a resistance halves it when the type matches: `\ _ "Fire" = 0 "Resisted" ^Var 1 < & [1 "Resisted" ^Let Damage 2 / "Damage" ^Let] ?`. The `Resisted` (and `Vulnerable`) flow variables are the no-stacking convention: the first matching instance sets the flag, later ones see it — "multiple instances ... count as only one instance", enforced by the variable's per-event lifetime. The adjusted amount then applies normally, and the "damage" hook fires with the final figure, keeping Concentration's DC keyed to damage actually taken. Halving rounds down for free (integer division); vulnerability doubles by the same pattern.

Statlang applies hit-point changes through the `^Damage` and `^Heal` traps, which share the action's implementation — so an item or effect that deals damage fires this hook (Concentration keeps its contract) and healing respects the caps and temp-HP ordering, instead of poking HP with ^Set.

### "longrest"

```
--
```

Fired when the player takes a long rest, after the standard rulebook effects are applied in C (regain all HP and spent hit dice, temporary hit points end). Callbacks take no inputs and leave nothing — features recharge themselves here (e.g. Portent rerolling its foretold dice, Spellcasting restoring every spell slot). Ability score and HP-maximum restoration belong to the effects system, since reductions will be effects.
