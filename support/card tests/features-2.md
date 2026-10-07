# Card tests: features (2 of 2)

Improved Illusions to Wizard.

Conventions: fixtures are `../Testing.md`'s. Numbers assume the Fresh Wizard's scores
(STR 8, DEX 12, CON 14, INT 17, WIS 14, CHA 10; PB 2, 3 from level 5, 4 from 9, 5 from
13; Speed 30; spell save DC 13). The Fresh Wizard knows Fire Bolt, Ray of Frost and Mage
Hand (Spellcasting), Light, Prestidigitation and Sleep (Magic Initiate), and is proficient
in Arcana, History (Sage), Investigation, Medicine (Wizard) and Perception (Human). It
carries two Daggers and two Quarterstaffs and has 13 GP.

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

*Expected:* the first picker lists only your own prepared level 1+ spells (no cantrips,
not Sleep, which Magic Initiate keeps prepared); the second lists known, unprepared
spells of levels 1 to 3, no cantrips. Either cancel leaves the row unchecked and changes
nothing. After step 2 Shield is unprepared and Burning Hands prepared, and the row is
checked. The next short rest shows the row unchecked again.
*Covers:* `shortrest.rows` (both cancel guards, the swap, the `done` slot).

### Ritual Adept
*Prereq:* Fresh Wizard (Find Familiar in the book, not prepared; Detect Magic prepared).
1. Spells → Find Familiar → Cast; pick "Ritual Adept: ritual".
2. Detect Magic → Cast. Magic Missile → Cast.

*Expected:* Find Familiar's menu has Level 1 and "Ritual Adept: ritual" (detail "+10 min,
read from your book"). Picking the latter asks only the costly-component confirm (no
"isn't prepared!") and spends no slot. Detect Magic shows the built-in Ritual and no
Ritual Adept entry; Magic Missile (no Ritual tag) shows neither.
*Covers:* `cast.methods` (not a ritual, prepared, unknown guards; the offer).

### Scholar
*Prereq:* Fresh Wizard.
1. Level up to 2; on Scholar's "Expertise" row look over the list, pick Arcana. Done.
2. Reopen the Level 2 header; Expertise → History.
3. Stat page: Level → 1.

*Expected:* the list holds only Arcana, History, Investigation and Medicine (Nature and
Religion aren't proficient). Arcana goes from +5 to +7. The re-pick puts Arcana back to
+5 and History to +7 (History pre-checked next time). Lowering the level removes
Scholar and History drops to +5.
*Covers:* `setup` (proficiency filter, revert, pick), `onremove`.

### Signature Spells
*Prereq:* Level 20 Wizard; Fireball and Lightning Bolt learned, not prepared.
1. On the "Signature spells" row (note its value column first), tick only Fireball.
2. Open it again; tick Fireball and Lightning Bolt.
3. Cast Fireball → "Signature Spells: free". Cast it again.
4. Cast Lightning Bolt; Magic Missile.
5. Short Rest; cast Fireball.

*Expected:* one pick alerts "Choose two spells" and leaves the row unchecked. With two,
the row reads "Fireball, Lightning Bolt" and both are always prepared. Fireball's menu
adds "Signature Spells: free" (detail "level 3"): it rolls 8d6 Fire and spends no slot;
the second time it is dimmed. Lightning Bolt's free entry is still enabled (its own
pool); Magic Missile has none. The short rest restores both.
*Covers:* `setup` (too few, two, value column), `spells.prepared`, `cast.methods` (s1, s2
and neither branches; `u1`/`u2` pools).

### Spell Mastery
*Prereq:* Level 18 Wizard; Scorching Ray and Misty Step learned.
1. On "Mastered spells": the level 1 picker → Magic Missile; at the level 2 picker look
   for Misty Step, then cancel.
2. Open the row again; level 1 → cancel; level 2 → Scorching Ray.
3. Cast Magic Missile → "Spell Mastery: at will"; again; then cast it at 2nd.
4. Long Rest.

*Expected:* each picker lists Action-time spells of its level from the book (level 1:
Magic Missile, Detect Magic, Mage Armor, Burning Hands; not Shield or Find Familiar;
level 2: no Misty Step). After step 1 the row is unchecked (only m1 set). A cancelled
picker keeps that spell, so after step 2 the row is checked with "Magic Missile,
Scorching Ray", both always prepared. "Spell Mastery: at will" (detail "no slot") is
always enabled and casts 3 darts with no slot every time; the 2nd-level cast takes a
slot. The long rest checklist has "Spell Mastery: change from Edit", which checks when
pressed.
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
5. Level up to 2, to 3 and to 4, filling the rows.

*Expected:* with fewer than three cantrips (six spells) the row comes back unchanged
("3/3", "6/6") and the spells stay known. The long-rest row lists your three
Spellcasting cantrips; afterward Mage Hand is forgotten and Minor Illusion known, the
row checked; the next long rest shows it unchecked, and a cancel changes nothing. Copy
a found spell lists unknown Wizard spells up to level 1 (your highest slot), asks to pay
50 GP and learns Feather Fall. Copy to another book lists known level 1+ spells and
asks for 10 GP; nothing is learned. Each level-up has "Spellbook: two new spells" (0/2,
then 2/2), offering level 1 at level 2 and up to level 2 at level 3; level 4 adds "New
cantrip".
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

