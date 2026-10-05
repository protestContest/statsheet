# Batch 04 notes

48 files, 50 cards: 48 listed cards, plus two companion effects I added (`=E The Third Eye` in
third-eye.txt and `=E Anchored` in climbers-kit.txt).

Honesty note: while checking my output directory I ran `ls -R` on `authoring-test/authored/`
and saw other batches' file names (e.g. `Effects/Other/darkvision.txt`,
`greater-comprehension.txt`). I did not open them or use them. They do suggest that a
"Darkvision" effect exists that The Third Eye could reuse, but the guide never lists the
existing effect cards, so an author can't know what's there to reuse (see General).

## Per-card issues

### Overchannel
- **Max damage:** I wrote it as a `roll.actions` offer on the spell's damage roll. A loop sets every die
  to its size. This works with the documented verbs, but I'm assuming `^SetDie` on an unrolled
  die counts as rolled.
- **Untestable conditions:**
  - "with a spell slot": the context has `CastLevel` but nothing says whether a slot was spent. A free
    cast from Signature Spells or Spell Mastery at level 1–5 would wrongly qualify.
  - "Wizard spell": `^SpellInfo` has no class-list field.
  - "on the turn you cast it": a damage roll replayed later with `^WithContext` still carries `CastLevel`,
    so the offer would show up on later turns too.
  - A `Slot` context key (slot level spent, 0 if free) would fix the first one. An `Origin`/`Replayed`
    marker would fix the last.
- **Backlash damage:**
  - **Rolling it:** there's no verb for "roll dice and then apply them to me". I used
    `{ {n 12 0} } title ^RollPool` and then `total "Necrotic" 2 ^Damage`.
  - **Immunity:** the guide says flag 2 = "ignores resistance". The rules also ignore Immunity, and the
    guide doesn't say whether flag 2 skips `^Immune`. Flag 1 ("unpreventable") isn't defined either. Does
    it skip `damage.before` entirely? Does it skip `damage.absorb`? (RAW, Arcane Ward should still absorb
    this.)
  - **Timing:** "Immediately after you cast it" can't be hooked, because there's no `cast.resolved`
    hook. `cast.after` runs *before* resolve. So the backlash happens inside the damage-roll action.
- **Escalating counter:** it's plain state with `longrest.end` reset plus `onedit`. A pool doesn't fit a
  count that goes *up*. A `counter` state type that resets on rest would help.

### Portent
- **Subclass level:** the blank text gives none. I used 3 (2024 Diviner), from my own knowledge.
- **Rolling the dice:** the two d20s are rolled automatically in `longrest.end` and kept in plain
  state. The guide's Portent pattern is elided (`…`), so I wrote the full offer myself.
- **Menu labels:** they had to be built with `[ … ] .` inside `{ }`. The guide doesn't confirm that
  `{ }` evaluates quotes-with-`.` and keeps only their results, but that's how I read "evaluate the
  items".
- **Advantage:** with Advantage/Disadvantage there are two test d20s. I set both to the foretold
  number (my ruling). The guide doesn't say how to "replace a D20 Test" under Advantage.
- **Once per turn:** not enforced. The app only knows *your* turns, and the limit also covers other
  creatures' turns.
- **Other creatures' tests:** handled through Use. It spends a roll and alerts the number.
- **`^Format` argument order:** with two `%d` I pushed d1 and then d2, assuming the first `%d` takes the
  deeper value. The guide's "consumed from the stack in order" is ambiguous about which end comes first.
- **Greater Portent (level 14):** it gives a third d20, and Portent's state only has two slots. The guide
  says nothing about how a later feature extends an earlier one's state. Neither "Greater Portent
  edits Portent" nor "Portent checks `"Greater Portent" ^Granted`" is described.

### Potent Cantrip
This only reaches Assist (reminders), and noisily.
- **Missed cantrip attacks:** `^SpellAttack` rolls damage only on a hit. There's no hook on the
  attack verdict, so I can't add "on a miss, roll the damage at half".
- **No access to the dice:** a feature can't read the cantrip's damage dice, and there's no "halve"
  verb or damage-roll flag.
- **Reminders:** I alert on every cantrip spell-attack roll and on every save-cantrip damage roll (a
  damage roll with no `Attack` context).
- **What would fix it:** an `attack.after` hook (`verdict --`) plus a way to roll the attack's damage
  at half, or a "Half" roll flag.

### Ritual Adept
- **The ritual flag:** the guide documents `spell "flags" ^SpellInfo` but not its encoding. I assumed
  it's a bitmask in letter order (V=1, S=2, M=4, C=8, R=16, E=32) and marked this clearly in a
  comment.
