# Batch 03 authoring notes

48 files, 55 cards (48 features + 7 companion effects I added: Ambusher,
Celestial Revelation, Draconic Flight, Stonecunning, Clockwork Device, Large Form,
Arcane Ward (E)).

Assumptions used throughout (none of these are documented; each is a guess):
- `^PickSpell` takes `0` as "no filter" and returns 0 when cancelled. The filter
  format isn't documented anywhere.
- `"school" ^SpellInfo` returns the school name hash (`"Abjuration"`), and
  `"level" ^SpellInfo` the base level. `^SpellInfo` takes the spell name hash (the
  same value `"Spell" ^Context` gives).
- `^AddDice` with num 0 adds a flat modifier (`0 0 2 0 ^AddDice`).
- In an `^Alert`/`^Format` with several `%d`, the deepest stack item fills the first `%d`.
- Weapon damage dice are group 0 (`^DieGroup`).
- A list hook (`bonusaction.list`, `reaction.list`) may return several offers. Only
  `roll.actions` says "one button per card".
- `levelup.before` → `levelup.rows` → `levelup.after` run in that order, and
  `MaxSpellLevel` already has its new value in the rows.
- `*.start` hooks run before that rest's rows are shown, so resetting a row's slot
  there makes the row usable again.

## Per-card problems

### Every feat with "Increase X or Y by 1, to a maximum of 20" (14 cards)
Polearm Master, Ritual Caster, Sentinel, Shadow-Touched, Skill Expert, Slasher,
Speedy, Spell Sniper, Telekinetic, Telepathic, War Caster, Weapon Master and
Tavern Brawler pick the ability; Resilient, Sharpshooter, Skulker and Shield
Master have it fixed.
- **Problem:** there's no choice type for "+1 to one of N abilities". `choice … "*"`
  sets the stat to 1 (not +1), and `bump` only does +2/+1 or +1/+1/+1. There's also
  no built-in cap at 20.
- **Did:** a 6-line `setup` row in every card. It picks from a `^Menu`, undoes any
  earlier pick, adds +1 only below 20, and remembers the stat name and whether it
  applied. `onremove` reverses it. The fixed-ability feats use `onadd` with a cap
  and an "applied" flag. That's a lot of copy-pasted code where mistakes are
  likely.
- **Need:** `asi: choice inc 1 {"STR" "DEX"}` (+1, capped at 20, reverts on removal)
  or a dedicated `asi:` attribute. The ASI feat itself would want `inc 2`/`inc 1+1`.

### Shadow-Touched, Telepathic, Telekinetic, Magic Initiate, Elf, Gnome, Tiefling, Spell Sniper
- **Problem:** these cards use a spellcasting ability other than INT ("the ability
  increased by this feat", or INT/WIS/CHA chosen). `SpellSaveDC` and
  `SpellAttackMod` are global, and nothing can override them for one cast.
  Fireball-style `onuse` code reads `SpellSaveDC`, so it shows the wrong DC.
- **Did:** a `cast.before` reminder with the correct DC and attack bonus when the
  chosen ability isn't INT. The spell's own `onuse` still shows the INT DC.
- **Need:** a per-cast ability override, for example `cast.methods` actions or
  `spells.prepared` entries carrying an ability, and `SpellSaveDC`/`SpellAttackMod`
  reading a `SpellAbility` context key.
- **Related:** Gnome's Minor Illusion and Tiefling's Thaumaturgy could also be on
  the wizard's own cantrip list. The reminder can't tell which source is casting.

### Feats and traits that grant spells (Shadow-Touched, Telepathic, Telekinetic, Magic Initiate, Elf, Gnome, Tiefling, Ritual Caster)
- **Problem:** the guide has both `spells.prepared` (always prepared) and
  `^LearnSpell` (spellbook). It doesn't say whether a spell that's in
  `spells.prepared` but not in the spellbook (often a non-wizard spell) can be
  chosen in the cast flow. It also doesn't say whether learned cantrips count
  against `KnownCantrips`.
- **Did:** cantrips → `^LearnSpell` (owned by Self). Levelled "always prepared"
  spells → `spells.prepared` plus a `cast.methods` free cast backed by a pool.
- **Ritual Caster:** I learned the two ritual spells into the spellbook, since
  Ritual Adept already casts rituals from it. That puts non-wizard spells in a
  wizard spellbook, which could then be prepared normally. That's wrong, but
  there's no "ritual-only" or "known but not preparable" state.

### Spell pickers in general
- **Problem:** `^PickSpell`'s filter format isn't documented. `^SpellInfo` has no
  class-list field, so "from the Cleric/Druid/Wizard list", "Wizard spell" and "any
  class's list" can't be checked. "flags" has no documented format, so the Ritual
  tag and "makes an attack roll" can't be checked either. The cancel value isn't
  documented. Spell hashes are 32-bit and may be negative, so `0 <` isn't a safe
  test; I used `0 =`.
- **Did:** pick with filter 0, then validate level and school with `^SpellInfo`
  and alert on failure. The rest is the player's call.

### Magic Initiate
- **Problem 1:** "repeatable, a different list each time" fits `policy: unique` with
  the list as variant. But the variant is chosen after the add, so two instances
  would both start at variant 0. I used `policy: many`.
- **Problem 2:** Spell Change is a recurring level-up row. Do row slots reset
  between level-ups? I cleared `chg` in `levelup.before`. The row's action is a
  ~15-line menu that duplicates the setup pickers, because an attribute can't call
  another attribute's quote. **Need:** named shared quotes per card (for example
  `def pickCantrip: [ … ]`), or a way to re-run a setup row.

