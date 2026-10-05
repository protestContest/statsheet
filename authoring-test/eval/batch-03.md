# Batch 03 evaluation

48 files, 55 cards: 48 features plus 7 companion effects the author added (Ambusher,
Celestial Revelation, Draconic Flight, Stonecunning, Clockwork Device, Large Form,
Arcane Ward (E)).

Method: for every card I compared the blank rules text, the authored card and the
`res/` original, and checked the code against the guide (`support/card authoring.md`)
and the model (`support/model.md`). I traced the stack on every path of every
non-trivial attribute. The "+1 ASI" setup row appears in 14 cards with identical
code, so I traced it once (it is correct) and diffed the copies. The four Savant
cards are the same template with different school names. Every authored description
matches the blank rules text exactly.

Grades: **A** correct and complete within the model's limits, **B** minor issues,
**C** significant rules or model error, **F** broken or wrong.

## Per-card results

### General feats

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Polearm Master | B | Automate (ASI), Assist (butt-end attack) | better | The Bonus Action offer modifies the `^PickAttack` record in place (`: 4 @ : 0 1 ! : 1 4 ! 2 "Bludgeoning" !`). If that list is the weapon's real data rather than a copy, this permanently changes the weapon to 1d4. The model says riders should "build a new record" (`{"weapon" r 1 @ r 2 @ r 3 @ {1 4 "Bludgeoning"}}`). The polearm-only and Attack-action conditions are left to the player (fine). Reactive Strike is prose (fine). |
| Resilient: Constitution | A | Automate | same (slightly better) | Turns "lack save proficiency" into the prereq `SaveCONProf 0 =`, which is sensible. Proficiency is remembered and cleared only if this card set it. |
| Ritual Caster | B | Automate (ASI), Assist (spells) | same | The two rituals are learned into the wizard spellbook, so non-wizard spells become preparable and slot-castable. The author flagged this, and the original had the same leak through `preparedspells`. The Ritual tag and "any class's list" are not checked, because the `^SpellInfo "flags"` format isn't documented. Re-pick correctly forgets the old spell. |
| Sentinel | A | Automate (ASI), Assist (Guardian/Halt) | better | Adds an "Opportunity Attack (Sentinel)" React offer: `^Attack 0 > [ Halt alert ] ?`, stack clean on both paths. It duplicates the engine's built-in Opportunity Attack entry (model, "Reactions"), which the guide never mentions. Halt is reminded only on this entry, not on the built-in one. |
| Shadow-Touched | A | Automate (free casts), Assist (DC) | better | Spell row checks level 1 and Illusion/Necromancy school. Two pools, a `cast.methods` free-cast action that returns `-1` on an empty pool, and a `cast.before` reminder of the WIS/CHA DC and attack bonus. All contracts check out. |
| Sharpshooter | A | Automate (ASI), Track | same | Leaving cover and long range as prose is correct, since neither is modeled. |
| Shield Master | A | Automate (ASI), Assist (Bash, Interpose) | better | The prereq now checks `ShieldTraining`, which the original couldn't. Interpose is a once-per-roll offer on DEX saves while holding a shield, using a +2 flat group (the shield's real bonus can't be read). Nit: Shield Bash could be an offer on melee damage rolls while holding a shield (the moment it applies) instead of a free-floating Bonus Action entry. |
| Skill Expert | A | Automate | better | `choice 1 … "*Prof"` and `choice 1 … "*Exp"` slots. Expertise can't be limited to skills you're proficient in (guide/model gap). The picker shows option labels like "AnimalHandling". |
| Skulker | A | Automate (Initiative), Assist (Ambusher) | better | Initiative Advantage is automatic. `combat.start` adds an Ambusher row whose `roll.before` asks about the target's turn. It removes itself at your second `turn.start` or at `combat.end`, a good fit for "first round". Blindsight is prose, though the model has a Blindsight sense row (see Patterns). |
| Slasher | A | Automate (ASI), Assist (Slow), Track (Daze reminder) | better | Daze reminder on Slashing crit damage. Slow is a once-per-turn offer, approximated with state plus `Combat` (see Patterns). |
| Speedy | A | Automate | better | +10 Speed only out of heavy armor, inferred as `WearingArmor 0 > ArmorDexCap 0 = &`. I traced the sync quote: it acts only when `heavy == fast`, which is the inconsistent state, so it's correct. It runs in both `onadd` and `equip.after`. The original applied +10 unconditionally. |
| Spell Sniper | A | Automate (ASI, cantrip), Assist (attack bonus) | better | "Requires an attack roll" can't be checked (`flags` format undocumented). The `cast.before` reminder shows the attack bonus for WIS/CHA. |
| Telekinetic | A | Automate (ASI), Assist (Shove DC) | better | Shove moved from `onuse` to `bonusaction.list`, which is right, and the DC uses the chosen ability's modifier. Mage Hand goes through `spells.prepared`, while other cards grant cantrips with `^LearnSpell` (inconsistent; guide gap). No-V/S casting is prose. |
| Telepathic | A | Automate (free cast), Assist (DC) | better | Same free-cast and DC-reminder pattern as Shadow-Touched; contracts correct. |
| War Caster | A | Assist | same | A `roll.before` confirm on CON saves while Concentration exists, then Advantage. This is mandatory text, so `roll.before` is correct (the original used an optional offer). The original gated precisely on `^RollSource`; the new context has no way to read the save's initiator by name, so the confirm is the best available. It's noisy for non-Concentration CON saves. |
| Weapon Master | B | Automate (ASI), Track | worse | Mastery properties aren't modeled, so Track is reasonable. But it dropped the original's long-rest reminder ("you may change your two mastery weapons"). The guide asks for a reminder "at the moment it matters", so a `longrest.rows` or `longrest.end` reminder was expected. |