- **Unprepared spells:** I also don't know whether the cast picker offers unprepared spells at all. If
  it shows only prepared spells, a `cast.methods` offer for unprepared spells never shows up.
- **Ritual time:** there's no ritual flag in the context, so a feature can't tell a ritual cast from a
  normal one.
- **Ritual casting in general:** engine-side, but the guide doesn't say whether the standard ritual
  offer needs the spell prepared.

### Scholar
- **Proficiency requirement:** "a skill in which you have proficiency" can't be enforced. A `choice`
  slot has a fixed option list and no filter. Trusted to the player.

### Sculpt Spells
- **Subclass level:** the blank text gives none. I used 6 (2024 Evoker).
- **Reminder:** I put it on the damage roll of an Evocation spell with no attack. Non-damaging
  Evocations with saves get no reminder. Magic Missile gets one it doesn't need.
- **Where to hook:** `cast.after` would catch every Evocation, including Light and Shield-like spells
  where it's irrelevant. Nothing tells a feature whether the spell "affects other creatures" or "has a
  save". A `"save"` field in `^SpellInfo` (the ability, or 0) would let Sculpt Spells, Potent Cantrip,
  Overchannel and Empowered Evocation-like cards gate correctly.

### Signature Spells / Spell Mastery
- **`^PickSpell` is undefined.** The guide lists `filter ^PickSpell` but never says what `filter` is
  (a quote? a level? a flag?) or what a cancel returns. I assumed a predicate quote `spell -- 0/1`, and
  that cancel returns 0 or -1, so I check both.
- **Spell names are hashes, so cancel is ambiguous.** Spell "names" are 32-bit hashes, which can be
  negative or (in theory) -1, so -1 as "cancelled" isn't safe. Pickers should return 0 for cancel.
- **Casting time:** Spell Mastery's "casting time of an action" can't be filtered. `^SpellInfo` has no
  `"time"` field.
- **Free casts:** both use `cast.methods` for the free cast. Signature Spells uses two `pool [1] short`s.
  Spell Mastery is at will and returns the spell's own level.
- **`spells.prepared` must return a list,** but the spells are unset until setup. I guarded against
  zero entries with nested guards. Is it OK to return 0 in the list? Not specified.
- **Re-choosing:** `setup` rows: are they re-runnable from Edit? I added `onedit`s (duplicated code),
  because the guide says plain state needs one.
- **Optional long-rest swap:** done as a `longrest.rows` row whose "done" slot (`swapped`) I clear in
  `longrest.start`. The guide doesn't explain how *optional* checklist rows should work. A row is
  "checked when its slots are nonzero", so a once-per-rest row needs its own reset. I'm also assuming
  `longrest.start` runs before the rows are shown.
- **No subroutines:** there's no way to share code between `setup`, `onedit` and rows, so the same pick
  code appears three times.

### Spell Resistance
- **Advantage on saves against spells:** this is easy with the `SaveSource` shared question.
- **Resistance to spell damage:** incoming damage has no source context, so I `^Confirm` on *every* hit
  you take. That's noisy. It needs a shared question for damage too ("DamageSource": Spell/Magic/
  Nonmagical), or a source field on the damage-entry dialog.

### Spellcasting
This was the hardest card: it isn't clear what the engine does and what the card does.
- **What I assumed the engine does:**
  - slots
  - prepared-count stats and the prepare UI
  - changing prepared spells on a long rest
  - INT as spellcasting ability
  - focus/components
- **What I authored:**
  - **Setup:** 3 cantrips + 6 level-1 spells, as nine setup rows that `^LearnSpell`.
  - **Level-up:** two spells each level, plus a cantrip at levels 4 and 10, as `levelup.rows` with
    slots reset in `levelup.before`.
  - **Long rest:** an optional cantrip swap in `longrest.rows`.
  - **Use:** copy a found spell (`^Pay` 50 GP/level, then `^LearnSpell`) or copy into a backup book
    (`^Pay` 10 GP/level).
- **Open questions:**
  - Does the engine already do any of this (the "Spellbook" page)? If it does, my rows double up.
  - Does `levelup.rows` run once per level gained, or once per level-up session?
  - Is `MaxSpellLevel` already updated when the rows show?
- **Repetition:** nine near-identical rows. A "pick N spells" row primitive (e.g. a
  `spells: choice-spell 6 [filter]` state type, like `choice`) would cut ~60 lines to one.