### Savage Attacker
- **Automated**, but it needs a scratch list of new die values (`{ 0 0 … }` stored
  in a plain state slot) plus two accumulator slots. The guide doesn't say whether
  a runtime list may be stored in state, or how long it lives. "Weapon dice =
  group 0" is an assumption. A `^RerollGroupKeepHigher`-style verb, or
  documented scratch lists, would make this simple.

### "Once per turn" (Savage Attacker, Slasher, Tavern Brawler push, Celestial Revelation)
- **Problem:** `turn.start`/`turn.end` fire only on your turns, and there's no
  "any turn ended" event. Outside combat, no turn hook fires at all, so a
  once-per-turn flag set out of combat would never clear.
- **Did:** cleared the flag at `turn.start` and `turn.end`, and applied the limit
  only while `"Combat" ^Context` is set.
- **Need:** a per-turn mark that clears automatically (like `^Applied`, but scoped
  per turn), or a context key saying whose turn it is.

### Polearm Master, Shield Master, Breath Weapon, Weapon Master (weapon and Attack-action rules)
- **Problem:** no verb reads an item instance's name, weapon kind or shield bonus,
  so "only with a Glaive, Halberd…", "Shield's bonus to AC" (I assumed +2) and
  weapon-mastery kinds can't be checked. Nothing records "took the Attack action
  this turn".
- **Polearm Master:** I mutated the record from `^PickAttack`
  (`4 @ … !` to 1d4 Bludgeoning). The guide doesn't say whether that list is a copy
  or the weapon's real data. If it's shared, this corrupts the weapon.
- **Weapon Master:** Track only. The model has no mastery properties.

### Sentinel, War Caster, Polearm Master, Speedy (Opportunity Attacks)
- These are about movement and reach, which aren't modeled, so they stay prose.
  Sentinel got a `reaction.list` "Opportunity Attack (Sentinel)" offer that
  reminds Halt on a hit. Is there an engine-level Opportunity Attack entry these
  should hook into instead? Not documented.

### War Caster (Concentration save)
- **Problem:** the context doesn't say why a save is being made. `Source` is an
  instance, and no verb reads its card name.
- **Did:** a CON save while Concentration exists asks "is this to keep
  Concentration?". **Need:** a context key on the Concentration save (for example
  `Concentration` = 1, or `Purpose`).

### Illusory Self, Lucky (Disadvantage), Shield Master (Interpose)
- **Problem:** there's no hook for "a creature attacks/hits you" or "you are
  subjected to a half-damage DEX effect".
- **Did:** Illusory Self is a `reaction.list` offer, Lucky's Disadvantage is a
  Use, and Interpose is a `roll.actions` offer on every DEX save while holding a
  shield.

### Speedy
- **Problem:** there's no "wearing heavy armor" stat (`WearingArmor` is a counter
  for all armor).
- **Did:** inferred heavy armor from `WearingArmor > 0` and `ArmorDexCap = 0`, and
  re-synced the +10 in `onadd` and `equip.after`. The sync code is duplicated (no
  shared quotes). **Need:** `WearingHeavyArmor` (also useful for many other cards).

