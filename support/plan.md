# Implementation Plan

How the current engine migrates to the model (`support/model.md`, with exact formats in
`support/card authoring.md` Part II). Work happens on `refactor2`.

## Rules for every stage

- **Every stage has a visible, testable result.** A change with no visible effect
  waits for the stage that needs it, and lands as part of that stage. Groundwork
  (renames, internal refactors, new verbs with no caller) is never a stage of its own.
- **The ROM builds and runs at the end of every stage.**
- **Cards belong to Statpack,** which writes the final card set from the docs. This
  plan keeps only a **test subset** working: the cards the host tests and emulator
  sessions use. Once a stage breaks cards outside it, the ROM packs only the subset
  (`res/Cards.txt` lists it). Each stage rewrites the subset cards it touches to the
  guide.
- **Old and new can coexist briefly.** When a stage replaces a trap, hook or key, it
  moves the test subset off the old one and deletes it before the stage ends.
- **Each stage ends with:**
  - `make test` passing: the host harness and the strict card linter;
  - the stage's manual checks in mGBA;
  - a commit.
- **Save format.** Every change keeps version 1 saves loading ("save format.md",
  "Compatibility"); a layout change bumps the version and converts older records on load.
- **BUGS.md:** each bug is fixed in the stage that rewrites its code. Each stage lists
  the bugs it closes.

## Stage 0. Docs

Every doc in the repo agrees with the model before any code changes.

- `model.md` owns the game model; `card authoring.md` owns the card reference;
  `design.md` covers the platform and UI; `statlang.md` the language and its host
  interface; `card format.md` the binary card format; `Testing.md` the manual checklist.
- Delete what the model replaced; fix every cross-reference.

## Stage 1. Test harness *(done)*

- **`make test`** builds the engine core (`src/` without `main.c`) and the kit as a
  32-bit ARM Linux program in a Docker container (`test/Dockerfile`), since statlang
  keeps pointers in 32-bit values. It runs against the real packed cards, then runs
  the card linter. See `test/README.md`.
- **The GBA memory map** is recreated at its addresses, so the real kit (canvas, text,
  sprites, input) runs unchanged; the BIOS calls are C.
- **Scripted dialogs:** confirms, menus, multi-choose, number prompts and the keyboard
  answer from a queue (or safe defaults when a test is lenient); every prompt and
  alert goes to a transcript.
- **Baseline tests:** every card loads; adding and removing every feature, effect,
  item and spell restores every stat; a saved character loads identically in a fresh
  process.
- **Known failures:** the BUGS.md items the harness reproduces are `KNOWN_FAIL` tests
  that report FIXED when a stage fixes them: the duplicate Resistance card, Magic
  Missile's `^AddGroup` assert, the empty menu, Arcane Ward's wrong entity, and the
  Enlarge removal crash. The round trip also found a new one: backgrounds clear
  existing proficiencies when removed (BUGS.md §4).

## Stage 2. Crash fixes *(done)*

The crashes in normal play, fixed where the model says they should be.

- **Self:** one current entity, set and restored around every engine-initiated Eval:
  hooks, lifecycle code, offer actions, widgets, Use.
- **Execution rules:**
  - two-phase removal: mark the instance removing → `onremove` → unregister →
    cascade by Source → delete;
  - firing skips instances that are being removed;
  - callbacks run in instance-id order;
  - removed instances are swept at flow boundaries.
- **Hardening:** zero `.bss` at startup, bounds checks in `vec.c`, the save's size
  bound and checksum, and the untrusted-card-data checks.
- **Packer:** card identity is (kind, name) across the whole ROM; rename the duplicate
  `=E Resistance`.

**Closes:** the crash review's crash and hardening fixes in BUGS.md.

**Visible result:**
- the BUGS scenarios no longer crash, in the harness and in mGBA: Arcane Ward on an
  Abjuration cast, Contact Other Plane with a damage reactor, removing Enlarge;
- the Resistance cantrip works;
- a corrupt save or scanned payload is refused, not crashed on.

## Stage 3. Card format *(done)*

The binary format and packed code from `card format.md`.

- **Packer:** 1-byte attribute and hook keys; the 8-, 4- and 12-byte records; minified
  code; the symbol table (the model's traps and stats, strings shared by three or more
  cards; fixed for the format version) and references in packed code;
  known strings as table indices in attribute values; slot records with list and pool
  types.
- **Loader:** format version 1; key lookups by byte; hooks registered by number.
- **Interpreter:** the `'xx` reference token; `ScanSymbols` reports stat references.
- **Tools:** a disassembler that prints packed code as source; the write station packs
  against the ROM's symbol table.
- **Migration:** the key and hook enums (`inc/cardkeys.h`) list today's names at
  numbers 200 and up until the stages that replace them, and leave out the target keys
  no card uses yet (`weapon`, `armor`, `tool`). Enum numbers and the symbol table
  (`tools/gensymbols.py`) are free to change, regenerated as the cards change, until
  stage 13; they freeze when the migration ends.

**Cards:** none change.

**Visible result:**
- `make` reports each card's payload size; the ROM shrinks;
- every card round-trips: packed, loaded and disassembled, it matches its minified
  source;
- a card packed alone for a tag previews like the ROM's own copy (a harness test; the
  real reader is a manual check).

## Stage 4. Instances and effects *(done)*

One instance store, the two instance policies, and the Effects page that shows them.

- **One store:** a single `Instance` record (id, def, variant, source, flags, slots) in
  one list. `feature.c`, `effect.c`, `item.c` and the learned-spell list become views
  over it, filtered by kind. Version becomes Variant (`^Variant`, `^SetVariant`).
