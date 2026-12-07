# App Model

The game model: what the app does, its flows, and how cards plug into them. The exact
formats (keys, hooks, traps, data structures) are in `card authoring.md` Part II; the
platform and UI are in `design.md`.

## Purpose

The app does three things:

1. **Stat reference.** When the DM asks "what's your spell save DC?", the player
   looks at the app instead of a paper sheet. Anything the player needs to track
   must be representable in the app.
2. **Flows.** The game consists of a small number of mechanical interactions:
   saving throws, casting spells, making attacks, long rests, and so on. The app
   supports every flow the Player's Handbook (2024) defines.
3. **Extensible components (cards).** Items, spells, features and effects can
   modify stats and flows in any way the Handbook does.

Two principles hold everywhere:

- **Automate and remind.** The app makes the right decision automatically where it
  can, and keeps the player from forgetting anything that applies.
- **Everything is editable, and the player judges.** The DM can say "that hits
  anyway" or "I'll give you advantage" at any time. So the player can edit a roll's
  parameters, and the app *asks* whether something succeeds instead of assuming it.

Every flow is designed from the scene at the table. A player meets a rule either
**instructed** ("make a DEX save", "take 14 fire": the flow they open must surface
everything that applies) or **looking for options** ("does a 14 hit you?", "your turn":
one place gathers them, which the player may skip). A prompt costs a press, so it must
usually matter when it appears; what costs nothing (an automatic change, a line in the
dialog already open, a list entry) comes first.

## Mechanical overview

- **Stats:** every number, as formulas plus adjustments.
- **Cards:** definitions, plus *instances* the character holds (features, effects,
  items, spells). Instances have state and can create other instances; removing one
  removes what it created.
- **Flows:** everything that happens is one of four shapes:
  - **roll:** dice, plus things that modify them;
  - **negotiation:** a proposed change others can modify or block (casting, taking
    damage, gaining a condition);
  - **choose:** gather options, then the player picks one;
  - **lifecycle:** gaining or losing a card.
- **Cards plug into flows** by reacting at their steps, offering options, or starting
  a flow themselves.
- **Context:** every flow runs in a context (where this came from, under what
  circumstances), including Self, the instance whose code is running.

## Instances

Every assigned card (feature, effect, item, spell) is an instance. Kinds differ only in
policy and in which windows they have (equip, attune, prepare).

- **Every card can declare every hook.** Any kind can carry `onuse`, the offer
  attributes (`action.list`, `bonusaction.list`, `attack.list`), roll hooks, damage hooks,
  turn events, `cast.after`, `effect.before`, and so on.
- **Instance policy.** A card declares what happens when it's added while an
  instance with the same name already exists:
  - `unique` (default): one instance per name. Adding it again ends the old one
    (`onremove`, its dependents) and adds the new one, whatever the variant: a new
    Concentration ends one on another spell, Cover (Half) replaces Cover
    (Three-Quarters), a recast Armor of Agathys or Aid starts over.
  - `many`: every add is a new instance. Anything several sources can impose is
    `many`: conditions (Incapacitated from Paralyzed and from Stunned), Bless from two
    casters, Resistance (Fire) next to (Cold), Glyph of Warding, Arcane Lock, Bane
    from two casters. Exhaustion is one `unique` instance holding its level.

  **Items take no policy:** they stack by their state (see "Items stack" below).

  **Only the oldest instance of a (name, variant) group reacts to the rules hooks**
  (rolls, damage, casting, the lists): the rest are inert until it goes. So two Bless
  casters add one d4. **Time-based hooks run for every instance** (`turn.start`,
  `turn.end`, `combat.start`, `combat.end`, the rests' `.start` and `.end`), like
  lifecycle code, so two Banes from two casters each count down their own minute, and
  removing one leaves the other. A reminder there is a `^Remind`, shown once per card
  per firing. `name ^HasEffect` returns the instance
  count.

  **The Effects page stacks a (name, variant) group into one row with a count**
  ("Exhaustion x3"). Removing from the row removes one instance. A row's right side
  is the card's `viewdef`, else its pools, else its `duration` ("1 hr"; the generic
  "Spell (X)" row shows its spell's).
- **Some cards have variants.** One Resistance card covers every damage type:
  `"Fire" "Resistance" ^AddEffect` adds the Fire variant, shown as "Resistance
  (Fire)", and its hook reads the variant (`damage.before: _ ^Variant ^Resist 0`). The
  variant 0 means all damage. Immunity and Vulnerability work the same way. A card
  can also carry a preselected variant (`variant:`), from its `variants:` list.

The card format is specified in "Card format".

## Context

A **context** is a set of named fields with a parent. It answers "where did this come
from, and under what circumstances?" the same way everywhere.

- **Flows open contexts.** A cast opens one holding the spell and cast level; a roll
  inside it opens a child holding the roll's kind, ability, skill, DC and so on. An
  attack's damage roll is a child of the attack's context.
- **Lookup walks up the parents.** A damage roll inside a cast sees its own fields
  and the spell's.
- **`^Context` is always the current execution context:** the frame the engine is
  running, chained to whatever flow is open. `key ^Context` → value, or 0 if unset.
- **Self.** When the engine runs code on behalf of an instance (a hook, an offer's
  action, a lifecycle edge, a Use, a turn event), it opens a frame with **Self =
  that instance**. `^Self` reads it. Everything that needs the current instance
  or an owner derives from Self:
  - `^GetState`, `^SetState`, `^Variant`, `^Equipped`, `^Attuned` and the pool verbs act
    on Self;
  - grants and `^AddDependent` stamp Source = Self, and `^AddDice` stamps the
    group's source = Self. One engine flow overrides a new instance's Source:
    Resolve of a concentration spell uses the Concentration instance for instances
    whose Source would be the spell;
  - an offer's owner is the Self of the hook that answered, recorded by the engine;
  - a roll's initiator is Self when the roll opens.

**Saving a context is the card's job.** Instances don't snapshot anything
automatically. A card that needs creation-time facts saves them itself:
- **`^CaptureContext`** returns the **enclosing cast's** scalar fields (Spell,
  CastLevel, Ability, Source), never a roll's or an attack's: a smite cast inside a weapon
  damage roll must not make its later damage look like a weapon hit. It returns a
  list `{key value …}` for a plain slot: `onadd: ^CaptureContext "origin" ^SetState`.
- **`context quote ^WithContext`** pushes the saved frame onto the current chain
  and runs the quote. A roll the quote opens is innermost, so lookups find the
  roll's own fields first, then the saved frame, then the running flow.
  Cloudkill's turn damage: `"origin" ^GetState [ … ^DamageRoll ] ^WithContext`, so Elemental
  Adept sees Spell = Cloudkill at its cast level.
- **Or copy a single field into plain state:** Magic Weapon does
  `"CastLevel" ^Context "level" ^SetState` in `onadd` and reads its own state later.
- An effect added by hand captured nothing, as it should.

**A spell hands its effect what it asked.** The spell asks; the effect never does
(`onadd` stays silent for every card). The spell passes one choice as the variant
and anything else as fields on its cast frame, with `value key ^SetContext`. The
effect's `onadd` runs inside the cast, reads them with `^Context` and copies them
into its own state, since its later hooks run outside the cast:

```
=S Elemental Weapon
onuse: _ "Elemental Weapon: damage type" {"Acid" "Cold" "Fire" "Lightning" "Thunder"} ^Menu : 0 < [ _ ] ?
  0 ^PickAttack : 0 = [ _ _ ] ? 1 @ "weapon" ^SetContext
  {"Acid" "Cold" "Fire" "Lightning" "Thunder"} \ @ "Elemental Weapon" ^AddDependent

=E Elemental Weapon
state: { weapon: 0, bonus: 1 }
onadd: "weapon" ^Context "weapon" ^SetState
  "CastLevel" ^Context 1 - 2 / 1 ^Max "bonus" ^SetState
```

An effect added by hand has no cast around it: the fields read 0, and its state keeps
the card's defaults (weapon 0 = any weapon).

**Rules**, so it doesn't become an open variable namespace:
- **Fixed keys.** The vocabulary the flows set is defined, like the shared questions:
  Kind, Skill, Ability, Attack, Weapon, DamageType, DC, Target, Spell, CastLevel,
  Stored, Source, Rest, HealSource, Combat, the question keys, and so on.
- **Cards write little.** Flows set fields when they open. Cards write only **marks**
  (set-only flags: `key ^SetApplied`, read with `key ^Applied`), **question
  answers**, and **a spell's own fields** for the effects it adds (`value key
  ^SetContext`: only on the innermost cast's frame, never a flow's key; they end with
  the cast and aren't captured). They replay frames the engine built (`^WithContext`).
- **Captured contexts hold scalar values only,** so they can be saved.

## Flow inventory

Every player-facing mechanical interaction in the 2024 PHB, grouped by where the
rules define it.

| Group | Flows | Status |
|---|---|---|
| D20 tests | ability check (skill, tool, plain, initiative), saving throw, death save | Rolls: specified below |
| Combat | combat mode, taking a turn, attack, reactions, Grapple/Shove, Opportunity Attack, Dodge, Hide, the other standard actions, cover | Specified below |
| Damage and healing | take damage, Concentration save, heal, temporary HP, death saves, stabilize, instant death | Specified below |
| Spellcasting | cast, ritual, scroll, prepare, learn, recover slots, Ready | Specified below |
| Resting | short rest, long rest, Exhaustion | Specified below |
| Equipment | armor, weapons, attunement, using magic items, gold | Specified below |
| Conditions and effects | gaining or ending an effect, the 15 conditions, immunity | Specified below |
| Character building | creation, level up, feats, the Features page | Specified below |

## The roll flow

### Roll kinds

The mechanics split two ways: **tests** (a d20 plus modifiers, judged pass/fail) and
**pools** (dice whose results the caller interprets). Each roll also has a **kind**,
which riders use to decide whether they apply.

| Kind | Mechanics | The app knows | Riders that use it |
|---|---|---|---|
| **Check** | test | ability; skill or tool (or none: a plain ability check); whether it's initiative | Exhaustion, Poisoned, Enhance Ability, Pass without Trace, Skulker |
| **Save** | test | ability; DC; initiator (e.g. Concentration) | Bless, Gnomish Cunning, War Caster, Restrained |
| **Attack** | test | attack name; melee or ranged; weapon, spell or unarmed; the weapon and its properties; ability used | Bless, Poisoned, Magic Weapon, Tavern Brawler |
| **Damage** | pool | damage type per group; crit; the attack it follows; spell, cast level, cantrip or not | Elemental Adept, Empowered Evocation, Overchannel, Piercer |
| **Heal** | pool | source (spell, item, Hit Die, feat); target | Beacon of Hope, Healer, Chef, Durable |
| **DeathSave** | test | the tallies so far (the `DeathPasses` and `DeathFails` stats) | Durable, Bless |
| **Generic** | pool | the initiator only | — |

### The roll

A roll is a record. The caller builds it and the roll flow owns it while it's open.

- **Context:** the roll opens a context (see "Context") as a child of whatever is
  running: a cast, an attack, a replayed context. It holds the kind, the
  kind-specific fields (table above), the initiating card and the DC. Lookups reach
  the parents, so a damage roll inside a cast sees Spell and CastLevel.
- **Display:** title and info line.
- **Dice groups:** `(num, die, mod, source, damage type)`. A negative `num`
  subtracts (Bane, Mind Sliver). A group with `num` 0 is a flat modifier (Unarmed
  Strike's 1 + STR).
- **Damage types are per group.** A damage roll can mix them: True Strike's Radiant
  die on a weapon hit, Searing Smite's Fire dice on a melee hit. The roll itself has
  no type; riders read a die's (`"type" ^DieInfo`): "this roll deals Piercing" is
  `^Dice [ "type" ^DieInfo "Piercing" = ] ^Filter # 0 >`. A spell dealing several
  types (Ice Storm, Flame Strike) opens one roll with a group per type
  (`^DamageRolls`).
- **Flags:** Advantage, Disadvantage, Crit. Flags only decide how many of which dice
  get rolled:
  - Advantage or Disadvantage (but not both) adds a second d20 to a test;
  - Crit doubles every damage die, rider dice included.
