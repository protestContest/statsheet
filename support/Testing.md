# Testing

The manual checklist for the emulator (mGBA), written against `model.md` and the card
reference in `card authoring.md` Part II. Each item proves one mechanism once, with a
real card from `res/`. Check items off in place as they
pass; the link-cable reader is hardware-only (§13). Engine logic is also covered
automatically by `make test` (test/README.md); this checklist is for what only the
emulator shows.

Most scenarios need a leveled Wizard: create one (Wizard, Sage, Elf) and use Level Up
as needed.

## 1. Character creation and saves

- [ ] **Splash.** Fresh SRAM: only New Game. With saves: Continue lists them by name;
  a single save loads directly.
- [ ] **Name keyboard.** Shift flips case, [B] deletes and cancels when empty, [Start]
  accepts, 15-character cap; the name labels the record.
- [ ] **Creation steps.** Name, Class, Background, Species, Languages, Ability Scores,
  then Level 1's checklist. The scores start from Wizard's `abilities` seed.
- [ ] **Nothing written until Done.** Back out halfway, power-cycle: no record, and the
  next New Game starts clean (Features page empty).
- [ ] **Multi-save isolation.** Two characters: instances, pools and stats never bleed;
  Continue loads each correctly.
- [ ] **Delete.** [Select] on a Continue entry → confirm: record gone, the other saves
  still load.
- [ ] **Round trip.** With Exhaustion ×2, a concentration spell and its row, a
  part-spent pool, a pinned feature, Magic Weapon's captured level, a filled Backpack,
  combat mode mid-turn: Save, reboot, Continue. Everything matches, and no `onadd` runs
  (no alerts, no doubled stat deltas).
- [ ] **Missing definition.** A save holding an instance whose card the current build
  lacks loads; that instance and its subtree are skipped.
- [ ] **Old format.** A save from before the format bump is refused without a crash.

## 2. Instances and effects

- [ ] **Add Effect menu** lists standalone effects only (conditions, Bless, Cover,
  Resistance, senses), never a spell companion, Concentration or the Spell row.
  Picking an active `unique` effect opens its row's menu.