- **Building a list from a stack value:** `^ForgetSpells` takes a list, and there's no documented way
  to build `{ x }` from a value on the stack. I stored it in state first. A `^ForgetSpell` (single)
  verb would help.
- **"Wizard spell" can't be checked** (no class-list info).

### The Third Eye
- **Companion effect:** I added `=E The Third Eye` with the benefit as its variant, and ended it at
  `shortrest.start`/`longrest.start`. Is an author allowed to add a companion effect to a *feature*
  file? The guide only mentions spells having companions.
- **Darkvision and reading languages:** not modeled at all. There's no senses stat in the namespace
  and no darkvision effect listed in the guide, so this is Track (a row). A list of existing reusable
  effect cards (Darkvision, Blindsight, Resistance, conditions…) would let authors add
  `120 "Darkvision" ^AddDependent` instead of inventing names.
- **See Invisibility:** a `cast.methods` free offer, plus `action.list` and `onuse` that `^CastAt`
  level 2. I wasn't sure whether `cast.methods` is consulted for a spell you don't know or haven't
  prepared, hence the extra `^CastAt` paths.
- **Bonus action and Use:** the bonus-action offer and the Use repeat the same code. Can an offer
  call the card's own `onuse`? A `^UseSelf` verb would avoid the duplication.

### Wizard Subclass
- **The `Subclass` stat:** it's listed but its value isn't defined. I assumed it holds the subclass name
  hash and that setting it drives the grant sweep. I used set-with-restore through a setup-row menu.
- **The `Class` stat:** it isn't documented either (who sets it — the class card?), so I didn't touch it.

### Wizard (class card)
- **Undocumented class-card contract.** The guide only mentions `abilities:`. I had to decide:
  - whether the class card sets `HitDieType` (set-with-restore, assuming 6 means d6);
  - save proficiencies;
  - Simple Weapon proficiency;
  - skill choices (`choice 2 … "*Prof"`);
  - starting equipment (a setup row with `^AddItem`).
- **The `abilities:` seed order** is `{STR DEX CON INT WIS CHA}`. I used the 2024 suggested array
  8/12/13/15/14/10.
- **Flag proficiencies vs deltas:** the guide says proficiency is a flag set to 1, cleared only if your
  card set it. That forces a remember-slot per flag (pint/pwis/psimple), which is verbose. Making
  proficiency flags counters (like `CantWalk`) would allow plain `+1`/`-1` deltas.
- **Item names in `^AddItem`** ("Quarterstaff", "Robe", "Spellbook", "Scholar's Pack") are guesses. The
  guide has no item name list. The "Arcane Focus (Quarterstaff)" option has no obvious item.
- **Description parsing risk:** the description starts with lines like `Primary Ability: Intelligence`
  and `Hit Point Die: D6 per Wizard level`. These look like `key: value` attributes. I left a blank line
  before them, but the guide doesn't say whether a blank line ends the attribute block, or whether
  attribute keys can contain spaces.

### Heroic Inspiration
- **Category:** no `category` value fits a general rule. I omitted it.
- **Level:** `level: 1` with no class makes it belong to every character (per section 11).
- **The stat is a resource, not a reversible delta.** Spending and gaining change `HeroicInspiration`
  directly. The guide's "deltas, not sets / reverse in onremove" rule doesn't really apply to resources
  (`Gold`, `HeroicInspiration`, `DeathFails`). Worth a sentence in section 4.
- **Rerolling:** I used `^UnrollDie` + `^RollDice` (visible reroll), after `^PickDie`. The guide says
  `roll.after` rerolls are private via `^Rand`/`^SetDie`, but doesn't say which form an offer action
  should use.

### Items (general)
- **Price rounding:** "round fractions down, minimum 1" makes Candle (1 CP), Ink Pen (2 CP), Ladder
  (1 SP), Lamp (5 SP) and Blanket (5 SP) all cost 1 GP. That's a 100× error for a candle. Consider
  storing prices in CP or SP.
- **Generic cards with variable prices** (Ammunition, Arcane Focus, Druidic Focus, Holy Symbol): one
  `price` can't express "Crystal 10 / Orb 20 / Staff 5". I used the lowest or most common price.
  Variants for items aren't described.
- **Light sources** (Lantern, Hooded Lantern, Lamp, Candle): light isn't modeled, and "burns Oil" can't
  be automated because there's no verb to consume a *different* item (`^AddItem` with a negative count?
  a `^RemoveItem`/`^HasItem` pair?).
