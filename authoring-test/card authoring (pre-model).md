# Card Authoring Guide

This guide is for authors turning rules text — a spell, a magic item, a
feat, a class feature — into a data card the app can use.

The app is a living character sheet. Everything numeric on it is a **stat**;
stats recalculate from formulas plus a player-adjustable offset, and the
whole system is built around responding to play: actions the player takes
and events the DM announces. A **card** is how new rules enter that machine.
A card *definition* (in ROM, or scanned from a physical card) is inert data
until it is *assigned* — granted, added, possessed, or learned — and while
assigned, its code participates in play. Card code is **Statlang**, a small
stack language, and it runs at exactly two kinds of moment: **lifecycle
edges** (the card was just equipped, learned, activated…) and **hook
firings** (a roll is starting, a spell was cast, damage is being taken…).

The guide is organized to build that picture up:

- **Part I — How play flows through the app.** Each gameplay flow told from
  the table's point of view, showing *where* cards plug in. No code, no
  names — just the shape of play.
- **Part II — The language.** Enough Statlang to read and write card code,
  and the map of where state lives.
- **Part III — The card types.** Each kind in turn: what it's for, how to
  choose, its lifecycle in detail, and worked examples.
- **Part IV — Hooks.** The full catalog of hook points with signatures,
  organized by the flows from Part I.
- **Part V — Reference.** Every trap, the roll spec format, the stat
  namespace, and the card size budget.

---

# Part I — How play flows through the app

A principle first, because it shapes every flow below: the app **automates
what it can check, offers what it can't, and lets the player judge**. A
charge count is machine-checkable: automate it. "Advantage against undead"
is not: the card *offers* a button and the player presses it or doesn't.
Whether a 17 hits is the DM's secret: the app suggests, the player renders
the verdict. When you translate rules text, sorting each clause into
*automate / offer / judge* is most of the design work.

## Rolling dice

*The DM calls for a Dexterity save.* The player picks the save from the
action menu, and the **roll dialog** opens: the dice to be rolled, a
modifier, Advantage/Disadvantage checkboxes, and a row of buttons.

Cards have already had their say by the time the dialog appears: anything
assigned that cares about saving throws was invited to reshape the roll —
Bless has quietly added its d4 to the dice — and to add **buttons** beside
"Roll": Portent offers "Portent", the option to skip rolling entirely and
use a foretold die. The player can edit the dice, toggle advantage (the DM
said the ground is slick), then press Roll — or one of the offered buttons.

The dice land. Now cards get a second look, this time at the *results*, and
can offer follow-up buttons: Heroic Inspiration offers to reroll one die.
The result state shows each die, the kept d20 boxed, and the total. If the
roll had a DC the app knows, the buttons are **Pass** and **Fail** with the
arithmetic's suggestion pre-selected — but the player presses the button,
because the table may know things the app doesn't. A [NAT 20] badge shows
when it matters; what it *means* outside attacks and death saves is the
table's business.

Every roll in the app — checks, saves, attack rolls, damage, healing, hit
dice, death saves, initiative, or a die rolled for no reason at all — is
this one flow. Cards that modify rolls state which categories they care
about and compose freely: a reroll offer appears on a concentration save
made from inside a damage flow with no extra design, because it's all the
same dialog.

## Making an attack

*The player says "I attack with my dagger."* They pick Attack from the
action menu. The menu that opens is built by asking every assigned card
**"what attacks can you offer?"** — each weapon in the pack answers, a
prepared attack spell answers, and Unarmed Strike is always last. Each
entry shows a live description ("1d4+4 Piercing") so the player can choose
like they'd choose at the table.

Choosing one first pays any cost the option carries (a spell expends its
slot *now* — dismissing the roll later doesn't refund it), then enters the
roll flow twice:

1. **The attack roll** — the dialog as above, riders and all. The result
   state's buttons are **Hit** and **Miss**: the AC is the DM's, so the
   verdict is the player's. A natural 20 pre-selects Hit and checks the
   Crit box; a natural 1 pre-selects Miss; both are overridable.
2. **On Hit, the damage roll** — same dialog, crit carried in (dice
   doubled, checkbox still editable), the damage type shown under the
   title. Riders get their shot here too: an Enlarged wizard's fists add
   their die even to flat damage.

The total is read to the table. Nothing applies automatically — the target
is another creature, and other creatures aren't this app's business.

## Casting a spell

*The player wants to cast Hold Person.* They activate Spellcasting and pick
Cast Spell. The picker lists prepared spells, dimming any that can't
currently be cast — and "can't be cast" is decided by asking cards **"what
ways are there to cast this?"** Spellcasting itself answers with each slot
level that has slots left; Ritual Adept answers "Ritual" for ritual spells;
a feat's once-per-day free cast answers while unspent. One answer casts
directly; several become a menu (the upcast choice); none dims the spell.

The chosen way pays its cost, and the cast is announced to every assigned
card. That announcement is where spellcasting's bookkeeping lives:
concentration tracking installs itself (starting a second concentration
spell drops the first — and a dropped spell gets a chance to clean up
whatever it left behind); an ongoing spell adds its row to the effects
page; Expert Divination notices a qualifying Divination cast and opens its
slot-recovery dialog. An attack spell continues into the attack flow.

Preparation is its own small flow: the prepared list is assembled by
asking cards **"which spells are prepared?"** — the player's edited list is
one answer; features that make spells always-prepared (Magic Initiate)
answer with theirs, which show as locked and don't count against the
maximums.

## Taking damage

*The DM says "you take 14 fire damage."* The player records it: amount,
then damage type from a menu. Before anything applies, cards get to adjust
the number — fire resistance halves it (and if two cards resist fire, only
one applies, matching the rules). Then hit points change, temporary hit
points absorbing first.

After it lands, cards respond to what actually happened: Concentration
rolls its CON save — the roll dialog appears with a line explaining *why*
("Concentration: CON save DC 14 on damage"), runs like any roll (Portent
applies!), and on a Fail verdict the concentration drops and its spell
cleans up.

## Resting

*Short rest.* Cards are asked **"what do you offer on a short rest?"** and
the answers form a menu the player can work through: Arcane Recovery's
slot-recovery dialog, Memorize Spell's one-spell swap. Hit-dice spending is
part of the rest itself, not an offer.

*Long rest.* The rulebook effects apply first — HP, hit dice, temporary HP
end — then every card recharges itself: used-toggles clear, Portent
rerolls its foretold dice, spell slots restore, overnight effects remove
themselves. There's nothing to offer; it's silent bookkeeping.

## Conditions and ongoing effects

*The DM says "you're poisoned."* The player adds the Poisoned effect from
the action menu; a row appears on the effects page, and while it's there,
Poisoned's behavior participates in play (disadvantage offers on the rolls
it cares about). When it ends — the DM says so — the player removes the
row, and every trace unwinds.

Effects are the app's "ongoing state" primitive, and *other cards* add and
remove them constantly: a cast spell adds its reminder row; The Third Eye's
activation adds the chosen sense; a rest removes what expires. Durations
are never tracked — a row persists until removed, because round-counting
belongs to the table.

A condition that *implies* another (Petrified means Incapacitated) adds it
as a **dependent**: the implied instance is versioned by its source, so two
causes of Incapacitated coexist and the player stays Incapacitated until
the last one ends — and removing a source automatically removes what it
brought. The effects page shows one row per name and lists the sources
behind it.

## Activating features, using items

Feature rows on the features page do something when activated — anything
from toggling a stat to running a chooser (Scholar picks its expertise
skill) to a full dialog flow. Items offer Use / Equip / Unequip / Attune /
Drop from their inventory row as applicable; Use runs the item's behavior
and can consume one of it (a potion) or not (a wand). Equipping and
attuning are the windows around which wearable and attunable behavior
hangs — armor's AC applies while worn, not while carried.

## What stays at the table

The flows above draw a deliberate line. On the app's side: charges, slots,
toggles, HP arithmetic, roll composition, damage types as entered. On the
table's side: whether that damage was magical, whether the target is
undead, positioning, durations, other creatures, and every final verdict.
When rules text needs table knowledge, the card's job is to *offer* — a
labeled button the player can press when it applies — or to *ask*, never
to guess. An offer the player ignores is free; a wrong automation costs
trust.

---

# Part II — The language

## Statlang in brief

Full spec in `statlang.md`. Card code is a stack language; every value is
an i32 — a number, a string hash, a quote address, or a list ID — and code
must know which is which.

- **Numbers**: non-negative literals; negate by computing (`0 5 -`).
- **Symbols** (`SpellSaveDC`, `PB`): push a stat's value, or a flow
  variable if one shadows it. Unknown symbols are a hard error.
- **Strings** `"..."`: push a 32-bit hash — stable, comparable with `=`,
  storable in a stat. Display *text* is separate: `^Format` builds a
  display address for parameters that show text (dialog info lines).
- **Quotes** `[ ... ]`: push a code address; `.` calls it. Quotes don't
  capture their environment — reach context through variables or stats.
- **Lists** `{ ... }`: push a transient list ID, valid only within the
  current evaluation or flow. Never store one in a stat. `#` length,
  `<list> <i> @` fetch, `<list> <i> <v> !` store (existing slots only).
- **Traps** `^Name`: call into the app. Traps are the only way card code
  affects anything — the trap table (Part V) is the boundary of a card's
  power.
- **The guard**: `cond [ ... ] ?` runs the quote when cond is nonzero, and
  the quote's `]` abandons the rest of the current call — an early return.