- [ ] **`unique` restarts.** Cast Aid twice: one row, Max HP raised once (the first
  instance's `onremove` ran).
- [ ] **`many` stacks.** Add Exhaustion three times: one row "Exhaustion ×3", Speed −15,
  a single −6 group on d20 tests. Remove from the row: ×2, Speed −10.
- [ ] **Exhaustion edges.** A long rest removes one level; adding the sixth opens the
  death-save screen in its dead state.
- [ ] **Only the oldest reacts.** Add Bless twice: an attack gets one d4. Remove one:
  still one d4.
- [ ] **Conditions from two sources.** Add Paralyzed and Stunned: Incapacitated ×2.
  Remove Stunned: Incapacitated ×1 stays. Remove Paralyzed: it goes.
- [ ] **Dependents vs plain adds.** Add Unconscious: Incapacitated and Prone appear and
  Concentration ends. Remove Unconscious: Incapacitated goes, Prone stays.
- [ ] **Variants.** Resistance (Fire) and Resistance (Cold) are separate rows; Fire
  damage is halved only by the Fire one. A Darkvision row shows its range.
- [ ] **Cover.** Add Cover (Half): AC +2 and a +2 group on DEX saves. Add Cover
  (Three-Quarters): it replaces Half; AC is +5, not +7.
- [ ] **Immunity veto.** With Petrified active, add Poisoned: a confirm appears;
  declining adds nothing.
- [ ] **Cascade by Source.** Remove The Third Eye while its Darkvision is active: the
  dependent goes; a Darkvision from the spell stays.
- [ ] **Two-phase removal.** Enlarge/Reduce on yourself: removing the row ends
  Concentration, and ending Concentration removes the row. No crash either way.

## 3. Rolls

- [ ] **Kinds and verdicts.** Check (Pass/Fail with a DC), save (Pass/Fail), attack
  (Hit/Miss), damage and Roll Dice (OK). The suggested verdict is pre-selected.
- [ ] **Check menu.** Lists skills plus the six abilities; a plain STR check adds ModSTR
  only.
- [ ] **Tool check.** Use on Calligrapher's Supplies: its Utilize entries appear;
  picking one opens a DEX check with that DC, plus PB for a Sage.
- [ ] **`roll.before` once.** Bless + Exhaustion ×1 on a save: one d4 group and one −2
  group when the dialog opens; editing parameters doesn't add them again.
- [ ] **Reminder ends the roll.** Paralyzed, Start → Saving Throw → DEX: "Roll anyway /
  Cancel" before the dialog. A card-started DEX save shows [Fail] instead.
- [ ] **Advantage / Disadvantage.** Either adds a second d20; both cancel to one.
  Poisoned sets Disadvantage on a check automatically.
- [ ] **Editing with dice rolled.** Heroic Inspiration unrolls the d20, so parameters
  unlock; tick Advantage: kept dice keep their values, the new d20 is unrolled, and
  Roll rolls only unrolled dice.
- [ ] **Crit doubles rider dice.** A Dagger nat 20 suggests Hit + Crit; the damage
  roll doubles the dagger die and Searing Smite's dice.
- [ ] **Fresh dice.** Elemental Adept (Fire) + Fire Bolt: a 1 becomes 2. Heroic
  Inspiration rerolls that die; only the new value is checked again.
- [ ] **Private reroll.** Halfling: a nat 1 on a d20 test is rerolled automatically and
  kept, even if it's 1 again.
- [ ] **Lucky.** Offered only after the d20 is rolled and without Advantage: adds and
  rolls a second d20, spends a point. Gone at 0 points.
- [ ] **Portent with Heroic Inspiration.** Portent is offered while the d20 is unrolled
  (one button, a menu of both dice); picking sets the d20 and finishes the roll. Heroic
  Inspiration then unrolls it: Portent is offered again with the remaining die.
- [ ] **Shared question once.** A Dwarf with Protection from Poison: a CON save asks
  "Condition" once, and both riders apply to the answer Poisoned.
- [ ] **Relies on.** Blinded + Deafened, a Perception check: "Relies on" is asked once;
  Sight brings Blinded's auto-fail reminder.
- [ ] **Heal target.** Cure Wounds asks the target: You heals you, Other only shows the
  total, You + others heals you.
- [ ] **Nested roll.** Evoker, second Overchannel on a Fireball damage roll: the
  backlash roll opens on top, applies Necrotic to you ignoring Resistance, and
  returns to the Fireball roll.
- [ ] **Changing the outcome.** Mage Slayer's Guarded Mind on a failed WIS save closes
  the roll as a Pass and spends its use.
- [ ] **The player judges.** Pick Fail on a Concentration save that suggests Pass:
  Concentration ends.
- [ ] **Once per roll.** Searing Smite's offer disappears after use and returns on the
  next damage roll.
- [ ] **[Select]** on a group or offer opens its card's detail read-only, with no Cast or
  Use.

## 4. Damage and healing

- [ ] **Pipeline order.** Resistance (Fire), Arcane Ward at 10, 5 temp HP; take 30
  Fire: halved to 15, the ward takes 10, temp HP the last 5, HP unchanged.
- [ ] **Modify math.** 7 resisted is 3. Resistance + Vulnerability halves then doubles.
  Two Fire resistances halve once. Heavy Armor Master's −PB applies before halving.
- [ ] **Immunity.** Immunity (Psychic), take Psychic: 0 taken, no Concentration save.
- [ ] **Temporary HP.** 8 then 5 leaves 8; 5 then 8 leaves 8; a long rest clears them.
- [ ] **Concentration save.** Take 24: CON save DC 12. Take 8: DC 10. Fail ends
  Concentration and its row. War Caster gives Advantage.
- [ ] **Ward absorbs everything.** The Concentration save still prompts and can be
  dismissed.
- [ ] **Dropping to 0.** Leftover below max HP: Concentration ends with no save
  prompt, no Unconscious row is added, and the death-save screen opens.
- [ ] **Instant death.** Leftover at least max HP: the screen opens dead.
- [ ] **Damage at 0.** One failure; answer the crit question yes: two failures.
- [ ] **`damage.zero`.** An Orc drops to 1 HP instead, once per long rest; not on
  instant death.
- [ ] **Death saves.** Each is a roll dialog (DC 10) where Bless, Portent and Lucky
  apply. A nat 20 heals 1 HP and closes the screen; a nat 1 counts two failures; three
  successes stabilize; three failures show dead; Stabilize and Exit work.
- [ ] **Dying in combat.** Take Turn while at 0 prompts the death save.
- [ ] **Healing.** Start → Heal 10 at 0 HP: conscious again, tallies reset; healing caps
  at max HP. Beacon of Hope's `heal.before` applies to healing you receive.
- [ ] **Effects that end themselves.** Armor of Agathys goes when its temp HP run out;
  Warding Bond goes when you drop to 0.

## 5. Casting

- [ ] **Methods.** Magic Missile from the spellbook: a slot-level menu with remaining
  counts, empty levels dimmed. Magic Initiate's spell adds a free-cast offer.
- [ ] **Upcasting.** Magic Missile at 3rd: five darts, a 3rd-level slot spent.
- [ ] **Ritual.** Detect Magic as a ritual spends no slot, prepared or not.
- [ ] **Gates.** Each confirms and, declined, spends nothing: a Verbal spell under Can't
  Speak, any spell under Can't Cast, an unprepared spell, Leather Armor without training, a second slot in
  one turn, and Glyph of Warding's "Requires …" for its costly material component.
- [ ] **Concentration replacement.** Concentrating on Bless, cast Hold Person: the
  confirm names Bless. Cast: Concentration (Hold Person) replaces it, Bless's row goes.
- [ ] **`NoConcentration`.** Bestow Curse at 5th: a row, no Concentration, and no
  "breaks concentration" confirm over Bless. At 3rd: Concentration (Bestow Curse).
- [ ] **Spell rows.** Blur: Concentration (Blur) and the Blur row its code adds;
  removing either removes both. Arcane Lock (E flag): a "Spell (Arcane Lock)" row.
  Fireball leaves no row.
- [ ] **Ally casts.** Haste → Other: "Spell (Haste)" + Concentration; ending it gives no
  Lethargic. Haste → You: the Haste effect row (+2 AC) and the extra turn row.
- [ ] **Captured context.** Magic Weapon at 4th: +2 on that weapon, kept across save and
  load. Cloudkill at 6th: its later Use rolls 6d8.
- [ ] **Prepay / Resolve.** Contingency: the row's first Use picks a spell (5th or
  lower) and spends its slot; the second Use resolves it with no slot, no one-slot
  warning, and `Stored` set.
