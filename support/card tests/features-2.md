# Card tests: features (2 of 2)

Improved Illusions to Wizard.

Conventions: fixtures are `../Testing.md`'s. Numbers assume the Fresh Wizard's scores
(STR 8, DEX 12, CON 14, INT 17, WIS 14, CHA 10; PB 2, 3 from level 5, 4 from 9, 5 from
13; Speed 30; spell save DC 13). The Fresh Wizard knows Fire Bolt, Ray of Frost and Mage
Hand (Spellcasting), Light, Prestidigitation and Sleep (Magic Initiate), and is proficient
in Arcana, History (Sage), Investigation, Medicine (Wizard) and Perception (Human). It
carries two Daggers and two Quarterstaffs and has 13 GP.

*Expected* is what the card's description (and the 2024 rules it defers to) requires,
as the app should show it; each opens with the rule in brackets. Where the code does
something else, the scenario still says what the rules say, and the difference is listed
in the last section.

- **General feats:** "Level 4 Wizard; Feat → X" means pick X on the Feat row of Level 4's
  checklist (reopen the Level 4 header to change it). The feat's own rows nest under it.
  Re-picking the Feat row (to Tough, say) revokes the feat: that is its `onremove` path.
  The picker dims feats whose `prereq` fails; Start → Add Feature → General Feats grants
  one without that check, which is how scenarios get armor or shield training.
- **Ability prerequisites** a Wizard lacks (STR or DEX 13+): edit DEX to 13 on the Stat
  page before opening the Feat row.
- **Origin feats:** reopen the Level 1 header and pick X on Human's Versatile row;
  switching back to Lucky revokes it.
- **Class and subclass features** are named at the level the app grants them. Start →
  Add Feature → Wizard → the card, on a lower-level Wizard, is a shortcut.
- **Backgrounds and species** are picked in New Game (Wizard, then the named background
  and species; any two languages; seeded scores).

Turn lists are Combat → Take Turn → Action / Bonus Action / React, after Combat → Begin
Combat. Several cards in one file share one scenario.

## Class and class features

### Memorize Spell
*Prereq:* Level 5 Wizard (Shield prepared; Burning Hands in the book, not prepared).
1. Health → Short Rest. On "Memorize Spell", cancel the first picker. Open it again,
   pick Shield, then cancel the second picker.
2. Open it again: Shield, then Burning Hands. Done.
3. Short Rest again.