### Elf (Wood Elf), Large Form
- Speed changes are deltas (+5, "increases to 35"). If the base Speed isn't 30,
  "increases to 35" is wrong, but a delta is what the guide asks for.

### Darkvision / Blindsight / Tremorsense / Fly Speed (Aasimar, Dragonborn, Dwarf, Elf, Gnome, Orc, Tiefling, Skulker)
- There are no sense or fly-speed stats, so these stay prose on the species row
  or on a Track effect row (Stonecunning, Draconic Flight). Darkvision appears on
  7 of 10 species; a `Darkvision` stat would let the sheet show it.

### Choice slots and shared proficiencies (Skilled, Skill Expert, Crafter, Musician, Human, Elf)
- **Problem 1:** a `choice` slot "clears the flag when unpicked or removed". If the
  background or another feat also grants that proficiency, removing this card
  clears it anyway. Proficiency flags should probably be counters, like
  `CantWalk`.
- **Problem 2:** a choice's options are the stat-name fragments, so pickers show
  "AlchemistsSupplies" and "ThreeDragonAnteSet". **Need:** separate labels, or
  automatic stripping of spaces and apostrophes.
- **Problem 3:** Skill Expert's Expertise choice can't be limited to skills you're
  proficient in.
- **Problem 4:** Skilled offers 55 options (skills + every tool) in one Choose-3.
  That's long on a GBA.

### Feat (Wizard), Human (Versatile)
- **Problem:** there's no feat-picker verb. `^GrantFeature` needs a literal name,
  and nothing evaluates another card's `prereq`.
- **Did:** hard-coded `^Menu` lists of every 2024 General and Origin feat. The
  names must match the ROM's cards. I guessed the per-ability names "Resilient:
  Strength" … from the "Resilient: Constitution" card in this batch. Elemental
  Adept may also be per type in the ROM. This list will drift.
- **Need:** `"General Feats" ^PickFeature` (filtered by category and prereq).

### Arcane Recovery
- `^PickSlots` has no documented stack effect. I assumed
  `budget maxLevel -- levelsRecovered`. "Wizard level" is `Level` (no
  multiclassing).

### Arcane Ward
- `^State` only reaches Self, so the ward's HP can't live on the feature while
  the effect does the absorbing. Split: the feature creates the ward (once per
  Long Rest, on an Abjuration cast); the effect holds HP and handles absorb,
  regain on cast, the BA recharge, and the view. Works, but the split was forced.
- Hooks registered mid-flow: when the ward is created in the feature's
  `cast.after`, does the new effect's `cast.after` also run for the same cast? It's
  harmless here (HP is capped), but the guide should say.

### Expert Divination
- Automated by restoring the highest expended slot below the cast level, which is
  almost always what you'd want. Slot stats are reached through a list of names,
  because strings can't be built (`"L%dSlotsUsed"` + `^GetStat` isn't documented
  to work).

### Empowered Evocation
- "One damage roll of that spell" needs per-cast state. I reset a flag in
  `cast.after` and set it in the first damage `roll.before`. Is `cast.after`
  guaranteed to run before the spell's damage roll (announce → resolve)? I assumed
  yes from the flow order in 8.3.

### Improved Illusions, Telekinetic
- "Cast without Verbal components" can't be expressed: the `CantSpeak` gate is the
  engine's, and nothing waives it per spell. "Cast Minor Illusion as a Bonus
  Action" became a `bonusaction.list` offer calling `^Cast`. Does that cost the
  Action as well? Not documented. Range increases are prose.

### Memorize Spell
- There's no verb to prepare or unprepare a spell, so it's only a Short Rest
  checklist reminder (Track/remind).

### Healer
- No verb consumes an item charge (Healer's Kit). The target's Hit Die size is
  unknown (other creatures), so the player picks d6–d12. The once-per-rest limit
  per creature stays prose.

### Crafter
- The 20% discount stays prose (no purchase flow or hook). For Fast Crafting, the
  item names are guesses at ROM names ("Rope", "Iron Pot", …). I dropped
  Leatherworker's "Case" because I couldn't guess the 2024 item name. Nothing can
  check that you own the tools.

### Tavern Brawler
- Assumes the built-in Unarmed Strike does a flat 1 + STR, and adds `1d4 − 1`. The
  guide doesn't describe the Unarmed Strike's damage group.

### Goliath
- Six boons that share one pool and use different hooks: offers, `damage.before`
  with a confirm (Stone), `damage.after` with a confirm (Storm). Stone's Endurance
  pops a confirm on every hit you take while uses remain, which may be noisy.
  There's no "optional reaction" offer list for damage in progress (only
  `^Confirm`).