- **Policy:**
  - `unique` (one per name; adding again ends the old instance and adds the new one)
    and `many`;
  - the version-singleton behavior and `onrefresh` go;
  - the single-reactor rule applies to every kind, by (name, variant);
  - `name ^HasEffect` returns a count.
- **Effects page:** a (name, variant) group is one row with a count; Remove removes one
  instance.
- **Save:** the unified instance list. Restoring runs no card code; an instance whose
  definition is missing is skipped with its subtree.
- **Keys:** `policy` replaces `repeatable`, and on items replaces the `countable` flag
  (a `many` item stacks with a count); `variants` lists a card's variants for the Add
  Effect menu; `effect.before` replaces `preadd`.

**Cards:** the conditions and the shared effects (guide §J), rewritten to the guide.

**Closes:** the "saved spell with no card crashes every load" bug.

**Visible result:**
- Exhaustion ×3 on one row: Speed −15; removing one leaves ×2;
- Paralyzed and Stunned each add Incapacitated; removing Paralyzed leaves it;
- Cover (Half) replaces Cover (Three-Quarters);
- a save referencing a missing card loads without it.

## Stage 5. Pools and rests *(done)*

- **Pool state type:** `pool [max] reset [regain]`, with `^Remaining`, `n slot ^Spend`
  and `n slot ^Restore`. Pools get a charges widget and an Edit entry automatically.
- **Rests:** `.start`, the checklist, then on Done the standard effects (the long rest
  resets spell slots in C), the pool refills and `.end`; backing out of the checklist
  recharges nothing. The hooks take the model's names: `shortrest.start`/`.end`,
  `longrest.start`/`.end`, `shortrest.rows`, `longrest.rows`; `editactions` goes (pools
  and `onedit` fill the Edit menu).
- **Statlang:** lists in state slots (`^SetState` takes a list; the save stores one word
  per element), and `^State` becomes `^GetState`.

**Cards:** every hand-rolled "used" counter becomes a pool: feature uses (Lucky,
Arcane Recovery, Illusory Self, the species' traits, the feats' free casts), item charges
(the Wand of Magic Missiles). Portent's dice need no flags: a used die reads 0. Arcane
Ward's HP stays plain state (it isn't a count of uses).

**Visible result:**
- spending a use dims a pip; an empty pool refuses with an alert;
- a short rest refills `short` pools only, a long rest both;
- a wand regains d6+1 at dawn.

## Stage 6. Rolls *(done)*

The largest stage. `roll_dialog.c` (2,160 lines) holds both the roll logic and its UI;
the stage separates them and replaces the roll contract. Internal commits are fine, but
the stage ends only when the new rolls are visible.

- **Roll core:** a new `roll.c` owns the roll: kind, groups, dice (value, size, group,
  source, fresh), flags, the interpret quote and the phases. The dialog becomes a view
  over it.
- **Context chain:** context becomes a chain of frames with fixed keys. Rolls open
  frames; `key ^Context` replaces `^CurSkill`, `^CurSave`, `^CurAttack`,
  `^CurDamageType` and `^RollSource`; marks become context fields.
- **Hooks:** `roll.before`, `roll.actions`, `roll.after`.
- **Verbs:** `^AddDice`, `^SetDie`, `^UnrollDie`, `^SetFlag`, `^RollDice`, `^EndRoll`,
  `^PickDie`.
- **Readers:** `^Dice`, `^DieInfo`, `^TestDice`, `^HasFlag`, `^RollValue`.
- **Builders:** `^CheckRoll`, `^SaveRoll`, `^DamageRoll`, `^HealRoll`, `^RollPool`,
  `^SpellAttack`.
- **Rules:** shared questions with `^Ask`; the nested-roll rule.
- **No fixed caps:** the old dialog drops offers past 10 (`maxOffers`) and `hooks.c`
  drops callbacks past 16; the new code grows instead.
- **Statlang:** `^Each`, `^Times`, `^Filter` (Portent and Elemental Adept use them).
- **Deleted:** `^Roll`, `^Reroll`, `^Reopen`, `^AddGroup`, `^RollSpec`,
  `^RollResults`, `^RollTotal`, `^SetAdv`, `^SetDisadv`, `^SetCrit`, `^SkillRoll`,
  `^DismissModal`, `preroll`, `postroll`, and the roll offer hook.

**Cards:** everything with roll hooks, rewritten to the guide. Multi-type spell damage
(Ice Storm, Meteor Swarm) is one damage roll per type. (Since stage 7 a roll's types
are per group, riders read each die's, and these spells open one roll through
`^DamageRolls`.)

**Also:** `^Format` returns a string hash (an offer label or info line); a cast opens a
frame with Spell and CastLevel (the rest of the cast frame is stage 8); the check menu
lists the six plain ability checks; the test harness answers roll dialogs. The death
save screen doesn't use the roll core yet (its riders, Bless and Durable, wait for
stage 7).

**Closes:** the `^AddGroup` crash (Magic Missile, Healing Word, Ice Knife and the
rest).

**Visible result:**
- Bless adds one d4, even with two casters;
- Lucky and Portent each show one button; Portent sets the d20, and Heroic Inspiration
  then rerolls it;
- Elemental Adept turns fresh 1s into 2s, including after a reroll;
- crits double rider dice;
- the player can edit a roll and pick the verdict;
- Magic Missile casts.

## Stage 7. Damage and healing *(done)*

- **Damage pipeline:** `damage.before` (deltas and the resistance traps) → absorbers →
  `damage.zero` → `damage.after`. `^Damage` takes flags (unpreventable, ignores
  resistance).
- **Healing:** the healing pipeline with `^Heal`; `^GainTempHP` keeps the larger.
- **Death:** `^Die` opens the death-save screen.
- **Deleted:** `predamage`, `damage`.

**Cards:** everything with damage hooks, rewritten to the guide.