Ops: `+ - * / %` arithmetic, `& | ~` bitwise, `= < >` comparison (1/0),
`:` dup, `_` drop, `\` swap, `;` rot, `.` call, `?` guard, `$` recurse
(re-run the enclosing quote from the top — the loop primitive), `( )`
push/pop the auxiliary stack (park a value off the data stack across a
call). See `statlang.md` "Recursion and the auxiliary stack".

Stack signatures in this guide read `before -- after`, top of stack on the
right.

## Where state lives

Four places, in decreasing lifetime:

1. **Sheet stats** — the persistent, observable, saved namespace (Part V
   lists it). Anything a formula references or the player should see and
   correct. Write with `value "Name" ^SetStat`.
2. **Card state** — private state slots, on every kind: named values
   declared in the definition (`state:`), initialized per instance at
   assignment, saved with it. `"charges" ^State` reads, `value "charges"
   ^SetState` writes, resolving against the current entity — slots are
   instance-scoped, so two copies of the same card use the same slot
   names without colliding, and a scanned card brings its slots with it.
   Toggles, counters, charges, claims all live here. State is read and
   written only by the card's own code — cross-card influence flows
   through hooks, offers, and sheet stats, never another card's state.
3. **Flow working memory** — the once-per-flow applied marks: `key
   ^Applied` reads (0 when unmarked), `key ^SetApplied` marks, keyed by
   convention on your card's name or offer label. Never saved, never
   observed; they die with the flow. This is how riders remember "I
   already applied this roll". Expression-local scratch is the auxiliary
   stack (`(` / `)`), and the roll flows publish their context through
   the typed reads — `^CurSave`, `^CurSkill`, `^CurAttack`,
   `^CurDamageType`, `^RollSource` (Part IV). A bare symbol always
   reads a stat.
4. **Adjustments** — how a card modifies a stat it doesn't own.

**The delta convention** governs place 4, and it's the most important rule
in this guide: modify stats by *delta*, symmetrically, never absolutely.
`^SetStat` makes a stat's total equal your value by storing the difference in
its adjustment — the formula underneath is untouched — so:

```
apply:    AC 1 + "AC" ^SetStat
reverse:  AC 1 - "AC" ^SetStat
```

Deltas from any number of cards compose, remove in any order, and preserve
the player's own manual adjustments. An absolute write (`18 "AC" ^SetStat`)
composes with nothing and can't be undone without knowing what it
clobbered. (For rules that genuinely say "becomes N", see set-with-restore
in Part III — Items.)

One delta shape has its own name. When several sources can impose the same
*binary* state — speed zeroed, unable to speak — don't touch the target
stat: delta a **counter stat** whose formula folds it in (`CantWalk`,
`CantSpeak`, `WearingArmor`, `WieldingShield` — Part V lists them). Each
source adds 1 going on and subtracts 1 going off; the consumer reads
"positive = imposed". Counters compose like all deltas, so three
speed-zeroing conditions unwind in any order and Speed returns exactly
when the last one ends.

---

# Part III — The card types

## Anatomy of a card

Every card carries a **name**, a **description** (the prose the player
reads — stored compressed, shown in detail views), kind-specific metadata,
and its code: **lifecycle expressions** and **hook registrations**.

Every kind has an **assignment** — the membership the player holds. Entering
assignment runs `onadd` and leaving runs `onremove`. The kinds then add
their own narrower windows (equip, attune, prepare), each a pair of edges.

**Hooks are declared with a scope**, not registered by hand. Each hook a
card declares names the window it should be live for, and the runtime adds
it when that window opens and drops it when the window closes:

| Scope | Live while… | Kinds |
|---|---|---|
| `assigned` | the card is assigned (onadd…onremove) | all |
| `equipped` | the item is worn (onequip…onunequip) | items |
| `attuned` | the item is attuned (onattune…onunattune) | items |
| `prepared` | the spell is in the prepared union (the recompute opens/closes it) | spells |

So a spell's `listattacks` offer is a `prepared`-scope hook and armor's
stealth preroll is an `equipped`-scope hook — neither writes a line to
register itself, and both come back correctly after a save/load, because
the live hook set is a pure function of the card and its state. Because
registration is the runtime's job, the lifecycle expressions carry *only*
imperative work — deltas, state writes, alerts.

Two rules hold everywhere:

- **Symmetry.** Whatever an edge does, its opposite edge undoes: deltas
  reverse, state restores. (Scoped hooks reverse themselves — the runtime
  drops them at the closing edge, so you never write the unregister.)
- **Scope behavior to its window.** Declare a hook at the narrowest scope
  that fits; don't put a wide hook that checks a condition on every fire.
  The `^Equipped`/`^Attuned` predicates are for one-off decisions inside
  code that runs anyway, not for gating whole callbacks. (One sanctioned
  exception: worn-*and*-attuned behavior has no compound scope on purpose —
  scope to `attuned` and check `^Equipped` in the expression; the full
  idiom is under Items.)

Every hook is a scope declaration — there is deliberately no
expression-level registration trap, since a runtime-registered callback
couldn't be scope-declared and so couldn't survive a save.

While any of a card's code runs, that card is the **current entity** —
what `^State`/`^SetState` and `^Equipped`/`^Attuned` resolve against.

Choosing a kind: **feature** for what the character *is* (class features,
feats), **item** for what they *carry*, **spell** for the spellbook, and
**effect** for anything *ongoing that comes and goes*. One PHB entry is
often two cards — a spell plus the effect it leaves up, an item plus the
condition it inflicts — with the effect carrying the mechanics. Both ride
one physical card: the printed card is primarily its headline definition,
with companions embedded (a spell card embeds its effect). Scanning
defines everything on the card and assigns the primary; an embedded
effect stays inert until play adds it.

## Card files

Cards are authored as plain text and compiled to the card binary. A file
holds any number of card definitions: the first is the primary, and any
that follow are its embedded companions.

**One *logical* card per file (in `res/`).** A file holds one logical
card — which for a spell means the spell *plus the effect(s) unique to
it*. A spell's own ongoing row, **when it carries mechanics** (a hook-less
row is the generic reminder's job — see "A spell with a duration"), is
authored inline as a companion `=E`, **named the same as the spell** so
the cast's `E`-attribute auto-adds it by name (Mage Armor's `=E` with its
`AC` delta rides in `mage-armor.txt`); a spell with a cast-time choice
keeps both variants inline (Fire Shield's warm/chill). The unique effect
belongs to that one logical card and mirrors the physical tag, which
embeds its companions to stay self-contained.

**Folder organization.** Within each kind, files are grouped into
subfolders — items, features, and effects by their `category` (`res/Items/Weapons`,
`res/Features/Species`, `res/Effects/Conditions`), spells by level
(`res/Spells/0` for cantrips through `res/Spells/9`). Multi-word categories
hyphenate (`res/Features/Epic-Boons`) so the paths stay make-safe; a card
with no `category` sits in the kind's root. The folder is **source
organization only**: the packer recurses through it, a card's category and
level come from its own attributes (not the folder name), and the packed
order is the `(level, name)` sort regardless of how files are foldered — so
moving a file between folders never changes the ROM.

Only a **shared** effect — one more than one source uses (a condition like
Blinded, a sense like Darkvision) — is its own file, referenced by name: a
spell inflicts it with `^AddEffect`/`^AddDependent "Blinded"`, a feature
grants it the same way, and it's defined once under `res/Effects`.
Definition lookup returns the first match and the parser files every `=E`
into the Effects index regardless of which file carried it, so an inline
companion and a standalone file resolve identically. The write station
bundles a physical tag's companions from these same sources.

Each definition begins with a **title line**: `=` in the first column, the
kind letter in the second — `S` spell, `F` feature, `I` item, `E` effect —
then the card's name (leading whitespace skipped):

```
=S Acid Splash
```

A **metadata block** follows: one `name: value` entry per line, in any
order. The names are the kind's metadata fields (the tables below), its
lifecycle edges (`onequip:`, `onattune:`, …), hook names (`preroll:`,
`listattacks:`, …), `viewdef:`, and `state:`. Anything else is treated as
metadata — an entry the packer stores as a plain value (an integer if it
looks like one, otherwise a string) and the loader reads only if the kind
cares — so new metadata fields need no change to the format.

A hook entry may name the **scope** it lives for, after a comma:
`name, scope: value`. Omitted, the scope is `assigned` (live the whole
membership) — so `listattacks:` is the assigned-scope form and
`listattacks, prepared:` binds the same hook to the prepared window. The
scopes are `assigned`, `equipped`, `attuned`, and `prepared`; which windows
a kind has is in its table below. The same hook name may appear several
times — under different scopes or the same one — and each entry is its own
independent callback: a versatile weapon carries two `listattacks` entries,
one per grip.

`state:` declares the card's private slots as a **named-slot list** —
`{ slot: value, … }`, each value a constant: an integer, or a quoted string
stored as its hash. It is not statlang; the slots initialize straight from
these constants at assignment (which is what lets a save restore them
without running any code):

```
state: { charges: 7 }
```

A value continues across multiple lines when the continuation lines are
indented by spaces:

```
onuse: "charges" ^State 1 < ["No charges" ^Alert 0] ?
  "charges" ^State 1 - "charges" ^SetState
  0
```

A line beginning with `#` in the first column of a metadata block is a
**comment** — stripped at compile, zero tag bytes. Use one or two short
lines to explain non-obvious choices. Comments must be unindented (an
indented line continues the previous field) and can't appear in the
description. Each non-hook field may appear once per card — a duplicate
key is a compile error.

A blank line ends the metadata block; everything after it is the
**description** — free text, trimmed of leading and trailing whitespace
when compiled. Its one constraint: a description line can't begin with
`=`, which marks the next card definition.

A complete physical card — a spell with its embedded effect:

```
=S Mage Armor
level: 1
school: Abjuration
time: Action
range: Touch
duration: 8 hours
flags: VSE

You touch a willing creature who isn't wearing armor... (rules text)

=E Mage Armor
onadd: AC 3 + "AC" ^SetStat
onremove: AC 3 - "AC" ^SetStat

Protected by Mage Armor: base AC 13 + DEX modifier.
```

The `E` attribute makes the cast add the row; the effect shares the
spell's name, which is what lets the cast's
ongoing-row machinery find it (Part III — Spells).

## Features

What the character is: class features, feats, racial traits. Like items,
features are *defined* and separately *granted* — the granted set is a
list of instances, not a definition that is its own single grant.