*Expected:* one skill leaves the row unchecked; then Insight and Nature are proficient,
and the re-pick swaps them for Medicine and Religion. Saves: INT and WIS add PB; simple
weapons are proficient; Max HP uses a d6. [B] leaves Equipment unchecked; B gives 55 GP
(63 with Sage's A). Reopened, Equipment alerts "Starting equipment is already taken"
and stays checked. (Option A, the Fresh Wizard's: 2 Daggers, Quarterstaff, Robe,
Spellbook, the Scholar's Pack in a Backpack, 5 GP.)
*Covers:* `onadd`, `setup` (skills: short pick, re-pick; equipment: cancel, A, B, taken).
`onremove` has no in-app path (the class can't be removed).

### Wizard Subclass
*Prereq:* Level 2 Wizard.
1. Level up to 3. On "Wizard Subclass" press [B] in the menu; then pick Abjurer.
2. Reopen the Level 3 header; Wizard Subclass → Diviner.
3. Stat page: Level → 2.

*Expected:* [B] leaves the row unchecked. Abjurer: the row reads "Wizard Subclass
(Abjurer)" with "Abjurer" in its value column, the Subclass stat is Abjurer, and Arcane
Ward's and Abjuration Savant's rows join the checklist. Diviner: Abjurer's features go,
Portent and Divination Savant arrive, the row reads (Diviner). Lowering to 2 removes the
card; Subclass is empty again and the Diviner features go.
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

*Expected:* Color Spray casts without the Can't Speak confirm; Magic Missile still asks.
The Bonus Action entry (detail "Minor Illusion") casts Minor Illusion (its DC alert and
row) and checks Bonus Action. (b): the row "You know Minor Illusion: choose another
Wizard cantrip" lists unknown Wizard cantrips; its value column shows the pick; the
re-pick forgets Shocking Grasp and learns Acid Splash.
*Covers:* `onadd`, `setup` (no-row and row branches, value column), `cast.before`,
`bonusaction.list`.

### Overchannel
*Prereq:* Level 14 Evoker; Resistance (Necrotic) added.
1. Cast Magic Missile at 1st; on its damage roll, before rolling, pick Overchannel.
2. Cast it at 2nd; Overchannel again.
3. Cast it at 6th; cast Fire Bolt and Hit.
4. Features → Overchannel → Edit → 1. Long Rest.

*Expected:* step 1's offer reads "max damage"; picking it rolls every die at its maximum
(3d4+3 = 15), with no self-damage, and the row's number becomes 1. Step 2's offer reads
"max damage; 2d12 per level to you": the four darts max at 20, then an "Overchannel:
Necrotic damage to you" roll of 4d12 opens and its total comes off your HP unhalved;
the number is 2. Once picked, the offer leaves that roll. A 6th-level slot or a cantrip
gets no offer. Edit sets the number; the long rest resets it to 0.
*Covers:* `cast.after`, `roll.actions` (every gate, first and later uses), `roll.after`,
`longrest.end`, `onedit`, `viewdef`. `turn.end`/`combat.end` only clear the per-cast mark.

### Phantasmal Creatures
*Prereq:* Level 6 Illusionist.
1. Spells page: find Summon Beast and Summon Fey.
2. Cast Summon Beast → "Phantasmal Creatures"; accept the component; pick Land.
3. Cast Summon Fey; then Magic Missile. Long Rest; cast Summon Fey.

*Expected:* both spells are known and always prepared. The entry (detail "no slot, half
HP") alerts "Phantasmal Creatures: the spell is Illusion and the creature has half its
usual Hit Points", spends no slot, and leaves Concentration and the beast's row. Summon
Fey's entry is then dimmed (one shared use); Magic Missile has none. After the long
rest it is enabled.
*Covers:* `onadd`, `spells.prepared`, `cast.methods` (other spell, spend).

### Portent
*Prereq:* Level 3 Diviner.
1. Features: Portent's row shows two numbers.
2. Dice Check → Save → DEX; before rolling pick Portent → the first number.
3. Another save: Portent → the first number again; then the second.
4. Edit Portent → first → 17. Use Portent → the first.
5. Long Rest.

*Expected:* Portent is offered only before the d20 rolls and while a number is left.
Picking one sets the d20 (both, with Advantage) to it and that number becomes 0; a used
one alerts "That foretelling roll is used". With both at 0 nothing is offered. Edit sets
the number. Use alerts "Portent: the creature's d20 roll becomes 17. Declare it before
the roll" and zeroes it. The long rest rolls two new numbers.
*Covers:* `onadd`, `longrest.end`, `roll.actions`, `onuse`, `onedit`, `viewdef`.

### Potent Cantrip
*Prereq:* Level 3 Evoker; Acid Splash learned.
1. Combat → Attack → Fire Bolt; roll; pick Potent Cantrip on the attack roll.
2. Roll the damage; pick Potent Cantrip.
3. Fire Bolt again; Hit normally; roll damage.
4. Cast Acid Splash; roll damage; Potent Cantrip. Cast Magic Missile.

*Expected:* the attack-roll offer (detail "missed: roll half damage") ends the attack as
a hit and opens the 1d10 Fire roll; there the offer shows "half: N" and alerts "Potent
Cantrip: the target takes N (half) and no other effect", N rounded down. A normal hit's
damage roll has no offer. Acid Splash (no attack) offers it on every damage roll;
leveled spells never do.
*Covers:* `cast.before`, `roll.before` (the Potent mark), `roll.actions` (attack and
damage branches, both actions).

### Sculpt Spells
*Prereq:* Level 6 Evoker; Toll the Dead learned.
1. Cast Burning Hands at 2nd; on its damage roll pick Sculpt Spells.
2. Fire Bolt attack; Hit; damage. Cast Toll the Dead.

*Expected:* the offer (detail "3 creatures") alerts "Sculpt Spells: up to 3 creatures you
can see succeed on their saves and take no damage instead of half". No offer on Fire
Bolt's damage (an attack) or Toll the Dead's (Necromancy).
*Covers:* `roll.actions`.

### Spell Breaker
*Prereq:* Level 10 Abjurer.
1. Spells page: find Counterspell and Dispel Magic. Use Spell Breaker.
2. Cast Dispel Magic at 3rd; answer 4, roll the check; then cancel.
3. Use Spell Breaker → Regain.
4. Begin Combat; Take Turn → Bonus Action → "Spell Breaker: Dispel Magic", at 3rd;
   cancel the level question. Use Spell Breaker → No.
5. Cast Counterspell at 4th; Use → Regain.

*Expected:* both spells are known and always prepared. With nothing spent, Use alerts "No
Counterspell or Dispel Magic slot to regain". After a slot cast: "Spell Breaker: if it
fails to stop a spell, Use Spell Breaker to regain the slot". The check (DC 14) carries
a flat +4 group. Regain ("Regain the level 3 slot?") gives back one 3rd-level slot;
No keeps it spent. The Bonus Action entry casts Dispel Magic and checks Bonus Action.
Counterspell is remembered the same way (level 4).
*Covers:* `onadd`, `spells.prepared`, `bonusaction.list`, `roll.before`, `cast.after`,
`onuse` (nothing, No, Regain).

### Spell Resistance
*Prereq:* Level 14 Abjurer.
1. Dice Check → Save → DEX; answer Spell. Again; answer Nonmagical.
2. Health → Take Damage 20; answer Spell. Take Damage 20; answer Magic.

*Expected:* each save asks its source once, before the dialog: Spell ticks Advantage,
Nonmagical doesn't. Each hit asks the damage source: Spell takes 10, Magic 20 (no type
question).
*Covers:* `roll.before`, `damage.before`.

### The Third Eye
Also The Third Eye (effect) and Greater Comprehension.

*Prereq:* Level 10 Diviner; See Invisibility learned, not prepared.
1. Use The Third Eye; [B]. Use → Darkvision. Use again → any.
2. Begin Combat; Take Turn → Bonus Action: look at The Third Eye.
3. Health → Short Rest. Bonus Action → The Third Eye → Greater Comprehension.
4. Long Rest. Use → See Invisibility. Cast See Invisibility from the spellbook; Trigger
   The Third Eye's row.

*Expected:* [B] spends nothing. Darkvision adds "The Third Eye (Darkvision)" and
"Darkvision (120 ft)"; the next Use alerts "No uses left" and the Bonus Action entry is
dimmed. The short rest removes both rows as it starts and refills the use. Greater
Comprehension adds its row under The Third Eye. With See Invisibility, the spell's menu
adds "The Third Eye: no slot": it casts at 2nd with no slot (no "isn't prepared!") and
leaves "Spell (See Invisibility)"; the Trigger casts it again at 2nd with no slot. Other
spells don't get the entry.
*Covers:* `onuse` (cancel, spent, each pick), `bonusaction.list`; effect `onadd` (three
variants), `shortrest.start`, `longrest.start`, `cast.methods`, `onuse`.

## Backgrounds

### Merchant
*Prereq:* fresh SRAM.
1. New Game: Wizard, Merchant, Human. On Human's Versatile look for Lucky.
2. Merchant's Ability Scores: +2 CON, +1 CHA. Equipment: [B]; then A.
3. Reopen Equipment → B; then A.
4. Before Done, go back on the rail and pick Sage instead.

*Expected:* Lucky sits under Merchant (and is dimmed in Versatile's picker). Animal
Handling, Persuasion and Navigator's Tools are proficient. [B] changes nothing. A adds
Navigator's Tools, Traveler's Clothes, 2 Pouches and 22 GP (value "Option A"); B
removes them and nets +28 GP; A again restores them. Switching to Sage removes Lucky,
the proficiencies and the CON/CHA increases.
*Covers:* `onadd`, `setup` (scores; equipment cancel, A, B, switching both ways),
`onremove`.

### Noble
*Prereq:* fresh SRAM.
1. New Game: Wizard, Noble, Human. Tool Proficiency → Dice. Equipment → A.
2. Tool Proficiency → Playing Cards. Equipment → B. Tool Proficiency → Dice.
3. Equipment → A.

*Expected:* Skilled (with its own row) sits under Noble; History and Persuasion are
proficient. Dice gives DiceProf; A adds Fine Clothes, Perfume, Gaming Set (Dice) and 29
GP. Re-picking Playing Cards under A swaps the proficiency and the set (now Gaming Set
(Playing Cards)). B removes the clothes, perfume and set and nets +21 GP; the tool
re-pick under B moves only the proficiency. A again adds Gaming Set (Dice).
*Covers:* `onadd`, `setup` (scores, tool pick with and without kit A, equipment both
ways), `onremove` (as Merchant's step 4).

### Sage
*Prereq:* Fresh Wizard.
1. Reopen the Level 1 header. Sage's Equipment → B; then A.
2. Ability Scores: move the +2 from INT to WIS.

*Expected:* Magic Initiate (Wizard) sits under Sage; Arcana, History and Calligrapher's
Supplies are proficient. B removes one Quarterstaff, the Calligrapher's Supplies, a
Book, a Robe and 8 Parchment and nets +42 GP; A puts them back (−42). INT drops by 2,
WIS rises by 2.
*Covers:* `onadd`, `setup` (scores re-pick, equipment both ways), `onremove` (as
Merchant's step 4).

### Sailor
*Prereq:* fresh SRAM.
1. New Game: Wizard, Sailor, Human. Ability Scores: +2 DEX, +1 WIS. Equipment A; then B.
2. Human's Skillful: look for Acrobatics and Perception.

*Expected:* Tavern Brawler sits under Sailor (dimmed in Versatile); Acrobatics,
Perception and Navigator's Tools are proficient (Skillful no longer lists Acrobatics or
Perception). A adds a Dagger, Navigator's Tools, Rope, Traveler's Clothes and 20 GP; B
removes them and nets +30 GP.
*Covers:* `onadd`, `setup`, `onremove` (as Merchant's step 4).

### Scribe
*Prereq:* fresh SRAM.
1. New Game: Wizard, Scribe, Human. Ability Scores: +2 INT, +1 DEX. Equipment A; then B.

*Expected:* Skilled sits under Scribe; Investigation, Perception and Calligrapher's
Supplies are proficient. A adds Calligrapher's Supplies, Fine Clothes, a Lamp, 3 Oil,
12 Parchment and 23 GP; B removes them and nets +27 GP.
*Covers:* `onadd`, `setup`, `onremove` (as Merchant's step 4).

### Soldier
*Prereq:* fresh SRAM.
1. New Game: Wizard, Soldier, Human. Tool Proficiency → Three-Dragon Ante Set.
   Equipment A.
2. Tool Proficiency → Dragonchess Set. Equipment B.

*Expected:* Savage Attacker sits under Soldier; Athletics and Intimidation are
proficient. A adds a Spear, Shortbow, one bundle of Arrows, Gaming Set (Three-Dragon Ante
Set), Healer's Kit, Quiver, Traveler's Clothes and 14 GP; the tool re-pick swaps the set
for Dragonchess Set; B removes everything A added and nets +36 GP.
*Covers:* `onadd`, `setup` (tool with kit A, equipment both ways), `onremove` (as
Merchant's step 4).

### Wayfarer
*Prereq:* fresh SRAM.
1. New Game: Wizard, Wayfarer, Human. Equipment A; at the gaming-set menu pick Playing
   Cards.
2. Equipment A again; press [B] at the gaming-set menu. Then Equipment B.

*Expected:* Lucky sits under Wayfarer; Insight, Stealth and Thieves' Tools are
proficient (no gaming-set proficiency). A adds Thieves' Tools, a Bedroll, Traveler's
Clothes, Gaming Set (Playing Cards), 2 Daggers, 2 Pouches and 16 GP. Re-picking A
removes and re-adds the gear; [B] at the menu adds a plain Gaming Set. B removes it all
and nets +34 GP.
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

*Expected:* "Darkvision (120 ft)". Adrenaline Rush (detail "2 left") gives 2 temp HP and
alerts "Dash: 30 ft more movement this turn. +2 temporary HP"; after two it is dimmed;
the short rest restores it. Dropping to 0 asks "Relentless Endurance: drop to 1 HP
instead of 0?": 1 HP leaves you at 1. The second time nothing is asked (used) and the
death screen opens. Damage that kills outright (past Max HP) asks nothing.
*Covers:* `onadd`, `bonusaction.list`, `damage.zero` (outright, spent, No, Yes).

### Tiefling
*Prereq:* New Game: Wizard, Sage, Tiefling (if creation asks the legacy, Abyssal).
1. Fiendish Legacy: (legacy menu if asked) Abyssal; ability CHA.
2. Reopen the row: Chthonic; [B] at the ability menu. Reopen: Chthonic, INT.
3. Level up to 3. Cast False Life → look for "Fiendish Legacy: free". Long Rest; cast it
   free; cast it again.
4. Level up to 5; Long Rest; cast Ray of Enfeeblement free.

*Expected:* "Darkvision (60 ft)". Abyssal: Resistance (Poison), Poison Spray and
Thaumaturgy known; the row reads "Abyssal, CHA". [B] at the ability menu changes
nothing. Chthonic: Resistance (Necrotic) replaces Poison, Poison Spray is forgotten,
Chill Touch learned, the row is "Tiefling (Chthonic)". Level 3 learns False Life,
always prepared; its "Fiendish Legacy: free" casts with no slot once per long rest
(dimmed right after the level-up: see issues). Level 5 adds Ray of Enfeeblement with its
own free use.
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

*Expected:* Lucky appears only after the d20 rolls (detail "2 left"); it adds a second d20
with Advantage and spends a point. With Advantage already ticked it isn't offered. Use
alerts "Lucky: the attack roll against you has Disadvantage. 0 Luck Points left"; the
next Use alerts "No uses left", and checks no longer offer Lucky. The long rest restores
2.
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

*Expected:* the Sage's copy has Spellcasting Ability and Spells rows, no Spell List.
Sleep's alert shows DC 12 (WIS); the free entry spends no slot, then is dimmed until a
long rest. One cantrip restores the old picks and leaves the row as it was; the new
picks forget Prestidigitation and Sleep, learn Minor Illusion and Color Spray (always
prepared, with the free cast). Each level-up alerts "Magic Initiate (Wizard): you can
replace one of its spells with another of the same level (Edit)". The new feat's Spells
row alerts "Choose the spell list first"; Wizard is refused ("You already have Magic
Initiate (Wizard)"); Cleric re-variants it to "Magic Initiate (Cleric)", and its pickers
offer only Cleric spells.
*Covers:* `setup` (Spell List present/absent, same/refused/new list; ability; spells:
both alerts, short pick, picks), `spells.prepared`, `cast.methods` (other spell, spend,
refused), `levelup.after`.

### Musician
*Prereq:* Fresh Wizard; Versatile → Musician.
1. Musical Instruments: tick two, Done; then Lute, Flute and Drum.
2. Health → Short Rest: look at Encouraging Song. Add Item → Musical Instrument (Lute).
   Short Rest: Encouraging Song. Long Rest: the same.
3. Versatile → Lucky.

*Expected:* two picks leave the row unchecked; three give LuteProf, FluteProf and
DrumProf. Without an instrument the rest row is dimmed; with one it reads "2 allies" and
alerts "Encouraging Song: up to 2 allies who hear it gain Heroic Inspiration", then
checks; each rest shows it unchecked again. Switching back removes the three
proficiencies.
*Covers:* `setup`, `shortrest.rows`, `longrest.rows`, `onremove`.

### Savage Attacker
*Prereq:* Fresh Wizard; Versatile → Savage Attacker.
1. Combat → Attack → Dagger; Hit; roll damage; pick Savage Attacker.
2. Begin Combat; Take Turn; attack with the Dagger twice, rolling damage each time.
3. Fire Bolt; Hit; damage.

*Expected:* after the damage dice roll, Savage Attacker rerolls the weapon dice privately
and alerts "Savage Attacker: first roll A, second roll B. You keep the higher"; when B
is higher the dice show the new values. It then leaves that roll. Out of combat it is
always enabled; in combat the second attack's offer is dimmed until your next turn.
Spell damage gets no offer.
*Covers:* `roll.actions` (gates, the action's both comparisons, the turn pool).

### Skilled
*Prereq:* New Game: Wizard, Scribe, Human (Skilled under Scribe); later Level 4.
1. Skills and Tools: tick two, Done; then Athletics, Thieves' Tools and Lute.
2. Reopen: swap Lute for Stealth.
3. Level 4: Feat → Skilled (not dimmed, though held); pick three more.

*Expected:* two leave the row unchecked; three apply AthleticsProf, ThievesToolsProf,
LuteProf; the swap moves LuteProf to StealthProf. A second "Skilled" with its own picks
is added at level 4; re-picking that Feat row removes only its picks.
*Covers:* `setup`, `onremove`.

### Tavern Brawler
*Prereq:* Fresh Wizard; Versatile → Tavern Brawler.
1. Combat → Attack → Unarmed Strike; Hit; roll damage; pick "Tavern Brawler: Push".
2. Begin Combat; Take Turn; two Unarmed Strikes with damage.
3. Dagger attack with damage. Versatile → Lucky.

*Expected:* the unarmed damage roll gains a 1d4 Bludgeoning group at −1 (1d4 − 1 in all,
with STR 8); a die that lands 1 is rerolled at once. Push alerts "Push: the target is
also pushed 5 feet away from you" and leaves that roll. In combat the second strike's
Push is dimmed. Weapon damage gets nothing. ImprovisedWeaponProf is 1 while the feat
is held, 0 after switching back.
*Covers:* `onadd`, `onremove`, `roll.before`, `roll.after`, `roll.actions` (out of and
in combat).

### Tough
*Prereq:* Fresh Wizard; Versatile → Tough.
1. Note Max HP. Level up to 2. Versatile → Lucky.

*Expected:* Max HP +2 at level 1; level 2 adds 2 more than usual. Switching back takes
2 per level off.
*Covers:* `onadd`, `onremove`.

## General feats

### Inspiring Leader
*Prereq:* Level 4 Wizard; Feat → Inspiring Leader.
1. Ability Score Increase: WIS +1 (offered: WIS, CHA).
2. Health → Short Rest; Done; answer Yes. Long Rest; answer No.
3. Use Inspiring Leader; Yes. Reopen the row: CHA +1; Use.

*Expected:* each rest ends with "Bolstering Performance: up to six allies within 30 ft
gain 6 Temporary HP. You too?": Yes gives 6 temp HP (kept over a long rest), No none.
After the CHA re-pick (WIS back to 14) it offers 4.
*Covers:* `prereq`, `setup`, `onuse` (WIS, CHA, Yes, No), `shortrest.end`,
`longrest.end`, `onremove` (re-pick the Feat row).

### Keen Mind
*Prereq:* Level 4 Wizard; Feat → Keen Mind.
1. Note INT. Lore Knowledge: look over the list; pick Arcana.
2. Reopen: Nature.
3. Take Turn → Bonus Action → Quick Study → History; again → [B].
4. Feat → Tough.

*Expected:* INT 18 at once. The list shows the five skills. Arcana (already proficient)
gains Expertise, +6 → +8; the re-pick puts Arcana back to
+6 and Nature from +4 to +6. Quick Study (detail "Study action") rolls a History check
titled for Study; [B] does nothing. Switching to Tough restores INT 17 and Nature +4.
*Covers:* `prereq`, `onadd`, `setup`, `bonusaction.list`, `onremove`.

### Lightly Armored
*Prereq:* Level 4 Wizard; Feat → Lightly Armored.
1. ASI: DEX +1. Add Item Leather Armor and a Shield; equip both; cast Magic Missile.
2. Feat → Tough; unequip and re-equip the armor.

*Expected:* no Untrained Armor and no cast confirm; AC 14 (11 + 1 + 2). After the switch,
DEX is 12 and wearing the armor adds Untrained Armor.
*Covers:* `onadd`, `setup`, `onremove`.

### Mage Slayer
*Prereq:* Level 4 Wizard with DEX edited to 13; Feat → Mage Slayer.
1. Begin Combat; Take Turn. Fire Bolt; Hit; on the damage roll pick Concentration Breaker.
   Fire Bolt again with damage.
2. End Turn; Take Turn; Fire Bolt damage.
3. Dice Check → Save → WIS; Roll; pick Guarded Mind. Save → INT again. Save → CON.
4. Short Rest; Save → CHA.

*Expected:* Concentration Breaker (detail "target concentrating") alerts "the target has
Disadvantage on its save to keep Concentration"; it isn't offered again that turn and is
back next turn. Guarded Mind appears after an INT/WIS/CHA save's d20 rolls (detail
"succeed instead") and ends the roll as a success; then it is gone until the short
rest. CON saves never offer it.
*Covers:* `prereq`, `setup`, `roll.actions` (damage branch with both pools, save gates),
`onremove`.

### Martial Weapon Training
*Prereq:* Level 4 Wizard; Add Item Longsword.
1. Combat → Attack: note the Longsword's bonus. Feat → Martial Weapon Training (ASI STR).
2. Attack again. Feat → Tough.

*Expected:* the Longsword goes from −1 to +1 to hit (STR 9 is still −1, now plus PB);
Tough puts it back to −1 and STR returns to 8.
*Covers:* `onadd`, `setup`, `onremove`.

### Medium Armor Master
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Moderately Armored; DEX edited
to 15; Hide Armor added and equipped (AC 14).
1. Feat → Medium Armor Master; ASI: DEX +1.
2. Unequip the Hide Armor; equip it again.
3. Edit DEX to 13; Begin Combat. End Combat; edit DEX to 16; level up to 5.
4. Feat (level 4) → Tough.

*Expected:* the ASI makes DEX 16 and AC 15 at once. Unequipped AC is 13, equipped 15.
At DEX 13 Begin Combat drops the bonus (AC 13); at 16 the level-up restores it. Tough
removes the bonus and the DEX point.
*Covers:* `prereq`, `onadd`, `setup`, `equip.after`, `combat.start`, `levelup.after`,
`onremove`.

### Moderately Armored
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Lightly Armored; Feat →
Moderately Armored.
1. Add Item Hide Armor and a Shield; equip both.
2. Feat → Tough; re-equip the armor.

*Expected:* no Untrained Armor; AC 15 (12 + 1 + 2). After Tough, the Hide Armor brings
Untrained Armor (Lightly Armored still covers the Shield).
*Covers:* `prereq`, `onadd`, `setup`, `onremove`.

### Mounted Combatant
*Prereq:* Level 4 Wizard; Feat → Mounted Combatant (ASI offers STR, DEX, WIS).
1. Fire Bolt attack: look for Mounted Strike.
2. Use Mounted Combatant. Attack again; pick Mounted Strike. Save → DEX.
3. Attack with Advantage ticked. Use again.

*Expected:* the row's "Mounted" box is off and no offer appears. Use alerts "Mounted:
Mounted Strike is offered on attack rolls; remember Veer and Leap Aside" and ticks the
box. Attacks then offer Mounted Strike (detail "smaller unmounted foe"), which adds
Advantage and rolls; saves don't, nor an attack with Advantage. The second Use alerts
"Dismounted".
*Covers:* `onuse` (both), `viewdef`, `roll.actions`, `setup`, `onremove`.

### Observant
*Prereq:* Level 4 Wizard; Feat → Observant.
1. Keen Observer: [B]; then Insight. Reopen: Perception.
2. Take Turn → Bonus Action → Quick Search → Survival; again → [B].

*Expected:* [B] keeps the old pick. Insight goes from +2 to +4; then Insight is back to
+2 and Perception gains Expertise (+4 → +6, Passive Perception 14 → 16). Quick Search
rolls a Survival check for Search.
*Covers:* `prereq`, `setup` (ASI; Keen Observer cancel, proficiency, Expertise),
`bonusaction.list`, `onremove`.

### Piercer
*Prereq:* Level 4 Wizard; Feat → Piercer.
1. Begin Combat; Take Turn; Attack → Dagger; Hit; roll damage; Puncture → the d4.
2. Second Dagger attack this turn; roll damage. Quarterstaff attack; damage.
3. Attack until a natural 20; Hit; look at the damage roll.

*Expected:* Puncture (detail "reroll a damage die") appears after the Piercing dice roll
and rerolls only the picked die; [B] at the die picker does nothing. It is dimmed for
the rest of the turn. Bludgeoning damage gets no offer. A crit adds a flat Piercing group
of 1–4 (not doubled).
*Covers:* `setup`, `roll.actions`, `roll.before`, `onremove`.

### Poisoner
*Prereq:* Level 4 Wizard; Add Item Poisoner's Kit; Feat → Poisoner (ASI DEX).
1. Begin Combat; Take Turn → Bonus Action → Apply Poison, twice.
2. Dagger attack; Hit; on damage pick Potent Poison. Again.
3. Short Rest. Remove the kit; Short Rest. Fire Bolt damage.

*Expected:* PoisonersKitProf 1. Apply Poison (detail "2 doses") adds "Poisoned Weapon"
(×2), then is dimmed. Potent Poison (detail "+2d8 Poison") adds and rolls 2d8 Poison,
alerts "CON save DC 13 negates; on a failure, Poisoned until the end of your next turn.
Ignores Poison Resistance", and one row goes. A short rest with the kit gives 2 doses;
without it 0. Spell damage gets no offer.
*Covers:* `onadd`, `setup`, `bonusaction.list`, `onuse`, pool max, `onremove`; Poisoned
Weapon `roll.actions`.

### Polearm Master
*Prereq:* Level 4 Wizard with DEX edited to 13; Feat → Polearm Master.
1. Take Turn → Bonus Action → Polearm Strike → [B]. Again → Dagger. Again → Quarterstaff.

*Expected:* [B] does nothing; the Dagger alerts "Needs a Glaive, Halberd, Pike,
Quarterstaff or Spear"; the Quarterstaff makes a melee attack at +1 and a hit rolls 1d4
− 1 Bludgeoning. The entry's detail is "after the Attack action".
*Covers:* `prereq`, `setup`, `bonusaction.list` (cancel, wrong weapon, attack),
`onremove`.

### Resilient
*Prereq:* Level 4 Wizard; Feat → Resilient.
1. Ability: Wisdom. Then Constitution; at the increase dialog +1 CON.
2. Reopen: Dexterity; [B] at the increase dialog.

*Expected:* Wisdom alerts "You already have that saving throw proficiency" and nothing
changes. Constitution: CON save +2 → +4, CON 15, row "Resilient (Constitution)". The
Dexterity re-pick moves the proficiency and the variant to Dexterity and removes CON's
+1; after [B] no DEX increase is kept (see issues).
*Covers:* `setup` (menu, preset-variant search, already proficient, re-variant, ASI),
`onremove`.

### Ritual Caster
*Prereq:* Level 4 Wizard; Feat → Ritual Caster.
1. ASI: WIS +1. Ritual Spells: tick one, Done; then Comprehend Languages and Alarm.
2. Cast Detect Magic → Quick Ritual; again. Cast Comprehend Languages.
3. Reopen the ASI: INT +1. Level up to 5; Edit → Ritual Spells: add Unseen Servant.

*Expected:* one pick restores the old list (row unchanged). Comprehend Languages and
Alarm are known with WIS and always prepared. Detect Magic's menu adds "Quick Ritual"
(detail "no slot, regular time"); it spends no slot, then is dimmed until a long rest.
Comprehend Languages shows no Quick Ritual (see issues). The ASI re-pick re-learns both
with INT. Level 5 alerts "Ritual Caster: your Proficiency Bonus rose. Add a level 1
Ritual spell (Edit, Ritual Spells)"; three can then be picked.
*Covers:* `prereq`, `setup` (ASI and `ab`, short pick, picks), `levelup.after`,
`spells.prepared`, `cast.methods`, `onremove`.

### Sentinel
*Prereq:* Level 4 Wizard; Feat → Sentinel.
1. Begin Combat; Take Turn → React → Sentinel Attack → [B]. Again → Dagger; Hit. Again;
   Miss.

*Expected:* the entry reads "Opportunity Attack, with Halt"; [B] does nothing; a hit
alerts "Halt: the creature's Speed is 0 for the rest of this turn", a miss doesn't.
*Covers:* `setup`, `reaction.list`, `onremove`.

### Shadow-Touched
*Prereq:* Level 4 Wizard; Feat → Shadow-Touched.
1. ASI: CHA +1. Level 1 spell: Silent Image.
2. Cast Invisibility → "Shadow-Touched: free". Cast it again. Cast Silent Image free.
3. Reopen the ASI: INT +1. Reopen Level 1 spell: Color Spray.

*Expected:* the picker lists level 1 Illusion and Necromancy spells. Invisibility and
Silent Image are learned with CHA and always prepared. Each free entry spends no slot
and is dimmed afterward (separate uses); Magic Missile has none. The ASI re-pick
re-learns them with INT; the spell re-pick forgets Silent Image and learns Color Spray.
*Covers:* `setup` (ASI and `ab`, spell pick), `spells.prepared`, `cast.methods`
(Invisibility, the chosen spell, neither), `onremove`.

### Sharpshooter
*Prereq:* Level 4 Wizard with DEX edited to 13.
1. Feat → Sharpshooter. Feat → Tough.

*Expected:* DEX +1 at once (14); Tough takes it back.
*Covers:* `prereq`, `onadd`, `onremove`.

### Shield Master
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Lightly Armored; Add Item
Shield.
1. Feat → Shield Master; equip the Shield.
2. Take Turn → Bonus Action → Shield Bash. Dice Check → Save → DEX; pick Interpose
   before rolling.
3. Unequip the Shield; look at both again.

*Expected:* STR 9. Shield Bash (detail "after a melee hit") alerts "Shield Bash: STR save
DC 9 or pushed 5 ft or Prone". Interpose (detail "Reaction: +2") adds a flat +2 and
marks the reaction used; it's offered once per roll and only before rolling. Without the
Shield, Shield Bash is dimmed and DEX saves offer nothing.
*Covers:* `prereq`, `onadd`, `equip.after`, `bonusaction.list`, `roll.actions`,
`onremove`.

### Skill Expert
*Prereq:* Level 4 Wizard; Feat → Skill Expert.
1. ASI: any ability. Skills: proficiency → Athletics; Expertise → Arcana.
2. Reopen Skills: untick Athletics, tick Survival; Expertise → Survival.

*Expected:* the first picker lists only skills you lack; the second only proficient
skills without Expertise (Athletics included). Athletics −1 → +1, Arcana +5 → +7. The
re-pick reverts both first (the old picks show pre-checked): Athletics back to −1,
Arcana to +5, Survival +2 → +6.
*Covers:* `setup` (both pickers, revert), `onremove`.

### Skulker
*Prereq:* Level 4 Wizard with DEX edited to 13; Feat → Skulker; Light Crossbow added.
1. Effects: look for Blindsight. Begin Combat (Initiative).
2. Fire Bolt attack: answer Advantage. Take Turn; End Turn; Take Turn. End Combat.
3. Add Hidden. Attack → Light Crossbow; Roll; pick "Deft Stalking: miss".
4. Add Hidden; Fire Bolt attack.

*Expected:* DEX 14; "Blindsight (10 ft)". Initiative has Advantage; an "Ambusher" row
appears. Each attack in the first round asks "Ambusher: target hasn't had a turn?":
Advantage ticks it, No doesn't. The second Take Turn removes Ambusher (End Combat would
too). The crossbow roll removes Hidden; then "Deft Stalking: miss" (detail "stay
Hidden") ends the roll as a miss and Hidden is back. Fire Bolt gets no such offer.
*Covers:* `prereq`, `onadd`, `combat.start`, `roll.before` (Initiative, the mark),
`roll.actions`, `onremove`; Ambusher `roll.before`, `turn.start`, `combat.end`.

### Slasher
*Prereq:* Level 4 Wizard; Feat → Slasher; Add Item Handaxe.
1. Begin Combat; Take Turn; Handaxe attack; Hit; damage: "Slasher: Slow".
2. Second Handaxe attack this turn; Dagger attack.
3. Attack until a natural 20 with the Handaxe; roll its damage.

*Expected:* Slow (detail "once per turn") alerts "Slow: the target's Speed drops by 10 ft
until the start of your next turn", then is dimmed for the turn. Piercing damage gets no
offer. A Slashing crit's damage roll opens with "Daze: the target has Disadvantage on
attack rolls until the start of your next turn".
*Covers:* `setup`, `roll.before`, `roll.actions`, `onremove`.

### Speedy
*Prereq:* Level 4 Wizard; Feat → Speedy (ASI offers DEX, CON).
1. Note Speed. Feat → Tough.

*Expected:* Speed 40, then 30 again.
*Covers:* `prereq`, `onadd`, `setup`, `onremove`.

### Spell Sniper
*Prereq:* Level 4 Wizard; Feat → Spell Sniper.
1. Cantrip: look over the list; pick Eldritch Blast. ASI: WIS +1.
2. Reopen Cantrip: [B]. Reopen: Chill Touch.
3. Reopen ASI: INT +1.

*Expected:* the list has the attack cantrips you don't know (no Fire Bolt or Ray of
Frost). Eldritch Blast is learned; after WIS +1 it is re-learned with WIS (its attack
uses WIS). [B] keeps it. Chill Touch replaces it. The INT re-pick re-learns Chill Touch
with INT.
*Covers:* `prereq`, `setup` (ASI and `ab`, cantrip pick, cancel), `onremove`.

### Telekinetic
*Prereq:* Level 4 Wizard; Feat → Telekinetic.
1. ASI: INT +1.
2. Take Turn → Bonus Action → Telekinetic Shove.
3. Add Can't Speak; cast Mage Hand.

*Expected:* Mage Hand stays known (Spellcasting's copy). Shove (detail "30 ft") alerts
"STR save DC 14 or moved 5 ft". Mage Hand casts without the Can't Speak confirm.
*Covers:* `setup`, `bonusaction.list`, `cast.before`, `onremove`.

### Telepathic
*Prereq:* Level 4 Wizard; Feat → Telepathic.
1. ASI: WIS +1.
2. Cast Detect Thoughts → "Telepathic: free". Cast it again.
3. Long Rest.

*Expected:* Detect Thoughts is known (WIS) and always prepared. The free entry spends no
slot and leaves Concentration and its row; the second time it is dimmed; the long rest
restores it. Other spells show no entry.
*Covers:* `setup`, `spells.prepared`, `cast.methods`, `onremove`.

### War Caster
*Prereq:* Level 4 Wizard; Feat → War Caster.
1. Cast Detect Magic. Take Damage 4.
2. Dice Check → Save → CON. End Concentration; Save → CON.
3. Take Turn → React → War Caster: Reactive Spell → [B]; again → Magic Missile.

*Expected:* the Concentration save has Advantage; so does the plain CON save while
concentrating (see issues); without Concentration it doesn't. The picker lists
castable Action spells (Magic Missile, Fire Bolt, Detect Magic…, not Shield); Magic
Missile then casts normally from a slot and the reaction is spent.
*Covers:* `prereq`, `setup`, `roll.before`, `reaction.list`, `onremove`.

### Weapon Master
*Prereq:* Level 4 Wizard; Feat → Weapon Master.
1. Weapon Mastery: tick one, Done; then Dagger and Quarterstaff.
2. Add Feature → General Feats → Martial Weapon Training; reopen Weapon Mastery.
3. Long Rest.

*Expected:* only Simple weapons are listed at first; one pick leaves the row unchecked.
With Martial Weapon Training the Martial kinds join. The long rest has "Weapon Mastery:
change from Edit".
*Covers:* `setup`, `longrest.rows`, `onremove`.

## Data-only cards

| Card | Check |
|---|---|
| Greater Comprehension | Add Effect → Greater Comprehension shows its row and text (also reached from The Third Eye above). |

## Suspected card issues

- **Potent Cantrip** (`roll.actions`: `[ 1 "miss" ^SetState 1 ^EndRoll ]`): the attack-roll
  offer ends the attack as a hit so the half damage gets rolled, but the cantrip's
  `onuse` then also runs its on-hit rider: Ray of Frost alerts the Speed reduction, Chill
  Touch the no-healing, Shocking Grasp the no-Opportunity-Attacks. The rules say the
  target "suffers no additional effect".
- **Ritual Caster** (`cast.methods: … "prepared" ^SpellInfo 0 = | [ _ {} ] ?`): `"prepared"`
  reads only your own prepared list, so the feat's own always-prepared rituals (its
  `spells.prepared`) never get Quick Ritual. Those are the main spells it's for.
- **Ritual Adept** (`cast.methods: : "prepared" ^SpellInfo [ _ {} ] ?`): the same field. An
  always-prepared ritual (Ritual Caster's, Magic Initiate's) reads 0, so its menu shows
  both the built-in Ritual and "Ritual Adept: ritual". Harmless, but a duplicate.
- **Spell Breaker** (`cast.after … "slot" ^SetState`; `onuse … ^GetStat 1 - \ ^SetStat`):
  `slot` is never cleared at a rest. Cast Counterspell, long rest, then Use → Regain:
  `L3SlotsUsed` goes to −1, an extra slot. A `longrest.end: 0 "slot" ^SetState` (or a
  clamp at 0) would fix it.
- **Tiefling** (`state: … free3: pool [Level 2 >] long, free5: pool [Level 4 >] long`): the
  pools fill when the instance is created at level 1 (max 0) and only refill at a long
  rest, so "Fiendish Legacy: free" is dimmed from reaching level 3 (and 5) until the next
  long rest. `levelup.after` could `1 "free3" ^Restore` / `1 "free5" ^Restore`.
- **Signature Spells** (`setup` value column `"s1" ^GetState "s2" ^GetState "%s, %s"
  ^Format`) and **Spell Mastery** (the same with `m1`/`m2`): before both picks exist the
  quote formats hash 0, which shows as "#00000000" on the checklist (and is logged).
  Guard it like Tiefling's (`… 0 = [ 0 ] ?`).
- **War Caster** (`roll.before: "Kind" ^Context "Save" = "Ability" ^Context "CON" = &
  "Concentration" ^HasEffect &`): Advantage on every CON save while concentrating, not
  only the save to keep Concentration (a poison save gets it too).
- **Resilient** (`setup`: `"asi" ^GetState ^RevertStats … 1 1 20 {} ^AbilityBumps : "asi"
  ^SetState`): the old increase is reverted before the dialog, and [B] returns the empty
  `{}` passed as current, so the row completes with the +1 silently dropped. Passing the
  reverted pairs as current (or skipping the store on cancel) would keep it.