**Also:** the shared Immunity and Vulnerability effects; Death Ward (`damage.zero`)
and Shield's Magic Missile immunity; the Health menu's Temp HP. The death-save
screen is the dying state's hub: each save is a roll dialog (kind `DeathSave`, so
Bless and Durable apply), a natural 20 heals 1 HP through the pipeline, a natural 1
is two failures, and [Start] offers Stabilize. Prompting the save at the start of
your turn waits for stage 11.

**Visible result:**
- Resistance halves, Immunity zeroes, both together zero;
- Arcane Ward absorbs before HP;
- temporary HP doesn't stack;
- taking damage while concentrating asks for the Concentration save;
- the Orc's Relentless Endurance at 0 HP; otherwise the death-save screen.

## Stage 8. Casting and the spellbook *(done)*

- **Cast pipeline:** methods (`cast.methods`) → gate (built-in checks and
  `cast.before`) → pay → announce (`cast.after`) → resolve. The cast opens a context
  frame; `^CaptureContext` and `^WithContext` replay it.
- **Entry points:** `^Cast`, `^CastAt`, `^Prepay`, `^Resolve`, `^ExpendSlot`.
- **Material gate:** a spell with `material` confirms "Requires <material>" first.
- **Resolve:** Concentration becomes the Source of the spell's effects; the
  `NoConcentration` mark; the E flag adds the generic Spell row (`many`); removing a
  Concentration's child by hand ends it.
- **Spellbook:** `^Spells`, `^LearnSpells`, `^ForgetSpells`, `^PrepareSpells`,
  `^UnprepareSpells`, `^SpellInfo`; `spells.prepared`. Stored spells live in plain list
  slots.
- **Check:** two Magic Initiate instances offering the same spell both show their free
  cast (same-label offers collapse today).
- **Deleted:** `castoffers`, `spellcast`, `preparedspells`, `onunconcentrate`,
  `^ExpendCast`, `^FreeCast`, `^SlotOffers`, `^Concentrate`, `^NoConcentration`,
  `^AddSpellEffect` (internal to Resolve), the seven spell readers (`^SpellLevel`,
  `^SpellSchool`, `^SpellFlags`, `^SpellDuration`, `^SpellKnown`, `^SpellPrepared`,
  `^Castable`; folded into `^SpellInfo`), `^LearnSpell`, and the engine's `CastLevel`
  seeding (cards copy what they need). The spell pickers (`^PickSpell`, `^PickLevel`,
  `^ChooseSpells`, `^PrepareSpell`, `^SwapSpell`, `^PreparedList`) go in stage 9, with
  the new `^Choose` that replaces them.

- **Can't Move, Can't Speak, Can't Cast:** shared effects that own those rules. Can't
  Speak and Can't Cast confirm in `cast.before`; Can't Move holds `CantWalk`. The
  `CantSpeak` stat and the built-in Verbal gate go; the conditions add the effects as
  dependents.

**Test cards:** the spells and spell features the tests and sessions use, rewritten to
the guide.

**Closes:** `CollectPrepared` re-entering itself.