- [ ] **Glyph.** A Spell Glyph holding Hold Person resolves without Concentration.
- [ ] **Smite inside a damage roll.** Dagger hit: the damage roll offers Searing Smite;
  casting adds its Fire dice to this roll and, in combat, marks the Bonus Action. Cast
  from the spellbook, it opens its own damage roll.
- [ ] **Reaction from `damage.after`.** Hellish Rebuke prepared: taking damage offers
  the cast; it spends the reaction.
- [ ] **Spell attacks.** Fire Bolt from the attack list and from the spellbook reach the
  same attack. Melf's Acid Arrow deals half on a miss; Chromatic Orb offers its leap.
- [ ] **`cast.after`.** Abjurer: the first Abjuration slot cast offers the Arcane Ward
  (once per long rest).
- [ ] **Scroll and wand.** A Spell Scroll at or below your castable level casts without
  a slot; above it, an INT check DC 10 + level comes first; the scroll is consumed.
  Wand of Magic Missiles offers charges in the method menu.

## 6. Spellbook

- [ ] **Learn.** Learn Spell lists only unknown spells; the new spell appears.
- [ ] **Forget.** Forget (behind a confirm) works on cantrips too; the learning level's
  row then shows one pick fewer.
- [ ] **Prepare.** Prepare up to the limit; a full list offers a swap. Always-prepared
  spells (Spell Mastery, Magic Initiate) show and can't be unprepared. Allowed in
  combat.
- [ ] **Filter.** The spellbook filter narrows the list and clears back to all.
- [ ] **Copy a spell.** Spellcasting's Use charges 50 GP × level after a confirm, and
  alerts when Gold is short.

## 7. Picks and character building

- [ ] **Checklist tree.** Level 1: Wizard, Sage, Elf and Spellcasting are headers with
  their rows; Magic Initiate nests under Sage; the cursor walks into nested rows.