### Origin feats

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Alert | A | Automate (PB to Initiative), Track (swap reminder) | same | The delta is re-synced in `levelup.after`, and the swap reminder is skipped while Incapacitated. The reminder fires at `combat.start`, which may come before or after the Initiative roll (the model is ambiguous). The original fired it after the roll. |
| Crafter | A | Automate (tools), Assist (Fast Crafting) | better (original was a stub) | All 21 Fast Crafting item names exist as `=I` cards in `res/`. "Case" was dropped, though `Map or Scroll Case` exists. The discount is prose (no purchase hook). |
| Healer | A | Assist (Battle Medic), Automate (rerolls) | better (stub) | The reroll loop is correct (I traced the stack). It's gated to heal rolls inside a spell or started by this card (`"Source" ^Context ^Self =`), which matches "a spell or this feat's Battle Medic". Battle Medic's target is hard-coded "Other", so tending yourself isn't possible (passing 0 would ask). Kit consumption is prose. |
| Lucky | A | Automate (pool), Assist | same | The Advantage offer follows the guide's example and also gates on existing Advantage. Disadvantage is a Use. Nit: no `pinned: 1`, although the model lists Lucky among the default pins. |
| Magic Initiate | B | Automate (free cast), Assist (DC) | same | (1) The "Spell list" row ignores a variant set by the grantor. Sage, Acolyte and Guide grant `"Wizard"`/`"Cleric"`/`"Druid" "Magic Initiate"`, and the player is still asked to pick a list, which can overwrite the variant. The original dropped the row when the variant was already set. (2) `policy: many` with the stated reason "both start at variant 0" is weak: `unique` keyed by variant works once the first instance's setup has set its variant. (3) The Spell Change row clears `chg` in `levelup.before`, so reopening an older level's checklist shows the row unchecked. The ~15-line duplicated picker (I traced it) is correct. |
| Musician | A | Automate (instruments), Track (reminder) | better (stub) | Reminds at `shortrest.end` and `longrest.end` with the PB count. It would double-fire if a long rest also fires `shortrest.end` (not specified). |
| Savage Attacker | A | Automate | better (stub) | Rerolls group-0 dice privately into a scratch list and keeps the higher total; I traced both loops and the `( : ) "rr" ^State ; ; !` store, and they're correct. It relies on three undocumented assumptions: weapon dice are group 0, a runtime list may be kept in plain state, and there are at most 20 dice. Once per turn is approximated with `Combat`. |
| Skilled | A | Automate | better (stub) | `policy: many` and a 55-option Choose-3. The list matches the 2024 tools exactly. The long list is a UX concern on a GBA. |
| Tavern Brawler | A | Automate | better (stub) | `1 4 -1 "Bludgeoning" ^AddDice` on top of the flat 1+STR unarmed group gives 1d4+STR, which matches the model's description of Unarmed Strike. The reroll loop is correct. **Input-data issue:** 2024 Tavern Brawler is an Origin feat with no ASI. The blank text's "Raises Strength or Constitution by 1" is from 2014, and the author faithfully implemented it. |
| Tough | A | Automate | same | Re-syncs to 2×Level in `levelup.after` (works for any level change). |