**Also:** `value key ^SetContext` (a spell's fields for the effects it adds); the
spellcasting ability per spell (`ability list ^LearnSpells`, the cast's Ability, and
the three spell stats reading it); `classes:` on spells and `^SpellInfo`'s
`"classes"`; `x list ^Contains`.

**Notes:** the built-in slot rows show only levels you have slots of. Forget joined the
spell's menu. Hellish Rebuke's offer is gated on combat mode, so its check waits for
stage 11, which sets `Combat`.

**Visible result:**
- upcasting from the slot menu; a ritual cast;
- casting a second concentration spell asks first, then replaces the first;
- Cloudkill's later damage counts as the spell for Elemental Adept;
- Contingency pays now and resolves later; Glyph resolves without Concentration;
- a smite added to a damage roll; Hellish Rebuke after taking damage;
- forgetting a spell from its menu.

## Stage 9. Picks and character building *(done)*

- **Dialogs:** the new `^Choose` (`title {{value label} …} max current`) and
  `^AbilityBumps` (`abilities points perAbility cap current`).
- **Stats from picks:** `^ApplyStats` and `^RevertStats`.
- **Ability scores:** `STR` = max(`STRBase`, `STRFloor`) for each ability; creation
  and `^AbilityBumps` work on the base stats.
- **Rows:** `setup` rows with slots. Recurring per-level choices become features with a
  level list and `policy: many` (Spellcasting's learned spells, the Savants).
- **Levels as instances** of a hidden `=F Level`; the checklist becomes the checklist
  tree.
- **Feats:** `^GrantFeature` takes a variant; `prereq` replaces `featoffers`.
- **Grant sweep:** runs after a pick commits in a level-up checklist too, so a subclass
  picked at level 3 grants its level-3 features in the same sitting.
- **Deleted:** `^ChooseProfs`, `^ApplyBumps`, `^RevertBumps`,
  `^GrantFeatureVersion`, `^RevokeFeatureVersion`, `^ToggleFlags`, `levelupactions`.

- **Prompts:** `title min max ^AskNumber`.
- **Class numbers:** the class card sets `HitDieType` and `SpellAbility`; `SpellMod`,
  `SpellAttackMod` and `SpellSaveDC` come from `SpellAbility`, and `MaxHP` from
  `HitDieType`, `Level` and `ModCON`.
- **Deleted:** the spell pickers left over from stage 8.

**Test cards:** the backgrounds, species, feats and class features the tests and
sessions use, rewritten
to the guide. The six species cards that open menus from `onadd` and repeat the logic
in `onedit` (Elf, Dragonborn, Gnome, Goliath, Tiefling, Aasimar) move those choices to
`setup` rows.

**Closes:** backgrounds setting skill proficiencies absolutely; a stat observer running
full grants mid-notify; abandoning character creation leaving Heroic Inspiration
granted.

**Done so far** (the data half): the dialogs, `^ApplyStats`/`^RevertStats`,
`^AskNumber`, base and floor scores, class numbers, the new rows, `level` lists (the
packer takes one level or a list; `universal` and `repeatlevels` are gone), `prereq`,
`^GrantFeature`'s variant, `levelup.before`/`levelup.after`, the deletions, and the test
cards (every packed background and feat, Human, Dwarf, the Wizard features, the new
Wizard Spells and Wizard Cantrip, Heroic Inspiration, Amulet of Health, Headband of
Intellect). Proficiency stats became counters, which closed the background bug.
Session `picks` shows creation's rows. Then: levels as instances (a Level card; the
sweep sources grants to their level, and lowering the level drops the levels above),
the sweep at flow boundaries (closing the mid-notify and abandoned-creation bugs), the
checklist tree with a Stats node, "Cancel level up" through a save checkpoint, a
Level row's [A] reopening its checklist, START jumping to a checklist's Done, and
sessions `levelup` and `level4` (the Feat row picking Ability Score Improvement, its
row nested beneath, and a reopened level showing it collapsed), the species cards'
sub-options as `setup` rows, and finished subtrees collapsing (when a tree is built;
[A] opens one again).

**Also, for code earlier stages built** (rules the docs settled later): `^EndSpell`;
`^UseSelf`; `^SpendHitDie`; `n name ^RemoveEffect`; `^SpellAttack`'s kind;
`^Prevent` in `roll.before`; the cast gate reading Can't Cast and Can't Speak (the
cards lose their `cast.before`); the `NoMaterial` mark; a cast reading `SpellSaveDC` and
`SpellAttackMod` from its context; a temporary instance for an unknown spell, and its
`prepared` hooks live during its own cast; spells' hooks default to `prepared`;
`^Damage` flag 1 skipping temporary HP; HP following `MaxHP` down; one reacting
instance per firing; pools filling after `onadd`; Add Effect re-adding a `many`
effect; `HealSource` set by the flow; the Concentration save answering
`SaveCondition`; `roll.after` not refiring for dice it rolls; `"castable"` and
`"duration"` in `^SpellInfo`; the shared Burning effect.

**Visible result:**
- a level-1 character created from scratch;
- level 4 with Ability Score Improvement;
- re-picking a background's skills reverts the old ones;
- removing a feat removes what it granted;
- the level-up checklist shows each level's rows, and an old level's row reopens with
  its picks.

## Stage 10. Equipment and attacks *(done)*

- **Item data:** weapons as data (the `weapon:` grammar and what the engine does with
  each property); `armor:` maintaining `ArmorBase`, `ArmorDexCap`, `ArmorType` (replacing
  `WearingArmor`) and `WieldingShield`; the AC formula; `^ItemInfo`; a weapon's or armor's `+N` variant
  as its magic bonus.
- **Keys:** `price` (was `gold`).
- **Hooks:** `equip.before` / `equip.after`; equipped and attuned scopes.
- **Attacks:** attack records, `^Attack`, `^PickAttack`, and `attack.list` (was
  `listattacks`).

- **Item verbs:** `amount ^Pay`, `variant n name ^RemoveItem` (Self first, then the
  newest); `^ItemInfo`'s `"damage"`, `"bonus"`, and `"ac"` with the `+N`.
- **Item rules:** one shield at a time; a pack replaced by its items (into its
  Backpack); removal closes the attuned and equipped windows before `onremove`;
  `price` per variant; flat weapon damage adds the ability; thrown melee uses STR;
  `ranged(N/M) thrown`; a tool check's `Skill` is the variant's name; setup rows open
  when the player adds a card.

**Test cards:** the items the tests and sessions use, rewritten to the guide.

**Closes:** the 33 weapons with no attack entry; the armor stash-and-overwrite bug;
`ContainerTrailer` not NUL-terminating; a `contains:` manifest that lists itself.

**Also:** the attuned window of a wearable or holdable item needs it equipped too;
`FlySpeed`, `ClimbSpeed`, `SwimSpeed` (shown as 0 while `CantWalk`); `SpeedBonus`,
`SaveBonus` (on death saves too: done); a `+N` variant's price by rarity; `^RemoveItem` variant 0 preferring plain copies; a pack's rest into the first container it lists; `Skill` context as the skill's name.

**Done:** `src/gear.c` (weapon, armor and tool data, the magic bonus, armor on the AC
inputs, `^ItemInfo`, prices), the attack list rebuilt on `attack.list` offers and
records with weapon entries from data, the equip and attuned windows with
`equip.before`/`equip.after`, one shield and one suit, untrained armor (an engine
effect and a cast-gate confirm), the STR requirement, Stealth Disadvantage, the item
traps, Gold in manifests, packs into their first container, Add Item's variant menu,
price prompt and setup rows, the Effects page's categories, tests in
`test/tests/gear.c`, and session `gear`. The weapons, armor and the AC-touching cards
are Statpack's. **Moved to stage 12:** showing every speed as 0 under `CantWalk`.

**Visible result:**
- every weapon offers its attacks (two grips for versatile);
- swapping armor keeps AC right;
- Mage Armor ends when armor goes on;
- a magic weapon's offer appears only for attacks with that weapon.

## Stage 11. Combat mode and turns *(done)*

- **Combat mode:** `combat.start` / `combat.end` and turn state.
- **Turns:** `turn.start` / `turn.end`; `turn` pools refill.
- **Combat menu:** Action, Bonus Action, Reaction, and Grapple/Shove as attack options;
  `action.list`, `bonusaction.list`, `reaction.list`.

**Test cards:** the subset cards using the expiry idioms (guide §K.2).

**Also:** an item's `time:` puts its Use in the matching turn list; the effect row
menu labels an effect's Use **Trigger**; `BonusActionUsed`; casts not started from an
entry spend their casting time; the turn start clears the used stats, runs
`turn.start`, then the death save; the generic Spell row's expiry by `duration`, and a
non-Concentration spell's effects sourced to it; Concentration ends at the long
rest's end.

**Also:** the damage questions (`DamageType`, `DamageSource`, `DamageAttack`; model.md
"Shared questions"), and the cards that ask them. `damage.before` loses its type input
(`amount -- delta`), Take Damage stops asking the type, and Spell Resistance and Heavy
Armor Master drop their own confirms.

**Done:** `src/combat.c` (combat mode, the fresh turn, costs by time with turn-list
entries paying for the casts they make directly) and `src/views/combat_menu.c` (the
Combat menu, the turn checklist with `turn.rows` extras, the Action, Bonus Action and
React lists with Magic and the hooks' offers), the `Combat` context field, the
generic Spell row's expiry in the shared `Spell` card, the damage questions with
`damage.before` as `amount -- delta`, Take Damage without a type menu, an effect's Use
labelled Trigger, tests in `test/tests/combat.c`, and session `combat`. Origins are
now marked by `category` (Class, Background, Species), as the end-state cards do; the
`type` key is gone.

**Visible result:**
- Shield ends at the start of your next turn;
- "until the end of your next turn" effects end on time;
- once-per-turn pools refill each turn;
- a Bonus Action spell uses up the Bonus Action.

## Stage 12. Pages *(done but hardware checks)*

- **Start menu:** Combat Mode and the page extras.
- **Features page:** grouped by level, newest first, with Pinned; `viewpriority` goes.
- **Spellbook:** the Show Prepared / Show All filter.
- **Stat page:** every speed shows 0 while `CantWalk` is above 0.
- **Idle sleep:** after 2 minutes with no input, not while an info dialog is open; any
  button wakes. Check the GBA SP backlight.

**Visible result:** each of the above in mGBA; a full pass of `support/Testing.md`.

**Done:** the Start menu's order (Dice Check, Combat, Health, System) and Check; the
Features page grouped as Pinned then each Level newest first (its header reopens the
level), rows with something to use or see first and origin cards last, default pins
from `pinned`, and Pin / Unpin on the card detail's [Start]; `viewpriority` gone; the
spellbook's [B] filter; idle sleep (2 minutes, held off by a card detail; any button
wakes without counting). **Left:** waking from sleep and the SP backlight on
hardware (mGBA stops producing frames in Stop mode); a full pass of `Testing.md`; the
stat page doesn't show fly, climb or swim speeds at all, so their 0 under `CantWalk`
has nowhere to show.

## Stage 13. Final cards *(done)*

- **Cards:** Statpack's final card set replaces `res/`, and the ROM packs all of it
  again (no `res/Cards.txt`).
- **Freeze:** drop the legacy keys and hooks, regenerate the symbol table from the final
  cards, and fix both for format version 1.
- **Packer:** removed keys are errors, with a message naming the replacement:
  `viewpriority` (the Features page derives its order), `editactions` (pools and
  choices put themselves in the Edit menu), `repeatable` (`policy: many`), `universal`
  (derived), `repeatlevels` (`level` takes a list), `onunconcentrate` (Concentration is
  its effects' Source), `onrefresh`, `type` (`category`), `gold` (`price`; an origin
  card's gold is a `"Gold" n` entry in `contains`), `featoffers` (`prereq`), `attrs`
  (`flags`), `bonus` (a weapon's or armor's variant `+N`), the flag word `countable`
  (`policy: many`), `onlevelup`, `onshortrest`,
  `onlongrest` (the `levelup.*`, `shortrest.*`, `longrest.*` hooks), and the old hook
  names (`preroll`, `postroll`, `listattacks`, `castoffers`, `spellcast`, `damage`,
  `predamage`, `preadd`, `preparedspells`, `levelupactions`, `shortrestactions`,
  `longrestactions`).

**Visible result:** the add/remove round trip passes for every card; the lint is clean.

**Done:** `res/` is Statpack's set (944 cards in 717 files) plus the engine's `Level`
card and the shared `Spell` card's expiry; `res/Cards.txt` and its support are gone;
legacy keys and the flag word `countable` are packer errors naming their replacement;
`background` and `species` keys are gone (origin cards grant their own features). The
full set exposed: code string literals copied into the heap at load (138 KB, which
ran the GBA out of memory; now interned when they run), stat names missing from the
Symbols texts, cardlib's default scope for spells, and feature rows now being the
name followed by the viewdef's widgets. Every card round-trips (resource stats such
as HP and TmpHP are excluded: a card may heal or spend on purpose), lint and
cardcheck are clean, all 122 tests and the sessions pass on the final set.

## Stage 14. Cards grant cards *(done)*

The class/subclass grant sweep goes; parents grant their children (model.md
"Granting", "Levels").
- **Keys:** `levels` (key 32) replaces a feature's `level`; `class` and `subclass` retire
  (packer errors naming the replacement). A spell's `level` stays.
- **Instances:** each feature records the level it was granted at (save version 15).
  The checklist tree, the Features page groups and level headers come from it; lowering
  the Level removes the features above it. The per-level `Level` instances go; the
  `Character` card is the root, granted at creation.
- **`^GrantFeature`** is idempotent and per level: one instance for each listed level
  reached that this parent hasn't granted. Level-up adds the new level's instance of a
  parentless `levels` feature.
- **Load** restores only (no sweep); a record with no instances is built from its
  Class, Background, Species and Level stats.
- **Cards (Statpack):** Wizard grants its features, Wizard Subclass the picked
  subclass's, Spellcasting its per-level picks, Ritual Caster its Ritual Caster Spell
  companion (`levels: 5 9 13 17`); Character grants Heroic Inspiration.

**Visible result:** creation, level-ups to 20, a subclass re-pick and lowering the
level behave as before in the host tests and sessions; Ritual Caster's extra pick
shows on levels 5, 9, 13 and 17's checklists; a record with no instances loads as a
built character.

## Stage 15. The principles audit *(done)*

Every flow played out at the table against the model's two principles (audit.md).
- **Rolls:** every check and save ends with Pass or Fail, a known DC shown and
  pre-selecting; `roll.verdict`; flags record who set them ("Set by"); `^EndRoll` from
  `roll.after` closes the roll; death saves honor the verdict on a 1 or 20.
- **Combat:** Defend and `defend.list`; Begin Combat clears the turn state;
  `^SpendTime`; `AttackFrom`; the `Attacks` count and "Attack 1/2" on the Action row;
  the Movement row's Speed; Search, Study and Influence pick a skill; an entry spends
  when it goes ahead; a cast inside an item's Use doesn't spend twice; rituals aren't
  offered in combat; the death-save Roll is a turn.
- **Damage:** the confirm listing what the cards changed; the attack question's own
  title.
- **Equipment:** `mastery(…)` in weapon data, `"mastery" ^ItemInfo`, the `<Kind>Mastery`
  stats; the untrained-armor and STR confirm; each item's own price and Use time (`^SetTime`; save version 1 while unpublished,
  `"price" ^ItemInfo`); `tags` (key 33); `material` as the priced components only (`name price [consumed]`, parts by commas, alternatives by `or`),
  checked by the casting gate (a qualifying item carried, or picked and consumed).