- [ ] **Grants are silent.** No menus open at grant; every choice is a row.
- [ ] **`^Choose`.** Wizard's skills: pick 2; reopening pre-checks them; cancel keeps
  them.
- [ ] **Re-picks revert.** Change Arcana/History to Insight/Nature: the old proficiencies
  drop, the new ones apply.
- [ ] **`^AbilityBumps`.** Sage's +2/+1 or +1/+1/+1 over CON/INT/WIS, capped at 20;
  re-picking reverts the old bumps.
- [ ] **Variants from setup.** Elf → Wood Elf shows "Elf (Wood Elf)", Speed 35; switch to
  Drow: Speed back, Darkvision 120 ft.
- [ ] **Re-pick replaces a subtree.** Level 4 Feat Lucky → Alert: Lucky and its pool go,
  Alert's Initiative applies. The row reads "Feat (Level 4): Alert".
- [ ] **Prereqs.** The feat picker dims feats whose `prereq` fails and `unique` feats
  already held.
- [ ] **Level up.** The Stats node shows PB, Max HP, slots and counts before → after;
  each granted card has a readable node; the cursor skips info rows.
- [ ] **Per-level picks.** At 4, learn two spells: Level 4's instance of the
  learn-spells feature reopens with them remembered; level 5's is its own.
- [ ] **Subclass pick.** Choosing Diviner in level 3's checklist grants Portent and
  Divination Savant into the same tree.
- [ ] **`levelup.after`.** Tough adds 2 Max HP per level silently; Alert re-adjusts at a
  PB break.
- [ ] **Cancel level up.** Restores everything, including the Level stat and learned
  spells.
- [ ] **Unfinished rows.** Leave a row undone; [A] on that level's header finishes it
  later.
- [ ] **Removing grants.** Remove Fey Touched: its +1 and its spells go. Revoke Level 4:
  everything chosen at 4 goes and stats revert.

## 8. Pools and rests

- [ ] **Pool widget and Edit.** Lucky's row shows PB pips; Edit sets the remaining count.
- [ ] **Refusal.** Spending an empty pool alerts and changes nothing.
- [ ] **Live max.** Lucky's max grows when PB does.
- [ ] **Reset types.** A `turn` pool (Savage Attacker) refills at turn start and combat
  end; `short` on either rest; `long` only on a long rest. Wand of Magic Missiles
  regains 1d6+1, capped at 7.
- [ ] **Short rest.** Spend Hit Dice (a heal roll targeting you; Durable applies),
  Attune, and Arcane Recovery's slot dialog within its budget; short pools refill.
- [ ] **Long rest.** HP, Hit Dice and slots restored; temp HP lost; Exhaustion −1;
  Concentration ends; long pools refill; Portent rerolls; the "replace a cantrip" row
  starts unchecked.
- [ ] **Rest context.** Haste still up at a long rest: it ends with no Lethargic.
- [ ] **Backing out.** Leaving a rest before Done refills nothing.

## 9. Equipment and attacks

- [ ] **Weapons as data.** Quarterstaff: 1d6 and two-handed 1d8 entries. Dagger: melee
  and thrown. Light Crossbow: DEX. Rapier: the better of STR/DEX.
- [ ] **Proficiency.** PB on simple weapons; none on a Longsword without Martial Weapon
  Training. `bonus` adds to hit and damage.
- [ ] **Heavy.** Greatsword with STR under 13: Disadvantage is set automatically.
- [ ] **Standard entries.** Unarmed Strike deals 1 + STR; Grapple and Shove show their DC
  reminders.
- [ ] **AC.** Leather (11 + DEX), Chain Shirt (DEX capped at 2), Plate (no DEX; Speed −10
  under STR 15; Stealth Disadvantage), Shield +2. Swapping armor and changing DEX keep AC
  right.
- [ ] **Untrained armor.** `equip.before` confirms; while worn, STR/DEX tests have
  Disadvantage and casting confirms.
- [ ] **Mage Armor and floors.** Mage Armor: 13 + DEX unarmored; donning Leather removes
  it. Barkskin's floor applies to final AC; Shield doesn't stack on top.
- [ ] **Magic Weapon.** Its bonus appears only on the weapon it was cast on.
- [ ] **True Strike.** Builds an INT attack with Radiant or the weapon's type, plus its
  cantrip dice from level 5.