*Expected:* [after a Short Rest, replace one level 1+ spell prepared for Spellcasting with
another level 1+ spell from the book, of a level you can prepare.] The first picker lists
only the spells on your own Spellcasting list (level 1+, no cantrips); Sleep (Magic
Initiate's, always prepared) is not among them. The second lists book spells of levels 1
to 3 that aren't prepared, no cantrips. Either cancel leaves the row unchecked and
changes nothing. After step 2 Shield is unprepared, Burning Hands prepared, the number of
prepared spells is unchanged, and the row is checked. The next short rest shows the row
unchecked again.
*Covers:* `shortrest.rows` (both cancel guards, the swap, the `done` slot).

### Ritual Adept
*Prereq:* Fresh Wizard (Find Familiar in the book, not prepared; Detect Magic prepared).
1. Spells → Find Familiar → Cast; pick "Ritual Adept: ritual".
2. Detect Magic → Cast. Magic Missile → Cast.

*Expected:* [a spell with the Ritual tag in your spellbook can be cast as a Ritual,
prepared or not, reading from the book: 10 minutes longer, no slot.] Find Familiar's
menu has Level 1 and "Ritual Adept: ritual" (detail "+10 min, read from your book").
The ritual asks no "isn't prepared!" and spends no slot, but still confirms the 10+ GP
incense the spell consumes. Detect Magic (prepared) shows the ordinary Ritual entry,
once, and no Ritual Adept entry; Magic Missile (no Ritual tag) offers no ritual.
*Covers:* `cast.methods` (not a ritual, prepared, unknown guards; the offer).

### Scholar
*Prereq:* Fresh Wizard.
1. Level up to 2; on Scholar's "Expertise" row look over the list, pick Arcana. Done.
2. Reopen the Level 2 header; Expertise → History.
3. Stat page: Level → 1.

*Expected:* [Expertise in one of Arcana, History, Investigation, Medicine, Nature or
Religion that you're proficient in.] The list holds only Arcana, History, Investigation
and Medicine (no Nature or Religion: not proficient). Arcana goes from +5 to +7. The
re-pick puts Arcana back to +5 and History to +7 (History pre-checked next time).
Lowering the level removes Scholar and History drops to +5.
*Covers:* `setup` (proficiency filter, revert, pick), `onremove`.

### Signature Spells
*Prereq:* Level 20 Wizard; Fireball and Lightning Bolt learned, not prepared.
1. On the "Signature spells" row (note its value column first), tick only Fireball.
2. Open it again; tick Fireball and Lightning Bolt.
3. Cast Fireball → "Signature Spells: free". Cast it again.
4. Cast Lightning Bolt; Magic Missile.
5. Short Rest; cast Fireball.

*Expected:* [two level 3 spells from your book, always prepared; each can be cast once
at level 3 without a slot until you finish a Short or Long Rest; higher levels take a
slot.] The picker lists the book's level 3 spells. Before two are chosen the value column
is blank; one pick alerts "Choose two spells" and leaves the row unchecked. With two, the
row reads "Fireball, Lightning Bolt" and both are always prepared. Fireball's menu adds
"Signature Spells: free" (detail "level 3"): it rolls 8d6 Fire and spends no slot; the
second time it is dimmed, and only slot entries (3rd and up) remain. Lightning Bolt's
free entry is still enabled (each spell has its own use); Magic Missile has none. The
short rest restores both.
*Covers:* `setup` (too few, two, value column), `spells.prepared`, `cast.methods` (s1, s2
and neither branches; `u1`/`u2` pools).

### Spell Mastery
*Prereq:* Level 18 Wizard; Scorching Ray and Misty Step learned.
1. On "Mastered spells": the level 1 picker → Magic Missile; at the level 2 picker look
   for Misty Step, then cancel.
2. Open the row again; level 1 → cancel; level 2 → Scorching Ray.
3. Cast Magic Missile → "Spell Mastery: at will"; again; then cast it at 2nd.
4. Long Rest.

*Expected:* [a level 1 and a level 2 book spell with a casting time of an action, always
prepared, cast at their lowest level without a slot, any number of times; higher levels
take a slot; after a Long Rest you can swap either for an eligible spell of its level.]
Each picker lists Action-time spells of its level from the book (level 1: Magic Missile,
Detect Magic, Mage Armor, Burning Hands, not Shield or Find Familiar; level 2: Scorching
Ray, not Misty Step, a Bonus Action). After step 1 the row is unchecked and its value
column shows only Magic Missile. A cancelled picker keeps that spell, so after step 2
the row is checked with "Magic Missile, Scorching Ray", both always prepared. "Spell
Mastery: at will" (detail "no slot") stays enabled and fires 3 darts with no slot every
time; the 2nd-level cast spends a 2nd-level slot. The long rest checklist has "Spell
Mastery: change from Edit", which checks when pressed.
*Covers:* `setup` (both iterations, the cancel guard, the completion test),
`longrest.rows`, `spells.prepared`, `cast.methods`.

### Spellcasting
Also Spellcasting Cantrip and Spellcasting Spells.

*Prereq:* Fresh Wizard; Gold edited to 100 on the Stat page.
1. Reopen the Level 1 header. Spellcasting's Cantrips: untick one, Done. Spellbook:
   untick one, Done.
2. Long Rest: "Replace a cantrip" → Mage Hand → Minor Illusion. Long Rest again; cancel
   each picker in turn.
3. Use Spellcasting → "Copy a found spell…" → Feather Fall; accept the payment.
4. Use → "Copy to another book…" → Magic Missile.
5. Level up to 2, to 3 and to 4, filling the rows. Long Rest: open "Replace a cantrip".

*Expected:* [three Wizard cantrips and six level 1 Wizard spells; after a Long Rest you
may replace one cantrip from this feature; one more cantrip at levels 4 and 10; two
Wizard spells of levels you have slots for at each level after 1; copying a found spell
costs 2 hours and 50 GP per level and needs a level you can prepare; copying to another
book, 1 hour and 10 GP per level.] With fewer than three cantrips (six spells) the row
comes back unchanged ("3/3", "6/6") and the spells stay known. The long-rest row lists
your Spellcasting cantrips; afterward Mage Hand is forgotten and Minor Illusion known,
the row checked; the next long rest shows it unchecked, and a cancel changes nothing.
Copy a found spell lists unknown level 1 Wizard spells (your highest slot), asks for 50
GP and learns Feather Fall (100 → 50 GP). Copy to another book lists your known level 1+
spells and asks for 10 GP; nothing is learned. Each level-up has "Spellbook: two new
spells" (0/2, then 2/2), offering level 1 at level 2 and up to level 2 at level 3; level
4 adds "New cantrip". At level 4 the replacement lists all four Spellcasting cantrips,
the level 4 one included.
*Covers:* `setup` (cantrips and spellbook, short-pick guards), `longrest.rows` (both
cancels, the swap), `onuse` (cancel, both copies, `^Pay`); Spellcasting Cantrip `setup`;
Spellcasting Spells `setup`.

### Wizard
*Prereq:* fresh SRAM.
1. New Game: Wizard, Sage, Human. On Wizard's "Skill Proficiencies" tick one skill and
   confirm; then tick Insight and Nature.
2. "Starting Equipment": [B] from the menu; then B. Finish creation.
3. Reopen the Level 1 header: Starting Equipment again; Skill Proficiencies → Medicine
   and Religion.

*Expected:* [d6 Hit Die; INT and WIS saves; simple weapons; no armor; two skills from
Arcana, History, Insight, Investigation, Medicine, Nature, Religion; equipment A (2
Daggers, Quarterstaff, Robe, Spellbook, Scholar's Pack, 5 GP) or B (55 GP).] The skill
picker offers exactly those seven. One skill leaves the row unchecked; then Insight and
Nature are proficient, and the re-pick swaps them for Medicine and Religion. INT and WIS
saves add PB; simple weapons are proficient, armor isn't; Max HP is 6 + CON modifier.
[B] leaves Equipment unchecked; B gives 55 GP (63 with Sage's A). Reopened, Equipment
alerts "Starting equipment is already taken" and stays checked. (Option A, the Fresh
Wizard's: 2 Daggers, Quarterstaff, Robe, Spellbook, the Scholar's Pack in a Backpack, 5
GP.)
*Covers:* `onadd`, `setup` (skills: short pick, re-pick; equipment: cancel, A, B, taken).
`onremove` has no in-app path (the class can't be removed).

### Wizard Subclass
*Prereq:* Level 2 Wizard.
1. Level up to 3. On "Wizard Subclass" press [B] in the menu; then pick Abjurer.
2. Reopen the Level 3 header; Wizard Subclass → Diviner.
3. Stat page: Level → 2.

*Expected:* [pick a subclass; you gain its features of your level or lower.] [B] leaves
the row unchecked. Abjurer: the row reads "Wizard Subclass (Abjurer)" with "Abjurer" in
its value column, the Subclass stat is Abjurer, and Arcane Ward's and Abjuration
Savant's rows join the checklist. Diviner: Abjurer's features go, Portent and Divination
Savant arrive, the row reads (Diviner). Lowering to 2 removes the card; Subclass is empty
again and the Diviner features go.
*Covers:* `onadd`, `setup` (cancel, pick, re-variant), `onremove`.

## Subclass features

### Improved Illusions
*Prereq:* (a) Level 3 Illusionist; Color Spray learned and prepared. (b) Level 2 Wizard
who learned Minor Illusion.
1. (a) Spells page: Minor Illusion is known; there is no "Extra Cantrip" row.
2. (a) Add Can't Speak; cast Color Spray; then Magic Missile. Remove Can't Speak.
3. (a) Begin Combat; Take Turn → Bonus Action → Improved Illusions.
4. (b) Level up to 3, pick Illusionist. On "Extra Cantrip" pick Shocking Grasp; reopen
   it and pick Acid Splash.

*Expected:* [Illusion spells need no Verbal component (and gain 60 ft of range from 10+
ft); you know Minor Illusion, or another Wizard cantrip if you already did, outside your
cantrip count; Minor Illusion can be cast as a Bonus Action, sound and image together.]
Color Spray casts without the Can't Speak confirm; Magic Missile still asks. The Bonus
Action entry (detail "Minor Illusion") casts Minor Illusion (its DC alert and row) and
checks Bonus Action, not Action. (b): the row "You know Minor Illusion: choose another
Wizard cantrip" lists unknown Wizard cantrips; its value column shows the pick; the
re-pick forgets Shocking Grasp and learns Acid Splash. Range and sound-plus-image are the
table's.
*Covers:* `onadd`, `setup` (no-row and row branches, value column), `cast.before`,
`bonusaction.list`.

### Overchannel
*Prereq:* Level 14 Evoker; Resistance (Necrotic) added.
1. Cast Magic Missile at 1st; on its damage roll, before rolling, pick Overchannel.
2. Cast it at 2nd; Overchannel again.
3. Cast it at 6th; cast Fire Bolt and Hit.
4. Features → Overchannel → Edit → 2; cast Magic Missile at 1st and pick Overchannel.
   Long Rest.

*Expected:* [a damaging Wizard spell cast with a level 1–5 slot can deal maximum damage
on that turn; the first use after a Long Rest is free; each later use deals you 2d12
Necrotic per slot level, 1d12 more per level for each further use, ignoring Resistance
and Immunity.] Step 1's offer reads "max damage"; picking it sets every die to its
maximum (3d4 + 3 = 15), with no self-damage, and the row's number becomes 1. Step 2's
offer reads "max damage; 2d12 per level to you": the four darts max at 20, then an
"Overchannel: Necrotic damage to you" roll of 4d12 opens and its whole total comes off
your HP despite the Resistance; the number is 2. Once picked, the offer leaves that
roll. A 6th-level slot and a cantrip get no offer. With the number at 2 the offer reads
"3d12 per level" and rolls 3d12 at 1st. The long rest resets the number to 0.
*Covers:* `cast.after`, `roll.actions` (every gate, first and later uses), `roll.after`,
`longrest.end`, `onedit`, `viewdef`. `turn.end`/`combat.end` only clear the per-cast mark.

### Phantasmal Creatures
*Prereq:* Level 6 Illusionist.
1. Spells page: find Summon Beast and Summon Fey.
2. Cast Summon Beast → "Phantasmal Creatures"; accept the component; pick Land.
3. Cast Summon Fey; then Magic Missile. Long Rest; cast Summon Fey.

*Expected:* [Summon Beast and Summon Fey always prepared; cast as Illusion, either spends
no slot and the creature has half its Hit Points; once per Long Rest for the two.] Both
spells are known and always prepared. The entry (detail "no slot, half HP") still
confirms the 200+ GP component, alerts "Phantasmal Creatures: the spell is Illusion and
the creature has half its usual Hit Points", spends no slot, and leaves Concentration and
the beast's row. Summon Fey's entry is then dimmed (one shared use); Magic Missile has
none. After the long rest it is enabled.
*Covers:* `onadd`, `spells.prepared`, `cast.methods` (other spell, spend).

### Portent
*Prereq:* Level 3 Diviner, just reached.
1. Features: look at Portent's row. Long Rest; look again.
2. Begin Combat; Take Turn. Dice Check → Save → DEX; before rolling pick Portent → the
   first number.
3. Another save this turn: look for Portent. End Turn; Take Turn; Save → Portent → the
   first number, then the second.
4. Edit Portent → first → 17. Use Portent → the first.
5. Long Rest.

*Expected:* [after each Long Rest roll two d20s; before a D20 Test by you or a creature
you can see, replace its d20 with one of them; once per turn; each is used once; unused
ones are lost at the next Long Rest.] There are no foretelling rolls before the first
Long Rest; after it the row shows two numbers. Portent is offered only before the d20
rolls and while a number is left. Picking one sets the d20 (both, with Advantage) to it
and that number becomes 0. A second save in the same turn offers no Portent. Next turn a
used number alerts "That foretelling roll is used" and the second works. Edit sets the
number. Use alerts "Portent: the creature's d20 roll becomes 17. Declare it before the
roll" and zeroes it. The long rest replaces both with new numbers.
*Covers:* `onadd`, `longrest.end`, `roll.actions`, `onuse`, `onedit`, `viewdef`.

### Potent Cantrip
*Prereq:* Level 3 Evoker; Acid Splash learned.
1. Combat → Attack → Fire Bolt; roll; pick Potent Cantrip on the attack roll; then on
   the damage roll.
2. Fire Bolt again; Hit normally; roll damage.
3. Ray of Frost; roll; Potent Cantrip on the attack roll; then on the damage roll.
4. Cast Acid Splash; roll damage; Potent Cantrip. Cast Magic Missile.

*Expected:* [when a cantrip misses or its target succeeds on the save, the target takes
half the cantrip's damage and no additional effect.] The attack-roll offer (detail
"missed: roll half damage") ends the attack and opens the 1d10 Fire roll; there the offer
shows "half: N" and alerts "Potent Cantrip: the target takes N (half) and no other
effect", N rounded down. A normal hit's damage roll has no offer. Ray of Frost's missed
attack gives the half damage and no Speed-reduction alert. Acid Splash (a save) offers it
on its damage roll; Magic Missile (level 1) never does.
*Covers:* `cast.before`, `roll.before` (the Potent mark), `roll.actions` (attack and
damage branches, both actions).

### Sculpt Spells
*Prereq:* Level 6 Evoker; Toll the Dead learned.
1. Cast Burning Hands at 2nd; on its damage roll pick Sculpt Spells.
2. Fire Bolt attack; Hit; damage. Cast Toll the Dead.

*Expected:* [for an Evocation spell, 1 + the spell's level creatures you can see succeed
on their saves and take no damage instead of half.] At 2nd the offer (detail "3
creatures") alerts "Sculpt Spells: up to 3 creatures you can see succeed on their saves
and take no damage instead of half". No offer on Fire Bolt's damage (an attack, no save)
or Toll the Dead's (Necromancy).
*Covers:* `roll.actions`.

### Spell Breaker
*Prereq:* Level 10 Abjurer.
1. Spells page: find Counterspell and Dispel Magic. Use Spell Breaker.
2. Cast Dispel Magic at 3rd; answer 4, roll the check; then cancel.
3. Use Spell Breaker → Regain.
4. Begin Combat; Take Turn → Bonus Action → "Spell Breaker: Dispel Magic", at 3rd;
   cancel the level question. Use Spell Breaker → No.
5. Cast Counterspell at 4th; Use → Regain.
6. Cast Counterspell at 3rd. Long Rest; Use Spell Breaker.

*Expected:* [Counterspell and Dispel Magic always prepared; Dispel Magic as a Bonus
Action, adding PB to its ability check; a slot spent on either isn't expended if the
spell fails to stop a spell.] Both spells are known and always prepared. With nothing
spent, Use alerts "No Counterspell or Dispel Magic slot to regain". After a slot cast:
"Spell Breaker: if it fails to stop a spell, Use Spell Breaker to regain the slot". The
check (DC 14) carries INT and a flat +4 (PB). Regain ("Regain the level 3 slot?") gives
back one 3rd-level slot; No keeps it spent. The Bonus Action entry casts Dispel Magic
and checks Bonus Action. Counterspell is remembered the same way (level 4). After the
long rest every slot is back: Use finds nothing to regain and no slot count goes above
its maximum.
*Covers:* `onadd`, `spells.prepared`, `bonusaction.list`, `roll.before`, `cast.after`,
`onuse` (nothing, No, Regain).

### Spell Resistance
*Prereq:* Level 14 Abjurer.
1. Dice Check → Save → DEX; answer Spell. Again; answer Nonmagical.
2. Health → Take Damage 20; answer Spell. Take Damage 20; answer Magic.

*Expected:* [Advantage on saves against spells; Resistance to spells' damage.] Each save
asks its source once, before the dialog: Spell ticks Advantage, Nonmagical doesn't. Each
hit asks the damage source: Spell takes 10, Magic 20 (no type question).
*Covers:* `roll.before`, `damage.before`.

### The Third Eye
Also The Third Eye (effect) and Greater Comprehension.

*Prereq:* Level 10 Diviner; See Invisibility learned, not prepared.
1. Use The Third Eye; [B]. Use → Darkvision. Use again → any.
2. Begin Combat; Take Turn → Bonus Action: look at The Third Eye.
3. Health → Short Rest. Bonus Action → The Third Eye → Greater Comprehension.
4. Long Rest. Use → See Invisibility. Cast See Invisibility from the spellbook; Trigger
   The Third Eye's row.

*Expected:* [a Bonus Action: Darkvision 120 ft, reading any language, or casting See
Invisibility without a slot, until you start a Short or Long Rest; once per Short or Long
Rest.] [B] spends nothing. Darkvision adds "The Third Eye (Darkvision)" and "Darkvision
(120 ft)"; the next Use alerts "No uses left" and the Bonus Action entry is dimmed. The
short rest removes both rows as it starts and refills the use. Greater Comprehension adds
its row under The Third Eye. With See Invisibility, the spell's menu adds "The Third Eye:
no slot": it casts at 2nd with no slot (no "isn't prepared!") and leaves "Spell (See
Invisibility)"; the Trigger casts it again at 2nd with no slot. Other spells don't get
the entry.
*Covers:* `onuse` (cancel, spent, each pick), `bonusaction.list`; effect `onadd` (three
variants), `shortrest.start`, `longrest.start`, `cast.methods`, `onuse`.

## Backgrounds

Each background: [+2 and +1, or +1 to all three, among its three abilities, none above
20; its Origin feat; two skills; a tool; equipment A or B (50 GP).]

### Merchant
*Prereq:* fresh SRAM.
1. New Game: Wizard, Merchant, Human. On Human's Versatile look for Lucky.
2. Merchant's Ability Scores: +2 CON, +1 CHA. Equipment: [B]; then A.
3. Reopen Equipment → B; then A.
4. Before Done, go back on the rail and pick Sage instead.

*Expected:* [CON, INT, CHA; Lucky; Animal Handling, Persuasion; Navigator's Tools; A:
Navigator's Tools, 2 Pouches, Traveler's Clothes, 22 GP.] Lucky sits under Merchant (and
is dimmed in Versatile's picker). Animal Handling, Persuasion and Navigator's Tools are
proficient. [B] changes nothing. A adds Navigator's Tools, Traveler's Clothes, 2 Pouches
and 22 GP (value "Option A"); B removes them and nets +28 GP; A again restores them.
Switching to Sage removes Lucky, the proficiencies and the CON/CHA increases.
*Covers:* `onadd`, `setup` (scores; equipment cancel, A, B, switching both ways),
`onremove`.

### Noble
*Prereq:* fresh SRAM.
1. New Game: Wizard, Noble, Human. Tool Proficiency → Dice. Equipment → A.
2. Tool Proficiency → Playing Cards. Equipment → B. Tool Proficiency → Dice.
3. Equipment → A.

*Expected:* [STR, INT, CHA; Skilled; History, Persuasion; one Gaming Set; A: that Gaming
Set, Fine Clothes, Perfume, 29 GP.] Skilled (with its own row) sits under Noble; History
and Persuasion are proficient. Dice gives DiceProf; A adds Fine Clothes, Perfume, Gaming
Set (Dice) and 29 GP. Re-picking Playing Cards under A swaps the proficiency and the set
(now Gaming Set (Playing Cards)). B removes the clothes, perfume and set and nets +21
GP; the tool re-pick under B moves only the proficiency. A again adds Gaming Set (Dice).
*Covers:* `onadd`, `setup` (scores, tool pick with and without kit A, equipment both
ways), `onremove` (as Merchant's step 4).

### Sage
*Prereq:* Fresh Wizard.
1. Reopen the Level 1 header. Sage's Equipment → B; then A.
2. Ability Scores: move the +2 from INT to WIS.

*Expected:* [CON, INT, WIS; Magic Initiate (Wizard); Arcana, History; Calligrapher's
Supplies; A: Quarterstaff, Calligrapher's Supplies, Book, 8 Parchment, Robe, 8 GP.]
Magic Initiate (Wizard) sits under Sage; Arcana, History and Calligrapher's Supplies
are proficient. B removes one Quarterstaff, the Calligrapher's Supplies, a Book, a Robe
and 8 Parchment and nets +42 GP; A puts them back (−42). INT drops by 2, WIS rises by 2.
*Covers:* `onadd`, `setup` (scores re-pick, equipment both ways), `onremove` (as
Merchant's step 4).

### Sailor
*Prereq:* fresh SRAM.
1. New Game: Wizard, Sailor, Human. Ability Scores: +2 DEX, +1 WIS. Equipment A; then B.
2. Human's Skillful: look for Acrobatics and Perception.

*Expected:* [STR, DEX, WIS; Tavern Brawler; Acrobatics, Perception; Navigator's Tools;
A: Dagger, Navigator's Tools, Rope, Traveler's Clothes, 20 GP.] Tavern Brawler sits under
Sailor (dimmed in Versatile); Acrobatics, Perception and Navigator's Tools are proficient
(Skillful no longer lists Acrobatics or Perception). A adds a Dagger, Navigator's Tools,
Rope, Traveler's Clothes and 20 GP; B removes them and nets +30 GP.
*Covers:* `onadd`, `setup`, `onremove` (as Merchant's step 4).

### Scribe
*Prereq:* fresh SRAM.
1. New Game: Wizard, Scribe, Human. Ability Scores: +2 INT, +1 DEX. Equipment A; then B.

*Expected:* [DEX, INT, WIS; Skilled; Investigation, Perception; Calligrapher's Supplies;
A: Calligrapher's Supplies, Fine Clothes, Lamp, 3 Oil, 12 Parchment, 23 GP.] Skilled sits
under Scribe; Investigation, Perception and Calligrapher's Supplies are proficient. A
adds Calligrapher's Supplies, Fine Clothes, a Lamp, 3 Oil, 12 Parchment and 23 GP; B
removes them and nets +27 GP.
*Covers:* `onadd`, `setup`, `onremove` (as Merchant's step 4).

### Soldier
*Prereq:* fresh SRAM.
1. New Game: Wizard, Soldier, Human. Tool Proficiency → Three-Dragon Ante Set.
   Equipment A.
2. Tool Proficiency → Dragonchess Set. Equipment B.

*Expected:* [STR, DEX, CON; Savage Attacker; Athletics, Intimidation; one Gaming Set; A:
Spear, Shortbow, 20 Arrows, that Gaming Set, Healer's Kit, Quiver, Traveler's Clothes,
14 GP.] Savage Attacker sits under Soldier; Athletics and Intimidation are proficient. A
adds a Spear, Shortbow, one bundle of Arrows (20), Gaming Set (Three-Dragon Ante Set),
Healer's Kit, Quiver, Traveler's Clothes and 14 GP; the tool re-pick swaps the set for
Dragonchess Set; B removes everything A added and nets +36 GP.
*Covers:* `onadd`, `setup` (tool with kit A, equipment both ways), `onremove` (as
Merchant's step 4).

### Wayfarer
*Prereq:* fresh SRAM.
1. New Game: Wizard, Wayfarer, Human. Equipment A; at the gaming-set menu pick Playing
   Cards.
2. Equipment A again; press [B] at the gaming-set menu. Then Equipment B.

*Expected:* [DEX, WIS, CHA; Lucky; Insight, Stealth; Thieves' Tools; A: 2 Daggers,
Thieves' Tools, a Gaming Set of any kind, Bedroll, 2 Pouches, Traveler's Clothes, 16
GP.] Lucky sits under Wayfarer; Insight, Stealth and Thieves' Tools are proficient (no
gaming-set proficiency). A adds Thieves' Tools, a Bedroll, Traveler's Clothes, Gaming Set
(Playing Cards), 2 Daggers, 2 Pouches and 16 GP. Re-picking A removes and re-adds the
gear; [B] at the menu still adds a Gaming Set, with no kind named. B removes it all and
nets +34 GP.
*Covers:* `onadd`, `setup` (gaming-set menu and cancel, equipment both ways),
`onremove` (as Merchant's step 4).

## Species

### Orc
*Prereq:* New Game: Wizard, Sage, Orc (8 HP).
1. Effects page: look for Darkvision.
2. Begin Combat; Take Turn → Bonus Action → Adrenaline Rush, twice; then look again.
3. Short Rest. Health → Take Damage of current HP + temp HP + 1; answer 1 HP.
4. Take Damage 2.
5. Long Rest; Take Damage of current HP + 20.

*Expected:* [Darkvision 120 ft; Adrenaline Rush: Dash as a Bonus Action and gain PB
temporary HP, PB times per Short or Long Rest; Relentless Endurance: reduced to 0 but not
killed outright, drop to 1 HP instead, once per Long Rest.] "Darkvision (120 ft)".
Adrenaline Rush (detail "2 left") gives 2 temp HP and alerts "Dash: 30 ft more movement
this turn. +2 temporary HP"; after two it is dimmed; the short rest restores it.
Dropping to 0 asks "Relentless Endurance: drop to 1 HP instead of 0?": 1 HP leaves you
at 1. The second time nothing is asked (used) and the death screen opens. Damage that
kills outright (20 past 0, over the Max HP of 8) asks nothing.
*Covers:* `onadd`, `bonusaction.list`, `damage.zero` (outright, spent, No, Yes).

### Tiefling
*Prereq:* New Game: Wizard, Sage, Tiefling (if creation asks the legacy, Abyssal).
1. Fiendish Legacy: (legacy menu if asked) Abyssal; ability CHA.
2. Reopen the row: Chthonic; [B] at the ability menu. Reopen: Chthonic, INT.
3. Level up to 3. Cast False Life → "Fiendish Legacy: free"; cast it again. Long Rest;
   look again.
4. Level up to 5; cast Ray of Enfeeblement → "Fiendish Legacy: free".

*Expected:* [Darkvision 60 ft; Thaumaturgy; the legacy's resistance and cantrip at level
1 (Abyssal: Poison, Poison Spray; Chthonic: Necrotic, Chill Touch); its spells at
levels 3 and 5, always prepared, each cast once without a slot per Long Rest or with
slots; INT, WIS or CHA chosen with the legacy.] "Darkvision (60 ft)". Abyssal:
Resistance (Poison), Poison Spray and Thaumaturgy known; the row reads "Abyssal, CHA".
[B] at the ability menu changes nothing. Chthonic: Resistance (Necrotic) replaces
Poison, Poison Spray is forgotten, Chill Touch learned, the card is "Tiefling
(Chthonic)". Level 3 learns False Life, always prepared; its "Fiendish Legacy: free" is
enabled right away, casts with no slot, then is dimmed until the long rest (slot entries
stay). Level 5 adds Ray of Enfeeblement, whose own free use is enabled at once.
*Covers:* `onadd`, `setup` (legacy menu or preset variant, both cancels, re-pick),
`levelup.after`, `spells.prepared`, `cast.methods` (level 3 and level 5 spells,
neither).

## Origin feats

### Lucky
*Prereq:* Fresh Wizard (Lucky from Human).
1. Dice Check → Check → Arcana; look for Lucky before rolling; Roll; pick Lucky.
2. Check with Advantage ticked; Roll.
3. Use Lucky. Use it again. Roll a check.
4. Long Rest.

*Expected:* [PB Luck Points, regained on a Long Rest; spend one for Advantage on your
d20, or to give an attack roll against you Disadvantage.] Lucky appears only after the
d20 rolls (detail "2 left"); it adds a second d20 with Advantage and spends a point.
With Advantage already ticked it isn't offered. Use alerts "Lucky: the attack roll
against you has Disadvantage. 0 Luck Points left"; the next Use alerts "No uses left",
and checks no longer offer Lucky. The long rest restores 2.
*Covers:* `roll.actions` (every guard), `onuse` (spend, refused).

### Magic Initiate
*Prereq:* Fresh Wizard (Magic Initiate (Wizard) from Sage); later a Level 4 Wizard.
1. Features → Magic Initiate (Wizard) → Edit: note the rows. Spellcasting Ability → WIS.
2. Cast Sleep → "Magic Initiate: free". Cast it again.
3. Edit → Spells: tick one cantrip, Done. Again: Light and Minor Illusion, then Color
   Spray.
4. Level up (an alert appears). At level 4, Feat → Magic Initiate: open Spells first;
   then Spell List → Wizard; then Cleric; Ability WIS; Spells: Guidance, Sacred Flame,
   Cure Wounds.

*Expected:* [two cantrips and a level 1 spell from one list (Cleric, Druid or Wizard),
with INT, WIS or CHA; the level 1 spell always prepared, cast once free per Long Rest or
with slots; at each new level you may swap one; repeatable with a different list.] The
Sage's copy has Spellcasting Ability and Spells rows, no Spell List. Sleep's alert shows
DC 12 (WIS); the free entry spends no slot, then is dimmed until a long rest. One
cantrip restores the old picks and leaves the row as it was; the new picks forget
Prestidigitation and Sleep, learn Minor Illusion and Color Spray (always prepared, with
the free cast). Each level-up alerts "Magic Initiate (Wizard): you can replace one of
its spells with another of the same level (Edit)". The new feat's Spells row alerts
"Choose the spell list first"; Wizard is refused ("You already have Magic Initiate
(Wizard)"); Cleric re-variants it to "Magic Initiate (Cleric)", and its pickers offer
only Cleric spells.
*Covers:* `setup` (Spell List present/absent, same/refused/new list; ability; spells:
both alerts, short pick, picks), `spells.prepared`, `cast.methods` (other spell, spend,
refused), `levelup.after`.

### Musician
*Prereq:* Fresh Wizard; Versatile → Musician.
1. Musical Instruments: tick two, Done; then Lute, Flute and Drum.
2. Health → Short Rest: look at Encouraging Song. Add Item → Musical Instrument
   (Bagpipes); Short Rest: look again. Add Musical Instrument (Lute); Short Rest:
   Encouraging Song. Long Rest: the same.
3. Versatile → Lucky.

*Expected:* [proficiency with three Musical Instruments; as you finish a Short or Long
Rest, playing an instrument you're proficient with gives Heroic Inspiration to up to PB
allies who hear it.] Two picks leave the row unchecked; three give LuteProf, FluteProf
and DrumProf. With no instrument, or only the Bagpipes (not proficient), the rest row is
dimmed; with the Lute it reads "2 allies" and alerts "Encouraging Song: up to 2 allies
who hear it gain Heroic Inspiration", then checks; each rest shows it unchecked again.
Switching back removes the three proficiencies.
*Covers:* `setup`, `shortrest.rows`, `longrest.rows`, `onremove`.

### Savage Attacker
*Prereq:* Fresh Wizard; Versatile → Savage Attacker.
1. Combat → Attack → Dagger; Hit; roll damage; pick Savage Attacker.
2. Begin Combat; Take Turn; attack with the Dagger twice, rolling damage each time.
3. Fire Bolt; Hit; damage.

*Expected:* [once per turn, on a weapon hit, roll the weapon's damage dice twice and use
either roll.] After the damage dice roll, Savage Attacker rolls the weapon dice again and
alerts "Savage Attacker: first roll A, second roll B. You keep the higher"; when B is
higher the dice show the new values. It then leaves that roll. Out of combat it is always
enabled; in combat the second attack's offer is dimmed until your next turn. Spell
damage gets no offer.
*Covers:* `roll.actions` (gates, the action's both comparisons, the turn pool).

### Skilled
*Prereq:* New Game: Wizard, Scribe, Human (Skilled under Scribe); later Level 4.
1. Skills and Tools: tick two, Done; then Athletics, Thieves' Tools and Lute.
2. Reopen: swap Lute for Stealth.
3. Level 4: Feat → Skilled (not dimmed, though held); pick three more.

*Expected:* [proficiency in any three skills or tools; repeatable.] Two leave the row
unchecked; three apply AthleticsProf, ThievesToolsProf, LuteProf; the swap moves LuteProf
to StealthProf. A second "Skilled" with its own picks is added at level 4; re-picking
that Feat row removes only its picks.
*Covers:* `setup`, `onremove`.

### Tavern Brawler
*Prereq:* Fresh Wizard; Versatile → Tavern Brawler.
1. Combat → Attack → Unarmed Strike; Hit; roll damage; pick "Tavern Brawler: Push".
2. Begin Combat; Take Turn; two Unarmed Strikes with damage.
3. Dagger attack with damage. Versatile → Lucky.

*Expected:* [Unarmed Strike damage 1d4 + STR modifier Bludgeoning; a 1 on its damage die
is rerolled and the new roll used; proficiency with improvised weapons; once per turn an
Unarmed hit on your turn can also push 5 ft.] The unarmed damage roll totals 1d4 − 1
with STR 8 (the usual 1 + STR plus a 1d4 − 1 Bludgeoning group); a d4 that lands 1 is
rerolled once and kept. Push alerts "Push: the target is also pushed 5 feet away from
you" and leaves that roll. In combat the second strike's Push is dimmed. The Dagger's
damage gets nothing. ImprovisedWeaponProf is 1 while the feat is held, 0 after
switching back.
*Covers:* `onadd`, `onremove`, `roll.before`, `roll.after`, `roll.actions` (out of and
in combat).

### Tough
*Prereq:* Fresh Wizard; Versatile → Tough.
1. Note Max HP. Level up to 2. Versatile → Lucky.

*Expected:* [Max HP + twice your level on taking it, +2 at each later level.] Max HP +2
at level 1; level 2 adds 2 more than usual. Switching back takes 2 per level off (−4).
*Covers:* `onadd`, `onremove`.

## General feats

### Inspiring Leader
*Prereq:* Level 4 Wizard; Feat → Inspiring Leader.
1. Ability Score Increase: WIS +1 (offered: WIS, CHA).
2. Health → Short Rest; Done; answer Yes. Long Rest; answer No.
3. Use Inspiring Leader; Yes. Reopen the row: CHA +1; Use.

*Expected:* [Level 4+, WIS or CHA 13+; WIS or CHA +1; when you finish a Short or Long
Rest, up to six allies (you included) within 30 ft gain temporary HP equal to your level
plus the increased ability's modifier.] Each rest ends with "Bolstering Performance: up
to six allies within 30 ft gain 6 Temporary HP. You too?" (4 + WIS 15's +2): Yes gives 6
temp HP (kept after a long rest), No none. After the CHA re-pick (WIS back to 14) it
offers 4 (4 + CHA 11's +0).
*Covers:* `prereq`, `setup`, `onuse` (WIS, CHA, Yes, No), `shortrest.end`,
`longrest.end`, `onremove` (re-pick the Feat row).

### Keen Mind
*Prereq:* Level 4 Wizard; Feat → Keen Mind.
1. Note INT. Lore Knowledge: look over the list; pick Arcana.
2. Reopen: Nature.
3. Take Turn → Bonus Action → Quick Study → History; again → [B].
4. Feat → Tough.

*Expected:* [Level 4+, INT 13+; INT +1; one of Arcana, History, Investigation, Nature,
Religion: proficiency, or Expertise if already proficient; the Study action as a Bonus
Action.] INT 18 at once. The list shows the five skills. Arcana (already proficient)
gains Expertise, +6 → +8; the re-pick puts Arcana back to +6 and Nature from +4 to +6
(proficiency). Quick Study (detail "Study action") rolls a History check titled for
Study and checks Bonus Action; [B] does nothing. Switching to Tough restores INT 17 and
Nature +3.
*Covers:* `prereq`, `onadd`, `setup`, `bonusaction.list`, `onremove`.

### Lightly Armored
*Prereq:* Level 4 Wizard; Feat → Lightly Armored.
1. ASI: DEX +1. Add Item Leather Armor and a Shield; equip both; cast Magic Missile.
2. Feat → Tough; unequip and re-equip the armor.

*Expected:* [Level 4+; STR or DEX +1; training with Light armor and Shields.] No
Untrained Armor and no cast confirm; AC 14 (11 + 1 + 2). After the switch, DEX is 12 and
wearing the armor adds Untrained Armor.
*Covers:* `onadd`, `setup`, `onremove`.

### Mage Slayer
*Prereq:* Level 4 Wizard with DEX edited to 13; Feat → Mage Slayer.
1. Begin Combat; Take Turn. Fire Bolt; Hit; on the damage roll pick Concentration Breaker.
   Fire Bolt again with damage.
2. End Turn; Take Turn; Fire Bolt damage.
3. Dice Check → Save → WIS; Roll; pick Guarded Mind. Save → INT again. Save → CON.
4. Short Rest; Save → CHA.

*Expected:* [Level 4+, STR or DEX 13+; STR or DEX +1; a concentrating creature you damage
has Disadvantage on its Concentration save, once per turn; once per Short or Long Rest a
failed INT, WIS or CHA save succeeds instead.] Concentration Breaker (detail "target
concentrating") alerts "the target has Disadvantage on its save to keep Concentration";
it isn't offered again that turn and is back next turn. Guarded Mind appears after an
INT/WIS/CHA save's d20 rolls (detail "succeed instead") and ends the roll as a success;
then it is gone until the short rest. CON saves never offer it.
*Covers:* `prereq`, `setup`, `roll.actions` (damage branch with both pools, save gates),
`onremove`.

### Martial Weapon Training
*Prereq:* Level 4 Wizard; Add Item Longsword.
1. Combat → Attack: note the Longsword's bonus. Feat → Martial Weapon Training (ASI STR).
2. Attack again. Feat → Tough.

*Expected:* [Level 4+; STR or DEX +1; proficiency with Martial weapons.] The Longsword
goes from −1 to +1 to hit (STR 9 is still −1, now plus PB); Tough puts it back to −1 and
STR returns to 8.
*Covers:* `onadd`, `setup`, `onremove`.

### Medium Armor Master
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Moderately Armored; DEX edited
to 15; Hide Armor added and equipped (AC 14).
1. Feat → Medium Armor Master; ASI: DEX +1.
2. Unequip the Hide Armor; equip it again.
3. Edit DEX to 13; look at AC. Begin Combat; End Combat. Edit DEX to 16; look at AC.
4. Feat (level 4) → Tough.

*Expected:* [Level 4+, Medium armor training; STR or DEX +1; in Medium armor with DEX
16+, add up to 3 for DEX instead of 2.] The ASI makes DEX 16 and AC 15 (12 + 3) at
once. Unequipped AC is 13, equipped 15. At DEX 13 AC is 13 (12 + 1) as soon as DEX
changes; at DEX 16 it is 15 again as soon as DEX changes. Tough removes the bonus and the
DEX point (AC 14 at DEX 15).
*Covers:* `prereq`, `onadd`, `setup`, `equip.after`, `combat.start`, `onremove`.

### Moderately Armored
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Lightly Armored; Feat →
Moderately Armored.
1. Add Item Hide Armor and a Shield; equip both.
2. Feat → Tough; re-equip the armor.

*Expected:* [Level 4+, Light armor training; STR or DEX +1; training with Medium armor
and Shields.] No Untrained Armor; AC 15 (12 + 1 + 2). After Tough, the Hide Armor brings
Untrained Armor (Lightly Armored still covers the Shield).
*Covers:* `prereq`, `onadd`, `setup`, `onremove`.

### Mounted Combatant
*Prereq:* Level 4 Wizard; Feat → Mounted Combatant (ASI offers STR, DEX, WIS).
1. Fire Bolt attack: look for Mounted Strike.
2. Use Mounted Combatant. Attack again; pick Mounted Strike. Save → DEX.
3. Attack with Advantage ticked. Use again.

*Expected:* [Level 4+; STR, DEX or WIS +1; while mounted, Advantage on attacks against an
unmounted creature within 5 ft of the mount and smaller than it; Veer and Leap Aside
protect the mount.] The row's "Mounted" box is off and no offer appears. Use alerts
"Mounted: Mounted Strike is offered on attack rolls; remember Veer and Leap Aside" and
ticks the box. Attacks then offer Mounted Strike (detail "smaller unmounted foe"), which
adds Advantage and rolls; saves don't, nor an attack with Advantage. The second Use
alerts "Dismounted" and clears the box.
*Covers:* `onuse` (both), `viewdef`, `roll.actions`, `setup`, `onremove`.

### Observant
*Prereq:* Level 4 Wizard; Feat → Observant.
1. Keen Observer: [B]; then Insight. Reopen: Perception.
2. Take Turn → Bonus Action → Quick Search → Survival; again → [B].

*Expected:* [Level 4+, INT or WIS 13+; INT or WIS +1; one of Insight, Investigation,
Perception: proficiency, or Expertise if already proficient; the Search action as a Bonus
Action.] [B] keeps the old pick. Insight goes from +2 to +4; then Insight is back to +2
and Perception gains Expertise (+4 → +6, Passive Perception 14 → 16). Quick Search rolls
a Survival check for Search.
*Covers:* `prereq`, `setup` (ASI; Keen Observer cancel, proficiency, Expertise),
`bonusaction.list`, `onremove`.

### Piercer
*Prereq:* Level 4 Wizard; Feat → Piercer.
1. Begin Combat; Take Turn; Attack → Dagger; Hit; roll damage; Puncture → the d4.
2. Second Dagger attack this turn; roll damage. Quarterstaff attack; damage.
3. Attack until a natural 20; Hit; look at the damage roll.

*Expected:* [Level 4+; STR or DEX +1; once per turn, on a hit dealing Piercing damage,
reroll one damage die and use the new roll; on a Piercing crit, one extra damage die.]
Puncture (detail "reroll a damage die") appears after the Piercing dice roll and
rerolls only the picked die; [B] at the die picker does nothing. It is dimmed for the
rest of the turn. Bludgeoning damage gets no offer. A crit adds one extra d4 of Piercing
(a flat group of 1–4, not doubled again).
*Covers:* `setup`, `roll.actions`, `roll.before`, `onremove`.

### Poisoner
*Prereq:* Level 4 Wizard; Add Item Poisoner's Kit; Feat → Poisoner (ASI DEX).
1. Begin Combat; Take Turn → Bonus Action: look at Apply Poison. End Combat; Short
   Rest.
2. Begin Combat; Take Turn → Bonus Action → Apply Poison, twice. Dagger attack; Hit; on
   damage pick Potent Poison. Again.
3. Remove the kit; Short Rest; look at Apply Poison. Fire Bolt damage.

*Expected:* [Level 4+; DEX or INT +1; Poisoner's Kit proficiency; during a rest, with a
kit, you make PB doses; a Bonus Action coats a weapon or ammunition; on a hit +2d8 Poison
and Poisoned until the end of your next turn, both negated by a CON save, DC 8 + PB +
DEX or INT modifier; Poison Resistance is ignored.] PoisonersKitProf 1. Before any rest
there are no doses (Apply Poison dimmed); the short rest makes 2. Apply Poison (detail
"2 doses") adds "Poisoned Weapon" (×2), then is dimmed. Potent Poison (detail "+2d8
Poison") adds and rolls 2d8 Poison, alerts "CON save DC 13 negates; on a failure,
Poisoned until the end of your next turn. Ignores Poison Resistance", and one row goes.
The rest without the kit makes no doses (Apply Poison stays dimmed). Spell damage gets no
offer.
*Covers:* `onadd`, `setup`, `bonusaction.list`, `onuse`, pool regain, `onremove`;
Poisoned Weapon `roll.actions`.

### Polearm Master
*Prereq:* Level 4 Wizard with DEX edited to 13; Feat → Polearm Master.
1. Take Turn → Bonus Action → Polearm Strike → [B]. Again → Dagger. Again → Quarterstaff.

*Expected:* [Level 4+, STR or DEX 13+; STR or DEX +1; after the Attack action with only a
Glaive, Halberd, Pike, Quarterstaff or Spear, a Bonus Action melee attack with the butt
for 1d4 Bludgeoning.] [B] does nothing; the Dagger alerts "Needs a Glaive, Halberd, Pike,
Quarterstaff or Spear"; the Quarterstaff makes a melee attack at +1 and a hit rolls 1d4
− 1 Bludgeoning. The entry's detail is "after the Attack action". Reactive Strike is the
React list's Opportunity Attack, at the table's call.
*Covers:* `prereq`, `setup`, `bonusaction.list` (cancel, wrong weapon, attack),
`onremove`.

### Resilient
*Prereq:* Level 4 Wizard; Feat → Resilient.
1. Ability: Wisdom. Then Constitution; at the increase dialog +1 CON.
2. Reopen: Dexterity; [B] at the increase dialog.

*Expected:* [an ability whose save you aren't proficient in: +1 to it (max 20) and its
save proficiency.] Wisdom alerts "You already have that saving throw proficiency" and
nothing changes. Constitution: CON save +2 → +4, CON 15, row "Resilient (Constitution)".
The Dexterity re-pick moves the proficiency and the variant to Dexterity, removes CON's
+1 and gives DEX +1 (13): the increase is part of the feat, so dismissing the dialog
doesn't lose it.
*Covers:* `setup` (menu, preset-variant search, already proficient, re-variant, ASI),
`onremove`.

### Ritual Caster
*Prereq:* Level 4 Wizard; Feat → Ritual Caster.
1. ASI: WIS +1. Ritual Spells: tick one, Done; then Comprehend Languages and Alarm.
2. Cast Comprehend Languages: look for Quick Ritual. Cast Detect Magic → Quick Ritual;
   again.
3. Reopen the ASI: INT +1. Level up to 5; Edit → Ritual Spells: add Unseen Servant.

*Expected:* [Level 4+, INT, WIS or CHA 13+; one of them +1; PB level 1 Ritual spells,
always prepared, castable with slots, using the increased ability; one more each time PB
rises; Quick Ritual: once per Long Rest cast a prepared Ritual spell at its normal
casting time with no slot.] One pick restores the old list (row unchanged). Comprehend
Languages and Alarm are known with WIS and always prepared. Comprehend Languages' menu
offers "Quick Ritual" (detail "no slot, regular time"), as does Detect Magic's; it spends
no slot, then is dimmed for every spell until a long rest. The ASI re-pick re-learns both
with INT. Level 5 alerts "Ritual Caster: your Proficiency Bonus rose. Add a level 1
Ritual spell (Edit, Ritual Spells)"; three can then be picked.
*Covers:* `prereq`, `setup` (ASI and `ab`, short pick, picks), `levelup.after`,
`spells.prepared`, `cast.methods`, `onremove`.

### Sentinel
*Prereq:* Level 4 Wizard; Feat → Sentinel.
1. Begin Combat; Take Turn → React → Sentinel Attack → [B]. Again → Dagger; Hit. Again;
   Miss.

*Expected:* [Level 4+; STR or DEX +1; Guardian: an Opportunity Attack when a creature
within 5 ft Disengages or one within reach attacks someone else; Halt: an Opportunity
Attack hit drops its Speed to 0 for the turn.] The entry reads "Opportunity Attack, with
Halt"; [B] does nothing; a hit alerts "Halt: the creature's Speed is 0 for the rest of
this turn", a miss doesn't; the reaction is spent.
*Covers:* `setup`, `reaction.list`, `onremove`.

### Shadow-Touched
*Prereq:* Level 4 Wizard; Feat → Shadow-Touched.
1. ASI: CHA +1. Level 1 spell: Silent Image.
2. Cast Invisibility → "Shadow-Touched: free". Cast it again. Cast Silent Image free.
   Cast Magic Missile.
3. Reopen the ASI: INT +1. Reopen Level 1 spell: Color Spray.

*Expected:* [Level 4+; INT, WIS or CHA +1; Invisibility and one level 1 Illusion or
Necromancy spell always prepared, each cast once free per Long Rest or with slots, using
the increased ability.] The picker lists level 1 Illusion and Necromancy spells.
Invisibility and Silent Image are learned with CHA and always prepared. Each free entry
spends no slot and is dimmed afterward (separate uses); Magic Missile has none. The ASI
re-pick re-learns them with INT; the spell re-pick forgets Silent Image and learns Color
Spray.
*Covers:* `setup` (ASI and `ab`, spell pick), `spells.prepared`, `cast.methods`
(Invisibility, the chosen spell, neither), `onremove`.

### Sharpshooter
*Prereq:* Level 4 Wizard with DEX edited to 13.
1. Feat → Sharpshooter. Feat → Tough.

*Expected:* [Level 4+, DEX 13+; DEX +1; ranged weapon attacks ignore Half and
Three-Quarters Cover and long range imposes no Disadvantage.] DEX +1 at once (14); Tough
takes it back. Cover and range are the table's (the card is the reminder).
*Covers:* `prereq`, `onadd`, `onremove`.

### Shield Master
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Lightly Armored; Add Item
Shield.
1. Feat → Shield Master; equip the Shield.
2. Take Turn → Bonus Action → Shield Bash. Dice Check → Save → DEX; pick Interpose
   before rolling.
3. Unequip the Shield; look at both again.

*Expected:* [Level 4+, Shield training; STR +1; after a melee hit as part of the Attack
action while holding a Shield, a Bonus Action pushes 5 ft or knocks Prone (STR save, DC
8 + STR modifier + PB); Interpose: a Reaction adds the Shield's AC bonus to a DEX save
for half damage.] STR 9. Shield Bash (detail "after a melee hit") alerts "Shield Bash:
STR save DC 9 or pushed 5 ft or Prone". Interpose (detail "Reaction: +2") adds a flat +2
and marks the reaction used; it's offered once per roll and only before rolling. Without
the Shield, Shield Bash is dimmed and DEX saves offer nothing.
*Covers:* `prereq`, `onadd`, `equip.after`, `bonusaction.list`, `roll.actions`,
`onremove`.

### Skill Expert
*Prereq:* Level 4 Wizard; Feat → Skill Expert.
1. ASI: CON +1. Skills: proficiency → Athletics; Expertise → Arcana.
2. Reopen Skills: untick Athletics, tick Survival; Expertise → Survival.

*Expected:* [Level 4+; any ability +1; proficiency in one skill; Expertise in one skill
you're proficient in.] The first picker lists only skills you lack; the second only
proficient skills without Expertise (Athletics included). Athletics −1 → +1, Arcana +5 →
+7. The re-pick reverts both first (the old picks show pre-checked): Athletics back to
−1, Arcana to +5, Survival +2 → +6.
*Covers:* `setup` (both pickers, revert), `onremove`.

### Skulker
*Prereq:* Level 4 Wizard with DEX edited to 13; Feat → Skulker; Light Crossbow added.
1. Effects: look for Blindsight. Begin Combat (Initiative).
2. Fire Bolt attack: answer Advantage. Take Turn; End Turn; Take Turn. End Combat.
3. Add Hidden. Attack → Light Crossbow; Roll; pick "Deft Stalking: miss".
4. Add Hidden; Fire Bolt attack.

*Expected:* [Level 4+, DEX 13+; DEX +1; Blindsight 10 ft; Advantage on Initiative; in
the first round, Advantage on attacks against creatures that haven't had a turn; a
missed ranged weapon attack while Hidden doesn't reveal you.] DEX 14; "Blindsight (10
ft)". Initiative has Advantage; an "Ambusher" row appears. Each attack in the first round
asks "Ambusher: target hasn't had a turn?": Advantage ticks it, No doesn't. The second
Take Turn removes Ambusher (End Combat would too). The crossbow roll removes Hidden; then
"Deft Stalking: miss" (detail "stay Hidden") ends the roll as a miss and Hidden is back.
Fire Bolt (a spell) gets no such offer.
*Covers:* `prereq`, `onadd`, `combat.start`, `roll.before` (Initiative, the mark),
`roll.actions`, `onremove`; Ambusher `roll.before`, `turn.start`, `combat.end`.

### Slasher
*Prereq:* Level 4 Wizard; Feat → Slasher; Add Item Handaxe.
1. Begin Combat; Take Turn; Handaxe attack; Hit; damage: "Slasher: Slow".
2. Second Handaxe attack this turn; Dagger attack.
3. Attack until a natural 20 with the Handaxe; roll its damage.

*Expected:* [Level 4+; STR or DEX +1; once per turn, a Slashing hit can cut the target's
Speed by 10 ft until your next turn starts; a Slashing crit gives it Disadvantage on
attacks until then.] Slow (detail "once per turn") alerts "Slow: the target's Speed drops
by 10 ft until the start of your next turn", then is dimmed for the turn. Piercing damage
gets no offer. A Slashing crit's damage roll opens with "Daze: the target has
Disadvantage on attack rolls until the start of your next turn".
*Covers:* `setup`, `roll.before`, `roll.actions`, `onremove`.

### Speedy
*Prereq:* Level 4 Wizard; Feat → Speedy (ASI offers DEX, CON).
1. Note Speed. Feat → Tough.

*Expected:* [Level 4+, DEX or CON 13+; DEX or CON +1; Speed +10 ft; Dash ignores
Difficult Terrain; Opportunity Attacks against you have Disadvantage.] Speed 40, then 30
again. The rest is the table's.
*Covers:* `prereq`, `onadd`, `setup`, `onremove`.

### Spell Sniper
*Prereq:* Level 4 Wizard; Feat → Spell Sniper.
1. Cantrip: look over the list; pick Eldritch Blast. ASI: WIS +1.
2. Reopen Cantrip: [B]. Reopen: Chill Touch.
3. Reopen ASI: INT +1.

*Expected:* [as the card's description: Level 4+, a spellcasting feature; INT, WIS or CHA
+1; spell attacks ignore Half and Three-Quarters Cover; one attack-roll cantrip from any
list, cast with the increased ability.] The list has the attack cantrips you don't know
(no Fire Bolt or Ray of Frost). Eldritch Blast is learned; after WIS +1 it is re-learned
with WIS (its attack uses WIS). [B] keeps it. Chill Touch replaces it. The INT re-pick
re-learns Chill Touch with INT.
*Covers:* `prereq`, `setup` (ASI and `ab`, cantrip pick, cancel), `onremove`.

### Telekinetic
*Prereq:* Level 4 Wizard; Feat → Telekinetic.
1. ASI: INT +1.
2. Take Turn → Bonus Action → Telekinetic Shove.
3. Add Can't Speak; cast Mage Hand.

*Expected:* [Level 4+; INT, WIS or CHA +1; Mage Hand always prepared, cast without Verbal
or Somatic components; a Bonus Action shove of a creature within 30 ft: STR save, DC 8 +
PB + the increased ability's modifier, or moved 5 ft toward or away.] Mage Hand stays
known (Spellcasting's copy). Shove (detail "30 ft") alerts "STR save DC 14 or moved 5
ft" (8 + 2 + INT 18's +4) and checks Bonus Action. Mage Hand casts without the Can't
Speak confirm.
*Covers:* `setup`, `bonusaction.list`, `cast.before`, `onremove`.

### Telepathic
*Prereq:* Level 4 Wizard; Feat → Telepathic.
1. ASI: WIS +1.
2. Cast Detect Thoughts → "Telepathic: free". Cast it again.
3. Long Rest.

*Expected:* [Level 4+; INT, WIS or CHA +1; telepathy within 60 ft; Detect Thoughts always
prepared, cast once free per Long Rest or with slots, using the increased ability.]
Detect Thoughts is known (WIS) and always prepared. The free entry spends no slot and
leaves Concentration and its row; the second time it is dimmed; the long rest restores
it. Other spells show no entry.
*Covers:* `setup`, `spells.prepared`, `cast.methods`, `onremove`.

### War Caster
*Prereq:* Level 4 Wizard; Feat → War Caster.
1. Cast Detect Magic. Take Damage 4.
2. Dice Check → Save → CON. End Concentration; Save → CON.
3. Take Turn → React → War Caster: Reactive Spell → [B]; again → Magic Missile.

*Expected:* [Level 4+, a spellcasting feature; INT, WIS or CHA +1; Advantage on CON saves
to maintain Concentration; as a Reaction to a creature leaving your reach, cast a
one-action spell at it instead of an Opportunity Attack; Somatic components with full
hands.] The Concentration save (DC 10) has Advantage. A plain CON save has none, whether
or not you're concentrating. The picker lists castable Action spells (Magic Missile, Fire
Bolt, Detect Magic…, not Shield); Magic Missile then casts normally from a slot and the
reaction is spent.
*Covers:* `prereq`, `setup`, `roll.before`, `reaction.list`, `onremove`.

### Weapon Master
*Prereq:* Level 4 Wizard; Feat → Weapon Master.
1. Weapon Mastery: tick one, Done; then Dagger and Quarterstaff.
2. Add Feature → General Feats → Martial Weapon Training; reopen Weapon Mastery.
3. Long Rest.

*Expected:* [Level 4+; STR or DEX +1; the mastery property of two kinds of Simple or
Martial weapons you're proficient with, changeable after a Long Rest.] Only Simple
weapons are listed at first; one pick leaves the row unchecked. With Martial Weapon
Training the Martial kinds join. The long rest has "Weapon Mastery: change from Edit".
(Mastery properties themselves stay prose.)
*Covers:* `setup`, `longrest.rows`, `onremove`.

## Data-only cards

| Card | Check |
|---|---|
| Greater Comprehension | Add Effect → Greater Comprehension shows its row and "You can read any language." (also reached from The Third Eye above). |

## Where the code differs from the description

- **Memorize Spell** (`shortrest.rows`, first picker `"prepared" ^SpellInfo`):
  `"prepared"` reads your list *or* always prepared, so the picker also offers
  always-prepared spells (Sleep from Magic Initiate, Signature Spells, Spell Mastery,
  feat spells). The description limits the swap to spells prepared for Spellcasting.
  Picking one, `^UnprepareSpells` does nothing (it isn't on your list) while
  `^PrepareSpells` adds the new spell: one prepared spell more than the table allows.
- **Spellcasting** (`longrest.rows` "Replace a cantrip", `"cantrips" ^GetState`): only
  the three level 1 cantrips are offered. The description's "replace one of your
  cantrips from this feature" includes the cantrips learned at levels 4 and 10, which
  sit in Spellcasting Cantrip's `cantrip` slot and are never offered.
- **Portent** (`roll.actions`, `onuse`): the description allows one replacement per
  turn; the code has no limit and no reminder, so a second roll in the same turn offers
  Portent again. Also `onadd` rolls two numbers at grant, while the description rolls
  them only when you finish a Long Rest.
- **Potent Cantrip** (`roll.actions`: `[ 1 "miss" ^SetState 1 ^EndRoll ]`): the
  attack-roll offer ends the attack as a hit so the half damage gets rolled, but the
  cantrip's `onuse` then also runs its on-hit rider: Ray of Frost alerts the Speed
  reduction, Chill Touch the no-healing, Shocking Grasp the no-Opportunity-Attacks. The
  description says the target "suffers no additional effect".
- **Spell Breaker** (`cast.after … "slot" ^SetState`; `onuse … ^GetStat 1 - \ ^SetStat`):
  `slot` is never cleared at a rest and `L%dSlotsUsed` isn't clamped. Cast
  Counterspell, long rest, then Use → Regain: `L3SlotsUsed` goes to −1, a slot above the
  maximum. The description only returns a slot that was spent. A `longrest.end: 0 "slot"
  ^SetState` (or a clamp at 0) would fix it.
- **Tiefling** (`state: … free3: pool [Level 2 >] long, free5: pool [Level 4 >] long`):
  the pools fill when the instance is created at level 1 (max 0) and only refill at a
  long rest, so "Fiendish Legacy: free" is dimmed from reaching level 3 (and 5) until
  the next long rest. The description lets you cast the new spell once free as soon as
  you learn it. `levelup.after` could `1 "free3" ^Restore` / `1 "free5" ^Restore`.
- **Musician** (`shortrest.rows`/`longrest.rows` enabled: `"Musical Instrument"
  ^HasItem 0 >`): any instrument enables Encouraging Song; the rule needs one you're
  proficient with (Bagpipes without BagpipesProf still enables it).
- **Medium Armor Master** (the `+1` recomputed only in `onadd`, `setup`, `equip.after`,
  `levelup.after`, `combat.start`): a DEX change at any other time (an edit, an ability
  item, an increase revoked) leaves AC wrong until the next equip, level-up or Begin
  Combat. The description applies whenever DEX is 16+.
- **Poisoner** (`state: doses: pool [PB] short [...]`): a new instance's pools fill to
  their max, so the feat arrives with PB doses, kit or no kit, before any rest. The
  description makes doses only during a rest, with a kit.
- **Resilient** (`setup`: `"asi" ^GetState ^RevertStats … 1 1 20 {} ^AbilityBumps : "asi"
  ^SetState`): the old increase is reverted before the dialog, and [B] returns the empty
  `{}` passed as current, so the row completes with no +1. The description's +1 is part
  of the feat. Passing the chosen ability's pair as current (or skipping the dialog: the
  ability is already fixed) would keep it.
- **War Caster** (`roll.before: "Kind" ^Context "Save" = "Ability" ^Context "CON" = &
  "Concentration" ^HasEffect &`): Advantage on every CON save while concentrating, not
  only the save to keep Concentration (a poison save gets it too). The Concentration
  card's save sets nothing that identifies it (only `SaveCondition` 0).
- **Signature Spells** (`setup` value column `"s1" ^GetState "s2" ^GetState "%s, %s"
  ^Format`) and **Spell Mastery** (the same with `m1`/`m2`): before both picks exist the
  quote formats hash 0, which `GetString` shows as "#00000000" on the checklist (and
  logs). Guard it like Tiefling's (`… 0 = [ 0 ] ?`).
- **Descriptions vs the 2024 PHB** (for Statpack; the code follows the description):
  Sharpshooter's text lacks Firing in Melee (no Disadvantage on ranged weapon attacks
  within 5 ft of an enemy); Spell Sniper's text has the 2014 Cantrip benefit where the
  2024 feat has Casting in Melee and Increased Range (+60 ft).