- **Contracts:** entries in the attack, Action, Bonus Action, React and Defend lists
  return `done`, as does a feature's or effect's Use (`^UseSelf` passes it on; an item's
  Use returns -1 when backed out); `^RollValues`; `item ^WeaponAttack`; hooks 36
  `roll.verdict`, 37 `defend.list`.
- **Character building and pages:** Add Feature and scans open setup rows (a feature
  on its level's checklist); Add Feature's prerequisite override; every stat on the
  Stats page; the rest's Passive effects node; the Features page's Character section.
- **Groups:** time-based hooks run for every instance of a group (rules hooks stay
  oldest-only); `^Remind`; Exhaustion becomes one `unique` instance holding its level.
- **Rest rows:** card rows before the engine's Spend Hit Dice.
- **More verbs and fields:** `filter ^PickAttack`, `title labels ^Menu`, spells an item learns belonging to nobody, `"mastered"` and `"price"`
  `^ItemInfo`, the `Duration` cast field; `^SlotsLeft` and `^RestoreSlots`, and `^PickSlots` taking a max level (cards never build stat names with `^Format`); `"castable"` counts only known cantrips.
- **Cards (Statpack):** audit.md D, plus `Character` granting the Light property and
  mastery cards, a spell's duration ending its Concentration (1 minute as 10 turns),
  item cards for every costly material with `tags`, every `material` rewritten, and
  every list entry returning `done`.

**Visible result:** a save from the menu ends with Pass or Fail; Circle of Power's
reminder comes on Pass; Defend lists Blur and Shield; Bless ends after 10 turns;
"Resistance (Fire): damage halved" confirms; the Stats page shows languages.

**Done:** against Statpack 554321d (1010 cards in 773 files). Beyond the list: times
are a keyword or an integer and a unit (`sec`, `rnd`, `min`, `hr`, `day`), checked by
the packer and read with `^Rounds`, and expiry goes by length; `material` holds only
priced components, by part (commas) and alternative (`or`); `^UseAttack` counts an
attack that isn't an attack roll; Concentration always ends at a long rest; the
Stats page lists every stat; `Stats.txt` starts at no character (Level 0). 283 host
tests pass and the emulator sessions run.

## Stage 16. Proficiencies *(done)*

Proficiency becomes its own system, a set of named entries, rather than about 140 stats
fixed in the ROM (36 skill and 12 save Prof/Exp stats, 37 tools, 38 masteries, 10
languages, 7 weapon and armor categories). A tool, weapon or language that's new to the
ROM (a scanned or homebrew card) works by name.

- **The set:** the character holds entries of a kind, a name, and counts of proficiency
  and expertise grants. Kinds: `Skill`, `Save`, `Weapon`, `Armor`, `Tool`, `Language`,
  `Mastery`. Names are names: "Sleight of Hand", "DEX", "Simple Weapons", "Longsword",
  "Light Armor", "Shields", "Thieves' Tools", "Draconic", "Dagger". An entry's
  **tier** is 2 with any expertise grant, else 1 with any proficiency grant, else 0;
  two sources granting the same skill survive losing one, as the summed stats do now.
- **Verbs:**
  - `kind name ^Prof -- tier`: the row's tier, or its parent's when higher. Parents
    are a fixed list, read from the item's card: a weapon's category ("Simple
    Weapons", "Martial Weapons"), an armor's type ("Light Armor", "Medium Armor",
    "Heavy Armor", "Shields"), a tool variant's card ("Lute" → "Musical
    Instrument"). Other kinds have none. A homebrew category isn't on the list: its
    card checks both rows;
  - `kind name tier ^GainProf`: one grant (tier 1 proficiency, 2 expertise);
  - `kind name tier ^LoseProf`: revert one, for `onremove` and re-picks;
  - `{key value …} ^ItemQuery -- list`: the names of the item cards that match, as
    `^SpellQuery` does for spells (a repeated key is any of; `{}` is every item).
    Keys: `type` (`weapon`, `armor`, `tool`), `category` (`simple`, `martial`, or an
    armor type), `parent` (a tool's card: its variants), `tag` (an entry of the item's
    `tags`: Statpack tags the Artisan's Tools "Artisan's Tools", which is in no item data
    now). A tool with variants lists
    each variant. Choices that list weapons or tools build from it, so a homebrew
    weapon or tool appears in them: Weapon Master's
    `{type weapon} ^ItemQuery [ "Weapon" swap ^Prof 0 > ] ^Filter`, the backgrounds'
    Artisan's Tools, Gaming Set and instrument picks, Skilled, Crafter, Musician.

  `^ApplyStats`/`^RevertStats` stay for real stats.
- **Formulas stay declarative.** Stats computed from proficiency keep their
  `Stats.txt` formulas, reading the tier: `Arcana = ModINT "Skill" "Arcana" ^Prof PB *
  +`, `SaveDEX = ModDEX "Save" "DEX" ^Prof PB * + SaveBonus +`. The packer records which
  stats call `^Prof`, and a change to the set recalculates them as a stat change does
  its dependents.
- **The engine reads the set through `^Prof`'s lookup:** weapon proficiency, armor
  training (the casting and STR confirms), a weapon's mastery, a tool's proficiency
  in Utilize, the creation step's languages.
- **Hand edits:** the player judges. A hand edit sets an entry's tier as an
  adjustment on top of its grants, as a stat's `adj` sits on its formula, so later
  grants and reverts still count.
- **Stats page:** Skills and Saves keep a fixed row each with its tier selector (-/P/E).
  Weapons, Armor, Tools, Languages and Masteries list the entries held, then an Add
  row: every matching card or known name (the PHB's languages, the weapon and armor
  categories), or a typed name.
- **Save format:** the set goes in the character record: each entry's kind,
  name hash (the name's string where it isn't in the ROM), grant counts and adjustment.
- **Lint:** `Skill`, `Save` and `Armor` names come from fixed lists and are checked;
  a `Tool`, `Weapon` or `Mastery` name with no card warns.
- **Cards (Statpack):** every card that sets or reads these stats (41 feature files:
  backgrounds, species, classes, feats) moves to the verbs.

**Visible result:** a new character's background skills show P on the Stats page; a
Rogue's Expertise shows E and doubles the bonus; a scanned homebrew tool appears under
Tools' Add and in Crafter's choices, and once checked its Utilize adds the
Proficiency Bonus; removing a feat
removes only its own grants.

**Done:** against Statpack 487ad40. The Stats page rebuilds its proficiency sections
when the set changes; Max attuned moved to Character. 294 host tests pass.

## Stage 17. Items stack by their state *(done)*

An item stacks because its card has no state, not because of `policy: many` (model.md
"Items stack").

- **Stackable:** no `state`, no `onadd`/`onremove`; identical copies (card, variant,
  container, price, Use time, not equipped or attuned, nothing sourced from them) are
  one entry with a count. Empty containers stack.
- **Splits and merges follow the player:** equip and attune split one unit off;
  unequip and unattune merge it back; filling one of a stack of containers splits it;
  emptying it, moving an entry or taking one out merges.
- **Items take no `policy`:** the packer rejects it; Statpack removes it from the
  items that carry it.

**Visible result:** a new Wizard's two Daggers are one row, "Dagger 2"; equipping one
of two Robes shows two rows, and unequipping it shows one again; two Wands stay two
rows.

**Done:** against Statpack 8a7837c (seven items keep state and a row per unit).

## Stage 18. Messages between cards *(done)*

A card that introduces a system owns it; other cards ask it to act, rather than
reaching into its state or sharing a stat (model.md "Messages").

- **Defining:** `msg.<name>: code` hooks. Each runs as its card, with the sender's
  arguments (a list) on the stack, and leaves one value. A card's messages pack as
  its one `msg` hook (38): name/code pairs, an empty name ending them.
- **Sending:** `card msg args ^Send -- result`: the oldest live instance of that name
  with the message (feature, effect or item) runs it; 0 when none does.
- **Cards (Statpack):** the survey's five:
  - Heroic Inspiration owns its state (`msg.gain`, `msg.has`); Human sends `gain`. The
    `HeroicInspiration` stat and its Stats page row go.
  - Healer's Kit `msg.use`; Battle Medic sends it.
  - Exhaustion `msg.reduce` (and its level change for a second Exhaustion);
    Greater Restoration sends it.
  - Portent `msg.add` (a foretold roll); Greater Portent sends it instead of copying
    Portent.
  - Arcane Ward `msg.absorb`; Projected Ward's reaction moves to Projected Ward.

**Visible result:** a Human's long rest checks Heroic Inspiration's box on the
Features page; Greater Restoration lowers Exhaustion's level with no alert; Battle
Medic spends a kit use.

**Done:** against Statpack 772a872. `^Send` finds the oldest instance of the name that has
the message, so the Arcane Ward effect (not the feature) owns the ward; a message
returns a number or a string. 300 host tests pass.

## Stage 19. Effects count down *(done)*

An effect's duration is a keyword or a **ttl**: a time-to-live counter in rounds,
kept on the instance (model.md "Durations").

- **Grammar:** `rnd` only below a minute (1–9 rnd); a minute or more is `min`, `hr`
  or `day`. The packer enforces it.
- **The ttl:** an effect added during a cast takes the cast's Duration (upcasts
  included); otherwise its card's `duration`. A time converts to rounds (`1 hr` is
  600); a keyword (`Inf`) sets none. `time ^SetDuration` changes Self's the same way.
  Saved with the effect.