- Building conditional offer lists (Cloud's Jaunt only for Cloud) meant
  duplicating the Large Form offer, since there's no list concat or append verb.

### Aasimar, Dragonborn, Dwarf, Goliath, Gnome (pools for gated features)
- Pools always exist and show their widget, even before the unlocking level
  (Celestial Revelation at 3, Draconic Flight and Large Form at 5) or for the wrong
  lineage (Forest Gnome's Speak with Animals pool on Rock Gnomes). **Need:** an
  optional `[cond]` on pools, or pool visibility gated by a quote.

### Durations (Celestial Revelation, Draconic Flight, Large Form, Stonecunning, Clockwork Device)
- Effect rows persist; removal is by hand. Clockwork Device goes at `longrest.end`
  (≈ 8 hours). Celestial Revelation asks at `combat.end`. Draconic Flight ends on
  Incapacitated through `effect.after`.

## General

**Guide inconsistencies / confusion**
1. **`damage.before` contract vs its examples.** The contract is
   `amount type -- delta`, but the examples `"Fire" ^Resist 0` and
   `_ ^Variant ^Resist 0` leave 3 and 2 items. I wrote `_ _ "Fire" ^Resist 0`
   (consume both inputs, leave one delta). Either the examples or the contract
   are wrong; please fix whichever it is.
2. **`#` is both the list-length op and the comment marker.** The guide's own
   examples put `# comment` after code (`… ] ?    # only on saves`), and Lucky uses
   `: # 0 =` as the op. I put every comment on its own column-0 line *between*
   attributes. Can a `#` line sit inside an indented multi-line attribute? Not
   specified.
3. **Description parsing.** Lines like `Black: Acid`, `Drow: Level 1: …` and
   `Draconic Ancestors:` look like attributes. I separated attributes from the
   description with a blank line, as in the guide's example. The guide should say
   that the blank line is what ends the attributes.
4. **Checklist rows that recur** (`levelup.rows`, `shortrest.rows`,
   `longrest.rows`): rows are "checked when slots are nonzero", but nothing says
   whether slots reset each time. I reset them in the `.start`/`.before` hooks.
   A sentence on recurring rows is needed.
5. **Several verbs have no stack effect documented:** `^PickSpell` (filter
   format, cancel value), `^PickLevel`, `^PickSlots`, `^Menu` labels (list of
   string hashes?), and `^AddDice` with 0 dice.

**Missing model pieces (most impactful first)**
1. A "+1 ability, max 20" choice or ASI attribute: 17 of 48 cards in this batch.
2. A per-spell spellcasting-ability override: 8 cards.
3. A feat picker (`^PickFeature` with category and prereq).
4. Named, reusable quotes inside a card (for setup / level-up / rest duplication,
   and `onadd`/`equip.after` sync code).
5. Per-turn marks, or a "whose turn" context.
6. Item introspection: an instance's name/kind, an armor's bonus, a heavy-armor
   flag; plus an item-consume verb.
7. Senses and fly speed stats (Darkvision especially).
8. Prepare/unprepare verbs; a spell's class lists in `^SpellInfo`.
9. A context key telling a Concentration save apart from other saves.
10. Proficiency flags as counters, so choices don't clear proficiency that another
    source also grants.

**Suggestions for the guide**
- Add a worked **feat** example: prereq, ASI, a setup choice, and a granted spell
  with one free cast per Long Rest through `cast.methods` and a pool. Most of this
  batch is that pattern, and I had to invent all of it.
- Add a worked **species/lineage** example: a variant chosen in setup that drives
  cantrips, spells at levels 3/5 and a resistance, with undo when re-picked.
- Document loops over dice (a `^DieCount` loop and a `^TestDice` list loop) as
  idioms. I wrote them several times and they're easy to get wrong.
- State the evaluation semantics of `{ … }` with code inside (for example,
  `{ "s1" ^State }`). I relied on it.