- **Dice:** derived from the groups and flags. Each die has a size, its group (with
  the group's source and type), a value (0 = unrolled), a **fresh** bit and a test bit
  (a test d20).
- **Interpret quote:** supplied by the caller, `-- value suggestion` (the builders
  `^SaveRoll`, `^DamageRoll`, `^HealRoll`, `^SpellAttack` supply the standard ones). It turns the
  dice into the value the dialog shows, and suggests a verdict (pass, fail or none).

A roll's results are just the individual die values. How they're interpreted (summed,
keep highest, matched against a table) is up to the caller.

**The check menu** lists the six abilities (plain checks: ability modifier, no
proficiency) alongside the skills.

**Tool checks** have no menu: you can only make one with the tool in hand, so it's
the tool item's Use. The check uses the ability named on the tool's card, plus PB if
the character is proficient. Tool proficiency is the **character's** (a `Tool` row of
the proficiency set, by the tool's or its variant's name), set by backgrounds and feats,
never a flag on the item: you can be proficient without owning the tool. Use offers the card's Utilize entries as a menu, so the
roll opens with its DC set ("Write text with flourishes, DC 15").

### Phases and hooks

| Phase | What happens | Hook |
|---|---|---|
| **1. Open** | The caller builds the roll. Heal settles its target. | — |
| **2. Setup** | Automatic modifications, **once**; reminders; shared questions. | `roll.before` |
| **3. Edit** | The player edits parameters and picks an action ("Roll" or an offer). | `roll.actions` |
| **4. Roll** | Every unrolled die is rolled and marked fresh. Dice from earlier steps lose their fresh bit. | — |
| **5. Fix-up** | Automatic modifications on fresh dice. Runs after **every** roll step. | `roll.after` |
| **6. Result** | The interpret quote runs; the player picks a verdict or an offer. An offer that rolls dice goes back to phase 4. | `roll.actions`; `roll.verdict` once a verdict is picked |
| **7. Close** | The roll returns to the caller. | — |

**`roll.before`** runs once, when the roll opens:
- applies automatic modifications: Bless's d4, Exhaustion's −2, Adv/Disadv from
  conditions;