- **In combat:** each of your turns takes 1 off every ttl before `turn.start`; at 0 the
  effect ends. The row reads "7 rnd".
- **Out of combat:** time doesn't pass. The row reads rounds below a minute, else
  whole minutes, hours or days, rounded up ("6 min", "1 hr"). A keyword shows as
  written ("Inf").
- **Rests pass time:** a short rest takes 600 (1 hr) off every ttl, a long rest 4800
  (8 hr), before the rest's `.end` hooks; effects reaching 0 end. The rest's Passive
  effects lists them ("Light ends") on its own.
- **Cards (Statpack):** the per-card turn countdowns go (`turns` slots, their
  `turn.start` and " turns" labels), and so do the rest expiries a duration now covers
  (`…rest.end: ^RemoveSelf`, their "X ends" rows, the "over 24 hours?" questions);
  the generic Spell effect's too. `10 rnd` and longer become minutes.

**Visible result:** Bless cast in combat reads "10 rnd", then "9 rnd" after your next
turn, and ends after ten; out of combat Light reads "1 hr", and a short rest lists
"Light ends" and ends it; Mage Armor (8 hr) reads "7 hr" after a short rest.

**Done:** against Statpack d5b3b9d. Beyond the plan: combat's end ends every effect under a
minute; effects with widgets show their time after them. 306 host tests pass.

