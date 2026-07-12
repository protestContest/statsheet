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
`:` dup, `_` drop, `\` swap, `;` rot, `.` call, `?` guard.

Stack signatures in this guide read `before -- after`, top of stack on the
right.

## Where state lives

Four places, in decreasing lifetime:

1. **Sheet stats** — the persistent, observable, saved namespace (Part V
   lists it). Anything a formula references or the player should see and
   correct. Write with `value "Name" ^Set`.
2. **Card-owned state** — a card's own persistent values: a feature's
   owned stats (toggles, counters, claims — global names, so prefix them:
   `ArcaneRecoveryUsed`) and an item's private state slots (instance-scoped:
   `"charges" ^State` / `value "charges" ^SetState`).
3. **Flow variables** — working memory for the duration of a flow:
   `value "Name" ^Let` writes, bare symbols read (variables-first),
   `default "Name" ^Var` reads with a fallback. Never saved, never
   observed; they die with the flow. This is how riders remember "I
   already applied this roll".
4. **Adjustments** — how a card modifies a stat it doesn't own.

**The delta convention** governs place 4, and it's the most important rule
in this guide: modify stats by *delta*, symmetrically, never absolutely.
`^Set` makes a stat's total equal your value by storing the difference in
its adjustment — the formula underneath is untouched — so:

```
apply:    AC 1 + "AC" ^Set
reverse:  AC 1 - "AC" ^Set
```

Deltas from any number of cards compose, remove in any order, and preserve
the player's own manual adjustments. An absolute write (`18 "AC" ^Set`)
composes with nothing and can't be undone without knowing what it
clobbered. (For rules that genuinely say "becomes N", see set-with-restore
in Part III — Items.)

---

# Part III — The card types

## Anatomy of a card

Every card carries a **name**, a **description** (the prose the player
reads — stored compressed, shown in detail views), kind-specific metadata,
and its code: **lifecycle expressions** and **hook registrations**.

Every kind has an **assignment** — the membership the player holds. Entering
assignment runs `onAdd` and leaving runs `onRemove`; a card's top-level
`hooks[]` array registers at `onAdd` and unregisters at `onRemove`:
*assigned means hooked*. The kinds then add their own narrower windows
(equip, prepare, …), each a pair of edges.

Two rules hold everywhere:

- **Symmetry.** Whatever an edge does, its opposite edge undoes: deltas
  reverse, hooks unregister, state restores. Every example below is a
  matched pair.
- **Scope behavior to its window.** Behavior for a narrower window
  registers there: `[code] "name" ^Hook` in the opening edge,
  `"name" ^Unhook` in the closing edge (it removes every callback of that
  name the card owns, so nothing leaks). Don't register a wide hook that
  checks a condition on every fire; the `^Equipped`/`^Attuned` predicates
  are for one-off decisions inside code that runs anyway.

While any of a card's code runs, that card is the **current entity** —
what `^State`/`^SetState`, `^Equipped`/`^Attuned`, and `^Hook`/`^Unhook`
resolve against.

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
holds any number of card definitions: the first is the physical card's
primary, and any that follow are its embedded companions.

Each definition begins with a **title line**: `=` in the first column, the
kind letter in the second — `S` spell, `F` feature, `I` item, `E` effect —
then the card's name (leading whitespace skipped):

```
=S Acid Splash
```

A **metadata block** follows: one `name: value` entry per line, in any
order. The names are the kind's metadata fields (the tables below), its
lifecycle edges (`onequip:`, `onprepare:`, …), hook names (`preroll:`,
`listattacks:`, …), `viewdef:`, and `state:` — whose value is a statlang
list expression of (name, initial-value) pairs declaring the card's
private state slots:

```
state: { "charges" 7 }
```

A value continues across multiple lines when the continuation lines are
indented by spaces:

```
onuse: "charges" ^State 1 < ["No charges" ^Alert 0] ?
  "charges" ^State 1 - "charges" ^SetState
  0