| Field | Meaning |
|---|---|
| `viewdef:` | optional widget row on the features page |
| `onuse:` | the feature's verb — activation |
| `onedit:` | the state-correction flow |
| `onadd:` / `onremove:` | grant/revoke edges |
| hook keys (`preroll:`, …) | `assigned`-scope: live while granted |
| `state:` | private state: named instance-scoped slots |
| `setup:` / `levelupactions:` / `editactions:` | the card's interactive choice rows — option records (see "Leveling up and the choice sheet") |
| `onlevelup:` / `onshortrest:` / `onlongrest:` | automatic event halves, run by the system (see the same section) |
| `type:` | marks a PICKABLE card: `species`, `background`, or `class` — creation's pickers list these; a pick sets the matching stat |
| `class:` / `subclass:` / `species:` / `background:` | MEMBERSHIP: which pickable grants this card (`class: Wizard`, `subclass:` empty = base class); any axis combines with `level:` |
| `universal: 1` | MEMBERSHIP: every character — the sweep matches unconditionally (Heroic Inspiration) |
| `level:` | the level the card arrives at (absent = 0, creation-time) — read by the system's grant sweep |
| `repeatlevels:` | MEMBERSHIP, replacing `level:` on the card: the sweep grants a NEW instance at each listed level ≤ Level, versioned by that level ("Feat (Level 4)") instead of the grant-once version 0 — the Feat slot (`repeatlevels: 4 8 12 16`) |
| `featoffers:` | DEF-LEVEL qualification predicate `-- 0/1`: may this feat be taken? Evaluated over the INERT definition at `^ChooseFeat` collection — the one hook that runs unassigned; plain statlang (`Level 3 >` for "Level 4+" — there is no `>=`, only `< > =`; an ability floor is `STR 12 >`); absent = no prerequisite |
| `repeatable: 1` | the feat may be held more than once (Ability Score Improvement); without it a held feat lists DISABLED in `^ChooseFeat` — the once-only rule is the engine's, never per-card boilerplate |
| `contains:` | on a `type: class` / `type: background` card: the option-A starting-equipment manifest, expanded at creation's end with name-dedup at the max quantity offered (design.md "Character Creation") |
| `abilities:` | on a `type: class` card: the PHB's Standard Array by Class row as a statlang list `{8 12 13 15 14 10}`, STR DEX CON INT WIS CHA order — creation's ability step pre-seeds it, still fully editable there |
| `viewpriority:` | features-page ordering: rows sort DESCENDING by it, ties in grant order; unspecified reads 0 |

Features have only the `assigned` scope (no equip/prepare windows), so a
feature's hook keys are plain (`preroll:`, `castoffers:`, …).

[A] on the row dispatches between the two invocations: the sole declared
one runs directly, a two-entry **Use / Edit** menu appears when both
exist, and nothing happens when neither does ([Select] reads the card).

**Grant**: state slots initialize, the row is built, `assigned` hooks
register, `onadd` runs. **Revoke** unwinds all of it; a regrant starts
fresh. An instance is (name, version) as for effects — ordinary features
are singletons (version 0); version carries the repeatable case: several
instances of one definition (how a twice-taken Magic Initiate is
modeled). The Feat slot is the first user — its `repeatlevels:`
instances version by granting level, and each instance's picked feat
versions by the slot's own `^Version`, so two Ability Score
Improvements coexist (design.md "Leveling Up", "The Feat slot").

**Grants — the system sweep.** No card fires grants. The membership
axes say who a card belongs to, and the SYSTEM grants every
not-yet-granted match of the player's (Level, Class, Subclass, Species,
Background) — at creation's picks, on every level-up, after the
subclass pick, and once on load (the migration catch-up). Quiet and
idempotent: level ≤ Level, subclass empty or matching. A pick just sets
its stat; the sweep does the rest (design.md "Leveling Up").