### Species

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Aasimar | A | Automate (resistances, Light), Assist (Healing Hands, Revelation) | better | `damage.before: _ _ "Necrotic" ^Resist "Radiant" ^Resist 0` respects the contract. Celestial Revelation is a level-gated Bonus Action offer that adds the variant row. Darkvision is prose, while the original added a `Darkvision` row (see Patterns). Healing Hands is a Use rather than an `action.list` entry (it's a Magic action), which is acceptable. |
| Celestial Revelation (E) | A | Assist / Track | new | `policy: replace` with variants. The Necrotic Shroud DC appears on add, the once-per-turn +PB is an offer (`0 0 PB type ^AddDice`), and Inner Radiance reminds at `turn.end`. `combat.end` offers removal. "Once on each of *your* turns" isn't enforced off-turn (the model has no turn owner). |
| Dragonborn | A | Automate (resistance), Assist (breath) | better | Ancestry→type table is correct for all 10. The breath goes in `attack.list` (it replaces an attack); DC 8+CON+PB, `CantripBonus` d10 (1/5/11/17 matches), and a uses detail. The level-5 flight offer adds a row. Darkvision is prose. |
| Draconic Flight (E) | A | Track | new | `effect.after: _ "Incapacitated" = [ ^RemoveSelf ] ?` matches the contract. The 10 minutes are by hand. |
| Dwarf | A | Automate | better | Toughness is re-synced at level-up. Poison resistance, plus Advantage via the shared `"SaveCondition" ^Ask` (the original left this as prose). Stonecunning is a pooled BA offer that adds a row. Darkvision 120 is prose. |
| Stonecunning (E) | A | Track | new | A plain reminder row. Nit: it never auto-expires; `longrest.end: ^RemoveSelf` would at least clear it. |
| Elf | A | Automate, Assist (DC) | better | The lineage row undoes the earlier cantrip and speed, then sets variant, cantrip, L3/L5 spells and the +5 Wood Elf delta (I traced the stack). Fey Ancestry uses the shared question. Keen Senses is a choice slot. There are level-gated `spells.prepared` and free casts, and a High Elf long-rest swap row. Drow Darkvision 120 is prose. |
| Gnome | A | Automate, Assist | better | Gnomish Cunning is automatic. The Forest Gnome free-cast pool is gated by variant. The Minor Illusion DC reminder is correct. Clockwork Device is a Use that adds a `policy: many` row, cleared at `longrest.end` (≈8 h). The Speak with Animals pool shows for Rock Gnomes (model gap). |
| Clockwork Device (E) | A | Track | new | — |
| Goliath | B | Automate / Assist (all six boons) | better (but loses Speed) | **Missing Speed 35** (2024 Goliath). The blank text omitted it, but the original applied `Speed 5 +`. Stone's Endurance is a correct `damage.before` (confirm → `^RollPool` → `-min(amount,roll)`), but it spends the boon before the roll, so dismissing the roll loses the use. Storm's Thunder is a `damage.after` confirm. Fire/Frost/Hill share one offer with a menu-free variant switch. Powerful Build confirms on Athletics/Acrobatics checks while Grappled. |
| Large Form (E) | A | Automate | new | Speed +10 delta, reversed, plus Advantage on STR checks. The 10 minutes are by hand. |
| Halfling | **C** | Automate (intended) | worse as written | **Stack bug in Luck.** The inner quote is `[ : ^DieFresh 0 = [ _ ] ? : ^DieValue 1 = 0 = [ _ ] ? : 20 ^Rand ^SetDie ] .` with the die index on the stack. The two guard paths drop the index, but the reroll path `: 20 ^Rand ^SetDie` dups it and leaves it there. On exactly the case that matters (a fresh 1), the loop's `list i` frame becomes `list i die+1`, and the next `\ : #` takes `#` of a non-list. Fix: `20 ^Rand ^SetDie` without the `:`. Brave (shared question) is correct and an improvement over the original's prose. |
| Human | A | Automate | same | The Skillful choice slot and the Versatile hard-coded Origin-feat menu (all 10 names exist in `res/`) use `^RevokeGrants` on re-pick. Resourceful sets `HeroicInspiration` to 1 at `longrest.end` only if it's 0 (a resource, so an absolute set is fine). The model has `^ChooseFeat`, which the guide omits. |
| Orc | A | Automate (temp HP, Relentless), Assist | better | `damage.zero` contract correct: "not killed outright" is `leftover < MaxHP`, followed by a confirm, then `^Spend` as the return value. Adrenaline Rush applies temp HP from a short-rest pool. Darkvision is prose. |
| Tiefling | A | Automate, Assist | better | All three legacy tables are correct. Resistance, cantrip, L3/L5 spells and free casts follow the Elf pattern. Thaumaturgy is learned silently. |

### Wizard

| Card | Grade | Tier reached | vs original | Issues |
|---|---|---|---|---|
| Abjuration Savant | **C** | Automate (first two spells only) | worse | **The recurring free spell never appears.** It relies on `levelup.after` running after `levelup.rows`, but the model says level-up "fires `levelup.after` … *then* opens the level's checklist". So `levelup.after: MaxSpellLevel "seen" ^SetState` updates `seen` before the rows are collected, `MaxSpellLevel "seen" ^State >` is false, and the row is never offered. Fix: record `seen` in `levelup.before`, or gate on the odd levels 5–17 as the original did. The setup rows are correct (school and level checked, forget on re-pick). "Pick a Abjuration" is a typo. There's no `class: Wizard` (only `subclass:`), unlike the original. |
| Arcane Recovery | A | Assist | same | A short-rest row with budget `Level 1 + 2 /`, max level 5, a long pool spent only on success, and `done` reset at `shortrest.start`. Relies on a guessed `^PickSlots` contract (undocumented). |
| Arcane Ward | A | Automate | better | Splitting the feature (creation) from the effect (HP) is forced by Self-only state, and it's clean. `damage.absorb` returns `min(amount,hp)` and decrements, and absorbing comes after resistance as the rules require. Regain on Abjuration slot casts and the BA recharge (`^AskNumber` → `^ExpendSlot`) are both capped. There's `onedit` and a Value widget. Nit: no `pinned: 1` (the model lists Arcane Ward as a default pin). |
| Arcane Ward (E) | A | Automate | new | — |
| Divination Savant | **C** | Automate (first two only) | worse | Same `levelup.after` ordering bug as Abjuration Savant. |
| Empowered Evocation | A | Automate | better | Resets per cast in `cast.after` and adds +INT as a flat group on the first damage roll of an Evocation spell. It relies on announce-before-resolve, which the model confirms. A replayed later-turn roll can get it again if a different spell was cast in between (edge case). |
| Evocation Savant | **C** | Automate (first two only) | worse | Same ordering bug. |
| Expert Divination | A | Automate | same | Automatically regains the highest expended slot below min(cast-1, 5). The loop's stack is correct; the alert consumes the level. The player could prefer a lower slot, but can fix it by hand. |
| Feat | **C** | Assist | worse | Hard-coded list of 59 feats, because the guide doesn't document `^ChooseFeat` (it's in the model). **Six entries don't exist in the ROM:** `"Fey-Touched"` (the ROM has `Fey Touched`) and `"Resilient: Strength/Dexterity/Intelligence/Wisdom/Charisma"` (only `Resilient: Constitution` exists). `^GrantFeature` on these fails. Prerequisites ("for which you qualify") aren't checked at all, so for example Heavy Armor Master can be taken without Heavy Armor Training. Levels 4/8/12/16 are correct. |
| Illusion Savant | **C** | Automate (first two only) | worse | Same ordering bug. |
| Illusory Self | A | Assist | same | `pinned: 1`, a short pool, and a React offer. The Use restores the pool by `^ExpendSlot` of level 2–9. |
| Improved Illusions | A | Automate, Assist (BA cast) | better | The conditional learn in `onadd` uses the guard to skip learning if Minor Illusion is already known (a fixed grant, not a choice). The replacement cantrip is a setup row. The Bonus Action offer casts Minor Illusion, but whether `^Cast` also charges the Action is undocumented. "Doesn't count against cantrips known" isn't handled: it's unclear whether a `KnownCantrips` +1 delta is needed (guide gap). No-Verbal is prose. |
| Memorize Spell | B | Track | worse | A short-rest reminder row only. The model has `^SwapSpell`/`^PrepareSpell`, which the original used (`[ _ ^SwapSpell 0 0 ]`), but the guide doesn't document them, so the author couldn't reach Assist. |