## Stage 20. Level rows on the card *(done)*

A card's per-level choices live on the card, one state slot per level, instead of a
companion feature granted at every level (model.md "Levels").

- **`levelup.rows` with its level:** rows run with `"Level" ^Context`, the level whose
  checklist it is; a row names that level's slot (`{ "Level" ^Context "spells%d"
  ^Format }`), so its check reads that slot. Nothing is cleared at a level-up.
- **Every level checklist shows them:** creation's level 1, a level-up, and a level
  reopened from the Features page, each with its own level.
- **`leveldown` (hook 40), `level --`:** when the Level drops, once per level lost,
  highest first, before the features above the new level are revoked; a card undoes
  that level's picks.
- **Cards (Statpack):** Spellcasting, the Savants and Ritual Caster keep their picks
  in per-level slots and drop their per-level companions; Magic Initiate's swap keeps
  a slot per level.

**Visible result:** the Features page has no "Spellcasting Spells (Level N)" rows; a
level-up offers "New Spells" under Spellcasting; reopening level 4 shows level 4's
picks; lowering the Level forgets the spells learned above it.

**Done:** against Statpack 28a8803. Beyond the plan: a feature's level rows and `leveldown` are
for the levels after it was gained (its own level's choices are its `setup`). 309 host
tests pass.

## Stage 21. One level per feature *(done)*

With per-level choices on their cards (Stage 20), nothing needs a feature granted at
several levels.

- **Feat and Epic Boon** become the class card's `levelup.rows` (Feat at 4, 8, 12, 16;
  Epic Boon at 19), each pick in a per-level slot, the chosen feat granted at that
  level; `leveldown` revokes it. The Feat and Epic Boon slot cards go.
- **`level`, one number,** replaces `levels`: the level a feature is granted at. The
  packer rejects `levels` and a list; the engine grants once, at that level.

**Visible result:** level 4 on the Features page shows the chosen feat, with no "Feat
(Level 4)" row; reopening level 4 changes it.

## Stage 22. The Combat page *(done)*

In combat, a Combat page sits between Features and Effects: combat stops being a menu
you open and becomes a page you stay on.

- **Two columns under the header.** The left is a rail like creation's: between turns
  Start Turn, Defend, React and End Combat; during a turn the turn checklist (Movement,
  Action, Bonus Action, the cards' `turn.rows`, End Turn), its marks the turn's state.
  The right shows what the rail's selected row opens, following the cursor: the Action,
  Bonus Action or extra row's list, Defend's list (then Take Damage), React's.
  [A] or [Right] moves into it, [B] or [Left] comes back; a pick runs and returns to the
  rail. A used row's [A] asks Take another / Mark unused, as now.
- **In and out.** Begin Combat adds the page and shows it; End Combat (the page's row or
  the menu's) removes it and shows the Effects page.
- **The Combat menu:** Begin Combat, Attack, Defend, React out of combat; Attack, Defend,
  React, End Combat in it. Take Turn goes (the page's Start Turn).

**Visible result:** Begin Combat lands on the Combat page; moving over Action shows the
Action list beside the rail; Dodge from it checks Action; End Turn returns the rail to
Start Turn; End Combat lands on Effects.

## Stage 23. A playtest's fixes *(done)*

- **Combat:** an action between turns asks "Start turn?"; one that's spent asks, with
  Perform anyway. `ActionUsed` is a stat.
- **Another creature's save:** `^TargetSave` and `^SaveNote`, with the `save.actions` hook.
- **The spell list:** the `spells.show` and `spells.hide` hooks, and the hollow mark.
- **Saving** every 30 seconds, with a floppy in the title bar.
- **Pages:** a cast that leaves an effect shows Effects; empty pages say so; every level
  has its header; Hit Dice and the death saves are charges; armor type is a list;
  [Select] reads any row's card; redraw and scrolling fixes.
- **Healing** asks "Are you a target?"

The cards' side is Statpack's: Ritual Adept, Portent, Invisibility, and the cards that
alert a save DC (card authoring.md §K.4).

## Where the code differs from the docs

- **Self** is one global, the current entity (`curEntity` in `src/hooks.c`), set and
  restored around each runner, not a context frame.
- **Comments** in `inc/calc.h`, `src/calc.c`, `src/traps.c` and `tools/lintcards.py`
  point to design.md and to statlang.md's old "Flow contexts" section.
- **Hardware checks** from stage 12: waking from idle sleep, and the GBA SP backlight.

## Open questions

- **Harness scope:** C scenario files are the least work. A small script format would
  let card tests sit next to the cards. Start with C; revisit after stage 6.
- **Stage 6's size:** it may need two halves (the roll core, then the new contract). If
  so, the first half still has to end with something visible.