**Private state** is the feature's persistent memory — toggles, counters,
foretold dice, claims (Part II). Slots are instance-scoped: two copies of
Magic Initiate use identical slot names, each reading its own instance's.
State is invisible to the stats page, so **every stateful card must
author an `onedit:`** — the editor its slots need: a claim menu, a rank
adjuster, a toggle-and-choice reset. Mistakes at the table always need
correcting; the stats page edits the sheet, card state corrections live
on the card, and there is no generated fallback editor. Never author one
flow under both keys — a Use / Edit menu whose entries do the same thing
is the muddle the split exists to remove. A card whose only interaction
is maintaining its record carries just the onedit (Exhaustion's rank
menu), and the single-expression dispatch keeps it one press. The one
omission allowed is a card whose onuse already reaches every slot
(Heroic Inspiration's two-way toggle corrects itself).

**The view** is a Statlang expression run once at row-build; widget traps
each pop arguments and push a view, and the views left on the stack become
the row. Value arguments are *binding quotes*, re-evaluated whenever the
row redraws — with the card as the current entity, so `^State` reads
resolve. Rows stay current through two channels: the row observes the
sheet stats its expression references, and state-bound widgets repaint
through `^SetState`'s notification. Either way the row is right no matter
what changed the value:

```
"Heroic Inspiration" ^Label ^Spacing ["Inspiration" ^State] ^Check
"Portent" ^Label ^Spacing ["Portent1" ^State "Portent1Used" ^State] ^Spent
  ["Portent2" ^State "Portent2Used" ^State] ^Spent
```

**Activation** (`onuse:`) is the feature's verb — a rules-mechanical act:
Arcane Recovery's slot-recovery dialog, The Third Eye choosing its sense.
**Editing** (`onedit:`) is bookkeeping — Scholar picking its skill via
`^Menu`, Magic Initiate correcting a picked spell via its re-opened
setup checklist. Put a
flow in the one it belongs to: if pressing it changes what the character
has done in the fiction, it's onuse; if it maintains the record, it's
onedit — even when that's the card's only interaction. Never author one
flow under both keys.

The canonical feature shapes, each a hook plus a state slot or two:

**Once per rest** — a used-toggle, an offer gated on it, a rest hook that
clears it:

```
state: { FreeCastUsed: 0 }
castoffers: …gate on "FreeCastUsed" ^State 1 <; the offer's action sets it…
onlongrest: 0 "FreeCastUsed" ^SetState
```

**Roll rider** — a hook on the roll flow, gated on the roll's category
bits, offering a labeled button (Part IV, roll hooks, for the machinery).

**Claim feature** — state slots holding spell ids, answered to the
prepared-spells collection, edited through its setup rows. The claims
make the spells always-prepared without touching the player's list.

## Effects

Anything ongoing: conditions, active spells, temporary states. The churn
kind — added and removed all session, usually *by other cards*. A
definition carries a name, description, `onadd:`/`onremove:`, hook keys
(effects have only the `assigned` scope, so bare keys — live while the
effect is active), and optionally a widget row (`viewdef:`) and private
state slots (`state:`), and optionally `onuse:` — offered as **Use** on
the row's menu, and rare: a true verb an effect can perform — and
`onedit:`, offered as **Edit**: the correction affordance a stateful
condition needs. Maintaining a condition's record is editing even when
it's the row's only interaction (Exhaustion's rank menu, below). Many
effects are pure reminders (the row for an ongoing spell) and carry no
code at all.

**The reminder rule.** Every non-flavor clause an effect or feature
carries must reach the player through code, never sit as prose they're
trusted to remember — held effects are what gets forgotten. Meet it three
ways, in order: *implement* it; *remind* with an `^Alert` fired from the
hook that runs when it's relevant (Blinded's auto-fail on a sight check →
`preroll` mask 1; Hidden's reveal on a Verbal cast → `spellcast`); or
*gate* with `^Confirm` at that moment. Only pure flavor, or a rule with no
app event to fire at (movement, the action economy, at-will senses,
another creature's roll — see design.md "Design Boundaries"), is exempt.

**Condition immunity** is authored, not declared — the effect-add mirror
of `^Resist`. A card immune to a condition carries a **`preadd:`** hook,
fired by `AddEffect` before a new instance is created with the name being
added on the stack; filter by name, `^Confirm` with the player, and
`^Prevent` the add on decline:

```
preadd: "Poisoned" =
  ["Immune to Poisoned - gain it anyway?" "Gain" "Immune" ^Confirm
   0 = [^Prevent] ?] ?
```

The safe-out ("Immune", pre-selected) means a reflexive press gives *no
effect*; "Gain" is the table override. It fires on every add path except
save-restore, and only for a genuinely new instance (a re-add of the same
(name, version) is the silent no-op below), so an immune condition prompts
once per distinct source. Several immunities OR more name checks. No
`immune:` key exists — immunity is just this hook, the way resistance is
just `^Resist`. **Stack contract:** the callback receives the name and
must leave the stack empty on *every* branch — the firing asserts it, so
an early-exit guard that forgets to consume the name is a runtime assert.
In the example above the leading `=` consumes it on both paths.

**Instances are (name, version).** Version 0 is a **singleton**: re-adding
an existing instance is a no-op, so adding Poisoned twice is one Poisoned —
and the instance keeps its state (re-adding Exhaustion doesn't reset its
rank). Effects that can
coexist derive their version from their source — two castings of Bless
from different casters are two instances, correctly, and when one caster's
concentration breaks the other survives. The benefit still applies once
per roll: same-label offers collapse (Part IV). State is instance-scoped,
so stateful instances coexist freely — effects need no singleton rule to
hold state.

**Lifecycle**: add registers hooks and runs `onadd`; remove runs
`onremove` and unregisters. An effect may remove itself from inside its
own hook — Concentration failing its save does — safely.

**The delta pair** is the classic effect body (Part II). Mage Armor:

```
onadd: AC 3 + "AC" ^SetStat
onremove: AC 3 - "AC" ^SetStat
```

**Roll-participation effects** offer rather than force: Bless's roll hook
offers "Bless"; its action adds the d4 and re-opens the roll. Condition
effects mostly offer disadvantage the same way — the player applies it
when the table says it applies.

**A condition that implies another** adds the implied condition as a
**dependent** — versioned by the adding instance, so the same condition
from independent sources coexists, and removed automatically when its
source is removed. It's one line with no `onremove` partner (the cascade
is the automatic reverse), while ordinary deltas keep their symmetric
pair. Paralyzed, in full — the dependent add, the speed counter (Part II),
and a save reminder gated on roll context (Part IV):

```
=E Paralyzed
onadd: "Incapacitated" ^AddDependent  CantWalk 1 + "CantWalk" ^SetStat
onremove: CantWalk 1 - "CantWalk" ^SetStat
preroll: 2 & 0 >
  ^CurSave "STR" =
  ^CurSave "DEX" = | &
  ["Paralyzed: STR and DEX saves auto-fail" ^Alert 0] ? 0

(rules text)
```

**A ranked condition** keeps its rank in state, with `onedit` as its
maintenance — record-keeping, so Edit is the honest label, and with no
onuse the row's menu still reaches it in one press. Re-adding an active
singleton is a no-op, so the rank only moves through the card's own menu
(and its rest recharge). The preroll *mutates* rather than
offers, so it test-and-sets its applied mark — it runs during collection,
behind no button, and fires once per roll even through `^Reopen`:

```
=E Exhaustion
state: { rank: 1 }
viewdef: "Exhaustion" ^Label ^Spacing ["rank" ^State] ^Value
onedit: { "Add a level" "Remove a level" } ^Menu
  : 0 < [_] ?
  : 0 = [_ "rank" ^State 1 + "rank" ^SetState] ?
  _ "rank" ^State 1 - : 1 < [_ "Exhaustion" ^RemoveEffect] ? "rank" ^SetState
preroll: 71 & 0 > "Exhaustion" ^Applied 0 = &
  ["Exhaustion" ^SetApplied
  ^RollSpec 1 @ : 2 @ "rank" ^State 2 * - 2 \ ! 0] ?
  0
longrest: "rank" ^State 1 - : 1 < [_ "Exhaustion" ^RemoveEffect] ? "rank" ^SetState

(rules text)
```

(The preroll subtracts 2 × rank from the d20 test's modifier — mask 71 is
"any d20 test" — writing the group's mod slot directly; a long rest
removes one level, and the effect ends below rank 1. Death at rank 6 is
the table's to notice. The DM announcing another level reaches the same
menu: Add Effect on an already-active effect opens the row's menu rather
than no-op'ing silently.)

**Concentration** is an app-installed singleton effect; authors interact
with it only through spell attributes (below), the cleanup edge it
drives, and the per-cast `^NoConcentration` opt-out.

**ROM precedence.** The app pre-defines some effects (Concentration, the
generic "Spell" row, Bless, Guidance, Resistance, Mage Armor, Witch Bolt,
Fire Resistance, and the 2024 conditions), and definition lookup returns
the **first** match — ROM defs register at boot, so a card-embedded `=E`
with the same name is shadowed on-device. Still author the companion (it
keeps the card self-contained for scanning), but don't rely on a card
copy to *change* a ROM-defined effect's behavior.

## Items

What the character carries. The window-rich kind:

| Field | Meaning |
|---|---|
| `flags:` | `wearable` (1), `attunable` (2), `container` (4 — holds other entries; see `contains:`, Containers), `countable` (8 — acquisitions stack as ONE instance whose count is its first and only state slot; a def with other state must not be countable) |
| `count:` | the quantity a SCAN's Add grants (default 1) — a "20 Arrows" card is the countable def plus `count: 20`, stacking on arrival. Creation manifests and `^AddItem` pass their own quantities; only the scan assign reads this |
| `viewdef:` | optional widget row on the inventory line (a wand's pips) |
| `onadd:` / `onremove:` | possession edges |
| `onequip:` / `onunequip:` | worn window (wearables) |
| `onattune:` / `onunattune:` | attunement window (attunables) |
| `onuse:` | offered as "Use"; **the return value signals consumption**: leave 1 to decrement quantity, 0 to keep |
| `onedit:` | offered as "Edit": the state-correction flow (a wand fixing a miscounted charge); no consumption semantics |
| hook keys (`listattacks:`, …) | `assigned`-scope: live while possessed |
| `<hook>, equipped:` / `<hook>, attuned:` | scoped to the worn / attuned window |
| `state:` | private state: named instance-scoped slots |
| `contains:` | the seed manifest, `{"Name" qty …}` — quoted names, an optional quantity, and an optional braced sub-manifest filling the just-added container (each unit its own copy). On a container (a def flagged `container`) it seeds inside the entry; on anything else it makes a **bundle** — the equipment packs — expanding in place with no entry kept. Not statlang: declarative, expanded once by the engine (design.md "Inventory") |

**Private state** is the item's persistent memory: `"charges" ^State`
reads, `value "charges" ^SetState` writes, per instance. Stateless items
stack into one inventory entry by quantity; stateful items never stack —
each acquisition is its own entry with its own state (two wands, two
charge pools). State is saved with the inventory but invisible to the
stats page, so a stateful item must author an `onedit:` — the same
Exhaustion-style menu pattern corrects a charge pool.

**Scope to the right window.** Possession-wide behavior (a weapon's attack
offer) is an `assigned`-scope hook. Worn-only behavior is `equipped`-scope,
attunement-only `attuned`-scope — declared, so the runtime holds it live
across the window and you never write the register/unregister. The equip
edges then carry only the deltas — armor bumps the `WearingArmor` counter
alongside its AC (shields bump `WieldingShield`), so other cards can ask
"am I unarmored?" (Part II):

```
onequip:   AC 2 + "AC" ^SetStat  WearingArmor 1 + "WearingArmor" ^SetStat
onunequip: AC 2 - "AC" ^SetStat  WearingArmor 1 - "WearingArmor" ^SetStat
preroll, equipped: [ …stealth disadvantage offer… ]
```

**A weapon** offers its attack while possessed. The offer is **data, not
an action** (design.md "Make an attack"): a typed record the attack
runner interprets, built when the list fires so stat references stay
live:

```
listattacks: {"weapon" "melee" {1 4 FinesseMod} "Piercing"}
  "Dagger" FinesseMod "1d4+%d Piercing" ^Format
```

(The weapon record is `{"weapon" <kind> {num die mod} <type>}` — kind
`"melee"` or `"ranged"`. There is **no authored to-hit**: the runner
derives it as the damage mod + PB, so the one authored mod can't be
mispaired with its attack mod. The attack's name is the offer's label. A
versatile weapon answers two offers with distinct labels. Flat damage
rides a zero-dice group — `{0 4 ModSTR 1 +}`. An attack that fits
neither the weapon nor the spell shape — a to-hit that isn't
damage + PB — answers `{"other" [action]}`, the opaque escape hatch;
its quote runs exactly as the old action offers did — typically
`[… ^SpellAttack]`, since even hatch attacks are usually the standard
spell shape; a hand-built `[{name attackSpec damageSpec typeHash}
^Attack]` is the last resort.)

**A consumable** puts its behavior in `onuse` and returns 1. A spell
scroll is one line — a free cast through the normal machinery, so
concentration and every cast-consumer compose:

```
onuse: "Fireball" 0 ^FreeCast 0 < 0 =
```

(The cast's returned level — −1 when declined at a confirm gate — becomes
the consumption verdict, so an interrupted cast keeps the scroll for
free.)

**Charges** combine private state, a widget, and a recharge hook:

```
state: { charges: 7 }
viewdef: "Wand" ^Label ^Spacing [7 7 "charges" ^State -] ^Charges
onuse: "charges" ^State 1 < ["No charges" ^Alert 0] ?
  "charges" ^State 1 - "charges" ^SetState
  …the effect…  0
longrest: "charges" ^State 6 ^Rand 1 + +  : 7 > [_ 7] ?  "charges" ^SetState
```

**Set-with-restore** handles "your Strength becomes 21" — absolute sets
don't compose (in the rules or the app), so stash and restore:

```
onequip: STR "oldstr" ^SetState  21 "STR" ^SetStat
onunequip: "oldstr" ^State "STR" ^SetStat
```

**Worn *and* attuned** — some items work only while both (an Amulet of
Health). There is deliberately no compound scope: scope hooks to `attuned`
and check `^Equipped` in the expression; stat work runs on *both* windows'
edges, guarded by an applied-toggle in state so the pair applies once and
reverses once, whichever edge completes or breaks the pair. The four edges
are honest boilerplate — the cost of not having a compound scope, paid by
a handful of cards:

```
state: { applied: 0, oldcon: 0 }
onequip: ^Attuned "applied" ^State 1 < & CON 19 < &
  [1 "applied" ^SetState CON "oldcon" ^SetState 19 "CON" ^SetStat] ?
onattune: ^Equipped "applied" ^State 1 < & CON 19 < &
  [1 "applied" ^SetState CON "oldcon" ^SetState 19 "CON" ^SetStat] ?
onunequip: "applied" ^State [0 "applied" ^SetState "oldcon" ^State "CON" ^SetStat] ?
onunattune: "applied" ^State [0 "applied" ^SetState "oldcon" ^State "CON" ^SetStat] ?
```

(The `CON 19 <` guard is the item's own rule — it does nothing for a
character whose Constitution is already 19 or higher.)

## Spells

The spellbook. A spell record holds what code dispatches on; everything
else is prose in the description:

| Field | Meaning |
|---|---|
| `level:` | 0 for cantrips |
| `school:` | interned string ("Divination") |
| `time:`, `range:`, `duration:` | interned display strings |
| `flags:` | letters V, S, **C (Concentration), R (Ritual), E (leaves an ongoing effect row on cast — UI-invisible)** — the same key items use for `wearable`/`attunable`; the value vocabulary is per-kind |
| `onadd:` / `onremove:` | learn/forget edges |
| `onunconcentrate:` | cleanup when this spell's concentration ends |
| `onuse:` | the cast's behavior, run by every cast path with the effective level on the stack — never below the spell's own level; a free cast arrives at spell level, a cantrip at 0 |
| `onedit:` | the state-correction flow, should a spell ever keep state — none does today; keep durable spell state on a companion effect (which authors its own onedit) |
| `<hook>, prepared:` | scoped to the prepared window — where nearly all spell hooks belong (an attack spell's `listattacks`). `assigned` scope would fire while the spell merely sits learned, which is almost never wanted |
| `state:` | private state: named instance-scoped slots. *Pending: spell records don't carry state at runtime yet — keep durable spell state on a companion effect* |

S is informational. **V is lightly mechanical**: casting a V-attr spell
while the `CantSpeak` counter is positive (mute conditions delta it —
Part II) presents a Cast / Don't Cast confirm; declining cancels the cast
before anything expends. (An offer action's *own* pre-expenditure — a
toggle set before the cast trap — happens before the gate; the −1 return
is the refund signal: `1 "Used" ^SetState 0 ^FreeCast : 0 <
[0 "Used" ^SetState] ?` puts the toggle back on a declined cast.)
**Concentration, Ritual, and Effect are
mechanical**: the Concentration bit installs concentration tracking
automatically on cast; the Ritual bit is what ritual-casting features
look for; the **Effect bit** makes the cast leave an ongoing row (see "A
spell with a duration" below) — it's the one-letter opt-in that replaces
an `onuse: _ "<Name>" ^AddSpellEffect` line, and it never shows in the
UI. Material components are omitted by design.

**Most spells are pure data.** The description carries the rules; the
cast flow carries the bookkeeping, driven by the spell's attributes: an
`E`-attr cast leaves an ongoing row (a def matching the spell's name when
one exists, the generic "Spell (Name)" reminder row otherwise), and a
`C`-attr cast installs concentration tracking. Neither needs a line of
statlang. Author code only for spells that *do* something more in the
app:

**An attack spell** puts the attack itself in `onuse` — run by every cast
path, so casting from the picker, a scroll, or a free cast all reach the
same attack — and declares a `prepared`-scope `listattacks` offer whose
record just names the spell: the runner sends `{"spell" <name>}` through
the cast-offers flow (which pays; a cancelled cast never reaches `onuse`).
The scope handles register/unregister; there's no registration
boilerplate:

```
listattacks, prepared: {"spell" "Fire Bolt"} "Fire Bolt" CantripBonus "%dd10 Fire" ^Format
onuse: _ "Fire Bolt" CantripBonus 10 0 "Fire" ^SpellAttack
```

(`^SpellAttack` is the standard record — spell attack mod to hit, one
damage group; a leveled spell folds its dice from the pushed level first,
and gates its offer on `^Castable`. An attack whose shape is unusual
builds the record by hand and calls `^Attack`.)

The prepared window fires only on real transitions — a spell prepared by
both the user list and a feature claim gets one window, no double-fire.

**A save-or-effect spell** tells and asks rather than rolling the target's
save: `^Alert` the DC with live values, then roll the damage with
`^DamageRoll` — a damage-category roll, so riders apply. Fold the upcast
into the count; the clamp makes the same line safe for a free cast:

```
onuse: 5 + (
  SpellSaveDC "DEX save DC %d; 8d6 Fire, half on save" ^Alert
  ) 6 0 "Fire" ^DamageRoll _
```

(A cantrip's count is `CantripBonus`; two damage types are two groups in
a hand-built spec through `^Roll`.) Judged rolls (a DC'd `^Roll`
returning the player's verdict) are for saves *this character* makes.

**A spell with a duration** leaves its row by setting the **`E`
attribute** — no code (`^AddSpellEffect` runs under the hood: a def
matching the spell's name wins; else the generic "Spell (Name)"
reminder). Embed an `=E` companion **only when the effect carries
mechanics** (a delta pair, a roll offer, state): the generic row already
shows the live duration, so a reminder-text-only
companion strictly loses information — the reminder belongs to the
generic row. An authored companion shares the spell's name (how the
cast's machinery finds it) and opens its viewdef with
`^Spacing "<Name>" ^SpellDuration ^Label` — the duration is a plain
record read (`spellId ^SpellDuration -- hash`, like `^SpellSchool`), so
the row rebuilds the display the generic row would have shown. An **upcast-scaling** ongoing effect declares a `CastLevel` state
slot: the cast seeds it with the effective level, so the row's hooks can
read `"CastLevel" ^State` (Magic Weapon's +2/+3) — the level the row
otherwise can't see, since the flow, not the spell's onuse, added it. A spell whose real ongoing row is *differently named* — a cast-time
variant (Fire Shield's warm/chill) or a condition it adds — simply
**omits `E`** and adds its own row in onuse; there's no auto-row to
collide with.

**A buff on "a willing creature" gates on the target.** A beneficial
effect that can land on the caster *or* an ally (Mage Armor, Haste,
Protection from Energy, Stoneskin) must not auto-apply to the caster —
cast on an ally, the caster's sheet would gain a buff they don't have.
Omit `E` and ask in onuse, adding the row only on a self-cast:

```
onuse: "Apply to yourself?" "You" "Ally" ^Confirm
  [_ "Mage Armor" ^AddSpellEffect] ?
```

On "Ally" nothing is tracked (optionally a one-line `^Alert`). Self-range
buffs (Shield) need no gate; enemy effects never track on self.

A concentration spell that also sets `E` gets its own row *plus* the
automatic Concentration instance (set both letters: `C` for the tracking,
`E` for the row), and the runtime keeps the pair in sync: dropping the
Concentration row (failed save, replacement cast, long rest, the effects
page) removes the spell's row, and dropping the spell's row removes
Concentration — version-checked, so a stale row can never end a later,
unrelated concentration. Neither the spell nor its `=E` writes any of
this. **`onunconcentrate`** remains the spell's *custom* cleanup, for
casts that add more than their own row (Delayed Blast Fireball's
release roll): it fires when this spell's concentration ends, before the
automatic removals. (Witch Bolt needs none — its arc offer lives on its
`=E` row and dies with it.) A
concentration spell that needs no separate row sets `C` alone. Hold
Person, in full — the save alert is its only code:

```
=S Hold Person
level: 2
school: Enchantment
time: Action
range: 60 feet
duration: Concentration, up to 1 minute
flags: VSCE
onuse: _ SpellSaveDC "WIS save DC %d; fail: Paralyzed" ^Alert

(rules text)

=E Hold Person

Target is Paralyzed; repeats the WIS save at the end of each of its turns.
```

**Slot-dependent concentration** (Bestow Curse at 5+, Major Image at 4+)
opts out per cast: `onuse` checks the level and calls `^NoConcentration`,
which quietly drops the just-installed Concentration row — no cleanup
cascade, the spell's own row stays.

---

# Part IV — Hooks

A hook is a named event; registered callbacks run one at a time, each in a
fresh state — a misbehaving callback can't corrupt its neighbors. Shared
inputs (a roll's spec and results) flow through the sequence, so each
callback sees its predecessors' mutations. Firing snapshots the
registration list, so callbacks may register or unregister safely.

**Offer collapse:** wherever hooks offer labeled actions, same-label offers
collapse to one (first wins). That's dedupe and the non-stacking rule in
one: two Bless instances yield one "Bless" button. Offers whose benefits
differ should differ in label.

Signatures read `inputs -- outputs`; "or `-- 0`" means a callback declines
by leaving 0.

## The roll flow

The flow from Part I, with its hook points:

```
^Roll → "preroll" fires → edit dialog → dice land → "postroll" fires → result state
```

**"preroll"** — `type -- action label` or `type -- 0`
Before the dialog shows. The input is the roll's type word, so the
category gate is one masked test: `6 & 0 >` (attack|save). The roll
itself is ambient — mutate it through the traps (add groups, set mode
bits; `^RollSpec`/`^RollResults` reach the raw lists) and/or offer an
alternative-action button. Results are all zero here.

**"postroll"** — `type -- action label` or `type -- 0`
After dice land, same type-word input (crit and mode bits included).
Modify results and/or offer follow-up buttons. Read the total with
`^RollTotal`.

**Actions** (both hooks) — `--`
An action takes nothing — it runs over the still-open dialog, against
the same ambient roll. To cancel, return. To proceed: mutate the roll,
`^DismissModal`, then continue with one of the three continuations —

- `^Roll` **starts** a roll: fresh flow, preroll fires, edit state shows.
- `^Reopen` **reshapes** one: back to the edit state, results rezeroed,
  preroll offers re-collected (so other cards stack), identity kept.
- `^Reroll` **finishes** one: every zero slot rolls, nonzero slots keep,
  no preroll, postroll re-fires on the new results.

**Roll context.** The category bits gate the *what* — the callback's own
type input, masked (`2 & 0 >` for saves); the
typed context traps carry the rest of the machine-checkable context,
parked by the flow that starts the roll and read as one comparison:
`^CurSkill` (skill checks; "Initiative" for initiative rolls), `^CurSave`
(the ability, parked by every saving-throw flow, `^SaveRoll`'s included),
`^CurDamageType` (the attack flow's damage step and `^DamageRoll`), and
`^RollSource` (the card that started the roll, 0 for the sheet's own
flows — War Caster's concentration gate is `^RollSource "Concentration"
=`). Each reads 0 when the current roll never parked it, so `^CurSave
"DEX" =` is Dodging's whole gate; what the context can't say ("against
undead") stays with the table.

Gate once-per-roll behavior with an applied mark — the mark dies with
the flow, so "per roll" falls out; key it on your card's name. Bless, in
full (an `=E`'s bare `preroll:` key; the callback receives spec and
results, and so does its action):

```
preroll: 6 & 0 >
  "Bless" ^Applied 0 = &
  [[1 4 0 ^AddGroup "Bless" ^SetApplied ^DismissModal ^Reopen] "Bless"] ? 0
```

(The callback masks its type input — 6 is attack|save. The gate reads the
mark, never test-and-sets it: offers are re-collected on every `^Reopen`,
so a gate that marked for itself would hide the offer before the player
ever pressed it. The action marks, appends its d4 to the ambient roll,
and re-enters the edit state.)

The composition idioms, spelled out once:

- **Bless** (add a die): `^AddGroup`, `^Reopen`.
- **Portent** (force the test die): `^SetAdv ^SetDisadv` (one test slot
  from any mode), write the foretold value into results slot 0
  (`^RollResults 0 ; !`), `^DismissModal`, `^Reroll` — other dice still
  roll; the nonzero slot is protected.
- **Heroic Inspiration** (reroll a die): `^PickDie`, zero the chosen
  slot, `^DismissModal`, `^Reroll`.
- **Lucky** (post-hoc advantage): `^SetAdv`, `^DismissModal`, `^Reroll` —
  the inserted slot rolls, the sum keeps the higher.

Mode traps are **set-only ORs** — order-independent; never clear a bit.
Both advantage bits set reads as effective-normal everywhere.

## The attack flow

**"listattacks"** — `-- action label description` or `-- 0`
Fires when the attack menu is built, inside the flow's own context (so
`^Format` descriptions survive into the menu, and the chosen action runs
in the flow it continues). The description is the player's choosing
information — live values, a spell's level — or 0. The action performs its
own consumption, then `^Attack`; or returns to cancel. Weapons answer via
an `assigned`-scope hook (live while possessed); attack spells via a
`prepared`-scope hook (live while prepared).

Inside the flow the record's name hash reads through `^CurAttack`, for
riders that only apply to certain attacks.

## The spellcasting flow

**"preparedspells"** — `-- ids`
Collecting the prepared set (cached; recollected when anything relevant
changes). Answer with a list of spell ids. Claim features answer from
their claim stats; answers are "locked": always prepared, exempt from the
maximums.

**"castoffers"** — `spellId -- offers` or `spellId -- 0`
The player chose a spell to cast. Answer with a list of (action, label,
used, total) **quads** — your ways of casting it. The action runs with
`spellId` on its stack (contract `spellId -- level`); **an action of 0
offers a DISABLED row** (dim, unchoosable — a spent slot level, an
expended free cast). **used/total declare the offer's pool** for the
menu's charges strip; 0 total draws none (an at-will ritual). A single
enabled offer with no other rows runs directly; anything else menus;
none dims the spell. **Each action performs its own expenditure**,
ending in `^ExpendCast` (a slot) or `^FreeCast` (none) — consumption
stays with the offerer — and leaves the cast trap's return: the
effective level cast, −1 when a confirm gate declined (nothing
expended). Spellcasting's whole standard answer is one entry,
`castoffers: ^SlotOffers`; free-cast features add a gated offer with a
one-cell pool.

**"spellcast"** — `spellId slotLevel --`
A cast happened; the slot is already paid (0 = no slot: cantrip, ritual,
free cast). The bookkeeping hook: concentration installs here, ongoing
rows appear here, cast-watching features react here.

## The damage flow

**"predamage"** — `amount type -- delta`
Damage is recorded but not yet applied; `type` is a string hash (or
"None"). Every callback returns one signed modification of the amount —
0 for none — and the deltas sum. The multiplicative rules are set-only
marks, not arithmetic: `^Resist`/`^Vulnerable`/`^Immune` mark on a type
match (matchType 0 = unconditionally), each once per event by nature.
After every callback has run, the flow computes the result once, in the
rules' order — `max(0, amount + deltas)`, zeroed if immune, else halved
if resisted, then doubled if vulnerable — so callback order cannot
matter. Fire resistance, in full:

```
predamage: "Fire" ^Resist 0
```

(A callback with its own condition — Gaseous Form's multi-type set —
tests it and marks with matchType 0. A callback with its own arithmetic
returns its delta: the Resistance cantrip rolls its d4 and returns the
negative; Arcane Ward returns -min(ward, amount) and decrements its
pool; an observer returns `_ _ 0`.)

**"damage"** — `amount --`
Hit points have changed (temp HP absorbed first; amount is the full damage
taken). Concentration's save lives here. Healing fires no hook.

## The rest flows

Rests use the event split (see "Leveling up and the choice sheet"): the
automatic half is an attribute the system runs for every live instance
of any kind — `onshortrest:` / `onlongrest:` — and the interactive half
is an actions attribute evaluated to option records:
`shortrestactions:` / `longrestactions:`.

`onlongrest:` is the recharge home — do it silently: used-toggles clear,
foretold dice reroll, overnight effects remove themselves, Spellcasting
clears the used-slot counters (slot restoration belongs to it — don't
touch the slot stats). Player *choices* are rows in
`longrestactions:` / `shortrestactions:`, collected into the rest's
checklist alongside its built-in steps — Spellcasting's Change Prepared
Spells is the canonical one.

## Leveling up and the choice sheet

Interactive card choices ride one model. Three feature events split
into an automatic half and an interactive half, and the rest events
(above) follow the same split:

| Event | Automatic | Interactive |
|---|---|---|
| grant | `onadd:` | `setup:` |
| level gained | `onlevelup:` | `levelupactions:` |
| edit | — | `editactions:` |

The automatic halves are code attributes the system runs: `onadd` at
grant, `onlevelup` once per level gained *while granted* (Tough's
`MaxHP 2 + "MaxHP" ^SetStat`). Arrival state is `onadd`'s job, so a
catch-up grant never replays missed levels; character creation is not a
level-up — no `onlevelup` runs there.

The interactive halves each evaluate to a **list of option records**,
in display order:

```
{label {slotNames} [action]}      optional 4th element: [value quote]
```

- **label** — the row's name, from the card's benefit headings
  ("Cantrips", "Ability Scores").
- **slots** — the state slots this row owns: the row's MEMORY. The
  checklist reads them into the action's input and writes the returned
  choices back (zero-filled), so choices live in ordinary card state
  and save for free — and other card code reads them with plain
  `^State` (a claim row's `preparedspells` answer). `{}` marks a
  slotless flow/recurring row ("Prepared Spells", the per-level learn):
  nothing remembered, checked only within the sitting.
- **action** — `choices -- label choices'`: input is the remembered
  list (0 = never completed), the return is the display label (a hash;
  0 = bare check) and the new choices — or a single 0 to CANCEL. The
  action applies its own diffs (`^ForgetSpells` then `^LearnSpells`,
  clear-then-set proficiency flags) plus any private state beyond its
  slots.
- **value** — optional display binding for the dimmed column. Default:
  the first nonzero slot as a string hash (right for every named pick);
  a computed row (a bump's "+2 INT +1 WIS") authors the quote. A row
  with no value yet shows its ORIGINATING card's name instead (when it
  differs from the row label) — orientation on the flattened checklist,
  where many cards' rows interleave.

A `0` in the record list is a **dropped row**. Author a conditional
row as `cond {record} *` — the record's list ID times a 0/1 gate —
inside the list body: Magic Initiate's Spell List row appears only
while its version is provisional, never when the grantor already fixed
the list (Sage's Wizard).

**Check and advance.** A row shows checked iff its slots hold choices
(seeded so when the sheet opens). Cancel: unchecked stays unchecked, no
advance. Completing an unchecked row checks it and advances the cursor;
completing an already-checked row leaves the cursor put.

**Two presentations, same rows.** The CHECKLIST (grant, level-up,
rests, creation's Details step) walks the list with a Done row and
advancing checkmarks; the feature row's Edit shows `setup` ∪
`editactions` as a PLAIN MENU — random access, remembered values in the
dimmed column, no Done. A card with setup rows needs no onedit;
`editactions:` carries the edit-only extras (Magic Initiate's Free Cast
toggle).

**Grants during a sitting.** The open checklist observes grant and
revoke (the OnFeatureChange observer): a picked feat's rows join at the
end, a revoked card's rows leave, checked or not. Setup rows are
EDITORS — re-running pre-checks the remembered choice. Unwinding is
largely the ENGINE's: grants and learned spells carry the granting
entity's source id and cascade away with its revoke; onremove covers
only what the engine can't see (`^RevertBumps` for stat deltas,
proficiency flags).

---

# Part V — Reference

## Roll specs

A roll is `{type {num die mod} …}`: the type, then dice groups. The type
word is every preroll/postroll callback's input (`^RollSpec 0 @` reads it
elsewhere); groups start at index 1. A group's num may be 0 — a flat,
modifier-only contribution — and sign lives in num, so a negative flat is
a negative mod. A group added by a trap carries a fourth element, its
**source** — the adding card's name hash, stamped automatically by
`^AddGroup` and the builders, shown as the group row's label in the roll
dialog, ignored by readers indexing 0–2. Hand-built and player-edited
groups have none. The **results list** parallels the spec — one slot per die,
0 meaning unrolled — and every mutation preserves that pairing, which is
why reshaping goes through traps.

Type bits:

| Bit | Meaning |
|---|---|
| 0x001 | ability check |
| 0x002 | saving throw |
| 0x004 | attack roll |
| 0x008 | damage roll |
| 0x010 | healing roll |
| 0x020 | hit dice roll |
| 0x040 | death save |
| 0x100 / 0x200 | advantage / disadvantage (both = effective normal) |
| 0x400 | crit (dice doubled) |

Category bits all clear = generic roll. "Any d20 test" is `type 0x47 &`
(written `71` in source — Statlang literals are decimal).

## Traps

Signatures: `<args> ^Name -- results`. The "flow" column says where the
trap is legal or typical: **any** (any card code), **roll** (roll-flow
callbacks and actions), **view** (widget expressions), **action** (an
offer's action).

### Core

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^Alert` | `values… fmt --` | any | format and show a message |
| `^Confirm` | `values… fmt yes no -- 0/1` | any | a two-button confirm with ^Alert's formatting; yes/no are label hashes, the no button pre-selected as the safe out. ^Alert tells, ^Menu chooses, ^Confirm asks — the gate for "you may, at a cost": a potion at full HP (`"HP is full" "Drink" "Don't Drink" ^Confirm`), Dodging at Speed 0 |
| `^Format` | `values… fmt -- addr` | any | build a display string; `%d` number, `%+d` signed number ("+3", "-1" — a dice mod: `"1d6%+d"`), `%s` string-hash. Pushes an address; the context owns the memory. The string rule: display parameters take hashes everywhere — only parameters documented as *info lines* take an address (or 0) |
| `^SetStat` | `value name --` | any | write a stat; the difference lands in the adjustment (Part II) |
| `^GetStat` | `name -- value` | any | a stat's effective value by its name hash — the dynamic read beside `^SetStat`, for code whose stat name is data (a feat's chosen-ability claim) |
| `^Applied` | `key -- 0/1` | any | was the key marked in this flow? 0 when never set. The once-per-flow latch: key on your card's name or offer label (unique by construction); a shared key across cards is deliberate mutual exclusion. **Gates read; only the pressed action marks** |
| `^SetApplied` | `key --` | any | set the mark — set-only, dying with the flow |
| `^Rand` | `n -- roll` | any | uniform 1..n — for outcome tables (Wand of Wonder), never a player-facing die: anything the player rolls goes through the roll flow so riders compose |
| `^Menu` | `labels -- index` | any | chooser over label hashes; -1 on dismiss |
| `^Choose` | `title info labels disabled current -- index` | any | `^Menu` with a title bar and a short message (`info` a label hash, 0 = no message line); `disabled` a parallel 0/1 list (a list id, 0 = none) dimming rows [A] won't take; `current` (a label hash, 0 = none) pre-selects the remembered pick. -1 on cancel. Magic Initiate's Spell List row disables lists `^Granted` says are taken |
| `^DismissModal` | `--` | action | dismiss the modal this code runs over, before a continuation |

### Rolls

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^Roll` | `spec results dc title info -- verdict/total` | any | start a roll flow. dc 0: returns the total (-1 dismissed). dc >0: judged, returns the player's verdict 1/0/-1. title: string hash (0 = "Roll"); info: display address or 0 — why this dialog appeared |
| `^Reroll` | `--` | action | finish the current roll: zero slots roll, the rest keep, no preroll |
| `^Reopen` | `--` | action | reshape the current roll: edit state, results rezeroed, preroll re-collected |
| `^AddGroup` | `num die mod --` | roll | append a group and its zero slots to the current roll; stamps the group's source with the current card |
| `^SetAdv` / `^SetDisadv` | `--` | roll | OR the mode bit into the current roll; test slot inserted/removed as needed. Plain verbs, so they chain: `^SetAdv ^SetDisadv` forces effective-normal |
| `^SetCrit` | `--` | roll | OR the crit bit in; pool groups gain their doubled slots |
| `^DamageRoll` | `num die mod type -- total` | any | build and run a damage-category roll of one group. num clamps at 0 (a free cast's negative upcast fold rolls nothing); title is the current card's name; the info line is "<Type> damage" (type 0 for none); parks `^CurDamageType` and stamps the group's source. Riders compose as on any damage roll. Multi-type damage still builds a spec for `^Roll` |
| `^RollSpec` | `-- listId` | roll | the current roll's spec list — the raw-slot escape hatch (Exhaustion's mod rewrite); ordinary cards use the verbs. `^RollSpec 0 @` reads the type outside a callback (inside one, the type is the input) |
| `^RollResults` | `-- listId` | roll | the current roll's results list (Portent writing the foretold slot) |
| `^CurSkill` | `-- hash/0` | roll | the skill being rolled ("Stealth"; "Initiative" for initiative), 0 otherwise |
| `^CurSave` | `-- hash/0` | roll | the save's ability ("DEX"), 0 otherwise |
| `^CurAttack` | `-- hash/0` | roll | the attack's name, 0 outside the attack flow |
| `^CurDamageType` | `-- hash/0` | roll | the damage type in flight (a damage roll's), 0 otherwise |
| `^RollSource` | `-- id/0` | roll | the card that started the roll, 0 for the sheet's own flows — riders on another card's roll: War Caster gates `^RollSource "Concentration" =` |
| `^SaveRoll` | `ability dc info -- verdict` | any | the save-roll invocation: builds `{save {1 20 Save<Ability>}}`, parks `^CurSave`, stamps `^RollSource`, titles "<Ability> Save", judges like `^Roll` (dc 0 = bare total). Concentration's CON save |
| `^SkillRoll` | `skill dc info -- verdict` | any | the same for a skill check: `{check {1 20 <skill>}}`, parks `^CurSkill` |
| `^PickDie` | `-- slot` | action | the current roll's results grid as a picker; -1 on dismiss; zero slots skipped |
| `^RollTotal` | `-- total` | roll | the current roll's total, the way the dialog computes it (kept die, signs, mods) |
| `^Attack` | `{name attackSpec damageSpec typeHash} --` | action | run the attack flow: attack roll with Hit/Miss verdict, then damage with crit carried. Parks the name `^CurAttack` reads. The specs are raw roll specs under the category masks (4 attack, 8 damage) — the last resort: any spell-mod-to-hit + one-group shape is `^SpellAttack` instead |
| `^SpellAttack` | `name num die mod type --` | action | the standard spell attack: builds `{name {4 {1 20 SpellAttackMod}} {8 {num die mod}} type}` (num clamped at 0) and runs `^Attack` |
| `^PickAttack` | `type -- value/0` | any | the filtered attack chooser: collects the listattacks offers of one type, menus them (one match auto-picks), and returns the chosen record's value unrun — a weapon's `{kind {num die mod} type}` for the caller to reshape (True Strike). **Defined for `"weapon"` only**; other types return 0 until a consumer appears. 0 on cancel or no offers |
| `^Damage` | `amount type --` | any | damage the character through the full path: fires "predamage" (type 0 = untyped) so resistances apply no matter who deals it, then temp HP absorb and the "damage" hook |
| `^Heal` | `amount --` | any | heal respecting max HP and temp-HP ordering. Deliberately hookless — healing is bookkeeping, damage is a negotiation; no rule in scope reacts to regained hit points |
| `^Resist` | `amount type matchType --` | predamage | consume the hook's inputs and mark **resisted** when the entered type matches — matchType 0 marks unconditionally, for a card that tested its own condition. Set-only; the flow halves once at close, after the deltas. Fire resistance, whole: `predamage: "Fire" ^Resist 0` |
| `^Vulnerable` | `amount type matchType --` | predamage | the same protocol marking **vulnerable** (doubled at close, after resistance) |
| `^Immune` | `amount type matchType --` | predamage | the same protocol marking **immune** (0 at close, dominating everything — Mind Blank's Psychic) |

### Effects

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^AddEffect` | `version name --` | any | add an instance (version 0 = singleton; re-adding an existing instance is a no-op — state survives) |
| `^AddDependent` | `name --` | any | add an instance versioned by the current instance's identity and linked to it: removing this card's instance cascade-removes it (Petrified's Incapacitated). No `onremove` partner needed. The current instance may be an effect, a spell, or a **feature** (The Third Eye granting a shared Darkvision) |
| `^RemoveDependent` | `name --` | any | remove the instance *this* entity added via `^AddDependent` — matched by (name, my identity); no-op when absent. The source-scoped inverse, for removing a granted effect early (The Third Eye clearing its sense on a rest) without disturbing another source's instance of the same name |
| `^RemoveEffect` | `name --` | any | remove every instance of the name; no-op when none. Removals cascade to dependents |
| `^Concentrate` | `spellId --` | any | drop any concentration (firing its spell's cleanup), start concentrating on this spell. Automatic for Concentration-attr casts |
| `^NoConcentration` | `--` | onuse | per-cast concentration opt-out: quietly drop the automatic Concentration row for the spell being cast — no cleanup cascade, its spell row stays. For spells whose upcast sheds concentration (Bestow Curse 5+, Major Image 4+) |
| `^AddSpellEffect` | `spellId --` | any | the ongoing-spell row: a matching effect def wins; else a generic labeled row. No-op for instantaneous. The cast flow calls this automatically for every duration spell (Part III) — card code only needs it off the beaten path. Seeds the new instance's `CastLevel` state slot (when declared) with the cast's effective level, never lowering an existing seed (a lower recast keeps the higher — most potent applies) |
| `^Prevent` | `--` | preadd | veto the effect add being fired — the instance is not created (condition immunity: after `^Confirm`, on decline). No-op outside a "preadd" callback |

### Spells

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^Cast` | `spellId -- level` | action | run the cast-offers collection mid-flow; forwards the chosen action's return — the effective level cast (0 a cantrip), -1 on cancel or no offers |
| `^Castable` | `spellId -- 0/1` | any | whether any cast offer can currently pay for the spell — the gate for a leveled attack spell's `listattacks` offer (cantrips need no gate) |
| `^SlotOffers` | `spellId -- offers` | castoffers | the standard Spellcasting answer, system-built: the ready gate (prepared ∪ known — an unprepared book spell casts behind the confirm gate), the cantrip "Cast" row, and one row per unlocked slot level ≥ the spell's level with that level's used/total pool — enabled while a slot remains, disabled when spent. `castoffers: ^SlotOffers` is the whole entry; nonstandard economies author their own quads |
| `^PrepareSpell` | `--` | any | the Prepare Spell flow |
| `^SwapSpell` | `--` | any | single-swap prepare flow |
| `^PreparedList` | `-- ids` | hook | the user-edited prepared list plus every known cantrip (2024: cantrips are known, not prepared — always ready) |
| `^ChooseSpells` | `title minLevel maxLevel school flags class known prechecked count -- picks/0` | action | the PURE Choose-N spell dialog: filters (`class` a class-name hash, 0 = any, the hard-coded XPHB lists; `known` 1 restricts to the book), opens pre-checked from `prechecked` (a list, or 0), caps at `count`. Returns the picked ids, 0 on cancel. No memory, no side effects — the choice-sheet slots remember, the action applies (Magic Initiate, Spell Mastery; a learn row follows with `^ForgetSpells`/`^LearnSpells`). Spells another source already learned or claimed list DISABLED; the prechecked set stays live |
| `^SpellLevel` | `spellId -- level` | any | the record's spell level (0 = cantrip) |
| `^SpellPrepared` | `spellId -- 0/1` | any | in the prepared union? (user list, claims, known cantrips) |
| `^ExpendCast` | `spellId slotLevel -- level` | action | expend that slot (≥ 1, ≥ the spell's level) and cast, firing "spellcast"; returns the effective level cast, or −1 when a confirm gate declined — nothing expended. Slot casts only — a slotless cast is `^FreeCast` |
| `^FreeCast` | `spellId level -- level'` | action | cast without a slot, at the greater of `level` and the spell's own (0 = the spell's level: a cantrip's 0, a free-cast feature's offer; a Spell Scroll pushes its written level). Same gates, fires "spellcast" with slot 0, same return — the effective level, −1 declined |
| `^SpellFlags` | `spellId -- flags` | any | the record's flag bits (renamed from `^SpellAttrs` with the `attrs:`→`flags:` key unification) |
| `^SpellSchool` | `spellId -- school` | any | the record's school hash |
| `^SpellDuration` | `spellId -- hash` | any | the record's duration hash (an interned display string) — a companion row's duration display is `"<Name>" ^SpellDuration ^Label` |
| `^SpellKnown` | `spellId -- 0/1` | any | in the character's book? |
| `^LearnSpell` | `spellId --` | any | add the spell to the book (no-op when known) |
| `^LearnSpells` | `spellIds --` | any | learn each id in the list, source-tagged to the CURRENT entity (revoking it forgets them). **Recycled name** — the old count-based learn dialog is retired; a learn row is `^ChooseSpells` + this |
| `^ForgetSpells` | `spellIds --` | any | forget each id in the list; unknown ids no-op. The diff idiom: `prev ^ForgetSpells picks ^LearnSpells` |
| `^AddItem` | `quantity name -- entryId` | any | grant equipment (a class or background's starting gear); returns the new or quantity-bumped entry's id. Stateless items stack; grants don't unwind on revoke — a re-grant duplicates, the table corrects. Unknown names alert |
| `^PutItemIn` | `entryId containerId --` | any | set the entry's container (0 lifts to top level); a target not flagged `container` alerts. Manifest expansion is `^AddItem` + this composed |
| `^ChooseProfs` | `title noun labels flags prechecked count -- picks/0` | action | the PURE Choose-N multi-select over label hashes; `flags` is the parallel flag-stat-name list — a label whose flag is already set but isn't among `prechecked` lists DISABLED (proficiency from another source can't be double-picked). Pre-checked from `prechecked`, capped at `count`; returns picked labels, 0 on cancel ([B]) or no labels. No flags set — the action maps picks to its flag stats (clear old, set new). Wizard's Skills. Info line: "Choose N `noun`" |
| `^ChooseFeat` | `title category current -- pick/0` | action | the PURE feat picker: a menu over feat DEFINITIONS whose `featoffers:` predicate passes (absent = qualified); `category` a category hash filter (0 = every feat category — General, Origin, Fighting Style, Epic Boon; a C-side table, precedented by the class spell lists); `current` (a name hash, 0 = none) pre-selects the standing pick. Held feats list DISABLED unless `repeatable: 1` or current. [Select] reads the card. Returns the picked def's name hash, 0 on cancel — the action applies: `^RevokeGrants` the old, grant the new versioned by the slot's `^Version` |
| `^SetVersion` | `version --` | any | re-version the CURRENT instance. Identity is the instance ID (design.md "The instance model"), so the footprint and source tags survive; refused with an alert when that (name, version) is already assigned — the uniqueness backstop (the choosing row disables taken versions via `^Granted` first). The version-choice row is a card's FIRST setup row and fires ONCE: a version that is already real (grantor-fixed, or the prior pick) is SETTLED — the row is DROPPED from the list (the 0-record rule, gated `cond {record} *`); only a provisional version (0, a Feat slot's "Level N") emits the row and offers the choice. The action keeps a settled shortcut (complete silently with the version) for a re-tap after the sitting's own pick. Changing a settled version means re-picking the card at its granting row (revoke + fresh provisional grant), never editing mid-life |
| `^GrantFeature` | `name --` | any | grant a defined feature by name (version 0). An undefined name alerts. A grant opens the card's setup checklist; re-granting an existing card re-opens it for editing. The instance records the CURRENT entity as its source: revoking the granter cascades here |
| `^GrantFeatureVersion` | `version name --` | any | grant a versioned instance — `"Cleric" "Magic Initiate" ^GrantFeatureVersion`; the version is a class-name hash |
| `^RevokeFeatureVersion` | `version name --` | any | revoke a specific instance (version 0 for singletons); revokes CASCADE — the instance's own grants, learned spells, and applied effects go with it (its source id ties them) |
| `^RevokeGrants` | `--` | any | revoke everything the CURRENT entity granted — a changeable feat pick (Versatile) unwinding its earlier grant before a different one |
| `^Granted` | `version name -- 0/1` | any | is the instance granted? — a feat offer's remembered-check seed |
| `^AbilityBumps` | `abilities prechecked total max -- picks/0` | action | the PURE distribution dialog: ability stat names, the current distribution (a parallel list, 0 for none), the points, and the per-ability cap (`3 2` = a background's +2/+1 or +1/+1/+1; the 20 cap honored in the dialog). Returns the new distribution, 0 on cancel — the action applies the change (`^RevertBumps` old, `^ApplyBumps` new) |
| `^ApplyBumps` | `abilities amounts --` | any | apply a distribution: each ability += its amount, capped at 20 |
| `^RevertBumps` | `abilities amounts --` | any | reverse a distribution — the re-choose unwind and onremove's |
| `^PickSlots` | `rows budget info -- counts confirmed` | any | the slot-recovery dialog; rows is a flat list of (label, total, used, cost); counts parallels it; apply with `^SetStat` |

### The current entity

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^State` | `name -- value` | any | read a private state slot |
| `^SetState` | `value name --` | any | write one (bound rows repaint; the prepared-spell set recollects, since claims live in state) |
| `^Equipped` | `-- 0/1` | any | worn? For one-off checks — scope whole behaviors with windows (Part III) |
| `^Attuned` | `-- 0/1` | any | attuned? Same guidance |
| `^Version` | `-- version` | any | the current instance's version (features and effects; 0 for a singleton). Magic Initiate reads it to pick its class list; it also drives the row label "Name (Version)" |
| `^ToggleFlags` | `flags --` | onuse | inline selection over the row's Spent widgets; [A] toggles the paired state slot, [B] ends |

### Widgets (view expressions)

Each pops arguments, pushes a view; the views left on the stack become the
row. Value arguments are binding quotes, re-evaluated per redraw; one
quote can push a widget's whole value shape.

| Trap | Signature | Notes |
|---|---|---|
| `^Label` | `str -- view` | static text |
| `^Spacing` | `-- view` | blank space |
| `^Value` | `[expr] -- view` | a number |
| `^Check` | `[toggle] -- view` | checkbox |
| `^Spent` | `[value used] -- view` | a number struck through when its toggle is set |
| `^Charges` | `[total used] -- view` | charge pips |
| `^Fraction` | `[total used] -- view` | the same binding as "3/15", for big pools |
| `^Options` | `labels [index] -- view` | a string chosen from a list by a stat |

## The stat namespace

Cards may read any sheet stat by name; write only what you own or
deliberately adjust (Part II).

- **Core**: `Level MaxHP HP TmpHP NumHitDie HitDieType AC Speed PB
  PasvPercep Initiative Gold MaxAttuned`
- **Counters** (Part II — delta ±1, read "positive = imposed"):
  `CantWalk` (Speed's formula yields 0 while positive), `CantSpeak`
  (the V-attr cast confirm), `WearingArmor`, `WieldingShield` (bumped by
  armor/shield equip edges)
- **Attack/spell math**: `MeleeAttackMod RangeAttackMod FinesseMod
  FinesseAttackMod SpellAttackMod SpellSaveDC SpellMod CantripBonus`
  (`SpellMod` is the bare spellcasting ability modifier)
- **Abilities**: `STR DEX CON INT WIS CHA`, modifiers `ModSTR … ModCHA`,
  saves `SaveSTR … SaveCHA`, each with a `Save<Ability>Prof` flag folded
  into its formula (`SaveCON = ModCON SaveCONProf PB * +`) — set it to
  grant a save proficiency (Resilient), exactly as `<Skill>Prof` works
- **Skills**: `Acrobatics … Survival`, each with `<Skill>Prof` and
  `<Skill>Exp` flags folded into its formula
- **Spellcasting**: `KnownCantrips PreparedSpells`, `L1Slots … L9Slots`,
  `L1SlotsUsed … L9SlotsUsed`
- **Languages** (counters, Part II — positive = known): `LangCommon
  LangCommonSign LangDraconic LangDwarvish LangElvish LangGiant
  LangGnomish LangGoblin LangHalfling LangOrc` (the standard table;
  rare languages join as cards need them). The stats page lists the
  positives in one Languages row; creation's Choose-2 and any
  language-granting card set them through `^SetStat` deltas

## The size budget

A card's payload (name, description, metadata, code) is compressed onto
its tag: **~870 bytes usable on the default sticker**, ~3.4KB on the
large-format card. Prose compresses to roughly 60–75%; description and
code share the budget.

- The description dominates. Trim flavor before mechanics — the paper card
  carries the full text anyway.
- Lean on the stat namespace and the automatic machinery (concentration,
  spell-effect rows) instead of restating them.
- Check drafts with the write-station tool's `--check` mode — it reports
  packed size against both budgets, no hardware needed.
- Verbose random tables are the known budget-buster: outcomes go in the
  description; code just rolls.