```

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
attrs: VS

You touch a willing creature who isn't wearing armor... (rules text)

=E Mage Armor
onadd: AC 3 + "AC" ^Set
onremove: AC 3 - "AC" ^Set

Protected by Mage Armor: base AC 13 + DEX modifier.
```

The effect shares the spell's name, which is what lets the cast's
ongoing-row machinery find it (Part III — Spells).

## Features

What the character permanently is: class features, feats, racial traits.
Granted once, revoked essentially never (retraining, mistakes).

| Field | Meaning |
|---|---|
| `viewDef` | optional widget row on the features page |
| `onActivate` | run when the player presses [A] on the row |
| `onAdd` / `onRemove` | grant/revoke edges |
| `hooks[]` | registered while granted |
| `stats[]` | owned stats: (name, initial constant) pairs |

**Grant**: owned stats are defined, the row is built, hooks register,
`onAdd` runs. **Revoke** unwinds all of it; a regrant starts fresh.

**Owned stats** are the feature's persistent state — toggles, counters,
claims — and they're real sheet stats: saved, observable, and correctable
on the stats page (the player's escape hatch when something misbehaves).
The names are global, so prefix them with the feature.

**The view** is a Statlang expression run once at row-build; widget traps
each pop arguments and push a view, and the views left on the stack become
the row. Value arguments are *binding quotes*, re-evaluated whenever the
row redraws — and the row watches the stats its expression references, so
it stays current no matter what changed them:

```
"Heroic Inspiration" ^Label ^Spacing [Inspiration] ^Check
"Portent" ^Label ^Spacing [Portent1 Portent1Used] ^Spent [Portent2 Portent2Used] ^Spent
```

**Activation** is the feature's verb. It can be a chooser (Scholar picking
its skill via `^Menu`), a full dialog (Arcane Recovery's slot recovery), or
a claim editor (Magic Initiate correcting a picked spell via `^PickSpell`).

The canonical feature shapes, each a hook plus an owned stat or two:

**Once per rest** — a used-toggle, an offer gated on it, a rest hook that
clears it:

```
stats:   MyFreeCastUsed = 0
hooks:   "castoffers"  → gate on  MyFreeCastUsed 1 <  … offer sets the toggle
         "longrest"    → 0 "MyFreeCastUsed" ^Set
```

**Roll rider** — a hook on the roll flow, gated on the roll's category
bits, offering a labeled button (Part IV, roll hooks, for the machinery).

**Claim feature** — owned stats holding spell ids, answered to the
prepared-spells collection, edited in `onActivate`. The claims make the
spells always-prepared without touching the player's list.

## Effects

Anything ongoing: conditions, active spells, temporary states. The churn
kind — added and removed all session, usually *by other cards*. A
definition is typically just name, description, `onAdd`/`onRemove`, and
`hooks[]`: no activation, no widgets. Many effects are pure reminders (the
row for an ongoing spell) and carry no code at all.

**Instances are (name, version).** Version 0 is a **singleton**: re-adding
replaces, so adding Poisoned twice is one Poisoned. Effects that can
coexist derive their version from their source — two castings of Bless
from different casters are two instances, correctly, and when one caster's
concentration breaks the other survives. The benefit still applies once
per roll: same-label offers collapse (Part IV).

**Lifecycle**: add registers hooks and runs `onAdd`; remove runs
`onRemove` and unregisters. An effect may remove itself from inside its
own hook — Concentration failing its save does — safely.

**The delta pair** is the classic effect body (Part II). Mage Armor:

```
onAdd:     AC 3 + "AC" ^Set
onRemove:  AC 3 - "AC" ^Set
```

**Roll-participation effects** offer rather than force: Bless's roll hook
offers "Bless"; its action adds the d4 and re-opens the roll. Condition
effects mostly offer disadvantage the same way — the player applies it
when the table says it applies.

**Concentration** is an app-installed singleton effect; authors interact
with it only through spell attributes (below) and the cleanup edge it
drives.

## Items

What the character carries. The window-rich kind:

| Field | Meaning |
|---|---|
| `flags` | `wearable` (1), `attunable` (2) |
| `viewDef` | optional widget row on the inventory line (a wand's pips) |
| `onAdd` / `onRemove` | possession edges |
| `onEquip` / `onUnequip` | worn window (wearables) |
| `onAttune` / `onUnattune` | attunement window (attunables) |
| `onUse` | offered as "Use"; **the return value signals consumption**: leave 1 to decrement quantity, 0 to keep |
| `hooks[]` | registered while possessed |
| `state[]` | private state: named instance-scoped slots |

**Private state** is the item's persistent memory: `"charges" ^State`
reads, `value "charges" ^SetState` writes, per instance. Stateless items
stack into one inventory entry by quantity; stateful items never stack —
each acquisition is its own entry with its own state (two wands, two
charge pools). State is saved with the inventory but invisible to the
stats page, so stateful items should offer their own correction
affordances where it matters.

**Scope to the right window.** Possession-wide behavior (a weapon's attack
offer) lives in the top-level hooks. Worn-only behavior lives in the equip
window; attunement-only in the attune window:

```
onEquip:    AC 2 + "AC" ^Set
            [ …stealth disadvantage offer… ] "preroll" ^Hook
onUnequip:  AC 2 - "AC" ^Set
            "preroll" ^Unhook
```

**A weapon** offers its attack while possessed. The offer's action builds
the attack record *at attack time* — stat references resolve at that
moment, so everything stays live — and hands it to the attack flow:

```
hooks:  "listattacks" →
    [ {"Dagger" {4 {1 20 FinesseAttackMod}} {8 {1 4 FinesseMod}} "Piercing"} ^Attack ]
    "Dagger"
    FinesseMod "1d4+%d Piercing" ^Format
```

(The record is `{name attackSpec damageSpec typeHash}`; spec format in
Part V. A versatile weapon answers two offers. Flat damage rides a
zero-dice group — `{8 {0 0 ModSTR 1 +}}` — so riders can still add dice.)

**A consumable** puts its behavior in `onUse` and returns 1. A spell
scroll is one line — a free cast through the normal machinery, so
concentration and every cast-consumer compose:

```
onUse:  "Fireball" 0 ^ExpendCast  1
```

**Charges** combine private state, a widget, and a recharge hook:

```
state:   charges = 7
viewDef: "Wand" ^Label ^Spacing [7 7 "charges" ^State -] ^Charges
onUse:   "charges" ^State 1 <  ["No charges" ^Alert 0] ?
         "charges" ^State 1 - "charges" ^SetState
         …the effect…  0
hooks:   "longrest" → "charges" ^State 6 ^Rand 1 + +  : 7 > [_ 7] ?  "charges" ^SetState
```

**Set-with-restore** handles "your Strength becomes 21" — absolute sets
don't compose (in the rules or the app), so stash and restore:

```
onEquip:   STR "oldstr" ^SetState   21 "STR" ^Set
onUnequip: "oldstr" ^State "STR" ^Set
```

## Spells

The spellbook. A spell record holds what code dispatches on; everything
else is prose in the description:

| Field | Meaning |
|---|---|
| `level` | 0 for cantrips |
| `school` | interned string ("Divination") |
| `time`, `range`, `duration` | interned display strings |
| `attrs` | bitmask: Verbal 1, Somatic 2, **Concentration 4, Ritual 8** |
| `onAdd` / `onRemove` | learn/forget edges |
| `onPrepare` / `onUnprepare` | prepared-window edges |
| `onUnconcentrate` | cleanup when this spell's concentration ends |
| `onUse` | the cast's behavior, run by every cast path: `<level> onUse` |
| `hooks[]` | registered while learned |

V and S are informational. **Concentration and Ritual are mechanical**:
the Concentration bit gets tracking installed automatically on cast, and
the Ritual bit is what ritual-casting features look for. Material
components are omitted by design.

**Most spells are data plus one convention.** The description carries the
rules; the cast flow carries the bookkeeping; concentration tracking is
automatic. The convention an author supplies: **a spell with a duration
should add an effect** on cast, so the ongoing state is visible and
removable on the effects page. Beyond that, author code only for spells
that *do* something in the app:

**An attack spell** brackets its attack offer in the prepared window, and
its action casts first (paying the slot), then attacks:

```
onPrepare:   [ "Fire Bolt" ^Cast : 0 < [_] ?  _
               {"Fire Bolt" {4 {1 20 SpellAttackMod}} {8 {CantripBonus 10 0}} "Fire"} ^Attack ]
             "listattacks" ^Hook
             …offer label/description…
onUnprepare: "listattacks" ^Unhook
```

The prepared window fires only on real transitions — a spell prepared by
both the user list and a feature claim gets one window, no double-fire.

**A save-or-effect spell** tells and asks rather than rolling the target's
save: `^Alert` the DC with live values, roll the damage as a
damage-category roll so riders apply. Judged rolls (a DC'd `^Roll`
returning the player's verdict) are for saves *this character* makes.

**A spell with a duration** pairs with an effect card, typically embedded
on the same physical card: the cast adds it with `^AddSpellEffect`, which
uses an effect def matching the spell's name when one exists (that
effect's `onadd`/`onremove` carry the mechanics) or a generic
"Spell (Name)" reminder row otherwise. This is the recommendation, not
something the cast flow does for you.

Concentration spells follow the same convention, plus a sync pattern: the
cast leaves *two* rows — the automatic Concentration instance and the
spell's own effect — and each removes the other, so dropping either from
the effects page keeps the state honest. **`onunconcentrate`** fires when
this spell's concentration ends (failed save, replacement cast, long
rest, the effects page) and removes what the cast added; the effect's
`onremove` removes Concentration in turn. Removal of an absent effect is
a no-op, so the mutual references converge instead of looping. Hold
Person, in full:

```
=S Hold Person
level: 2
school: Enchantment
time: Action
range: 60 feet
duration: Concentration, up to 1 minute
attrs: VSC
onuse: _ "Hold Person" ^AddSpellEffect
onunconcentrate: "Hold Person" ^RemoveEffect

(rules text)

=E Hold Person
onremove: "Concentration" ^RemoveEffect

Target is Paralyzed; repeats the WIS save at the end of each of its turns.
```

A spell whose cast adds several effects unwinds them all in
`onunconcentrate` — cleanup lives with the spell, not a name-matching
rule.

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

**"preroll"** — `spec results -- action label` or `spec results -- 0`
Before the dialog shows. Mutate the roll in place (write slots, add
groups, set mode bits) and/or offer an alternative-action button. Results
are all zero here.

**"postroll"** — `spec results -- action label` or `spec results -- 0`
After dice land. Modify results and/or offer follow-up buttons. Read the
total with `^RollTotal`.

**Actions** (both hooks) — `spec results --`
An action runs over the still-open dialog. To cancel, return. To proceed:
mutate the roll, `^DismissModal`, then continue with one of the three
continuations —

- `^Roll` **starts** a roll: fresh flow, preroll fires, edit state shows.
- `^Reopen` **reshapes** one: back to the edit state, results rezeroed,
  preroll offers re-collected (so other cards stack), identity kept.
- `^Reroll` **finishes** one: every zero slot rolls, nonzero slots keep,
  no preroll, postroll re-fires on the new results.

Gate once-per-roll behavior with a flow variable — the variable dies with
the flow, so "per roll" falls out:

```
preroll:  0 "BlessApplied" ^Var 1 < [ [action] "Bless" ] ?  0
action:   1 "BlessApplied" ^Let  spec results 1 4 0 ^AddGroup  ^DismissModal  ^Reopen
```

The composition idioms, spelled out once:

- **Bless** (add a die): `^AddGroup`, `^Reopen`.
- **Portent** (force the test die): `^SetAdv ^SetDisadv` (one test slot
  from any mode), write the foretold value into slot 0 with `!`,
  `^DismissModal`, `^Reroll` — other dice still roll; the nonzero slot is
  protected.
- **Heroic Inspiration** (reroll a die): `results ^PickDie`, zero the
  chosen slot, `^DismissModal`, `^Reroll`.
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
own consumption, then `^Attack`; or returns to cancel. Weapons answer from
possession; attack spells from the prepared window.

Inside the flow the record's name hash sits in the `CurAttack` flow
variable, for riders that only apply to certain attacks.

## The spellcasting flow

**"preparedspells"** — `-- ids`
Collecting the prepared set (cached; recollected when anything relevant
changes). Answer with a list of spell ids. Claim features answer from
their claim stats; answers are "locked": always prepared, exempt from the
maximums.

**"castoffers"** — `spellId -- offers` or `spellId -- 0`
The player chose a spell to cast. Answer with a list of (action, label)
pairs — your ways of casting it. One total offer runs directly; several
menu; none dims the spell. **Each action performs its own expenditure**,
ending in `^ExpendCast` — consumption stays with the offerer. Spellcasting
answers with slot levels via `^SlotOffers`; free-cast features add a
gated offer.

**"spellcast"** — `spellId slotLevel --`
A cast happened; the slot is already paid (0 = no slot: cantrip, ritual,
free cast). The bookkeeping hook: concentration installs here, ongoing
rows appear here, cast-watching features react here.

## The damage flow

**"predamage"** — `amount type --`
Damage is recorded but not yet applied. The amount is in the `Damage` flow
variable; adjust it there. `type` is a string hash of the damage type (or
"None"). The first matching resistance sets the `Resisted` flow variable
and later ones see it — one resistance per event, per the rules
(`Vulnerable` likewise). Fire resistance, in full:

```
\ _ "Fire" = 0 "Resisted" ^Var 1 < & [1 "Resisted" ^Let  Damage 2 / "Damage" ^Let] ?
```

**"damage"** — `amount --`
Hit points have changed (temp HP absorbed first; amount is the full damage
taken). Concentration's save lives here. Healing fires no hook.

## The rest flows

**"shortrest"** — `-- action label` or `-- 0`
Offers collect into a menu the player may run any of.

**"longrest"** — `--`
No inputs, no outputs: recharge. Used-toggles clear, foretold dice reroll,
overnight effects remove themselves. Slot restoration belongs to
Spellcasting — don't touch the slot stats.

---

# Part V — Reference

## Roll specs

A roll is `{type {num die mod} …}`: the type, then dice groups. `spec 0 @`
reads the type; groups start at index 1. A group's num may be 0 — a flat,
modifier-only contribution — and sign lives in num, so a negative flat is
a negative mod. The **results list** parallels the spec — one slot per die,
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

Category bits all clear = generic roll. "Any d20 test" is `type 0x47 &`.

## Traps

Signatures: `<args> ^Name -- results`. The "flow" column says where the
trap is legal or typical: **any** (any card code), **roll** (roll-flow
callbacks and actions), **view** (widget expressions), **action** (an
offer's action).

### Core

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^Alert` | `values… fmt --` | any | format and show a message |
| `^Format` | `values… fmt -- addr` | any | build a display string; `%d` number, `%s` string-hash. Pushes an address for display-taking params; the context owns the memory |
| `^Set` | `value name --` | any | write a stat; the difference lands in the adjustment (Part II) |
| `^Let` | `value name --` | any | create/update a flow variable |
| `^Var` | `default name -- value` | any | read a variable, defaulting when unset |
| `^Hook` | `[code] name --` | lifecycle | register a callback owned by the current entity |
| `^Unhook` | `name --` | lifecycle | remove every callback of that name the entity owns |
| `^Rand` | `n -- roll` | any | uniform 1..n |
| `^Menu` | `labels -- index` | any | chooser over label hashes; -1 on dismiss |
| `^DismissModal` | `--` | action | dismiss the modal this code runs over, before a continuation |

### Rolls

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^Roll` | `spec results dc title info -- verdict/total` | any | start a roll flow. dc 0: returns the total (-1 dismissed). dc >0: judged, returns the player's verdict 1/0/-1. title: string hash (0 = "Roll"); info: display address or 0 — why this dialog appeared |
| `^Reroll` | `spec results --` | action | finish: roll zero slots, keep the rest, no preroll |
| `^Reopen` | `spec results --` | action | reshape: edit state, results rezeroed, preroll re-collected |
| `^AddGroup` | `spec results num die mod --` | roll | append a group and its zero slots (peeks the lists) |
| `^SetAdv` / `^SetDisadv` | `spec results --` | roll | OR the mode bit; test slot inserted/removed as needed |
| `^SetCrit` | `spec results --` | roll | OR the crit bit; pool groups gain their doubled slots |
| `^PickDie` | `results -- slot` | action | the results grid as a picker; -1 on dismiss; zero slots skipped |
| `^RollTotal` | `spec results -- spec results total` | roll | total the way the dialog computes it (kept die, signs, mods) |
| `^Attack` | `{name attackSpec damageSpec typeHash} --` | action | run the attack flow: attack roll with Hit/Miss verdict, then damage with crit carried. Parks the name in `CurAttack` |
| `^Damage` | `amount --` | any | apply damage through the standard path (temp HP, "damage" hook) |
| `^Heal` | `amount --` | any | heal respecting max HP and temp-HP ordering |

### Effects

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^AddEffect` | `version name --` | any | add an instance (version 0 = singleton, idempotent) |
| `^RemoveEffect` | `name --` | any | remove every instance of the name; no-op when none |
| `^Concentrate` | `spellId --` | any | drop any concentration (firing its spell's cleanup), start concentrating on this spell. Automatic for Concentration-attr casts |
| `^AddSpellEffect` | `spellId --` | any | the ongoing-spell row: a matching effect def wins; else a generic labeled row. No-op for instantaneous; concentration spells never reach it |
| `^SpellDuration` | `-- view` | view | label of the building effect's spell duration |

### Spells

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^Cast` | `spellId -- level` | action | run the cast-offers collection mid-flow; pushes the level cast (0 free), -1 on cancel |
| `^CastSpell` | `--` | any | open the Cast Spell picker |
| `^CastLevel` | `level --` | any | the picker pinned to a slot level |
| `^PrepareSpell` | `--` | any | the Prepare Spell flow |
| `^SwapSpell` | `--` | any | single-swap prepare flow |
| `^PreparedList` | `-- ids` | hook | the user-edited prepared list |
| `^SlotOffers` | `spellId action -- offers` | hook | an offer per castable slot level; the action quote serves each, with the slot level as its data |
| `^ExpendCast` | `spellId level --` | action | expend the slot (0 expends nothing) and cast — fires "spellcast" |
| `^SpellAttrs` | `spellId -- attrs` | any | the record's attribute bits |
| `^SpellSchool` | `spellId -- school` | any | the record's school hash |
| `^SpellKnown` | `spellId -- 0/1` | any | in the character's book? |
| `^PickSpell` | `-- spellId` | any | choose from the book; 0 on cancel |
| `^PickSlots` | `rows budget info -- counts confirmed` | any | the slot-recovery dialog; rows is a flat list of (label, total, used, cost); counts parallels it; apply with `^Set` |

### The current entity

| Trap | Signature | Flow | Notes |
|---|---|---|---|
| `^State` | `name -- value` | any | read a private state slot |
| `^SetState` | `value name --` | any | write one (bound rows repaint) |
| `^Equipped` | `-- 0/1` | any | worn? For one-off checks — scope whole behaviors with windows (Part III) |
| `^Attuned` | `-- 0/1` | any | attuned? Same guidance |
| `^ToggleFlags` | `flags --` | activate | inline selection over the row's Spent widgets; [A] toggles the paired stat, [B] ends |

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
- **Attack/spell math**: `MeleeAttackMod RangeAttackMod FinesseMod
  FinesseAttackMod SpellAttackMod SpellSaveDC CantripBonus`
- **Abilities**: `STR DEX CON INT WIS CHA`, modifiers `ModSTR … ModCHA`,
  saves `SaveSTR … SaveCHA`
- **Skills**: `Acrobatics … Survival`, each with `<Skill>Prof` and
  `<Skill>Exp` flags folded into its formula
- **Spellcasting**: `PreparedCantrips PreparedSpells`, `L1Slots … L9Slots`,
  `L1SlotsUsed … L9SlotsUsed`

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