- [ ] **Attunement.** Three at most, during a short rest. Amulet of Health sets CON 19
  only while attuned; unattuning restores it.
- [ ] **Containers.** Scholar's Pack becomes one Backpack holding its gear; Put in /
  Take out work; dropping a non-empty Backpack confirms and drops its contents.
  Items with `policy: many` are one row with a count.
- [ ] **Gold.** Add Item asks "Pay X Gold?" from `price`; paying while short alerts.
- [ ] **Consumables.** Potion of Healing is a heal roll asking the target; Alchemist's
  Fire is an attack.

## 10. Combat mode and turns

- [ ] **Begin Combat.** Rolls Initiative (Alert adds PB) and shows Take Turn and End
  Combat.
- [ ] **Turn checklist.** Movement, Action, Bonus Action, End Turn. The first open fires
  `turn.start` and resets the reaction; closing keeps the state; only End Turn resets.
- [ ] **Costs mark wherever they start.** Combat → Attack takes the Action; Misty Step
  from the spellbook takes the Bonus Action; Shield takes the reaction. Spending a used
  one warns but never blocks; every row toggles by hand.
- [ ] **Action list.** Dodge adds Dodging; Hide rolls Stealth DC 15 and adds Hidden on a
  Pass; Search, Study, Influence and Utilize open their checks; Dash and the others only
  mark. Magic lists Action spells and magic items.
- [ ] **Bonus Action list.** Misty Step appears from its `time:`; Arcane Ward's recharge
  appears.
- [ ] **`turn.rows`.** Haste on yourself adds "Action (Haste)" with a single attack and
  the listed entries; it disappears when Haste ends.
- [ ] **Expiry idioms.** Dodging and Shield end at your next turn start; Blink rolls its
  d6 at turn end; Hidden ends after an attack; Cover offers removal at End Combat.
- [ ] **React.** Lists `reaction.list` offers, Reaction spells and Opportunity Attack; a
  second reaction in a round warns.
- [ ] **End Combat.** Clears the turn state and fires `combat.end` offers.
- [ ] **Outside Take Turn,** turn events don't fire: Shield stays until removed by hand.

## 11. The Start menu and pages

- [ ] **Start menu.** Dice Check, Combat, Health and System match `model.md`; Combat's
  entries follow combat mode; the page extra matches the page (Add Effect on Effects,
  Learn Spell on Spells…).
- [ ] **Features page.** Grouped by level, newest first; within a level, usable or widget
  rows, then passive features, then class, background and species.
- [ ] **Pinned.** Heroic Inspiration, Portent, Lucky and Arcane Ward start pinned; Pin /
  Unpin toggles; a pinned feature shows in Pinned and in its level; pins survive a save.
- [ ] **Level headers.** [A] reopens that level's checklist with its choices.
- [ ] **Edit menu.** Pools and `setup` rows appear in Edit automatically (Magic
  Initiate's Edit reruns its rows).
- [ ] **Detail view.** Descriptions render cleanly to the end (Arcane Recovery); long
  menus scroll (Add Feature lists every feature).
- [ ] **Idle sleep.** After 2 minutes idle the screen sleeps, but not over an open info
  dialog; any button wakes it where it was.

## 12. Scanning (emulator)

- [ ] **No reader.** Scan Card shows "No reader connected" and dismisses cleanly.

## 13. Real hardware

The reader bring-up checklist is `../hardware/DESIGN.md` §10 (clock polarity and bit
order, hot-plug, mid-transfer yank, CRC retry, debounce, tuning). Then:

- [ ] **Scan flow end to end.** Scan → preview → Add → save checkpoint, then back to
  scanning. Each kind assigns (a spell learned, an item added with its count, a feature
  granted, an effect added); companions are defined but not assigned.
- [ ] **Shared pool.** A card scanned as one character is defined for all, assigned to
  none; rescanning dedups; the pool survives deleting that character.
- [ ] **Gulthias Staff** (`hardware/gulthias-staff.txt`): attacks from its weapon data;
  Vampiric Strike on its own damage rolls spends a charge, heals, then opens a nested
  DC 12 WIS save.
- [ ] **Save round trip** (§1) on real SRAM.
- [ ] **Display.** GBA SP backlight, idle sleep and wake.

v2 pod hardware: `../hardware/DESIGN.md` §4.4.