- adds rules to read to the info line under the title (`^RollNote`: "Topple: DC 13
  CON save"); a roll's buttons are only things to press;
- shows reminders, and can end the roll right there. For example: "You're Paralyzed:
  STR and DEX saves fail automatically. [Roll anyway] [Fail]". Reminders run before
  anything is spent;
- asks shared questions (below).

**`roll.actions`** is **pure**: it returns a list of offers (see "Offers") and changes
nothing.
The dialog collects it again after every change, so offers that are used up or no
longer apply disappear. Each offer gates on the state of the dice it would touch, not
on a before/after phase:
- Portent replaces a d20 that is **unrolled**;
- Lucky applies to a d20 that has been **rolled**.

Same-label offers collapse to one button.

**One button per card.** A card answers `roll.actions` with at most one offer; if it
has several options, its action opens a menu of them. Portent offers a single
"Portent" button whose menu lists both foretold dice; a used one reads 0 and alerts
when picked. This
keeps the dialog's button row short.

**`roll.after`** runs after every roll step and acts only on **fresh** dice:
- **Setting a die to a fixed value** is safe to run again. Elemental Adept turns a
  fresh 1 into a 2.
- **Rerolling uses a private reroll**, `size ^Rand`, then sets the value. The die
  doesn't become fresh again, so a 1 that must be kept isn't touched on later passes.
  Halfling Luck rerolls a fresh 1 on the d20.

**`roll.verdict`** runs once the player picks a verdict (Pass or Fail, Hit or Miss,
a reminder's [Fail] too), in the roll's context, with the verdict: rules that apply on
a pass, a fail, a hit or a miss. Circle of Power reminds "a save for half damage takes
none" on a passed save against magic; the Light property's card notes the Light weapon
that hit or missed; Graze deals its damage on a miss. It doesn't run when the roll is
dismissed or ends with OK.

### The dialog

- **Some die is unrolled:** parameters are editable, and the primary button is
  **Roll**. The player can add and remove groups, and pick a group's damage type
  from a menu.
- **All dice are rolled:** parameters are locked, and the primary buttons are the
  verdicts:
  - checks and saves: Pass / Fail. Every check and save has a DC, whether or not the
    app knows it: the DM rules and the player presses. A known DC (Concentration's,
    a tool's, a scroll's) shows in the info line and pre-selects the likely verdict;
    without one, the total against DC 10 pre-selects;
  - attacks: Hit / Miss;
  - death saves: Pass / Fail;
  - initiative and pools (damage, heal, generic): OK.

  The interpret quote's suggestion is pre-selected, and the player can always pick
  the other one. [B] dismisses the roll at any point: the table may disregard it.
- **Editing after some dice have values** reconciles them:
  - dice that still exist at the same size keep their values;
  - new dice are unrolled;
  - dice that no longer exist are dropped;
  - a group whose die size changed has its dice unrolled.

  Kept dice aren't fresh, and `roll.before` doesn't run again.
- **[Select]** on a group or offer opens the source card's detail, read-only. The
  detail has no Cast or Use action, so nothing unrelated starts from inside a roll;
  nested rolls and casts only come from offer actions. [Select] on a flag's checkbox
  lists who set it ("Set by: Dodging"), whatever the player has ticked since.

### Actions

An offer's action changes the roll through a small set of verbs. Names are
provisional.

| Verb | Effect | Used by |
|---|---|---|
| `num die mod type ^AddDice` | add a group (type 0 for none), with Self as its source | Bless, Bardic Inspiration, Boon of Fate, smites |
| `die value ^SetDie` | set a die's value | Portent, Elemental Adept, Overchannel, typing in physical dice |
| `die ^UnrollDie` | set a die back to unrolled | Heroic Inspiration, Savage Attacker |
| `flag ^SetFlag` | set Advantage, Disadvantage or Crit (set-only) | Lucky |
| `^RollDice` | roll every unrolled die (phase 4) | the Roll button; Lucky after adding its d20 |
| `verdict ^EndRoll` | close the roll with a verdict, from any roll hook or offer | Boon of Combat Prowess, Mage Slayer's Guarded Mind, a reminder's [Fail] |
| `text ^RollNote` | add a rule to read to the info line (from `roll.before`) | Topple's save, Alert's Initiative swap |
| `ability dc ^SaveNote` | before a damage roll: its info line asks for the target's save | Fireball |
| `filter ^PickDie` | the player picks a rolled die; a filter quote dims the rest | Heroic Inspiration |

**Readers** (usable in any hook or action):
- the dice: `^Dice` (every die), `die field ^DieInfo` (value, size, fresh, group,
  source, type, test), `^TestDice` (the test d20s);
- the flags (`^HasFlag`);
- the roll's context, through `key ^Context`: Kind, Ability, Skill, Attack, Weapon,
  Spell, CastLevel, DC, question answers, and so on;
- the interpreted value.

**Once-per-roll offers** (Vampiric Touch's Drain) use marks on the roll's context:
`key ^SetApplied` in the action, `key ^Applied` in the offer's gate. Nothing else in
the roll flow needs marks.

**Nested rolls, and the rule for them.** An action may open a new roll; it stacks on
top of the current one and returns to it. That's only for a **separate test** the
rules call for (the Gulthias Staff's WIS save after Vampiric Strike). Anything that
**changes this roll's outcome** (a reroll, extra dice, a replaced die, Advantage after
the fact) uses the roll verbs on the current roll, never a new roll.
- Verbs and readers act on the innermost open roll.
- A small depth cap refuses (with an alert) past a few levels, so a card bug can't
  recurse forever.
- Private rerolls (`^Rand`) still cover a single die, and `^SpellAttack` returning
  hit, miss or crit lets `onuse` start follow-up attacks itself (Chromatic Orb's
  leap).

**Actions may cast.** A cast isn't a roll, so an offer's action can run the cast
pipeline. The cast is a child of the roll's context, so a smite's `onuse` adds its
dice to this roll (see "Spellcasting").

### Shared questions

Some rules depend on facts only the table knows: what a save is against, or whether
a check relies on sight. Those are **shared questions**:
- asked the first time any card in the roll, or in the damage you're taking, needs one
  (for a roll, in `roll.before`, before the dialog opens);
- remembered for the rest of the roll or damage, so the player answers once;
- answered from a fixed set (no free text).

A question is shared only if two or more cards ask it, or if an automatic rider
depends on it. A rule only one card cares about stays that card's own `^Confirm` or
offer button.

| Question | Roll kind | Answers | Cards that ask it |
|---|---|---|---|
| **Target** | Heal | You, Other, You + others | every heal (skipped when the caller already knows) |
| **Relies on** | Check | Sight, Hearing, Both, Neither | Blinded, Deafened |
| **Source** | Save | Spell, Other magic, Nonmagical | Spell Resistance, Circle of Power |
| **Condition** (imposed or ended) | Save | None, or one of the 15 conditions | set by callers that know it (a repeat save, Concentration's 0); Dwarf, Elf, Halfling Brave, Antitoxin, Protection from Poison and Aura of Purity read it, and offer their benefit on the save when it isn't set, rather than asking on every save |
| **Damage type** | taking damage | None, or one of the 13 types (skipped when the caller already knows) | every typed Resistance, Immunity and Vulnerability; Heavy Armor Master; Shield |
| **Damage source** | taking damage | Spell, Other magic, Nonmagical | Spell Resistance, Aura of Warding |
| **Damage attack** | taking damage | Melee, Ranged, Not an attack | Heavy Armor Master, Fire Shield, Armor of Agathys |

Card-local confirms or offers instead of shared questions:
- **confirms:** Blanket / Bedroll (extreme cold?),
  Frightened (source in sight?), Grappled (attacking your grappler?);
- **offer buttons:** Truesight (against an illusion: Pass), Grappler, Mounted Combatant,
  Actor, gear like the Crowbar and Map,
  and riders on a creature you marked (Hex, Hunter's Mark).

Attack and damage rolls have no shared questions. Range, cover and visibility are
handled by the player ticking Adv/Disadv. The damage questions are about damage
you take: a spell attack is both a spell and an attack, so they're two questions.

**Heal always has a target.**
- The caller sets it when it already knows (Hit Dice heal you).
- Otherwise the roll asks before opening.
- **You** and **You + others** send the result through the healing pipeline (see
  "Healing"); **Other** only shows the total.
- Riders gate on it: Beacon of Hope only on healing you receive; Healer on healing
  you give either way.

### Another creature's save

The target rolls at the table, so the app asks and the player reports:

- **with damage** (Fireball), `^SaveNote` puts "Target: DEX save, DC 15" on the damage
  roll's info line, and the card then alerts what a failure and a success each do, with
  their numbers;
- **without** (Hold Person), `^TargetSave` asks in a dialog with Fail and Pass.

Both carry the offers of `save.actions`, for cards that change another creature's roll.
In the dialog an offer runs and the question stays.

### Return

A roll returns its **value** and **verdict** (pass, fail or none), or **dismissed**.

**Attack → damage:** after Hit, the caller opens the damage roll as a second roll. It
inherits the attack's context, and a crit carries over as the Crit flag. Nothing on
the sheet applies damage dealt: the total is read to the table.

### Worked examples

- **Bless:** `roll.before`, on attacks and saves (death saves included): `1 4 0 0 ^AddDice`. Automatic, because
  the rules text is mandatory.
- **Exhaustion:** `roll.before`, on every test: add −2 per level (its state) as a flat
  group. It runs once, so no marks are needed.
- **Paralyzed:** `roll.before`, on STR/DEX saves: the reminder with [Roll anyway] [Fail].
- **Portent:** `roll.actions`, while the test d20 is unrolled: one "Portent" button
  whose menu lists the two foretold dice ("14", "7"). Picking one sets the d20 to
  it, marks that die used, then calls `^RollDice` for the rest. With Advantage, both
  d20s are set.
  In `save.actions` (another creature's save), the same menu says what their d20
  becomes.
- **Heroic Inspiration:** `roll.actions`, once anything has been rolled: pick a die,
  unroll it, spend Inspiration. The dialog returns to "Roll", and Portent is offered
  again because the d20 is unrolled.
- **Lucky:** `roll.actions`, once the d20 has been rolled: spend a point, set
  Advantage (which adds an unrolled d20), then `^RollDice`.
- **Elemental Adept:** `roll.after`, on spell damage: each fresh die of the chosen
  type showing 1 is set to 2.
- **Halfling Luck:** `roll.after`, on tests: if a fresh d20 shows 1, reroll it
  privately and keep the result.

## Combat

Combat is mostly composition: nearly everything reuses the roll flow or adds an
effect. The rest is help with the **action economy**, and turn boundaries as
events.

### Combat mode

The character is either in combat or not.
- **Begin Combat** clears the turn state (Action, Bonus Action, reaction), rolls
  Initiative and enters combat mode; cards react through `combat.start` (Skulker,
  Alert).
- **End Combat** leaves it, clears the turn state, and fires `combat.end`, where
  combat-only states (Dodging, cover) remove themselves or offer to. A timed
  effect with under a minute left ends with it; a longer one keeps its time
  ("Durations").

### The Combat menu

| Entry | When |
|---|---|
| **Begin Combat** | not in combat: rolls Initiative, then shows the Combat page |
| **Attack** | always: the attack list |
| **Defend** | always: what applies when you're attacked (below) |
| **React** | always: the reactions |
| **End Combat** | in combat |

### The Combat page

In combat a **Combat page** sits between Features and Effects; it arrives showing as
combat begins, and as combat ends (its row or the menu's) it goes and the Effects page
shows. Under the header, the left is a **rail** like creation's:

- **between turns:** Start Turn, Defend, React, End Combat;
- **during a turn:** the turn's rows (below), checked as they're used.

The right shows **what the rail's selected row opens**, following the cursor: the
Action, Bonus Action or extra row's list, Defend's list (then Take Damage), React's.
[A] or [Right] moves into it and [B] or [Left] comes back; a pick that goes ahead
returns to the rail. Movement, Start Turn, End Turn and End Combat act on [A].

### Reactions

**React** lists the `reaction.list` offers from cards, spells whose casting time is a
Reaction (Shield, Counterspell, Feather Fall), and Opportunity Attack. In combat mode
one **reaction per round** is the `ReactionUsed` stat: React sets it, a card spending a
reaction from a hook spends it the same way (`"React" ^SpendTime`), and Start Turn
clears it. Spending it again asks first, with **Perform anyway**, since the player judges.

**Being attacked: Defend.** The DM asks "does a 14 hit you?" before any damage. The AC
on screen already includes every bonus (Shield of Faith, cover, a Shield already
cast). What else applies changes the attacker's roll or answers it, and Defend gathers
the choices in one optional place, titled with your AC, from `defend.list`, then
**Take Damage** for a hit. An always-on rule (Blur, Dodging) is on the Effects page,
never a row here:
- **choices that aren't reactions:** Lucky's Luck Point (Disadvantage on the attack),
  Mirror Image (roll for the duplicates; a duplicate hit means no damage at all);
- **defensive reactions:** Shield and Parry (alert the new AC), Illusory Self (the
  attack misses). They spend the reaction like any other, and stay in React too.

The player may skip Defend and use React or the Effects page directly. If the attack
misses, no damage flow starts. If it hits, the player takes the damage, and cards that
respond to it use the damage pipeline (below).

**Ready** adds the Readied Action effect, whose React entry takes the readied action
when its trigger comes, before your next turn. A readied spell has the same shape as
Contingency, paying now and resolving later, held with Concentration.

### Taking a turn

The Combat page's rail during your turn. It has fixed rows, plus rows that cards add
through `turn.rows` (below):

| Row | [A] does | Checked when |
|---|---|---|
| **Movement** | toggles; its detail is your current Speed ("30 ft", "0 ft" when you can't move; "30 ft, Fly 60") | the player checks it |
| **Action** | opens the action list beside the rail; its detail shows attacks left in an Attack action ("Attack 1/2") | a chosen action goes ahead; the player can also toggle it by hand |
| **Bonus Action** | opens the bonus-action list | same |
| **End Turn** | fires `turn.end`; the rail goes back to Start Turn | — |

- **Start Turn is how a turn starts.** It fires `turn.start`, resets the Action, Bonus Action and
  reaction, and refills `turn` pools. The app can't tell otherwise when your turn
  begins, so spending something already spent asks rather than refuses.
- **Between turns, an action asks "Start turn?"** (a cast, an item's Use or an attack
  begun on another page or the Combat menu). **Yes** starts the turn, and the player
  begins the action again: a busy start of turn may have changed their mind. **No** goes
  ahead untracked, but for a reaction. [B] cancels. React and Defend are for between
  turns, so they don't ask.
- **Turn state persists** while you're on other pages. Only End Turn resets it, so
  wandering off doesn't lose the turn.
- **Everything can be overridden.** The DM can grant an extra action, so every row
  can be toggled by hand.
- **An entry spends when it goes ahead,** like any checklist row: backing out of Magic,
  a cancelled cast or an empty Utilize spends nothing.
- **Any flow marks its cost, wherever it starts.** In combat mode, an attack (from
  the Combat menu or the turn), an Action-time spell (from the spellbook or the
  Magic action) or an item Use takes the Action (an item's `time` says otherwise: a
  potion is a Bonus Action); a Bonus Action spell takes the Bonus
  Action; a Reaction spell takes the reaction (the `ActionUsed`, `BonusActionUsed` and
  `ReactionUsed` stats, so cards can gate on them). An entry chosen from a list spends
  what that list spends, whatever it does (a Bonus Action offer that casts an
  Action spell spends the Bonus Action); a cast inside something that already paid
  (an entry, an item's Use) doesn't spend again. Spending an already-used one asks
  first: **Perform anyway** or Cancel. A card's own `^SpendTime` only says so.

**The Action list:**
- **Attack:** the attack list (below), the same as Combat → Attack. One Attack action
  holds `Attacks` attacks (1, or more with Extra Attack): the first spends the Action,
  the rest don't ask until they're used up.
- **Magic:** cast a spell whose casting time is an Action, or use a magic item (a
  `Magical` one, or one that takes attunement).
- **The standard actions:**
  - Dash, Disengage, Help: only marked as used;
  - Dodge: adds the Dodging effect;
  - Ready: adds the Readied Action effect and opens its Use at once (an action or a
    move, or a spell to cast now and hold); backing out of it backs out of Ready;
  - Hide: a Stealth check (Skill "Stealth", so Stealth riders and reminders apply), DC 15, adding Hidden on a Pass;
  - Search, Study, Influence: a menu of the action's skills with their modifiers,
    then that check: Search is WIS (Insight, Medicine, Perception, Survival), Study
    INT (Arcana, History, Investigation, Nature, Religion), Influence CHA (Deception,
    Intimidation, Performance, Persuasion) or WIS (Animal Handling);
  - Utilize: a nonmagical item's Use (a Healer's Kit) or a tool's check.
- **Card offers:** cards add entries through the `action.list` hook (see "Offers").

**The Bonus Action list:**
- **Magic:** spells whose casting time is a Bonus Action (Misty Step), and item Uses
  with `time: Bonus` (Potion of Healing), found automatically from `time:`.
- **Card offers** through a `bonusaction.list` attribute (Spiritual Weapon's attack,
  Arcane Ward's slot recharge, the Light property's off-hand attack).

**Extra actions** come from `turn.rows`, collected each time the turn opens. Each
answer is a row label plus the entries it allows:
- **Haste:** `{"Action (Haste)" {"Attack" "Dash" "Disengage" "Hide" "Utilize"}}`.
  The row opens the Action list filtered to those entries, with Attack limited to a
  single attack. The row disappears when Haste ends.
- **Time Stop** needs nothing: its extra turns are End Turn followed by a new turn.

### Attacks

**Weapon attack records** say what is attacking, not a precomputed modifier:

```
{"weapon" item ability kind {num die type} ...}
e.g. {"weapon" <Longsword +1> "STR" "melee" {1 8 "Slashing"}}
```

- **Magic weapons and armor are variants:** a Quarterstaff +1 is the Quarterstaff card
  with the variant `+1` (the row reads "Quarterstaff (+1)"; a DM's tag carries
  `variant: +1`). A weapon's or armor's variant `+1`, `+2` or `+3` is its magic bonus.
  Named magic items with their own rules (Flame Tongue) are their own cards.
- **To hit:** ability modifier + PB + the item's magic bonus.
- **Damage:** the dice + ability modifier + the item's magic bonus.
- **The default ability** comes from the weapon's properties: STR for melee (thrown
  melee weapons too), DEX for ranged, the better of the two for finesse. A flat damage
  number (the Blowgun's 1) still adds it.
- **The attack context** has Weapon (the item) and Ability fields, so riders can
  check "this weapon" (Magic Weapon, Elemental Weapon), and `AttackFrom`, what the
  attack is part of: the Attack action, an Opportunity Attack, a Bonus Action entry
  (Sentinel's Halt applies to Opportunity Attacks).
- **Core weapon rules are cards** that `Character` grants: the Light property's extra
  attack and the mastery properties. Weapon data names each weapon's mastery
  (`mastery(sap)`); a mastery works for the weapon kinds whose `<Kind>Mastery` stat is
  set (Weapon Master, a class's Weapon Mastery), which a card reads as
  `"mastered" ^ItemInfo`. They act on the verdict
  (`roll.verdict`) or inside the attack and damage dialogs, so they cost no press:
  Graze's damage on a miss, Cleave's extra attack, Topple's DC, Push, Sap and Slow as
  reminders, Vex as an offer on your next attack rolls while it's pending ("Vex:
  Advantage", picked when the roll is against that creature).
- **Spells that change an attack build a new record** from the one `^PickAttack`
  returns. True Strike swaps the ability to the spellcasting ability, picks Radiant
  or the weapon's type, and adds its cantrip dice as a second group. Shillelagh does
  the same for a Club or Quarterstaff.

The attack list shows:
- weapons, with entries built by the engine from each weapon's `weapon:` data (see
  "Equipment");
- `attack.list` offers: prepared attack spells, and special attacks from other cards;
- **Unarmed Strike** (damage);
- **Grapple** and **Shove**, each a reminder: "Target makes a STR or DEX save (its
  choice), DC 8 + STR + PB".

An attack is: choose → attack roll → Hit/Miss → damage roll → total read to the table
(see "The roll flow"). Several attacks (Scorching Ray, Tenser's Transformation) run
the attack again.

**Cards can start the attack flow.** A spell's attack lives in its `onuse`, so casting
it from the spellbook and choosing it from the attack list reach the same attack. A
slot is spent before the attack rolls.

**Extra attacks.** The Attack action holds `Attacks` attacks (Extra Attack raises the
stat; sources keep the larger). Grapple and Shove use one. A rule that grants an
attack on top is its card's offer: after an Attack-action attack with a Light weapon,
the Light property's card offers "Off-hand attack" in the Bonus Action list (in the
attack list with Nick), with your other Light weapons and no ability modifier on its
damage unless it's negative; Dual Wielder offers its own wider entry the same way;
Thirsting Blade's comes after an attack with the pact weapon.

**Riders on a creature you marked** (Hex, Hunter's Mark, Bestow Curse, Faerie Fire,
Guiding Bolt): the app doesn't track targets. The spell's effect offers its rider on
your attack or damage rolls ("Hunter's Mark +1d6"), and the player picks it when the
roll is against that creature. A mark keeps it to once per roll. Moving the mark is the
effect's Use.

### Turn events

Starting and ending a turn are events, run automatically for every live instance,
like the rest events:

- **`turn.start`:** expiry at the start of your turn (Dodging ends).
- **`turn.end`:** repeated saves (Hold Person, Hideous Laughter), per-turn rolls
  (Blink's d6), end-of-turn expiry.

**Other creatures' turns** have no events. An effect that acts on them (Cloudkill,
Spirit Guardians, Moonbeam, Wall of Fire) does it in its Use, which the effect's row
menu labels **Trigger**; the player presses it when a creature enters the area or ends
its turn there. What the effect does on your own turn is an `action.list` or
`bonusaction.list` offer.

They turn a whole category of "no trigger, no reminder" rules into automated ones.
The 2024 rule that a turn can spend only one spell slot can be reminded from the
turn state.

Turn events only fire when the player uses Start Turn and End Turn. Anything that depends on them
(Shield expiring, Heroism's temp HP) falls back to manual if the player doesn't.
While you're dying, the death-save screen's Roll is your turn (see "Death saves").

### Cover

One Cover effect with Half and Three-Quarters variants applies the AC bonus (+2 /
+5) and a DEX-save bonus through `roll.before` (see "Conditions and effects").

## Damage and healing

Taking damage and regaining HP are both **negotiations**: a proposed change that
cards can adjust or block before it applies. Damage is a pipeline with fixed stages;
healing is a shorter pipeline.

### Taking damage

Each damage instance opens a context frame holding its `DamageType` (once known), the
answers to the damage questions and the Resist, Vulnerable and Immune marks, and goes
through these stages, in order:

| Stage | What happens | Hook |
|---|---|---|
| **1. Enter** | amount and flags, and the type when the caller knows it: `amount type flags ^Damage` sets it; the Take Damage menu asks only the amount, and the type is asked when a card needs it ("Shared questions") | — |
| **2. Modify** | the cards' deltas sum; then the marks: Immune makes it 0, Resist halves (rounding down), Vulnerable doubles; then, if the amount changed, the player confirms it (below) | `damage.before` |
| **3. Absorb** | card pools take damage first, then temporary HP | `damage.absorb` |
| **4. Apply** | HP goes down | — |
| **5. Would drop to 0** | a card can keep you at 1 HP instead | `damage.zero` |
| **6. Consequences** | see below | — |
| **7. After** | receives the amount taken (after Modify, before Absorb); not fired when Modify leaves 0 | `damage.after` |

**`damage.before`** (`amount -- delta`) returns a signed delta (flat adjustments)
and can set marks with `type ^Resist`, `type ^Vulnerable` and `type ^Immune`. Each
takes the type it covers and marks only if it matches the damage being taken, which
asks the damage type if it isn't known yet; 0 covers any type and never asks. A card
that reads the type itself uses `"DamageType" ^Ask`. Each mark counts once however
many cards set it. Cards:
- Heavy Armor Master (−PB);
- Stone's Endurance (confirms first, since it uses your reaction);
- the Resistance cantrip;
- Spell Resistance;
- every resistance effect.

**The player confirms what the cards changed.** "Take 14 fire" with Resistance: Modify
ends with one confirm listing each change by the card that made it ("Resistance
(Fire): damage halved", "Heavy Armor Master: −3"), [Take 14] [Take 7], the changed
amount pre-selected. It tells the player what to say to the DM, and [Take 14]
overrules ("this one is special"). The engine records which card set each mark or
delta; a change from a hook that asked its own question (Stone's Endurance's
confirm) counts as confirmed and isn't asked again. Absorbing (Arcane Ward, temporary
HP) isn't a change.

**Reactions around damage, by when they happen:** one that changes the damage asks in
`damage.before` (Stone's Endurance); one to being hit is in Defend (Shield, Parry,
Mirror Image), so a miss never reaches the damage flow; one that responds to having
been damaged asks in `damage.after` (Hellish Rebuke, Fount of Moonlight). Each asks
only when it could be used: in combat, the reaction unused, a use or slot left.

**`damage.absorb`** (`amount -- absorbed`) takes the remaining amount and returns how
much it absorbed, reducing its own pool. Arcane Ward is the example. The rules have
the ward "take the damage instead" of you, so card pools absorb **before** temporary
HP. Absorbers always see damage after Resistance, as the ward's rules text requires.

**`damage.zero`** (`leftover -- saved`) fires when HP would reach 0. The first card
that answers 1 keeps you at 1 HP, and the rest don't run: Death Ward, Relentless
Endurance (only if not killed outright), Boon of Recovery's Last Stand.

**Consequences at 0 HP:**
- **Dropping to 0:** if the leftover damage is at least your max HP, **instant
  death**. Otherwise Concentration ends and death saves begin. The death-save screen
  stands in for Unconscious, so the app doesn't add the condition.
- **Taking damage while already at 0:** one death-save failure, or two if it was a
  critical hit (the app asks, only in this case). Instant death if the damage is at
  least your max HP. A stable character starts dying again.
- **The death-save screen** opens once the damage is done. Damage taken inside
  another flow (a cast, a roll, another damage's `damage.after`) opens it when the
  outermost damage finishes. `^Die` opens it in the dead state.

**`damage.after`** runs last, so it sees the final state:
- **Concentration:** CON save, DC max(10, half the amount taken), capped at 30. If
  dropping to 0 already ended Concentration, its hook is gone and no pointless save
  prompts. If the ward absorbed everything, the save still prompts; whether it
  should is a table call, and the player can dismiss it.
- **Reactions to being damaged or hit,** as reminders or offers: Hellish Rebuke;
  Fire Shield and Armor of Agathys (the attacker takes damage).
- **Effects that end** when you drop to 0 (Warding Bond), or when their temporary
  HP run out (Polymorph, Shapechange, Armor of Agathys), check HP or temp HP and
  remove themselves.

**Damage flags:**
- **1, unpreventable:** skips `damage.before` and the card absorbers. Wish Stress
  ("can't be reduced or prevented in any way").
- **2, ignores resistance:** skips Resistance and Immunity. Overchannel's self-damage.

### Healing

Every heal goes through one pipeline, rolled or not: heal rolls targeting You, flat
heals from cards (`amount ^Heal`: Vampiric Touch's half damage, Boon of Recovery,
Wish), and the Health menu's Heal.

| Stage | What happens | Hook |
|---|---|---|
| **1. Adjust** | the cards' deltas sum (`amount -- delta`); `^Prevent` blocks the heal | `heal.before` |
| **2. Apply** | HP goes up, capped at max HP | — |
| **3. From 0 HP** | the dying state ends and the death-save tallies reset | — |
| **4. After** | receives the amount healed (`healed --`) | `heal.after` |

`heal.before` cards: Boon of Fortitude (+CON mod), Chill Touch ("can't regain HP", as a
reminder that can block). Heal rolls keep their own roll riders (Beacon of Hope's
maximum dice, Healer's reroll 1s); `heal.before` sees the final amount.

### Temporary HP

`amount ^GainTempHP`, or the Health menu's Temp HP.
- They're their own stat (`TmpHP`); `HP` doesn't include them, and the status bar
  shows the sum.
- Temporary HP don't stack: the rules let the player keep the current amount or take
  the new one. The app takes the usual choice, the larger, with no prompt (Heroism
  grants them every turn); the Temp HP cell is how the player chooses otherwise (an
  effect tied to its own temporary HP, like Armor of Agathys).
- They're lost on a long rest.
- Per-turn sources (Heroism) use `turn.start`.

### Maximum HP

Changes to max HP are stat deltas: Aid, Tough, Dwarf, Heroes' Feast, Harm, Boon of
Fortitude. Aura of Life's "max HP can't be reduced" is a reminder.

### Death saves

The **death-save screen** is the dying state's hub: it shows the success and failure
tallies and rolls the save; its Start menu offers Stabilize, Save (the game) and Exit.
- **The `Dying` stat** says the screen is the character's state, so saving and
  loading resumes there.
- **Each save is a normal roll dialog** (kind DeathSave, DC 10) opened over the
  screen, so riders apply: Bless, Exhaustion, Durable's Advantage, Portent, Lucky,
  Heroic Inspiration. Riders read the tallies from the `DeathPasses` and
  `DeathFails` stats.
- **The screen reads back** the verdict and the natural d20, after the riders
  (a Portent die isn't a natural 20). The rule pre-selects and the player's verdict
  decides: a natural 20 pre-selects Pass, and Pass regains 1 HP through the healing
  pipeline, which ends dying; a natural 1 pre-selects Fail, and Fail counts two
  failures; otherwise, and when the player picks the other button, a pass or failure
  counts one.
- **In combat, Roll is your turn,** since the rules roll the save at its start: it
  ends the open turn (`turn.end`), starts a new one (`turn.start`: Regenerate's 1 HP
  may end dying, Burning burns, Shield ends), then rolls if you're still dying.
- **3 successes:** stable. **3 failures** or instant death: the screen shows you
  dead. The screen *is* the dead state.
- **Stabilize** (an ally's Medicine check, or Spare the Dying) marks you stable.
- **Exit** is the table's correction, for a revival: it clears the tallies and
  `Dying`.
- **Regenerate** (regain 1 HP at the start of each of your turns) uses
  `turn.start`, which the Roll above runs. (Aura of Life's 1 HP is for allies.)

### Outside the sheet

Effects that kill without dealing damage (Power Word Kill, Finger of Death) are the
table's call. Death Ward's "negates an instant-death effect" is a reminder.
Companions dropping to 0 (Find Familiar, the Summon spells) are deferred with
companions.

## Spellcasting

### The cast pipeline

| Step | What happens | Hook / source |
|---|---|---|
| **1. Choose the spell** | from the spellbook, the Magic action (filtered by casting time), the attack list, an item, or React | — |
| **2. Choose how to cast it** | slot levels (upcasting), Ritual (out of combat), free casts (Magic Initiate, Signature Spells), charges | `cast.methods` |
| **3. Gate** | reminders that can cancel before anything is spent | built-in checks, plus `cast.before` |
| **4. Pay** | the chosen offer's action spends its slot, use or charge, and returns the effective level | the offer's action |
| **5. Announce** | a spell was cast: `spell slotLevel` (0 when no slot was spent); the cast level is `"CastLevel" ^Context` | `cast.after` |
| **6. Resolve** | Concentration and the generic Spell row (E flag) are installed, then the spell's `onuse` runs at the effective level and adds any effects of its own | — |

**Gate** combines built-in checks with a card hook. The chosen method has fixed the
level by now, so `cast.before` receives it; `CastLevel` joins the context at Announce.
- **`cast.before`:** card gates and reminders, such as Wish being lost. They run
  before the built-in checks, so a card can change what the built-ins see (below).
- **Built-in,** in this order:
  - casting in armor you aren't trained with;
  - Can't Cast (any spell), or else Can't Speak (a Verbal spell without the
    `NoVerbal` mark): one confirm, read from the shared effects;
  - replacing Concentration ("Breaks concentration on Witch Bolt");
  - spending a second slot this turn (the 2024 one-slot-per-turn rule, from the turn
    state);
  - casting an unprepared spell with a slot;
  - the priced materials (`material: Holy Symbol 5`, `material: Diamond 300 consumed,
    Ruby Dust 100`, `material: Jewel 1000 or Pearl 1000`; components that cost nothing
    aren't written): every part needs its own item, which qualifies when its name or a
    tag matches one of the part's alternatives and its price is at least that one's.
    Parts with nothing carried are listed in one confirm ("No Holy Symbol worth 5+ GP.
    Cast anyway?"). Consumed: a menu of the qualifying items carried, with their prices,
    plus [Skip]; the pick is removed once the cast is paid. Not consumed: carrying one
    passes silently. Skipped with the `NoMaterial` mark (a scroll).

**Cast-offer actions only pay.** They spend what they spend and return the level; the
pipeline itself announces and resolves.

**Self during Resolve** is the learned spell's instance. A spell you don't know (a
scroll, Wish's duplicate) gets a temporary one: state at its defaults, gone when the
cast ends. During its own cast a spell's `prepared` hooks run however it's cast, so a
scroll's Sorcerous Burst still explodes.

**Casting spends the casting time** in combat mode unless something that already
paid started the cast (a turn-list entry spends its list's action; an item's Use, a
scroll, spends the item's time). `^CastAt` and `^Resolve` never spend it: their caller
pays, and a glyph or Contingency going off spends nothing of yours. A Reaction spell cast from a hook sets
`ReactionUsed`. A cast that leaves an effect then shows the Effects page. The tracker records; it never refuses.

**An item's own numbers:** a cast inside a context holding `SpellSaveDC` and
`SpellAttackMod` reads those values (a Spell Scroll's DC 13 and +5).

**A spell's effects are added by its code.** The E flag adds only the generic
"Spell (Name)" row, for a lasting spell with no effect card of its own; a spell with
one adds it in `onuse`. Nothing is matched by name. **Buffs that can target an ally**
ask "Cast on yourself?": on You the spell's effect card is added; on Other the
generic row is, so a lasting spell cast on someone else still leaves a row.
Instantaneous and 1-round spells leave no row.

**A spell ends by its `duration`** (see "Durations"): the generic row for a spell
without Concentration, and the Concentration itself for a concentration spell (taking
everything the spell added), each counting down its ttl. Concentration also always
ends at a long rest, since you're Unconscious while you sleep through it. A spell
that lasts longer when upcast (Hunter's Mark at level 3+) sets the cast's `Duration`
field in `cast.before`, and that's the duration used. A non-Concentration spell's
effects take the row as their Source, so they end with it (Darkvision's 8 hours).

### Durations

An effect's duration is a keyword (`Inf`: until removed) or a **ttl**: its time to
live, in rounds, kept and saved on the instance.

- **Where it comes from:** a spell's effects (Concentration, the generic Spell row:
  their variant names the spell) take the cast's `Duration`, else the spell's
  `duration`; any other effect its card's `duration`, or the cast's `Duration` when one
  is set (an upcast). A time converts to rounds (`1 min` is 10, `1 hr` 600, `1 day`
  14400); `time ^SetDuration` sets Self's the same way.
- **Time passes three ways:** each of your turns in combat takes 1 off every ttl (before
  `turn.start`); a short rest takes 600 (an hour) and a long rest 4800 (eight hours),
  before their `.end` hooks. A ttl reaching 0 ends its effect. When combat ends, every
  effect with under a minute left ends too (before `combat.end`): the fight's last
  seconds have passed. Nothing else passes time: out of combat the clock stands still
  between rests, and the player removes by hand what ran out.
- **The row shows it:** in combat in rounds ("7 rnd"); out of combat in rounds below a
  minute, else whole minutes, hours or days, rounded up ("6 min", "1 hr"). A keyword
  shows as written. A rest's Passive effects lists the effects it will end ("Light
  ends").
- **Grammar:** a `duration` is a keyword or an integer and a unit (`sec`, `min`, `hr`,
  `day`, or `rnd` below a minute: `6 rnd`, never `10 rnd`).

**The cast opens a context** holding Spell, CastLevel and Ability. `cast.after` hooks, the
spell's `onuse` and any roll it starts see them, and so does the `onadd` of any
instance it creates. An effect that needs them later (Cloudkill's turn damage, Magic
Weapon's bonus) captures them there (see "Context").

**Spellcasting ability.** A learned spell's variant is its spellcasting ability, set
by the card that learned it (`ability list ^LearnSpells`; 0 = the class's). A feature
that grants a spell learns it, so the spellbook shows "Fire Bolt (CHA)". The cast's
Ability field holds that ability (the class's for a spell with no instance: a scroll,
Wish's duplicate). Inside a cast, including a replayed one, `SpellAttackMod`,
`SpellSaveDC` and `SpellMod` use it, and a spell attack's Ability is the cast's.

**Concentration** is installed at Resolve for spells with the C flag, unless the
`NoConcentration` mark is set somewhere up the context chain. The built-in "breaks
concentration" confirm checks the same mark.
- **Bestow Curse / Major Image:** `cast.before` sets the mark when the cast level drops
  Concentration: `\ _ 4 > [ "NoConcentration" ^SetApplied ] ?` (Major Image: `3 >`). The C
  flag stays, so the spell still reads as a concentration spell.
- **Glyph of Warding:** its Trigger action replays the captured cast with
  `^WithContext`, sets the `NoConcentration` and `NoMaterial` marks on that frame, then
  casts the stored spell with `^CastAt` (not `^Resolve`: its target is whoever set the
  glyph off, so the spell must not read as Stored).

**Casting inside another flow** is allowed. A cast isn't a roll, so roll offers and
the `damage.after` hook may call the cast verbs. The cast runs as a child of the current
context:
- **Searing Smite** (an offer on a melee damage roll): its `onuse` finds the open
  damage roll in its parent context and adds its dice with `num die mod type
  ^AddDice`. Cast from anywhere else, it opens its own `^DamageRoll`.
- **Hellish Rebuke** (an offer from the `damage.after` hook) casts in response to taking
  damage.
- A Bonus Action or Reaction casting time marks the turn state.
- **One slot per turn:** the built-in gate skips a pay nested inside another cast's
  context (Contingency, Glyph).

### Entry points

Each step can run on its own, which is what the unusual cards need:

| Verb | Steps | Used by |
|---|---|---|
| `spell ^Cast` | all | normal casting |
| `spell level ^CastAt` | gate, announce, resolve (no choice, no pay, no time) | scrolls, wands, Spell Mastery, Glyph of Warding when triggered |
| `spell maxLevel ^Prepay` → level | choose, gate, pay, announce (no resolve); the slot menu is capped at maxLevel | Contingency, Glyph of Warding (spell glyph), Ready |
| `spell level ^Resolve` | resolve only, with the Stored field set in its context (the spell takes effect on you) | Contingency and Ready when triggered (Wish's duplicate is a `^CastAt`) |

**Pay now, resolve later:** `^Prepay`, then store `{spell level}` in a plain state slot
of the effect. The effect's Trigger action calls `^Resolve`. A spell's `onuse`
can check `"Stored" ^Context`: Contingency's spell takes effect only on you, and
Freezing Sphere's held globe doesn't ask "fire or hold" again.

**Spell attacks report back.** `^SpellAttack` returns hit, miss or crit, so `onuse`
can continue after it: Melf's Acid Arrow's half damage on a miss and its delayed
damage on a hit, Chromatic Orb's leap on matching dice.

### Other spell flows

| Flow | How |
|---|---|
| **Ritual** | a built-in cast offer for a prepared ritual spell, out of combat (a ritual takes too long for a fight); a feature can add more, gated the same way (Ritual Adept: rituals in the book, prepared or not) |
| **Spell scroll** | the item's `onuse`: if the spell is above your castable level, a spellcasting-ability check vs DC 10 + spell level first; then `^CastAt` the scroll's level |
| **Prepare / unprepare** | the user list plus always-prepared spells from features (`spells.prepared`), with a swap when full. Allowed anytime, since the DM decides. The prepared list also shows what cards add to it (`spells.show`: Ritual Adept's rituals), less what they take out (`spells.hide`) |
| **Learn** | level-up picks, scans, `^LearnSpells`, with the learner's spellcasting ability as the variant |
| **Forget** | a spell's actions menu offers Forget (behind a confirm), cantrips included, to correct mistakes. A learned spell is an instance whose Source is the feature that learned it (none when learned by hand), so forgetting removes the instance and that feature's learn row shows one pick fewer |
| **Slots** | spent by casts and `^ExpendSlot`; recovered by a long rest and the slot-recovery dialog (Arcane Recovery, Natural Recovery) |
| **Counterspelled** | the player announces a cast and casts it in the app once it goes through, so a countered spell never reaches the app (Counterspell: the slot isn't expended, the action is wasted); the wasted action is ticked on the turn's row |

### Hooks and verbs

**Hooks:**
- `cast.methods`
- `cast.before`
- `cast.after`
- `onuse`
- `spells.prepared`, `spells.show`, `spells.hide`
- `attack.list` (attack spells; see "Combat")

**Verbs:**

| Group | Verbs |
|---|---|
| Casting | `^Cast`, `^CastAt`, `^Prepay`, `^Resolve`, `level ^ExpendSlot`, `level ^SlotsLeft`, `n level ^RestoreSlots`, `^PickSlots` (slot recovery). Slot offers are built in; Concentration is installed at Resolve |
| Spellbook | `^Spells` (every spell), `query ^SpellQuery` (the spells matching `{key value …}`: level, class, school, known…), `ability list ^LearnSpells`, `list ^ForgetSpells`, `list ^PrepareSpells`, `list ^UnprepareSpells` |
| Pickers | none: `^Choose` over a filtered `^Spells` list |
| Facts | `spell field ^SpellInfo`: level, school, time, flags, known, prepared, castable |

Spells that add effects conditionally use `^AddEffect`. The engine doesn't seed
`CastLevel` into an instance: cards copy `"CastLevel" ^Context` into state, or capture
the context, in `onadd`.

The roll builders `^SpellAttack`, `^DamageRoll`, `^SaveRoll` and `^HealRoll` belong
to the roll flow.

### More spell verbs

- `num die mod type ^AddDice`: dice groups carry a damage type.
- `title min max ^AskNumber` → n: a card asks for a number (Mass Heal's share,
  Power Word Fortify, temporary HP equal to a new form's HP).
- `{ {num die mod type} … } ^DamageRolls`: one damage roll of several types (Ice
  Storm, Meteor Swarm, Flame Strike, Storm of Radiance).
- `amount type flags ^Damage`: the unpreventable and ignores-resistance flags.
- `^HealRoll` takes a target, or asks **"Are you a target?"**: Yes applies the total to
  you too, No only shows it.

## Resting

A rest is a **choose** flow (a checklist) bracketed by events: `shortrest.start` /
`longrest.start` when it begins, and `shortrest.end` / `longrest.end` (the recharges)
when it finishes, each run for every live instance. The rest opens a context with a **Rest**
field (Short or Long).

| Rest | Standard effects (C) | Event | Checklist |
|---|---|---|---|
| **Short** | — | `shortrest.end`; short pools refill | Spend Hit Dice, Attune, plus `shortrest.rows` (Arcane Recovery, Natural Recovery, Memorize Spell) |
| **Long** | all HP and all Hit Dice back, slots reset, temp HP lost, Exhaustion −1 | `longrest.end`; short and long pools refill | `longrest.rows` |

- **Passive effects:** the rest checklist closes with an info node, after the rows to
  do (the cards' rows, then Spend Hit Dice and Attune), like level-up's Stats node,
  listing what finishing the rest will do: the engine's own (HP and Hit
  Dice on a long rest, slots restored, temporary HP lost, the cards whose uses come
  back) and the cards' (an info row each: "Concentration (Bless) ends", "Exhaustion
  2 → 1"). It's read if wanted; no alert at the end.
- **Hit Dice** are heal rolls: Target You, source Hit Die. Chef, Durable and Periapt of
  Wound Closure apply as roll riders.
- **Max-HP reductions** that last "until a long rest" are effects that remove
  themselves in `longrest.end`.
- **Re-preparing spells** is allowed anytime; the long rest doesn't gate it.
- **Effects ended by a rest** can check `"Rest" ^Context`. Haste's `onremove` skips
  Lethargic when a rest ends it, so a Haste row left over from combat doesn't make
  you Lethargic after a long rest.
- **Interruption** is the table's call: the player picks Short instead of Long, or
  backs out of the checklist, which ends the rest with no recharges.
- **"At dawn"** recharges (magic items) happen on a long rest, since the app doesn't
  track days.

### State type: pool

A state slot that counts uses which recharge on rests:

```
state: { luck: pool [PB] long }
state: { freecast: pool [1] long }
state: { charges: pool [7] long [6 ^Rand 1 +] }
```

Lucky has PB points back on a long rest; Magic Initiate one free cast; the Wand of
Magic Missiles regains 1d6+1.

- **max:** a quote, evaluated live, so it grows with level (PB, `Level 2 * ModINT +`).
  The pool keeps the uses spent, so a max that rises brings its new uses at once (a
  use unlocked at level 3, a point more of Lucky when PB rises).
- **reset:** `turn` (refilled at each turn start and at combat end: "once per
  turn"), `short` (refilled by short and long rests), `long`, or `never`.
- **regain (optional):** a quote returning how much comes back. The default is all of it.

The engine resets pools at rests, gives them a charges widget for the card's row, and
puts them in the card's edit menu (set the remaining count), so every pooled card
gets its correction affordance for free.

Card verbs: `"luck" ^Remaining` → n; `n "luck" ^Spend` → 1/0 (refused with an alert
when fewer remain); `n "luck" ^Restore`.

Use counters are pools (Lucky, Breath Weapon, Relentless Endurance, Arcane Recovery,
Signature Spells…). Not pools: Portent's dice (values, not counts), Arcane Ward's HP
(it has creation rules), and spell slots and Hit Dice (already core stats; they could be
unified later).

## Conditions and effects

### The flows

| Flow | Steps |
|---|---|
| **Gain an effect** (Add Effect menu, `^AddEffect`, `^AddDependent`, a spell's generic row) | `effect.before` (immunity can veto) → instance policy → `onadd` (deltas, counters, dependents; a card may capture its context here) → hooks register → `effect.after` |
| **End an effect** (Remove on the effects page, `^RemoveEffect`, self-removal, cascade) | mark → `onremove` → unregister → cascade by Source → delete |

From the Add Effect menu, a card with variants asks which; a `many` effect already
active gets another instance, and a `unique` one opens its row's menu. Setup rows open when the player adds a card, by hand or by scan.

### How the effects map

| Group | Cards | How |
|---|---|---|
| **Advantage / Disadvantage** | Blinded, Frightened, Grappled, Invisible, Poisoned, Prone, Restrained | automatic `roll.before` (`^SetFlag`), gated on `^Context` |
| **Auto-fail** | Paralyzed, Petrified, Stunned, Unconscious | the `roll.before` reminder: [Roll anyway] [Fail] |
| **Relies on sight / hearing** | Blinded, Deafened | the shared "Relies on" question, then the auto-fail reminder |
| **Can't move, speak or cast** | Grappled, Restrained, Paralyzed, Incapacitated, Silence, Gaseous Form, Polymorph… | the shared effects **Can't Move**, **Can't Speak** and **Can't Cast**, added as dependents: one card owns each rule, and only the oldest instance reacts, so overlapping sources warn once. Can't Move holds the `CantWalk` counter every speed reads; the cast gate reads Can't Cast and Can't Speak (one confirm) |
| **No Concentration** | Incapacitated | removes Concentration in `onadd` |
| **Dependents** | Paralyzed / Petrified / Stunned / Unconscious → Incapacitated | `^AddDependent`; Unconscious adds Prone as a plain add, so you stay Prone |
| **Immunity** | Petrified (Poisoned) | `effect.before` confirm, then `^Prevent` |
| **Exhaustion** | one `unique` instance holding its level (Edit sets it; adding it again raises the level: its `effect.before` catches the re-add and vetoes it) | `roll.before` adds −2 × level as a flat group; `onadd` and level changes move Speed by 5 a level; `longrest.end` lowers the level by one and removes it at 0; level 6 calls `^Die` |
| **Turn reminders** | Incapacitated ("no actions"), Prone ("standing costs half your movement") | `turn.start` with `^Remind`, so two sources remind once |
| **Buffs and states** | Bless, Dodging, Hidden | automatic `roll.before` (mandatory text); Dodging ends at `turn.start`; Hidden ends after an attack |
| **Concentration** | | policy `unique`; the `damage.after` save; ends by its spell's duration |
| **Cover** | one **Cover** card with variants Half / Three-Quarters | AC delta (+2 / +5) and a DEX-save bonus in `roll.before`; adding one variant replaces the other |
| **Speeds** | Fly, Spider Climb, Athlete, Aasimar, Dragonborn | the stats `FlySpeed`, `ClimbSpeed`, `SwimSpeed` (0 = none): a card raises one to its value while it works, and two sources keep the larger |
| **Senses** | Blindsight, Darkvision, Tremorsense, Truesight | Track rows; the variant carries the range ("Darkvision (150 ft)"); Truesight's auto-succeed vs illusions is an offer that ends the roll as Pass |
| **Resistance, Immunity, Vulnerability** | one card each, with damage-type variants | `damage.before` marks (see "Instances") |
| **Reminder rows** | Greater Comprehension, the generic Spell row (`many`) | Track |

**`^Die`** opens the death-save screen in its dead state. The screen *is* the dead
state; there's no Dead effect. Exhaustion 6 calls it; the table's instant kills can
too.

**Concentration and its spell's effects.** Effects added while resolving a
concentration spell take the **Concentration instance as their Source**, so ending
Concentration (a failed save, a new concentration spell, its duration ending,
removal by hand, `^EndSpell`) cascades them away. Enlarge's variant rows and Witch Bolt's arc are simply
children of the Concentration instance.

- **Concentration's variant is the spell,** so the Effects page shows
  "Concentration (Bless)".
- **The spell's own rows** (its effects, or the generic "Spell (X)" row) show too,
  next to it, to avoid confusion.
- **Removing a Concentration's child by hand ends the Concentration.** Removing
  "Bless" ends "Concentration (Bless)", and ending the Concentration cascades to
  everything else the spell added. This is a rule of Concentration itself: nothing
  else ends its Source when removed, and removal from code (`^RemoveSelf`,
  `^RemoveEffect`) doesn't, so Invisible can end on you alone. A card ends its spell
  on purpose with `^EndSpell` ("on a success, the spell ends"). Two-phase removal keeps the round trip safe:
  whichever goes first is already marked *removing* when the other reaches it.

## Equipment

| Area | Model |
|---|---|
| **Weapons** | weapons carry **data**, not code: `weapon: 1d8 Slashing martial versatile(1d10) mastery(sap)`. The engine builds the attack-list entries from it (one per grip for Versatile, a ranged entry for Thrown), and the weapon record computes to-hit and damage (see "Attacks") |
| **Weapon proficiency** | `Weapon` rows of the proficiency set, a category (`"Martial Weapons"`) or one weapon (`"Longsword"`), granted by the class and feats; the attack adds PB only when proficient |
| **Heavy property** | Disadvantage when STR (melee) or DEX (ranged) is under 13, derived by the attack from the weapon data |
| **Ammunition** | out of scope: an item the player keeps by hand (a unit is the bundle it's sold in); attacks don't spend it |
| **AC** | a formula: `max(ArmorBase + min(ModDEX, ArmorDexCap) + ACBonus, ACFloor)` (a floor like Barkskin's applies to the final AC, so a Shield doesn't stack on it). Armor sets ArmorBase and ArmorDexCap while worn; Shield and items like the Ring of Protection add to ACBonus; Barkskin sets ACFloor; Mage Armor adds 3 to ArmorBase while unarmored. Order doesn't matter, and DEX changes apply live |
| **Armor training** | `Armor` rows of the proficiency set (`"Light Armor"`, `"Medium Armor"`, `"Heavy Armor"`, `"Shields"`), granted by the class and feats. Equipping armor you aren't trained with, or whose STR requirement you don't meet, confirms first and says what it costs ("Plate: not trained (Disadvantage on STR and DEX tests; casting warns). Needs STR 15 (−10 Speed). Equip anyway?"). Wearing untrained armor adds an effect: Disadvantage on STR/DEX D20 tests (`roll.before`), plus the built-in casting gate |
| **STR requirement, Stealth** | armor data (`str 15`, `stealth`): Speed −10 under the STR score, and Stealth Disadvantage, while equipped |
| **Attunement** | max 3. The rules attune during a short rest, whose checklist has an Attune row; the Items page attunes anytime, since the DM decides. A wearable or holdable item works only while it's equipped, so its attuned window is open while it's both attuned and equipped: `onattune` / `onunattune` fire as that window opens and closes, and `attuned:` hooks run inside it. Removing an item closes its windows first (`onunattune`, `onunequip`), then runs `onremove` |
| **Ability floors** | each ability is the larger of its base score and its floor (`STR` = max(`STRBase`, `STRFloor`)). Creation and increases add to the base; an item that sets a score ("your Constitution is 19", the Amulet of Health) raises the floor to that number while it works and lowers it after. Everything else (modifiers, prerequisites, armor's STR requirement) reads `STR` |
| **Charges** | pools: `charges: pool [10] long [6 ^Rand 4 +]` |
| **Consumables** | potions are heal rolls (the Target question covers feeding someone else); thrown flasks are attacks |
| **Containers, packs** | a `container` item holds other items (Put item in / Take out); `contains` lists a container's starting contents or a pack's items. A pack is replaced by its items when added, the rest going inside the first container it lists (the Backpack). A `container` is never `many` |
| **Armor and shields** | one suit of armor and one shield at a time: the engine refuses equipping a second |
| **Use time** | each item instance has its own `time` (its card's by default; `^SetTime` changes it): a Healing Word scroll is a Bonus Action item, in the Bonus Action list |
| **Prices** | each item instance has its own price, set when it's added from the card's `price` (per variant: a list matching `variants`) and editable: a 50 GP diamond and a 300 GP one. Spell materials compare against it |
| **Tags** | `tags` say what else an item counts as for a spell's material: an Amulet, Emblem or Reliquary is a Holy Symbol |
| **Gold** | one whole-number **Gold** stat; no other coins, no fractions. `amount ^Pay` confirms and alerts when short (costly components, scribing). Adding an item from the Add Item menu can ask "Pay X Gold?" using its `price:` |
| **Equip changes** | `equip.before` fires before an equip or unequip and can confirm or veto ("You're not trained with Plate. Equip anyway?"); `equip.after` fires once it's done. Mage Armor checks `ArmorType` there and removes itself |
| **Weapon and armor facts** | `item field ^ItemInfo` reads an item's card data: name, category and each `weapon:` property; an attack's weapon is `"Weapon" ^Context` (Great Weapon Master: `"Weapon" ^Context "heavy" ^ItemInfo`). The worn armor is the `ArmorType` stat (0 none, 1 light, 2 medium, 3 heavy), kept by the engine. A rule that holds while wearing some armor (Defense, Speedy, Heavy Armor Master) re-checks in `equip.after` |

**Special weapons** are weapon data plus ordinary hooks, gated on "this attack is made
with me": `"Weapon" ^Context ^Self =`, where `^Self` is the current instance. The
Gulthias Staff, for example:
- attacks as a quarterstaff from its `weapon:` data;
- keeps its charges in a pool;
- offers Vampiric Strike on its own damage rolls: spend a charge, heal the damage
  dealt, then open a nested DC 12 WIS save.

**Left to the table:** carrying capacity and weight, donning and doffing time,
lifestyle and services, mounts. Crafting (scribing scrolls, brewing potions) is Track
for now.

### Items stack

- **What stacks:** an item whose card has no `state` and no `onadd`/`onremove`
  (Daggers, Darts, Torches, Potions, Robes, empty containers) stacks with its identical
  copies: one entry with a count. Identical means the same card, variant, container,
  price and Use time, neither equipped nor attuned, and nothing sourced from either (a
  container holding something, an effect a worn item brought).
- **What doesn't:** an item with state gets its own entry each time, so two Wands never
  merge because their charges happen to match.
- **Only the player's acts split or merge a stack.** A stateless entry can't change by
  itself. Equipping or attuning one unit splits it off; unequipping or unattuning merges
  it back. Putting an item in a stack of empty containers fills one of them; taking the
  last item out merges it back. Moving an entry into a container merges it with any
  stack already there. Editing a stack's price changes it for the whole stack.
- **A stack is one instance:** its hooks run once, Drop and `^RemoveItem` take one unit,
  and the save stores its count.

## Character building

### Granting

**Cards grant cards.** `variant name ^GrantFeature` grants a feature owned by Self:
the class card grants the class's features, the subclass card the chosen subclass's,
a background its origin feat, a feat what it brings. Removing a card removes what it
granted (the Source cascade). The engine grants only the roots: **`Character`** once
at creation (it grants what every character has: Heroic Inspiration), and the
Class, Background and Species picks.

**Every feature records its level:** the character level it was granted at.
- A feature with a **`level`** (one number: Scholar's `level: 2`) arrives when the
  character reaches it.
- A feature without one is granted at the level of the checklist that picked it (a
  feat on the Wizard's level-8 row is a level-8 feature, `"Level" ^Context`), else at
  its parent's: Sage's Magic Initiate comes at level 1. The roots come at level 1; a
  card added by hand takes the current level.

**Granting is idempotent:** `^GrantFeature` gives only what this parent hasn't
granted yet (per card, variant and level). So a parent grants its whole list in
`onadd` and again in `levelup.after`, with no level logic: Scholar (`level: 2`)
appears on level 2's checklist. A card granted late gets its passed levels' features
at once: re-picking the subclass at level 9 grants the new subclass's level 3, 6 and
9 features. `variant name ^RevokeFeature` takes back one such grant, at the level
context's level (a level row's re-pick, a `leveldown`).

### Levels

- **Level up** fires `levelup.before`, raises the Level stat, fires `levelup.after`
  (the parents grant what the new level brings; per-level automatic work, like
  Tough's HP), then opens the level's checklist.
- **A level's checklist** is the features granted at that level, then the rows the
  cards you hold add for it (`levelup.rows`, run with `"Level" ^Context`: Spellcasting's
  new spells, Magic Initiate's "Swap a spell"), each under its card. A feature adds rows
  only to the levels after the one it was gained at; that level has its `setup` rows. A card keeps each
  level's picks in that level's own slot, so creation, a level-up and a level reopened
  from the Features page all show that level's picks.
- **Lowering the Level** fires `leveldown` once per level lost, highest first (a card
  undoes that level's picks), then removes the features granted above it.
- **Recurring choices live on their card,** one slot per level (a Wizard's "learn 2
  spells" at each level, a Savant's free spell at levels 3, 5…), not on a companion
  feature granted at every level: the Wizard's feats at 4, 8, 12, 16 and Epic Boon at
  19 are its `levelup.rows`, each granting the chosen feat at that level. A `level` is
  for a feature a level brings (a subclass's features), granted once.
- **Lowering your level** removes every feature granted above it; the cascade removes
  what they brought.
- **Creation** is level 1's checklist, preceded by its own steps (Name, Class,
  Background, Species, Languages, Ability Scores).
- **No catch-up:** a load restores exactly what was saved. A card update that adds a
  feature reaches characters who are granted it from then on.

### The checklist is a tree

The creation and level-up checklists show that level's features as a tree built
from the Source chain (a feature whose parent came at an earlier level heads its own
branch):
- every card with something to choose is a header with its `setup` rows beneath it;
  a card with nothing to choose (no rows, none under it) is listed instead under a
  **Passive features** row at the bottom, whose [A] lists them (each card's detail on
  [A] or [Select]); the Character root's core rules aren't listed at all (the Features
  page's Character section has them);
- a card granted *by a row* (the Feat row granting Magic Initiate) nests under that
  row; a card granted by another card's `onadd` (Sage → Magic Initiate) nests under
  that card;
- the cursor walks the tree in order, so a row that grants a card moves on to that
  card's first row;
- re-picking replaces the subtree in place;
- finished subtrees collapse to their parent row (whose value column summarizes),
  and [A] expands them to edit;
- a card with a single row folds its header into the row ("Sage: Ability Scores").

**Choices apply immediately.** Child rows exist because the parent's grant happened,
and later rows read earlier results (a feat's prerequisite sees the ability bump just
chosen).
- **Cancel:** Level Up saves a checkpoint before it starts; "Cancel level up" restores
  it, rolling back everything including the Level stat. Creation writes nothing until
  Done.
- **Unfinished rows** are picked up later from the Features page: [A] on the level's
  header reopens its checklist. There's no separate "continue" state.

**Info rows.** The checklist also shows what the level brought without a choice, so
the player can see it:
- **every granted card gets a node,** even with no rows, so [Select] reads what was
  gained ("Arcane Recovery");
- **a Stats node** at the top lists the headline stats that changed when Level went
  up (Proficiency Bonus +2 → +3, Max HP 22 → 27, new spell slots, prepared-spell and
  cantrip counts). The engine diffs a fixed list of headline stats before and after
  the increment;
- info rows count as done: the cursor skips them, but they stay readable.

### Proficiencies

Proficiency is its own set, not stats: rows of a **kind**, a **name** and a **tier**.

| Kind | Names |
|---|---|
| `Skill` | the skill's display name (`"Sleight of Hand"`) |
| `Save` | `"STR"` … `"CHA"` |
| `Weapon` | a weapon's name (`"Longsword"`), or a category: `"Simple Weapons"`, `"Martial Weapons"`, `"Improvised Weapons"` |
| `Armor` | `"Light Armor"`, `"Medium Armor"`, `"Heavy Armor"`, `"Shields"` |
| `Tool` | a tool's name, or a variant's (`"Lute"`) |
| `Language` | any language (`"Common"`, `"Draconic"`, `"Thieves' Cant"`) |
| `Mastery` | a weapon's name: you can use its mastery property |
| `Check` | `"Initiative"`: Alert's Initiative Proficiency |

- **Names are names,** so a tool, weapon or language the ROM doesn't know (a scanned or
  homebrew card) works with no ROM change.
- **The tier:** each row counts its proficiency grants and its expertise grants. It's
  2 (expertise) with any expertise grant, else 1 (proficient) with any proficiency
  grant, else 0. Expertise is a skill's only (the rules' Expertise). Two sources granting one skill survive losing one.
- **Fixed parents:** `kind name ^Prof` reads the row, or its parent's when higher. A
  weapon's parent is its category (`"Longsword"` → `"Martial Weapons"`), an armor's its
  type (`"Chain Mail"` → `"Heavy Armor"`), a tool variant's its card (`"Lute"` →
  `"Musical Instrument"`), each read from the item's card. Other kinds have none. A
  homebrew category isn't on the list, so its card checks both rows.
- **Formulas stay declarative:** a skill is `ModINT "Skill" "Arcana" ^Prof PB * +`, a
  save `ModDEX "Save" "DEX" ^Prof PB * + SaveBonus +`, and a change to the set
  recalculates them.
- **Cards grant** with `kind name tier ^GainProf` in `onadd` (or a `setup` row) and
  take it back with `^LoseProf` in `onremove`.
- **The player judges:** the Stats page edits any row's tier (an offset on top of its
  grants, as a stat's adjustment sits on its formula, so later grants and reverts still
  count): a skill's -/P/E and a save's -/P in their sections, and the rest in one
  Proficiencies list (name and kind; Add... adds one by kind and name, [A] on one
  removes it).
- **Choices list items with `^ItemQuery`,** not by hand, so a scanned weapon or tool
  appears in them (Weapon Master's weapons, the backgrounds' tools).

### Choices and variants

**Choices live in `setup` rows, never in `onadd`.** A grant stays silent; anything to
decide is a row.

**Picks.** A pick is a `setup` row: a dialog returns values, a plain slot stores them
as a list, and stat changes are applied from that list.

- `title {{value label} …} max current ^Choose -- {values}`: the generic pick (skills,
  tools, languages, expertise, damage types); proficiency picks grant each with
  `^GainProf` and a re-pick takes the old ones back with `^LoseProf`. Labels are explicit; options that don't
  apply are left out of the list (`^Filter`).
- `abilities points perAbility cap current ^AbilityBumps -- {stat n …}`: ability score
  increases, as pairs on the base scores (`{"STRBase" 1}`) (a background's +2/+1, the Ability Score Improvement feat, the "+1 to STR
  or DEX, max 20" line on about 60 feats), enforcing the distribution rules and caps.
- `{stat n …} ^ApplyStats` / `^RevertStats`: apply or undo stat/count pairs. Picks
  become pairs with `{ picks [1] ^Each }`.
- Both dialogs pre-check `current`, and cancel returns it, so a re-pick is
  revert, ask, store, apply. `onremove` reverts.

**Sub-options are variants.** Elf (Drow / High / Wood), the Dragonborn and Goliath
ancestries, the Tiefling legacies, Magic Initiate (Wizard), Elemental Adept (Fire),
Resilient (CON): one card each, with the variant picked in a `setup` row
(`^SetVariant`). It displays as "Elf (Wood Elf)", and the
card's hooks read the variant.

### The Features page

```
Heroic Inspiration            [■]
Portent                       14  7
──────────────────────────────────
Level 5
…
──────────────────────────────────
Level 4
Lucky                         ■■□
──────────────────────────────────
Level 3
Portent                       14  7
…
──────────────────────────────────
Character
Heroic Inspiration            [■]
```

- **Pinned features first**, with no header; each also shows in its own level.
- **A line divides each section** from the one above it.

- **Grouped by level (each feature's level), newest first.** Every level has its header,
  even with no features to show. [A] on a level header
  reopens that level's checklist, with every choice remembered, to fix a forgotten row or change a
  pick.
- **A Character section** closes the page, below Level 1: what the `Character` card
  grants every character (Heroic Inspiration), so it doesn't crowd the first level.
  Cards in the `Rules` category (the Light property, the weapon masteries) are core
  rules: never displayed, on this page or in a checklist; they act inside the flows
  (an attack's offer, whose [Select] shows the card).
- **Within a level, the order is derived:** rows with something to do or see (an
  `onuse` or a widget) first, then passive features, then origin cards (class,
  background, species); ties keep grant order. No `viewpriority`.
- **Pinned** is a per-instance flag, saved, toggled with the Pin / Unpin button on the
  feature's card detail ([Select], then [Left] to the button and [A]; OK, selected
  first, just closes). A pinned feature appears at the top *and* in its level;
  both rows are the same instance.
- **Default pins** come from a card attribute (`pinned: 1`) on features used outright
  (Heroic Inspiration, Portent, Arcane Ward, Lucky). Only 13 of 129 feature cards have
  an `onuse`; most features are hooks that act inside other flows. The player can
  override any pin.
- Pinning is features-only for now.
- **Add Feature** adds any defined feature, like Add Effect and Add Item. A feature
  added by hand or scanned takes the current level and opens that level's checklist on
  its first row ([B] leaves it for the level header). A feat whose `prereq` fails stays
  dimmed but can be taken after "Prerequisite not met. Take anyway?", for the DM's
  exceptions; it isn't the level's Feat pick, whose row stays open. The level-up Feat
  row stays strict.

### Deferred PHB gaps

Ability-score point buy and rolling; rolled HP on level up.

## The Start menu

At any idle moment, [Start] opens the menu of flows:

```
Start
├─ Dice Check
│   ├─ Check            (skills + the six abilities)
│   ├─ Saving Throw
│   └─ Roll Dice
├─ Combat
│   ├─ Begin Combat     (not in combat: rolls Initiative, shows the Combat page)
│   ├─ Attack
│   ├─ Defend           (what applies when you're attacked)
│   ├─ React
│   └─ End Combat       (in combat)
├─ Health
│   ├─ Take Damage      (the amount; the type only if a card asks)
│   ├─ Heal
│   ├─ Temp HP
│   ├─ Short Rest
│   └─ Long Rest
├─ System
│   ├─ Save
│   ├─ Level Up
│   └─ Scan Card
└─ [page extra]         Add Feature / Add Item / Learn Spell / Add Effect
```

- **Page extras** stay per page: the player goes to the Effects page to Add Effect.
- **Casting** happens from the spellbook page (and the turn's Magic action), not the
  Start menu.
- **Death saves** start automatically when you drop to 0; there's no menu entry. The
  death-save screen has its own Start menu (see "Death saves").
- **Initiative** is part of Begin Combat; a mid-fight re-roll is a check.

## Card format

What a card definition says, what an instance tracks, and how instances are saved.

### Definitions

A card file is `=K Name` (K = F feature, E effect, I item, S spell), then `key: value`
lines, then the description. Identity is **(kind, name)**, unique across the whole
ROM; the packer checks it across every folder. A companion `=E` block in a spell's
file is a separate card that happens to share the file.

| Group | Keys |
|---|---|
| **Display** | `category` (also marks the creation pickers: Class, Background, Species), `viewdef` (the widget row), `pinned` (features: pinned by default), `variants` (the variants a picker offers; code may add any), `variant` (the variant an instance takes when this card itself is assigned: a "Resistance (Fire)" tag is the Resistance card with `variant: Fire`) |
| **Policy** | `policy`: `unique` (default) / `many`, on features and effects (items stack by their state). `flags`, per kind: spells V S C R E M; items wearable, attunable, holdable, container |
| **Level** (features) | `level` (one number: `level: 2`): the level a feature is granted at, by whatever card grants it ("Granting") |
| **Spell data** | `level`, `school`, `time` (normalized: Action, Bonus Action, Reaction, or a longer duration), `range`, `duration`, `material` (the priced material components; it sets the M flag), `classes` (the class spell lists it's on) |
| **Item data** | `price`, `time` (when its Use happens; default Action), `contains` (a manifest; a `Gold` entry adds starting gold), `weapon` (dice, damage type, simple/martial, properties), `armor` (base, DEX cap, STR requirement, Stealth), `tool` (ability, Utilize entries with DCs) |
| **Class data** | `abilities` (the standard-array seed) |
| **Lifecycle code** | `onadd`, `onremove`, `onequip`, `onunequip`, `onattune`, `onunattune` |
| **Verbs** | `onuse`, `onedit` |
| **Qualification** | `prereq` (feats: `-- 0/1`) |
| **Hooks** | every key in the hook index, each optionally scoped: `key, equipped: …` (scopes: assigned, equipped, attuned, prepared; default assigned). Events (`longrest.end`, `levelup.after`, `turn.start`…) are hooks too, so they can be scoped like anything else |
| **State** | `state: { name: type … }`, the typed slots below |

**Raised, not decided:** whether spell flag **E** can be derived from `duration`;
effect tags (curse, ability reduction, max-HP reduction) for Greater Restoration.

### Typed state

| Type | Source syntax | Stores |
|---|---|---|
| plain | `ward: 0`, `skills: {}` | one i32 or a list |
| pool | `luck: pool [PB] long` (max quote, reset, optional regain quote) | the uses spent (remaining = max − spent) |

### Instances

| Field | Saved | |
|---|---|---|
| **id** | ✓ | one per-character counter shared by all kinds; never reused; 0 = none |
| **def** | ✓ | (kind, name hash) |
| **variant** | ✓ | a string hash; 0 = none |
| **source** | ✓ | the parent instance id: the grantor, the Concentration instance, or (for items) the container; 0 for a root (Character, the creation picks) or anything added by hand |
| **level** | ✓ | features: the character level it was granted at; 0 for the other kinds |
| **flags** | ✓ | equipped, attuned, open, prepared, pinned |
| **count** | ✓ | items: how many units the entry stands for (a stack) |
| **state** | ✓ | the typed slots, laid out from the definition's slot table: a pool takes one word; a plain slot one word, or one per element when it holds a list |
| **removing** | — | runtime only (execution rule 2) |
| **view, registered hooks** | — | rebuilt from the definition plus flags |


### The save

One **unified instance list** per character:

```
record: length, version, name
  strings     interned strings referenced below (variants, string state)
  stats       sparse adjustments: (stat id, adj)
  profs       the proficiency set: (kind, name text, grants, hand offset)
  next id     the shared instance counter
  instances   u16 count, then each, in id order:
                u8 kind, u32 def, u32 id, u32 source, u32 variant, u16 flags,
                u16 count (a stack's units), u8 level (features), [u32 price, u8 time (items)], u8 slots,
                then per slot: u32 name hash, u8 n, n × u32
```

- **Restoring runs no card code.** Instances are rebuilt in id order, so every Source
  exists before its children; hooks and views are rebuilt from the definitions; no
  `onadd` runs.
- **Slots match by name hash,** so a slot added to a card gets its default and a
  removed slot is dropped.
- **An instance whose definition is gone is skipped, with its subtree.**
- **The scanned-card pool** is a separate global section, with a size bound and
  checksum.
- **A record with no instances is built on its first load** (a test character made by
  a tool): the engine grants `Character` and the Class, Background and Species cards
  its stats name, as creation does, and their grants fill in everything up to its
  Level, with setup rows left to fill and HP set to Max HP.
- Combat mode and the turn aren't saved: a loaded character is out of combat. What's been
  used of the turn is (the stats).
- **It saves itself** every 30 seconds, between flows, besides the checkpoints (design.md
  "Checkpoints").
- Every app loads every older save, converting it if the format changed ("save
  format.md", "Compatibility").

## Messages

A card that introduces a system (Heroic Inspiration, a Healer's Kit's uses,
Exhaustion's level, Portent's foretold rolls) owns it. Its state stays private;
another card that wants to affect or read it sends a **message**, and the owner acts
on its own state, with its own rules.

- **Defining:** `msg.<name>` hooks (`msg.gain`, `msg.has`, `msg.reduce`), each `args --
  result`, run as the card.
- **Sending:** `card name args ^Send -- result`. The oldest live instance of that name
  with the message answers: a feature, an effect or an item, so a feature and its
  effect can share a name (Arcane Ward) and the one holding the system answers. When the card isn't held, or has no such
  message, nothing happens and the result is 0: the system doesn't exist then.
- **Why not a stat:** stats are fixed in the ROM, so a homebrew system can't add one,
  and a stat lets any card bypass the owner's rules (Heroic Inspiration's "if you gain
  it while you have it, you can give the new one away").

## Offers

Everywhere cards propose options to the player (roll buttons, the attack list, cast
offers, the turn lists, rest, level-up and setup rows), they use one record:

```
{label action detail enabled}
```

- **label:** the button or menu text. Same-label offers collapse to one, everywhere.
- **action:** what runs when it's picked. Usually a quote; for attacks, a data record
  the attack flow interprets. Each hook defines the action's stack contract (a roll
  action takes nothing; a cast offer takes the spell and returns the level; an entry in
  the attack, Action, Bonus Action, React and Defend lists returns `done`, 1 when it
  went ahead and 0 when the player backed out, and the list spends only on 1).
- **detail** (optional): the dimmed right column ("1d8+3 Slashing", a cast offer's
  "2/3", a checklist row's remembered value).
- **enabled** (optional, default 1): when 0, the offer shows dimmed but readable: an
  entry that can't be taken right now (a Luck Point with none left). Rows are never
  reminders; the one exception is the rest checklist's Passive effects, where an
  enabled-0 row is an **info row** saying what the rest does ("Concentration (Bless)
  ends").
- **The owner is stamped by the engine:** the card whose hook answered. [Select]
  reads it everywhere.
- **Checklist rows add slots:** the state slots that hold the row's answer; the row
  is checked when they're set.

**Every list hook returns a list of offers,** possibly empty, except `turn.rows`
(`{label {allowed}}` rows) and the `spells.` hooks (spell lists). A card answers a roll
with at most one offer.

Collection, collapsing, dimming and [Select] are implemented once for all list hooks:
`roll.actions`, `save.actions`, `attack.list`, `cast.methods`, `action.list`, `bonusaction.list`, `reaction.list`,
`defend.list`, `setup`, `shortrest.rows`, `longrest.rows`.

## Hook index

Hooks are named `flow.stage`. Stages come in pairs: every `before` has an `after`,
every `start` an `end`. Lists are named for what they list. `setup` and
`roll.verdict` stand alone. A card's own transitions and verbs stay `on…` attributes
(below).

| Hook | Section | Fires |
|---|---|---|
| `roll.before`, `roll.after` | The roll flow | roll setup (once); after each roll step |
| `roll.actions` | The roll flow | the roll dialog's offer buttons |
| `save.actions` | The roll flow | another creature's save: offers beside its question |
| `roll.verdict` | The roll flow | the player picked a verdict (`verdict --`) |
| `cast.before`, `cast.after` | Spellcasting | the gate; a spell was cast |
| `cast.methods` | Spellcasting | the ways to cast a spell (slot levels, Ritual, free casts, charges) |
| `damage.before`, `damage.absorb`, `damage.zero`, `damage.after` | Damage and healing | modify; absorb; would drop to 0; after |
| `heal.before`, `heal.after` | Damage and healing | adjust or block healing; after healing |
| `effect.before`, `effect.after` | Conditions and effects | an effect is about to be added (can veto); one was added |
| `equip.before`, `equip.after` | Equipment | an item is about to be equipped or unequipped (can confirm or veto); one was |
| `turn.start`, `turn.end` | Combat | turn boundaries |
| `combat.start`, `combat.end` | Combat | entering and leaving combat mode |
| `turn.rows` | Combat | extra rows on the turn's rail (Haste's extra action) |
| `attack.list`, `action.list`, `bonusaction.list`, `reaction.list` | Combat | entries for the attack, Action, Bonus Action and React lists |
| `defend.list` | Combat | Defend: entries for being attacked |
| `msg.<name>` | Messages | another card sent this one `<name>` (`^Send`) |
| `shortrest.start`, `shortrest.end` | Resting | a short rest begins; it finishes (recharges) |
| `longrest.start`, `longrest.end` | Resting | a long rest begins; it finishes (recharges) |
| `shortrest.rows`, `longrest.rows` | Resting | rows for the rest checklists |
| `levelup.rows` | Character building | a card's rows on each level's checklist (`"Level" ^Context`) |
| `leveldown` | Character building | the Level dropped past a level: undo that level's picks |
| `levelup.before`, `levelup.after` | Character building | before Level increments; per-level automatic work |
| `setup` | Character building | a card's first-grant choices |
| `spells.prepared` | Spellcasting | the prepared set (a data answer, not offers) |
| `spells.show`, `spells.hide` | Spellcasting | spells listed with the prepared ones; spells left out of them (data answers) |

Not hooks, but code attributes on the card:
- **Lifecycle edges** (per instance): `onadd`, `onremove`, `onequip`, `onunequip`,
  `onattune`, `onunattune`.
- **Verbs:** `onuse`, `onedit`.
- **`prereq`** (feats): a qualification check over the definition, `-- 0/1`.
- **`viewdef`:** the widget row.

## Verb index

Every trap the model uses, in one place. Exact stack effects and data formats are in
the authoring guide's reference (support/card authoring.md, Part II). Names are
provisional.

| Group | Verbs |
|---|---|
| **Loops and math** | `list quote ^Each`, `n quote ^Times`, `list quote ^Filter -- list'`; `a b ^Min`, `a b ^Max`, `x list ^Contains` |
| **Context** | `key ^Context`; `value key ^SetContext` (a spell's own fields, for its effects); marks `key ^SetApplied`, `key ^Applied` (context fields); `^Self` → the current instance; `^CaptureContext -- {key value …}`, `context quote ^WithContext` |
| **Stats** | `^SetStat`, `^GetStat`; `time ^SpendTime` (spend the Action, Bonus Action or reaction: warns when spent, marks it) |
| **Roll builders** | `groups title ^RollPool` (generic); `groups title ^RollValues` → each die's value; `^SaveRoll`; `ability dc ^TargetSave` (another creature's, reported); `ability dc ^SaveNote` (on the next damage roll); `skill dc info ^CheckRoll`; `num die mod type ^DamageRoll`; `{ {num die mod type} … } ^DamageRolls` (several types in one roll); `^HealRoll` with a target; `name kind num die mod type ^SpellAttack` → hit / miss / crit; `^SpendHitDie`; `record ^Attack` (weapon records carry item and ability); `filter ^PickAttack` (0, or a quote choosing which weapons); `item ^WeaponAttack` (one weapon's record) |
| **Roll actions** | `num die mod type ^AddDice`; `die value ^SetDie`; `die ^UnrollDie`; `flag ^SetFlag`; `^RollDice`; `verdict ^EndRoll`; `text ^RollNote`; `filter ^PickDie` |
| **Roll readers** | `^Dice`, `die field ^DieInfo` (value, size, fresh, group, source, type, test), `^TestDice`, `flag ^HasFlag`, `^RollValue` (the interpreted value) |
| **Casting** | `spell ^Cast`; `spell level ^CastAt`, `spell maxLevel ^Prepay`, `spell level ^Resolve`, `level ^ExpendSlot`; `level ^SlotsLeft`; `n level ^RestoreSlots`; `^PickSlots`. Slot offers are built in; the `NoConcentration` mark skips Concentration |
| **Spellbook** | `^Spells`, `query ^SpellQuery`, `ability list ^LearnSpells`, `list ^ForgetSpells`, `list ^PrepareSpells`, `list ^UnprepareSpells`; `spell field ^SpellInfo`. Pickers are `^Choose` |
| **Damage and HP** | `amount type flags ^Damage`; `amount ^Heal` (runs the healing pipeline); `amount ^GainTempHP`; `^Die`; in `damage.before`: `type ^Resist`, `type ^Vulnerable`, `type ^Immune` (0 = any type) |
| **Effects** | `variant name ^AddEffect`; `name ^HasEffect` → count; `^AddDependent`, `^RemoveDependent`; `n name ^RemoveEffect` (newest first); `^EndSpell`; `^Prevent` (in `effect.before`, `heal.before`, `cast.before`, `equip.before` and `roll.before`) |
| **Instance state** | `^GetState`, `^SetState`, `^Variant`; pools: `^Remaining`, `n slot ^Spend`, `^Restore`; `^RemoveSelf`; `^UseSelf` (run Self's `onuse`); `^ApplyStats`, `^RevertStats` |
| **Items** | `^AddItem`, `^PutItemIn`, `^Equipped`, `^Attuned`; `amount ^Pay`, `variant n name ^RemoveItem`; `item field ^ItemInfo`; `query ^ItemQuery` (item names, for choices) |
| **Proficiencies** | `kind name ^Prof` → tier (with the fixed parent); `kind name tier ^GainProf`, `kind name tier ^LoseProf` |
| **Messages** | `card name args ^Send` → the card's `msg.<name>` result |
| **Features** | `variant name ^GrantFeature` (0 for no variant), `^RevokeGrants` (everything Self granted), `variant name ^Granted`, `^SetVariant`, `^ChooseFeat` |
| **UI** | `^Alert`, `^Remind` (once per card per firing), `^Confirm`, `title labels ^Menu`, `^Choose` (multi-pick, values), `^AbilityBumps`, `^Format`, `^Rand`; `title min max ^AskNumber`; `question ^Ask` → the answer to a shared question, asked once per roll |
| **Widgets** | `^Label`, `^Tile`, `^Spacing`, `^Check`, `^Spent`, `^Charges`, `^Value`, `^Fraction`, `^Options` |

## Execution rules

Engine invariants, from the crash review (BUGS.md). Cards never see them; they make
card code unable to crash the game.

1. **Code knows who it is.** Code run on behalf of an instance runs in a frame with
   Self = that instance (see "Context"). Arcane Ward's `cast.after` hook can't read
   Spellcasting's state.
2. **Removal is two-phase:**
   1. mark the instance *removing* (lookups no longer see it);
   2. run its `onremove`;
   3. unregister its hooks;
   4. cascade to its children;
   5. delete it by identity, never by a saved index.

   Removing Enlarge (whose `onremove` ends Concentration, which removes Enlarge
   again) can't free it twice.
3. **No callbacks for instances that are leaving.** A hook fire snapshots its
   callbacks; before each one runs, the engine checks that its owner is still live
   and not marked *removing*, and skips it otherwise. So **`onremove` is an
   instance's last word**: anything a card must do when it leaves belongs there,
   not in an event hook. A long rest that ends Concentration, which removes the
   spell's row, doesn't run that row's `longrest.end` against freed memory.
4. **Grants come from card code and the engine's flows** (creation, level-up,
   building a hand-made record), never from inside a stat notification.
5. **Callbacks run in instance id order** (oldest first) within one hook:
   deterministic, and stable across save and load.
6. **A callback that removes its own instance finishes:** its return value and the
   marks it set still count (Feather Fall's `0 ^Immune` before `^RemoveSelf`).
   An instance removed while its own `onadd` runs (its Source ended mid-add)
   finishes `onadd`, then goes; its hooks never register.
7. **The reacting instance of a group is picked once per firing** (rules hooks; the
   time-based ones run for every instance), so an oldest
   instance that removes itself doesn't hand the same firing to the next.
8. **A new instance's pools fill after its `onadd`.**
9. **HP never exceeds `MaxHP`:** when `MaxHP` drops, HP drops with it.

## Deferred

- **Companion trackers** (Simulacrum, familiars, summons): other creatures stay out
  of scope, including rolls they make with your numbers (~10 cards).
- **Free-text notes on instances:** deferred.
- **Class-gated rules:** attunement prerequisites ("requires attunement by a cleric or
  paladin") and item properties keyed to other classes' features (the Holy Symbol of
  Ravenkind's Turn Undead) stay prose for now. Alignment isn't tracked.