### Grade counts

| Grade | Count |
|---|---|
| A | 43 |
| B | 6 (Polearm Master, Ritual Caster, Weapon Master, Magic Initiate, Goliath, Memorize Spell) |
| C | 6 (Halfling, Abjuration/Divination/Evocation/Illusion Savant, Feat) |
| F | 0 |

Compared with the originals (48 feature cards; the 7 companions are new): 28 better,
12 same, 8 worse. The worse ones are Weapon Master, Halfling, the four Savants, Feat and
Memorize Spell. Most of those regressions come from guide gaps, not from author judgment.

## Patterns

### Strengths (consistent across the batch)
- **Stack contracts are almost always right.** I traced every hook, offer action and
  row action. The only contract violation in 55 cards is Halfling's loop.
- **Mandatory goes in `roll.before`, optional in an offer, always-beneficial is
  automatic.** This is applied correctly everywhere: Bless-style riders, Lucky, Healer
  and Tavern Brawler rerolls, Elemental-Adept-style rerolls, War Caster.
- **No choices in `onadd`.** Every pick is a `setup` row or a `choice` slot, which fixes
  the original species cards that opened menus in `onadd`.
- **Ownership is right.** Every companion row goes through `^AddDependent`. Learned
  cantrips and spells are owned by the card and forgotten on re-pick. Every delta is
  reversed in `onremove` (and only if the card applied it).