- **"While in a Bedroll" / "wrapped in a Blanket":** I modeled these as `wearable` + `equipped` scope
  so the hook only runs while you're in it. That's a stretch of "wearable" but works. The extreme-cold
  check is a `^Confirm` on CON saves, because there's no environmental context. A shared question
  (`"SaveSource"` could get an "Environment" answer, or a `"Hazard"` key) would avoid per-item confirms.
- **Book:** the +5 bonus needed a flat modifier. The guide has `^AddDice` with `num die mod type`, so I
  used `0 0 5 0 ^AddDice`, assuming 0 dice with a mod is valid. A documented flat-bonus idiom would help.
- **Optional vs mandatory for conditional item bonuses:**
  - Crowbar ("Advantage where leverage applies") and Book ("consulting") involve a choice to use the
    item, so I made them offers.
  - Costume and Blanket are passive states with a situational condition, so I made them `roll.before`
    `^Confirm`s.
  - The guide's rule ("mandatory → roll.before, optional → offer") doesn't cover *mandatory but
    situational* well. Should it be an offer or a confirm?
- **Bundled items with per-unit use** (Iron Spikes ×10, Healer's Kit 10 uses): stackable items can't
  have state, so I made them non-stackable with a `pool [10] never` and return consumed=1 when the
  last unit is spent. This works, but buying two bundles makes two rows.
- **Packs:** `contains` with assumed item names ("Oil", "Rations", "Torch", "Map or Scroll Case",
  "Paper", "Parchment"). The guide says `contains` is "a container's starting contents, or a pack's
  bundle". Should a pack have `flags: container`? I didn't set it. Does adding a pack unpack it?
  Unclear.
- **Hunting Trap:** it's ambiguous who is trapped. If it's you, the damage and Speed 0 aren't
  automated (that would need an effect). I used a Use menu instead (set / spring and roll 1d4 /
  free-check).
- **Utilize actions:** the Use / `onuse` items (Ball Bearings, Caltrops, Chain, Grappling Hook) don't
  show up in the combat action checklist. Should items add an `action.list` "Utilize" offer? The guide
  only says spells appear automatically.

## General

1. **Undefined verb signatures are the biggest blocker.** Signature Spells, Spell Mastery,
   Spellcasting and Ritual Adept all depend on details the guide doesn't give:
   - `^PickSpell`'s filter and cancel value;
   - `^SpellInfo "flags"` encoding;
   - `^SpellInfo "school"` return type (I assumed a name hash);
   - `^Choose`'s `disabled`/`current` arguments;
   - what `^Label`/`^Value` push.
   One line each would remove most of my assumptions.
2. **Missing `^SpellInfo` fields:** casting time, save ability, attack/no-attack, damaging or not, and
   class list. Many Wizard features gate on these (Sculpt Spells, Potent Cantrip, Overchannel, Spell
   Mastery).
3. **Missing hooks and context keys:**
   - an attack-verdict hook (`attack.after`);
   - a "cast resolved" hook (after `onuse`);
   - a context key for "slot spent / slot level";
   - a damage-source key for incoming damage;
   - a "replayed" marker for `^WithContext` rolls.
4. **Missing verbs:**
   - remove/consume an item (`^RemoveItem`, `^HasItem`);
   - forget a single spell;
   - call own `onuse`;
   - a flat roll modifier;
   - "halve this damage".
5. **No code reuse:** pick-a-spell rows get duplicated across `setup` / `onedit` / `levelup.rows` /
   `longrest.rows`. Either let `onedit` re-run `setup` rows automatically, or add a spell-choice state
   type (`spells: spellchoice 2 [filter]`) that the engine handles like `choice`, including
   always-prepared and learn/forget.
6. **Class-card contract is missing:** which stats it sets (`HitDieType`, `Class`, save profs), how
   starting equipment works, and what the engine does for Spellcasting. Without this, authors will
   either duplicate engine behavior or leave it out.
7. **Optional checklist rows:** document how a once-per-rest optional row resets its "done" slot.
8. **Reusable effect catalogue:** the guide should list existing shared effects (conditions,
   Darkvision, Resistance, Spell, Concentration) so feature authors reuse them instead of inventing
   companions.
9. **File format:** say whether a blank line ends the attribute block, and whether keys may contain
   spaces. Several class/background texts start with `Label: value` lines.
10. **Prices:** whole-GP prices lose cheap items badly. Store CP.
11. **Noise:** several "Assist" solutions are a modal `^Alert`/`^Confirm` on every matching roll
    (Potent Cantrip, Spell Resistance, Costume, Bedroll). A non-modal reminder (a dim line in the roll
    dialog, e.g. `text ^Note` in `roll.before`) would be a much better fit for "remind at the moment
    it matters".