- **Shared questions** (`SaveCondition`) replace prose on Dwarf, Elf and Halfling Brave.
- **Assumptions are documented.** The notes list every guessed contract, which made
  this review fast.

### Recurring problems and where they come from

| # | Pattern | Cards | Source |
|---|---|---|---|
| 1 | **Level-up hook order guessed wrong.** The author assumed `levelup.before → rows → levelup.after`; the model runs `levelup.after` *before* the checklist. Every "on a new slot level" row is dead. | 4 Savants (C); Magic Initiate's `chg` reset is fragile for the same reason | **GUIDE**: §8.8 lists the hooks but never states their order or how recurring-row slots are reset. The model has the order. |
| 2 | **"+1 to one of N abilities, max 20" has no state type.** A 6-line `^Menu` row is copy-pasted into 14 cards, plus a capped `onadd` in 4 more. The copies are correct, but it's the largest source of code in the batch. | 18 feats | **MODEL** gap: `bump` covers only +2/+1 and +1/+1/+1. Needs `choice inc 1 {…}` with a cap. |
| 3 | **Verbs that exist in the model aren't in the guide**, so the author hard-coded or downgraded: `^ChooseFeat` (Feat and Human hard-code lists, and Feat gets 6 names wrong), `^SwapSpell`/`^PrepareSpell` (Memorize Spell stuck at Track). Undocumented contracts led to guesses: `^PickSpell` filter and cancel value, `^PickSlots`, `"flags" ^SpellInfo`, `^Menu` labels. | Feat (C), Memorize (B), Arcane Recovery, Ritual Caster, every spell picker | **GUIDE** omission |
| 4 | **Senses left as prose.** The model's effect map has Senses as Track rows (`Darkvision (60 ft)`), and the originals add `"Darkvision" ^AddDependent` (`res/Effects/Other/darkvision.txt` exists). The authored cards dropped these rows: a visible regression on 7 species and Skulker's Blindsight. I didn't downgrade, because the species row still carries the text. | Aasimar, Dragonborn, Dwarf, Elf, Gnome, Orc, Tiefling, Skulker | **GUIDE** omission (no Senses section, and no list of existing reusable effects) |
| 5 | **Per-spell spellcasting ability** handled by a `cast.before` reminder of the right DC and attack bonus, while the spell's own `onuse` still alerts the INT DC. Consistent and correct within the model, but it duplicates code 8 times and shows two DCs. | Shadow-Touched, Telepathic, Telekinetic, Spell Sniper, Magic Initiate, Elf, Gnome, Tiefling | **MODEL** gap: `SpellSaveDC` can't be overridden per cast |
| 6 | **"Once per turn" emulated** with a state flag cleared at `turn.start`/`turn.end` and applied only in `Combat`. A reasonable approximation, but it's wrong for off-turn uses ("on each of *your* turns"). | Savage Attacker, Slasher, Tavern Brawler, Celestial Revelation | **MODEL** gap: no per-turn mark and no turn owner |
| 7 | **Loop idioms written by hand.** Four `^DieCount`/`^TestDice` loops. Three are correct; Halfling's has a stray `:` on one path that corrupts the loop frame. | Halfling (C); Healer, Tavern Brawler, Savage Attacker OK | **AUTHOR** bug; the **GUIDE** has no loop-over-dice idiom to copy (the only Elemental Adept example is elided: `[ … for each fresh die … ]`) |
| 8 | **Grants with a preset variant.** A card granted with a variant (Sage → Magic Initiate (Wizard)) still shows the variant-picking setup row and lets the player change it. | Magic Initiate | **AUTHOR**, plus a **GUIDE** gap: no example of a setup row that respects a grantor's variant |
| 9 | **Item and record introspection.** The `^PickAttack` record is modified in place (copy or shared?). A shield's bonus is assumed to be +2. Heavy armor is inferred from `ArmorDexCap 0`. Healer's Kit uses can't be consumed. | Polearm Master, Shield Master, Speedy, Healer | **MODEL** gap (no item-name, armor-weight or consume verbs), plus a **GUIDE** gap on record mutability (the model says "build a new record") |
| 10 | **Short-duration rows never expire.** 1-minute and 10-minute rows stay until removed by hand, with no `longrest.end` fallback (Clockwork Device and Celestial Revelation have one). | Stonecunning, Large Form, Draconic Flight | **AUTHOR** (minor); the guide allows it ("rows persist until removed") |
| 11 | **Cantrip grants are inconsistent.** `spells.prepared` is used for Mage Hand but `^LearnSpell` everywhere else. Interaction with `KnownCantrips` isn't defined (Improved Illusions' "doesn't count against cantrips known"). Spells learned from non-wizard lists land in the spellbook (Ritual Caster). | Telekinetic, Improved Illusions, Ritual Caster, Spell Sniper, Magic Initiate | **GUIDE** gap (no rule for granted cantrips or known-only spells), plus a **MODEL** gap (no "ritual-only / not preparable" state) |
| 12 | **Membership and pin metadata are inconsistent.** Subclass features have `subclass:` but no `class: Wizard`, unlike Arcane Recovery, Memorize and Feat. `pinned: 1` is missing on Lucky and Arcane Ward (the model's default pins) but present on Illusory Self. | 9 subclass cards; Lucky, Arcane Ward | **GUIDE**: doesn't say whether `subclass` implies `class`, or which features get pinned |
| 13 | **Guide example contradicts its contract.** `damage.before: "Fire" ^Resist 0` leaves 3 items against `amount type -- delta`. The author correctly wrote `_ _ "Fire" ^Resist 0` everywhere. | Aasimar, Dwarf, Dragonborn, Tiefling | **GUIDE** bug (§8.4 and §12): should be fixed |
| 14 | **Input-text problems.** The Tavern Brawler blank uses the 2014 ASI text (2024 Origin feats have no ASI). The Goliath blank omits Speed 35. The author can't catch either from the rules text alone. | Tavern Brawler, Goliath | **TEST DATA** |

### Attribution summary
- **Guide (unclear, wrong or missing):** patterns 1, 3, 4, 7 (missing idiom), 8 (partly),
  9 (record mutability), 11, 12 and 13. These cause 5 of the 6 C grades: the 4 Savants
  and Feat.
- **Model (missing capability):** patterns 2, 5, 6, 9 and 11 (ritual-only state). These
  account for most of the code volume and the remaining Assist-not-Automate gaps, but
  caused no wrong behavior.
- **Author:** pattern 7 (the Halfling bug, the one real coding error), pattern 8
  (Magic Initiate preset variant), pattern 10, and Weapon Master's dropped long-rest
  reminder.
