# Card tests: features (1 of 2)

Range: **Aasimar – Illusory Self** (`res/Features/aasimar.txt` … `illusory-self.txt`, 62
files). Companion effects in the same file (Celestial Revelation, Arcane Ward, Nimble,
Merge with Shadows, Crusher Crit, Draconic Flight, Stonecunning, Clockwork Device, Large
Form, Illusory Reality) are tested with their feature.

Format and fixtures are Testing.md's. Extra notes for this file:

- **Fresh Wizard scores:** STR 8, DEX 12, CON 14, INT 17, WIS 14, CHA 10; PB 2; 8 HP.
- **Backgrounds and species** are picked at creation: "made with X" means the Fresh
  Wizard with X in place of Sage (background) or Human (species). Going back on the
  rail and picking a different card removes the old one (its `onremove` runs).
  Add Feature's Backgrounds list is empty (it filters on "Backgrounds"; the cards say
  `category: Background`), so creation is the only way in.
- **General feats:** a Level 4 Wizard's Feat row. Switching that row to Ability Score
  Improvement afterwards removes the feat: that is its `onremove` check (its ASI and
  any stats it changed revert).
- **Origin feats:** the Fresh Wizard's Level 1 header → Human's Versatile row; switching
  back to Lucky removes the feat.
- **Epic Boons:** Start → Add Feature → Epic Boons → X on the Wizard named (Add Feature
  doesn't check `prereq`). For `onremove`, use a Level 19 Wizard's Epic Boon row: pick
  the boon, then switch the row to another one.
- Typing a die's value in the roll dialog counts as a fresh roll; "type 20" below means
  that (or roll until it comes up).

## Feat prerequisites

### Prerequisite sweep
*Prereq:* Level 4 Wizard (Fresh scores), Feat row not yet filled.
1. Open the Feat row's picker and read which feats are dimmed.
2. Stat page: raise DEX, STR and CHA to 13. Reopen the picker.
3. Start → Add Feature → General Feats → Moderately Armored; reopen the picker. Then
   Add Feature → Heavily Armored; reopen the picker.
4. On a Level 19 Wizard, open the Epic Boon row's picker.

*Expected:* step 1 enabled: Ability Score Improvement, Chef, Crusher, Dual Wielder,
Durable, Elemental Adept, Fey Touched, Alert, Crafter, Healer; dimmed: Lucky (held),
Actor, Athlete, Charger, Crossbow Expert, Defensive Duelist, Grappler, Great Weapon
Master, Heavily Armored, Heavy Armor Master and every Boon. Step 2 enables Athlete,
Charger, Grappler, Crossbow Expert, Defensive Duelist (DEX), Great Weapon Master (STR),
Actor (CHA). Step 3 enables Heavily Armored, then Heavy Armor Master. Step 4: every Boon
enabled, Boon of Spell Recall included (the Wizard has `SpellAbility`).
*Covers:* `prereq` of every feat and boon in this file.

## Wizard features

### Abjuration Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Abjurer.
1. On the checklist's Abjuration Savant (Level 3) row check one spell; Done.
2. Open it again; check Alarm and Arcane Lock; Done.
3. Reopen; swap Arcane Lock for Protection from Evil and Good. Reopen once more; [B].
4. Level Up to 5; fill the Abjuration Savant (Level 5) row.

*Expected:* the list holds only Wizard Abjuration spells of level 1–2 not in your book
(Alarm, Protection from Evil and Good, Arcane Lock, Arcane Vigor; never Shield, Mage
Armor or Blade Ward). One pick learns nothing and leaves the row unchecked; two learn
both and check it. The swap forgets Arcane Lock and learns Protection (Arcane Lock is
back in the list on reopening); [B] keeps the picks. Level 5's row takes exactly one
spell of level 1–3 (Counterspell, Dispel Magic… now listed).
*Covers:* `setup` (Level 3 and later-level branches, wrong count, cancel, re-pick).

### Arcane Recovery
*Prereq:* Level 3 Wizard, two 1st-level slots and one 2nd-level slot spent.
1. Health → Short Rest. Open Arcane Recovery; Done in the dialog without picking.
2. Open it again; recover two 1st-level slots; Done.
3. Short Rest again; look at the row. Back out.
4. Long Rest; Short Rest.

*Expected:* the row reads "Up to 2 slot levels"; the dialog shows "Recover up to 2
levels of spell slots" with rows only for levels you have. Recovering nothing leaves
the row unchecked and the use unspent. Two 1st-level slots come back (L1 used 0, L2
still 1) and the row checks. The next short rest shows "Used until a Long Rest",
dimmed. After the long rest it's offered again.
*Covers:* `shortrest.rows` (cancel, empty pick, pick, spent detail), `uses` pool.

### Arcane Ward
*Prereq:* Level 3 Wizard (Abjurer), Shield and Mage Armor prepared; Alarm learned.
1. Cast Shield → Not now. Cast Alarm as a Ritual.
2. Cast Mage Armor → Create.
3. Health → Take Damage 5. Cast Shield (1st-level slot).
4. Combat → Begin Combat → Take Turn → Bonus Action → Recharge Arcane Ward → 2.
5. Take Damage 12. Cast Shield again.
6. Ward row → Edit → 4. Long Rest; cast Shield.
7. At Level 6 (Projected Ward granted): React → Projected Ward → 10 (ward at 4).

*Expected:* "Create your Arcane Ward?" only for a slot-cast Abjuration spell; Not now and
the ritual create nothing. Create adds an "Arcane Ward" row showing 9 (2×3 + INT 3).
Damage 5: ward 4, HP unchanged; Shield: ward 6; recharge spends a 2nd-level slot: ward
9 (capped). Damage 12: ward 0, HP −3; the next Shield regains 2 and asks nothing (ward
exists). Edit sets 4. The long rest removes the row; the next Shield asks again. Projected
Ward ("Ward: 4 HP") alerts "Projected Ward: the creature takes 6", ward 0, then dimmed.
*Covers:* Arcane Ward (F) `cast.after` (slot 0, non-Abjuration, exists/used, no, yes);
Arcane Ward (E) `onadd`, `damage.absorb`, `cast.after`, `bonusaction.list`,
`reaction.list` (and its not-granted branch at Level 3: no React entry), `onedit`,
`viewdef`, `longrest.end`.

### Divination Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Diviner.
1. Divination Savant (Level 3) row: check one; Done. Then check Detect Thoughts and
   See Invisibility; Done.
2. Reopen; swap See Invisibility for Augury. Reopen; [B].
3. Level Up to 5; fill the Level 5 row.

*Expected:* the list is the unknown level 1–2 Wizard Divination spells (Comprehend
Languages, Identify, Augury, Detect Thoughts, Locate Object, Mind Spike, See
Invisibility; not Detect Magic, not True Strike). One pick changes nothing; two learn
both. The swap forgets See Invisibility and learns Augury; [B] keeps them. Level 5 takes
one spell of level 1–3 (Clairvoyance, Sending, Tongues appear).
*Covers:* `setup` (both level branches, wrong count, cancel, re-pick).

### Empowered Evocation
*Prereq:* Level 10 Wizard (Evoker); Chill Touch learned.
1. Cast Magic Missile at 1st.
2. Combat → Attack → Fire Bolt; Hit.
3. Cast Burning Hands; Attack → Chill Touch, Hit.
4. Stat page: INT 10; cast Magic Missile. Restore INT.

*Expected:* Magic Missile's, Fire Bolt's and Burning Hands' damage rolls each carry one
flat +INT-modifier group (no type); Chill Touch's (Necromancy) doesn't; with INT
modifier 0 none is added.
*Covers:* `cast.after` (resets the once-per-cast flag), `roll.before` (Evocation,
other school, no spell, modifier ≤ 0).

### Epic Boon
*Prereq:* Level 18 Wizard; Level Up to 19.
1. On the Epic Boon row press [B] in the picker.
2. Pick Boon of Truesight; fill its Ability Score row (+1 INT).
3. Reopen; pick Boon of Fate.

*Expected:* the picker lists every feat category with the boons enabled and Lucky dimmed
(held); [B] leaves the row unchecked. Truesight's row nests under Epic Boon with a
Truesight (60 ft) row and INT +1; switching removes both and adds Boon of Fate (row
detail shows the feat).
*Covers:* `setup` (cancel, pick, re-pick with `^RevokeGrants`).

### Evocation Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Evoker.
1. Evocation Spells row: one pick; Done. Then Shatter and Thunderwave; Done.
2. Reopen; swap Thunderwave for Chromatic Orb. Reopen; [B].
3. Level Up to 5; fill the Level 5 row.

*Expected:* title "Choose two level 1-2 Evocation spells"; the list is unknown level
1–2 Wizard Evocation spells (no Magic Missile or Burning Hands, no cantrips). One pick:
unchecked, nothing learned; two: learned, detail "Shatter, Thunderwave". The swap forgets
Thunderwave. Level 5's title is "Choose an Evocation spell", one pick up to level 3
(Fireball, Lightning Bolt), detail the one name.
*Covers:* `setup` (both branches, wrong count, cancel, re-pick, 0/1/2-name detail).

### Expert Divination
*Prereq:* Level 6 Wizard (Diviner) with Detect Thoughts learned and prepared.
1. Cast Magic Missile at 1st. Cast Detect Thoughts at 2nd → Level 1.
2. Cast Detect Thoughts at 3rd; [B] the menu.
3. Long Rest. Cast Detect Thoughts at 2nd.
4. Cast Detect Magic at 1st, and as a Ritual.

*Expected:* step 1: a menu of "Level 1"; picking it alerts "Expert Divination: regained
a level 1 slot" and L1 used drops back. Step 2 offers "Level 2" only (L1 isn't spent);
[B] changes nothing. Step 3 alerts "Expert Divination: no lower expended slot to
regain". Step 4: nothing (slot below 2, or no slot).
*Covers:* `cast.after` (slot < 2, non-Divination, none to regain, cancel, regain).

### Feat
*Prereq:* Level 3 Wizard; Level Up to 4.
1. Feat row: [B] in the picker.
2. Pick Tough. Reopen; pick Ability Score Improvement (+2 INT).
3. Reopen; pick Ability Score Improvement again.

*Expected:* [B] leaves "Feat (Level 4)" unchecked. Tough: Max HP +8; switching removes
it (Max HP back) and nests ASI's row (INT 19). Re-picking the same feat revokes and
regrants it: INT back to 17 and ASI's row unchecked (see Suspected card issues).
*Covers:* `setup` (cancel, pick, switch, same pick).

### Greater Portent
*Prereq:* Level 14 Wizard (Diviner).
1. Features: note Greater Portent's number N (pinned).
2. Dice Check → Check → Arcana; before rolling pick Greater Portent ("N").
3. Another check: no offer. Greater Portent → Edit → 15.
4. Use. Use again.
5. A check: roll first, then look for the offer. Long Rest.

*Expected:* the offer sets the d20 to N and closes the dice; the row then shows 0 and the
offer is gone. Edit sets 15. Use alerts "Portent: the creature's d20 roll becomes 15.
Declare it before the roll" and zeroes it; the second Use alerts "That foretelling roll
is used". No offer once the d20 has rolled. The long rest shows a new number.
*Covers:* `onadd`, `longrest.end`, `roll.actions` (unrolled, used, rolled), `onuse`
(both branches), `onedit`, `viewdef`.

### Heroic Inspiration
*Prereq:* Fresh Wizard. If the pinned box is checked, Use → Expend first.
1. Features: Heroic Inspiration → Use. Use again → Keep.
2. Dice Check → Check → Arcana: look before rolling; Roll; Heroic Inspiration → pick
   the d20; Roll.
3. Use; Use → Expend.

*Expected:* the first Use alerts "You gain Heroic Inspiration" and checks the box; Use
while checked asks "You have Heroic Inspiration; a new one can go to another player.
Expend yours?": Keep changes nothing, Expend clears it. On the check the offer ("reroll a
die") appears only after a die rolls; it unrolls the picked die, clears the box, and
disappears. Picking an unrolled die alerts "Pick a die that has been rolled".
*Covers:* `roll.actions`, `onuse` (gain, keep, expend), `viewdef`.

### Illusion Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Illusionist.
1. Illusion Spells row: one pick; Done. Then Silent Image and Mirror Image; Done.
2. Reopen; swap Mirror Image for Blur. Reopen; [B].
3. Level Up to 5; fill the Level 5 row.

*Expected:* title "Choose two level 1-2 Illusion spells"; list = unknown level 1–2
Wizard Illusion spells (Color Spray … Phantasmal Force; no Minor Illusion). One pick:
unchecked; two: learned, detail "Silent Image, Mirror Image". Swap forgets Mirror Image.
Level 5: "Choose an Illusion spell", one pick up to level 3 (Fear, Major Image…).
*Covers:* `setup` (both branches, wrong count, cancel, re-pick).

### Illusory Reality
*Prereq:* Level 14 Wizard (Illusionist) with Silent Image prepared.
1. Combat → Begin Combat → Take Turn. Cast Minor Illusion; open Bonus Action.
2. Cast Silent Image from a slot; Bonus Action → Illusory Reality.
3. Cast Silent Image again; End Turn; Take Turn; open Bonus Action.
4. End Combat → Keep. Begin and End Combat again → Remove.

*Expected:* no entry after the cantrip. After Silent Image: "Illusory Reality — Silent
Image"; it adds an "Illusory Reality (Silent Image)" row and alerts "Illusory Reality: one
nonmagical object in the illusion is real for 1 minute…", and the entry is gone. After
End Turn the second cast's entry is gone. End Combat asks "Remove Illusory Reality?".
*Covers:* `cast.after` (no slot, non-Illusion, Illusion), `bonusaction.list`,
`turn.end`, `combat.end`; Illusory Reality (E) `combat.end`.

### Illusory Self
*Prereq:* Level 10 Wizard (Illusionist).
1. Combat → React → Illusory Self.
2. React → Illusory Self → [B] the number.
3. React → Illusory Self → 2.
4. Short Rest; React.

*Expected:* first: "when hit" detail, alert "Illusory Self: the attack misses you". Then
the detail reads "when hit; level 2+ slot"; it asks "Illusory Self is used. Expend a spell
slot of level" (2 to your max); [B] ends with "No uses left"; 2 spends a 2nd-level slot
and alerts the miss. The short rest restores it.
*Covers:* `reaction.list` (both details), `onuse` (unused, slot restore, cancel).

## Backgrounds

### Acolyte
*Prereq:* New Game as the Fresh Wizard, Background → Acolyte.
1. Checklist: Acolyte's Ability Scores: +2 WIS +1 CHA. Equipment: A.
2. Equipment again → B; then → A. Ability Scores again → +2 INT +1 WIS.
3. Back on the rail: Background → Sage.

*Expected:* Magic Initiate (Cleric) nests under Acolyte; Insight, Religion,
Calligrapher's Supplies proficient; the scores row offers only INT, WIS, CHA. A adds
Calligrapher's Supplies, Book, Holy Symbol, Robe, 10 Parchment, +8 GP ("Option A"); B
takes them and the 8 GP back, adds 50 GP ("Option B"); A again reverses. The re-pick
replaces the old bumps. Switching to Sage removes Magic Initiate (Cleric), the
proficiencies and bumps; the kit and Gold stay (see issues).
*Covers:* `onadd`, `setup` (both rows, A→B→A), `onremove`.

### Artisan
*Prereq:* New Game as the Fresh Wizard, Background → Artisan.
1. Equipment: A. Tool Proficiency: Smith's Tools.
2. Tool Proficiency → Tinker's Tools. Equipment → B. Tool → Mason's Tools. Equipment → A.
3. Ability Scores: +2 STR +1 DEX. Rail: Background → Sage.

*Expected:* Crafter nests under Artisan; Investigation and Persuasion proficient. A first
adds 2 Pouches, Traveler's Clothes, 32 GP (no tool yet); picking Smith's Tools adds
Smith's Tools (proficient). Switching tools swaps proficiency and item. B removes the
tool, Pouches, Clothes and 32 GP, adds 50 GP; a tool picked under B adds no item; A
again adds Mason's Tools with the rest. Scores offer STR, DEX, INT. Switching to Sage
removes Crafter, profs, tool prof and bumps.
*Covers:* `onadd`, `setup` (three rows, kit/tool in both orders), `onremove`.

### Charlatan
*Prereq:* New Game as the Fresh Wizard, Background → Charlatan.
1. Ability Scores: +2 CHA +1 DEX. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Skilled nests under Charlatan (its rows open); Deception, Sleight of Hand,
Forgery Kit proficient; scores offer DEX, CON, CHA. A: Forgery Kit, Costume, Fine
Clothes, +15 GP; B: those and 15 GP out, +50 GP; A reverses. Sage removes Skilled,
profs and bumps.
*Covers:* `onadd`, `setup`, `onremove`.

### Criminal
*Prereq:* New Game as the Fresh Wizard, Background → Criminal.
1. Ability Scores: +2 DEX +1 INT. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Alert nests under Criminal (Initiative +PB); Sleight of Hand, Stealth,
Thieves' Tools proficient; scores offer DEX, CON, INT. A: Thieves' Tools, Crowbar,
Traveler's Clothes, 2 Daggers, 2 Pouches, +16 GP; B: those out (two Daggers fewer),
+50 GP; A reverses. Sage removes Alert, profs and bumps.
*Covers:* `onadd`, `setup`, `onremove`.

### Entertainer
*Prereq:* New Game as the Fresh Wizard, Background → Entertainer.
1. Equipment: A. Tool Proficiency: Lute. Tool → Flute.
2. Equipment → B; Tool → Drum; Equipment → A.
3. Ability Scores: +2 CHA +1 DEX. Rail: Background → Sage.

*Expected:* Musician nests under Entertainer; Acrobatics, Performance proficient. A
before a tool adds Mirror, Perfume, Traveler's Clothes, a plain Musical Instrument, 2
Costumes, +11 GP; Lute replaces the plain instrument with "Musical Instrument (Lute)"
(LuteProf); Flute swaps it. B removes the kit and the instrument, +50 GP; Drum under B
adds no item; A again adds "Musical Instrument (Drum)". Scores offer STR, DEX, CHA. Sage
removes Musician, profs, the instrument prof and bumps.
*Covers:* `onadd`, `setup` (three rows, kit/tool in both orders), `onremove`.

### Farmer
*Prereq:* New Game as the Fresh Wizard, Background → Farmer.
1. Ability Scores: +2 CON +1 WIS. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Tough nests under Farmer (Max HP +2); Animal Handling, Nature, Carpenter's
Tools proficient; scores offer STR, CON, WIS. A: Sickle, Carpenter's Tools, Healer's Kit,
Iron Pot, Shovel, Traveler's Clothes, +30 GP; B: those out, +50 GP; A reverses. Sage
removes Tough (Max HP back), profs and bumps.
*Covers:* `onadd`, `setup`, `onremove`.

### Guard
*Prereq:* New Game as the Fresh Wizard, Background → Guard.
1. Equipment: A. Tool Proficiency: Dice; then Playing Cards.
2. Equipment → B; Tool → Dragonchess Set; Equipment → A.
3. Ability Scores: +2 STR +1 WIS. Rail: Background → Sage.

*Expected:* Alert nests under Guard; Athletics, Perception proficient. A before a tool:
Spear, Light Crossbow, Hooded Lantern, Manacles, Quiver, Traveler's Clothes, a plain
Gaming Set, Ammunition (Bolts), +12 GP; Dice replaces the plain set with "Gaming Set
(Dice)", Playing Cards swaps it. B removes the kit, set and Bolts, +50 GP; A again adds
"Gaming Set (Dragonchess Set)". Scores offer STR, INT, WIS. Sage removes Alert and profs.
*Covers:* `onadd`, `setup` (three rows), `onremove`.

### Guide
*Prereq:* New Game as the Fresh Wizard, Background → Guide.
1. Ability Scores: +2 WIS +1 DEX. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Magic Initiate (Druid) nests under Guide; Stealth, Survival, Cartographer's
Tools proficient; scores offer DEX, CON, WIS. A: Shortbow, Cartographer's Tools,
Bedroll, Quiver, Tent, Traveler's Clothes, Ammunition (Arrows), +3 GP; B: those out,
+50 GP; A reverses. Sage removes Magic Initiate (Druid), profs and bumps.
*Covers:* `onadd`, `setup`, `onremove`.

### Hermit
*Prereq:* New Game as the Fresh Wizard, Background → Hermit.
1. Ability Scores: +2 WIS +1 CON. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Healer nests under Hermit; Medicine, Religion, Herbalism Kit proficient;
scores offer CON, WIS, CHA. A: Quarterstaff, Herbalism Kit, Bedroll, Book, Lamp,
Traveler's Clothes, 3 Oil, +16 GP; B: those out, +50 GP; A reverses. Sage removes Healer,
profs and bumps.
*Covers:* `onadd`, `setup`, `onremove`.

## Species

### Aasimar
*Prereq:* Fresh Wizard made with Aasimar.
1. Effects and Spells pages. Features: Aasimar → Use → Celestial Revelation.
2. Use → Healing Hands; answer Other. Use → Healing Hands again.
3. Level Up to 3; Long Rest. Use → Celestial Revelation → Necrotic Shroud.
4. Combat → Begin Combat → Take Turn; Attack → Fire Bolt; Hit; on the damage roll pick
   Celestial Revelation; look at it again. End Turn; Take Turn; End Combat → End.
5. Long Rest. Begin Combat → Take Turn → Bonus Action → Celestial Revelation → Heavenly
   Wings; check Fly Speed. End Combat → Keep; remove the row by hand.
6. Add Effect → Celestial Revelation → Inner Radiance. Begin Combat → Take Turn → End Turn.

*Expected:* Darkvision (60 ft), Resistance (Necrotic), Resistance (Radiant); Light known
(no duplicate of Magic Initiate's). Step 1 alerts "Celestial Revelation starts at
character level 3". Healing Hands rolls 2d4 and asks the target; the second time "No uses
left" (Action list's Healing Hands dimmed). At 3, before the long rest the revelation has
no use yet (a pool that grew fills at the next rest). Necrotic Shroud adds "Celestial
Revelation (Necrotic Shroud)" and alerts its "CHA save (DC 10)". The damage offer reads
"+2, once per turn", adds a flat 2 Necrotic group, then dims until the next turn. Heavenly
Wings: Fly Speed 30, back to 0 when removed; its offer adds Radiant. End Combat asks "End
Celestial Revelation?". Inner Radiance: End Turn alerts "…each creature within 10 ft of
you takes 2 Radiant damage".
*Covers:* `onadd`, `onuse` (both items, level gate, cancel), `action.list`,
`bonusaction.list`; Celestial Revelation `onadd`, `onremove`, `roll.actions`,
`turn.end`, `combat.end`.

### Dragonborn
*Prereq:* Fresh Wizard made with Dragonborn.
1. Combat → Attack (no Breath Weapon yet). Draconic Ancestry row: Red. Again: Silver.
2. Combat → Attack → Breath Weapon, three times.
3. Features: Dragonborn → Use.
4. Level Up to 5; Long Rest; Begin Combat → Take Turn → Bonus Action → Draconic Flight.
5. Add Effect → Stunned. Remove Stunned; Long Rest; Use; Short Rest.

*Expected:* Darkvision (60 ft). Red: "Dragonborn (Red)", detail "Red, Fire", Resistance
(Fire); Silver replaces it with Resistance (Cold), "Silver, Cold". Breath Weapon ("2
left") alerts "Breath Weapon (15-ft Cone or 30-ft Line): DEX save DC 12, half damage on a
success" and rolls 1d10 Cold; the third "No uses left". Use at Level 1 alerts "Draconic
Flight starts at character level 5" and the Bonus Action list has no entry. At 5: DC 13,
2d10; flight adds a Draconic Flight row, Fly Speed 30; Stunned (its Incapacitated) ends
it, Fly 0; the short rest ends it too.
*Covers:* `onadd`, `setup` (pick, re-pick), `attack.list` (no ancestry, uses),
`onuse`, `bonusaction.list`; Draconic Flight `onadd`, `onremove`, `effect.after`,
`shortrest.end`, `longrest.end`.

### Dwarf
*Prereq:* Fresh Wizard made with Dwarf; then on the rail switch Species to Human and back
to Dwarf once.
1. Effects page; Max HP. Level Up to 2.
2. Dice Check → Saving Throw → CON: answer Poisoned. Again: answer none.
3. Features: Dwarf → Use. Begin Combat → Take Turn → Bonus Action → Stonecunning.
   Use a third time.
4. Short Rest.

*Expected:* Darkvision (120 ft), Resistance (Poison); Max HP 9 at Level 1 (switching to
Human gave 8 and dropped both rows), and Level 2 adds 1 more than a Human would. The save
asks its condition question; Poisoned adds Advantage, none doesn't. Each Stonecunning
adds a Stonecunning row with Tremorsense (60 ft) ("1 left", then dimmed); the third Use
says "No uses left". The short rest removes Stonecunning and its Tremorsense.
*Covers:* `onadd`, `onremove`, `roll.before`, `onuse`, `bonusaction.list`; Stonecunning
`onadd`, `shortrest.end`, `longrest.end`.

### Elf
*Prereq:* Fresh Wizard made with Elf; Level Up to 2 before step 2.
1. Elven Lineage: Drow, CHA. Keen Senses: Survival.
2. Level Up to 3. Spells page. Cast Faerie Fire; Long Rest; cast it twice more.
3. Saving Throw → WIS → Charmed. Add Effect → Unconscious → Immune; again → Add.
4. Reopen Elven Lineage → High Elf, INT. Long Rest → "High Elf: swap cantrip" →
   Shocking Grasp. Next Long Rest → swap to Acid Splash.
5. Reopen → Wood Elf, WIS. Level Up to 5.

*Expected:* Drow: Darkvision 120 replaces 60; Dancing Lights learned (CHA); detail
"Drow, CHA"; Survival proficient. Level 3 learns Faerie Fire, always prepared; its
"Elven Lineage: free" method is dimmed until the long rest, then spends no slot once and
dims again. Charmed save: Advantage. Unconscious confirms "Trance: magic can't put you to
sleep…"; Immune adds nothing. High Elf forgets Dancing Lights and Faerie Fire, Darkvision
back to 60; Prestidigitation and Detect Magic were already known so nothing new. First
swap learns Shocking Grasp and leaves Prestidigitation (Magic Initiate's); the second
forgets Shocking Grasp. Wood Elf: Speed 35, Druidcraft and Longstrider; Level 5 adds Pass
without Trace (prepared, its own free use).
*Covers:* `onadd`, `setup` (both rows), `levelup.after`, `spells.prepared`,
`cast.methods` (both free pools), `roll.before`, `effect.before`, `longrest.rows`
(High Elf only, cancel, swap); `onremove` by switching Species on the rail (Speed and
skill revert).

### Gnome
*Prereq:* Fresh Wizard made with Gnome.
1. Gnomish Lineage: Forest Gnome, INT. Spells page.
2. Cast Speak with Animals (method menu). Long Rest; cast it twice free; a third time.
3. Saving Throws: INT, then DEX. Features: Gnome → Use.
4. Reopen the lineage → Rock Gnome, INT. Use → Fire Play, four times. Long Rest.

*Expected:* Darkvision (60 ft). Forest: Minor Illusion and Speak with Animals learned
(INT), Speak with Animals always prepared; detail "Forest Gnome, INT". The "Forest Gnome:
free" method is dimmed before the first long rest (see issues), then works twice and
dims. INT/WIS/CHA saves get Advantage, DEX doesn't. Forest Use alerts "Only a Rock Gnome
builds clockwork devices". Rock: Minor Illusion and Speak with Animals forgotten, Mending
learned (Prestidigitation already known), no free method; three "Clockwork Device (Fire
Play)" rows (×3), the fourth alerts "You already have three clockwork devices"; the long
rest removes all three.
*Covers:* `onadd`, `setup`, `roll.before`, `spells.prepared`, `cast.methods`, `onuse`
(Forest, full, menu); Clockwork Device `longrest.end`.

### Goliath
*Prereq:* Fresh Wizard made with Goliath. Long Rest whenever the two uses run out.
1. Giant Ancestry: Fire Giant. Speed. Attack → Quarterstaff; Hit; damage: Fire's Burn.
2. Ancestry → Frost Giant: same attack, Frost's Chill. Hill Giant: Hill's Tumble.
3. Stone Giant: Take Damage 10 → Reduce. Take Damage 10 → No.
4. Storm Giant: Take Damage 3 → Strike.
5. Cloud Giant: Use → Cloud's Jaunt; Use → Large Form.
6. Add Effect → Grappled; Check → Athletics → Yes; Check → Arcana.
7. Level Up to 5; Long Rest; Begin Combat → Take Turn → Bonus Action → Large Form.
   Check → Athletics. Short Rest.

*Expected:* Speed 35. Fire's Burn ("2 left") adds and rolls 1d10 Fire, then is gone on
that roll; Frost adds 1d6 Cold and alerts the Speed drop; Hill alerts Prone. Stone asks
"Stone's Endurance: take a Reaction to reduce the 10 damage by 1d12 + CON?"; Reduce rolls
1d12+2 and cuts the damage by it (not below 0), sets the reaction; No takes 10. Storm asks
"Storm's Thunder…", Strike rolls 1d8 Thunder. Cloud: Use menu; Jaunt alerts the teleport
(Bonus Action list shows "Cloud's Jaunt" only for Cloud); Large Form at Level 1 alerts
"Large Form starts at character level 5" (bonus entry dimmed, detail "Level 5"). Grappled
Athletics asks "Powerful Build…", Yes gives Advantage; Arcana asks nothing. Large Form:
Speed 45, STR checks Advantage; the short rest ends it (Speed 35).
*Covers:* `onadd`, `onremove` (rail switch: Speed 30), `setup`, `onuse`,
`bonusaction.list`, `roll.actions`, `damage.before`, `damage.after`, `roll.before`;
Large Form `onadd`, `onremove`, `roll.before`, `shortrest.end`, `longrest.end`.

### Halfling
*Prereq:* Fresh Wizard made with Halfling.
1. Dice Check → Check → Arcana; type 1 on the d20.
2. Attack → Fire Bolt; Hit; type 1 on the damage die.
3. Saving Throw → WIS → answer Frightened; again → none.

*Expected:* the check's 1 is replaced at once, with "Luck: you rolled a 1 and rerolled
it: N" (N stands even if 1); the damage die's 1 stays. Frightened adds Advantage; none
doesn't.
*Covers:* `roll.before`, `roll.after`.

### Human
*Prereq:* Fresh Wizard.
1. Level 1 header → Skillful: read the list; change Perception to Stealth.
2. Versatile → Lucky (the current pick); then [B]; then Tough; then back to Lucky.
3. Clear Heroic Inspiration (use it on a roll); Long Rest.

*Expected:* Skillful lists only skills you aren't otherwise proficient in (no Arcana,
History, Investigation, Medicine; Perception listed as the current pick); the change
moves the proficiency. Re-picking Lucky or [B] changes nothing (Lucky's points kept);
Tough adds Max HP +2 and removes Lucky's row; back to Lucky reverses. The long rest
checks Heroic Inspiration.
*Covers:* `setup` (both rows: same pick, cancel, switch), `longrest.end`, `onremove`
(rail switch to another species: Stealth reverts).

## Origin feats

### Alert
*Prereq:* Fresh Wizard; Versatile → Alert.
1. Stat page: Initiative. Combat → Begin Combat.
2. End Combat; Add Effect → Stunned; Begin Combat.
3. Versatile → Lucky.

*Expected:* Initiative +3 (DEX 1 + PB); after the Initiative roll an alert "Alert: you
can swap your Initiative with a willing ally's (neither of you Incapacitated)"; with
Stunned no alert; back to Lucky Initiative is +1.
*Covers:* `onadd`, `onremove`, `combat.start` (both branches).

### Crafter
*Prereq:* Fresh Wizard; Versatile → Crafter.
1. Artisan's Tools row: two picks; Done. Then Smith's Tools, Calligrapher's Supplies,
   Tinker's Tools.
2. Long Rest → Fast Crafting.
3. Add Item Smith's Tools. Long Rest → Fast Crafting → Caltrops; open it again → Bucket.
4. Long Rest again (look at Items as the checklist opens).
5. Versatile → Lucky.

*Expected:* two picks change nothing; three add the proficiencies. Step 2 alerts "No
tools you can use" (Calligrapher's isn't on the list) and the row stays open. Step 3
menu: Ball Bearings, Bucket, Caltrops, Grappling Hook, Iron Pot; Caltrops is added (row
detail "Caltrops"), the second pick removes it and adds Bucket. Step 4: the Bucket is gone
before the rows. Lucky: the three tool proficiencies revert.
*Covers:* `setup`, `longrest.rows` (none usable, cancel, pick, re-pick),
`longrest.start`, `onremove`.

### Healer
*Prereq:* Fresh Wizard, 5 HP down; Versatile → Healer; Cure Wounds learned and prepared.
1. Features: Healer → Use. Combat → Begin Combat → Take Turn → Action (look).
2. Add Item Healer's Kit. Use → Yourself. Use → d8.
3. Spend every Hit Die (Short Rest); Use → Yourself.
4. Cast Cure Wounds; type 1 on a die. Drink a Potion of Healing; type 1.

*Expected:* no kit: alert "Battle Medic needs a Healer's Kit", Action entry dimmed.
Yourself: a Hit Die heal roll (1d6+2), then PB more HP, then "Expend one of the
Healer's Kit's uses (its Edit)". d8: a 1d8+2 heal roll for Other (your HP unchanged) and
the same reminder. With no Hit Dice: "You have no Hit Point Dice left". A typed 1 on
Battle Medic or Cure Wounds dice is rerolled at once; the potion's stays.
*Covers:* `action.list`, `onuse` (no kit, menu cancel, Yourself, die), `roll.after`
(spell, own roll, other source).

## General feats

### Ability Score Improvement
*Prereq:* Level 4 Wizard.
1. Feat row → Ability Score Improvement: +2 INT.
2. Reopen ASI's row: +1 INT +1 WIS.
3. Feat row → Durable.

*Expected:* INT 19; the re-pick starts from INT 17/WIS 14 and ends INT 18, WIS 15; INT
can't go past 20; switching to Durable removes the row and both bumps (CON +1 instead).
*Covers:* `prereq`, `setup`, `onremove`.

### Actor
*Prereq:* Level 3 Wizard; Stat page CHA 13; Level Up to 4; Feat row → Actor.
1. Stat page: CHA.
2. Check → Deception: pick Impersonation. Check → Performance with Advantage ticked.
   Check → Persuasion.
3. Features: Actor → Use. Feat row → ASI.

*Expected:* CHA 14 with no setup row. Deception shows "Impersonation — while disguised";
it adds a second d20 and rolls; no offer once Advantage is on, none on Persuasion. Use
alerts "Mimicry: a listener needs a DC 12 Insight check to tell it's faked". ASI: CHA 13.
*Covers:* `prereq`, `onadd`, `onremove`, `roll.actions`, `onuse`.

### Athlete
*Prereq:* Level 3 Wizard, DEX 13; Level Up to 4; Feat row → Athlete, +1 DEX.
1. Stat page: Climb Speed. Add and equip Plate Armor; Climb Speed; unequip.
2. Add Effect → Prone; Combat → Begin Combat → Take Turn. Remove Prone; End Turn; Take
   Turn.
3. Feat row → ASI.

*Expected:* Climb 30; 20 in Plate (Speed 20), 30 again unequipped. With Prone the turn
alerts "Athlete: standing up from Prone costs only 5 ft of movement"; without, nothing.
ASI: Climb 0, DEX 13.
*Covers:* `prereq`, `setup`, `onadd`, `onremove`, `equip.after`, `turn.start`.

### Charger
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Charger, +1 STR.
1. Begin Combat → Take Turn → Action → Dash (Charger).
2. Attack → Quarterstaff; Hit; damage: Charge Attack → +1d8 damage. Attack again; Hit.
3. End Turn; Take Turn; Attack → Unarmed Strike; Hit; Charge Attack → Push.
4. Attack → Fire Bolt; Hit.

*Expected:* Dash alerts "Improved Dash: 40 ft of extra movement". Charge Attack ("moved
10 ft straight first") offers +1d8 / push; +1d8 adds and rolls a 1d8 Bludgeoning group;
the second hit that turn has no offer. Next turn Push alerts "Charge Attack: push the
target up to 10 feet away". Fire Bolt: no offer.
*Covers:* `prereq`, `setup`, `onremove`, `action.list`, `roll.actions` (both choices,
once per turn, spell attack).

### Chef
*Prereq:* Level 4 Wizard; Feat row → Chef (+1 CON); 10 HP down.
1. Short Rest: check Replenishing Meal; Spend Hit Dice twice; Done.
2. Begin Combat → Take Turn → Bonus Action → Eat a Bolstering Treat.
3. Features: Chef → Use → Another. Bonus Action list again.
4. Long Rest; Take Damage 2 (clear temp HP); Use → Me.

*Expected:* Cook's Utensils proficient; the meal row reads "feeds up to 6" and checks.
The first Hit Die heal roll should carry an extra 1d8, the second not (it currently
never appears: see issues). The treat gives 2 temp HP ("2 left" → "1 left"); Another
alerts "Bolstering Treat: the eater gains 2 Temporary HP (Bonus Action to eat)" and the
entry dims at 0. Me: 2 temp HP, no alert.
*Covers:* `setup`, `onadd`, `onremove`, `shortrest.rows`, `roll.before`,
`bonusaction.list`, `onuse` (Me, Another, none left).

### Crossbow Expert
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Crossbow Expert; Add Item Hand Crossbow.
1. Stat page: DEX.
2. Begin Combat → Take Turn → Bonus Action → Hand Crossbow attack → Hand Crossbow.
3. Again → Dagger. Again → [B].

*Expected:* DEX 14, no setup row. The Hand Crossbow attack runs (DEX, no PB: not
proficient). Dagger alerts "Crossbow Expert: pick a Hand Crossbow"; [B] does nothing.
*Covers:* `prereq`, `onadd`, `onremove`, `bonusaction.list`.

### Crusher
*Prereq:* Level 4 Wizard; Feat row → Crusher, +1 STR.
1. Begin Combat → Take Turn; Attack → Quarterstaff; Hit; damage: Crusher: push.
2. Attack → Quarterstaff; type 20 (Hit, Crit).
3. Attack → Dagger; type 20.
4. End Turn; Take Turn; Attack → Unarmed Strike; Hit.

*Expected:* push ("once per turn") alerts "Crusher: move the target 5 ft…" and isn't
offered again that turn. The Quarterstaff crit's damage roll opens with a "Crusher
Crit" row and "Crusher: attack rolls against that creature have Advantage until the start
of your next turn"; the Dagger crit (Piercing) does neither. The new turn removes Crusher
Crit and offers push again, also on the Unarmed Strike.
*Covers:* `setup`, `onremove`, `roll.before`, `roll.actions`; Crusher Crit
`turn.start` (and `combat.end`: End Combat with it present).

### Defensive Duelist
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Defensive Duelist.
1. Stat page: DEX, AC. Combat → React → Parry.

*Expected:* DEX 14, AC 12; Parry ("holding a Finesse weapon") alerts "Parry: your AC is
14 against this attack".
*Covers:* `prereq`, `onadd`, `onremove`, `reaction.list`.

### Dual Wielder
*Prereq:* Level 4 Wizard; Feat row → Dual Wielder, +1 DEX; Add Item Light Crossbow.
1. Begin Combat → Take Turn → Bonus Action → Dual Wielder attack → Dagger; Hit.
2. Next turn: Bonus Action → Dual Wielder attack → Light Crossbow.
3. Bonus Action → Dual Wielder attack → Quarterstaff; Hit.
4. Attack → Dagger (Action); Hit.

*Expected:* the bonus Dagger damage shows 1d4 + DEX plus a flat −2 group (net 1d4);
the crossbow alerts "Dual Wielder: pick a melee weapon without Two-Handed"; the
Quarterstaff (STR −1) gets no extra group; the Action's Dagger keeps its modifier.
*Covers:* `setup`, `onremove`, `bonusaction.list`, `roll.before`.

### Durable
*Prereq:* Level 4 Wizard; Feat row → Durable; 10 HP down.
1. Stat page: CON. Begin Combat → Take Turn → Bonus Action → Speedy Recovery.
2. Spend the remaining Hit Dice; Features: Durable → Use.
3. Take Damage to 0; roll a death save.

*Expected:* CON 15, no setup row. Speedy Recovery ("spend 1 Hit Point Die") rolls a
Hit Die heal (1d6+2), dimmed once none are left; Use then alerts "Speedy Recovery: no
Hit Point Dice left". The death save rolls two d20s (Advantage).
*Covers:* `onadd`, `onremove`, `roll.before`, `bonusaction.list`, `onuse`.

### Elemental Adept
*Prereq:* Level 4 Wizard; Feat row → Elemental Adept.
1. Ability Score Increase: +1 INT. Energy Mastery: [B]; then Fire.
2. Cast Burning Hands; type 1 on a die. Attack → Fire Bolt; Hit.
3. Cast Magic Missile. Attack → Quarterstaff; Hit.
4. Energy Mastery → Cold; Attack → Ray of Frost; Hit.
5. (Level 8) second Feat row → Elemental Adept → Cold; then Acid.

*Expected:* [B] leaves the row open. "Elemental Adept (Fire)"; Fire spell damage rolls
alert "Fire Resistance ignored" as they open and turn any 1 on a Fire die into 2; Magic
Missile and the staff: nothing. Cold: the row and alerts follow. A second instance picking
Cold alerts "You already have Elemental Adept (Cold)" and stays unchecked; Acid works.
*Covers:* `prereq`, `setup` (cancel, pick, refused), `onadd` (variant copy; a hand-picked
variant needs a scan), `roll.before`, `roll.after`, `onremove`.

### Fey Touched
*Prereq:* Level 4 Wizard; Feat row → Fey Touched.
1. Fey Magic: Bless. Ability Score Increase: +1 WIS.
2. Spells page. Cast Misty Step → Fey Touched: free; cast it again.
3. Cast Bless → Fey Touched: free.
4. Reopen Ability Score Increase → +1 CHA. Reopen Fey Magic → Command.

*Expected:* the Fey Magic list holds level-1 Divination and Enchantment spells of any
class. Misty Step and Bless are learned and always prepared (with INT until the score
row, then WIS; detail "WIS"). Each free method spends no slot and then dims ("1/Long
Rest") while slot methods remain. CHA relearns both with CHA; Command replaces Bless.
*Covers:* `setup` (both rows, either order), `spells.prepared`, `cast.methods` (Misty
Step, the pick, other spells), `onremove`.

### Grappler
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Grappler.
1. Begin Combat → Take Turn; Attack → Unarmed Strike: before rolling pick Grappler; Hit;
   damage: Punch and Grab.
2. Attack → Unarmed Strike; Roll, then look; Hit; damage.
3. Attack → Quarterstaff; Hit; damage.

*Expected:* "Grappler — target Grappled by you" adds Advantage before the roll (gone once
the d20 rolls or Advantage is on). Punch and Grab ("once per turn") alerts "…DC N, or is
Grappled" with your Grapple DC, and isn't offered on the second unarmed hit; the
Quarterstaff damage has none.
*Covers:* `setup`, `onremove`, `roll.actions` (damage and attack branches).

### Great Weapon Master
*Prereq:* Level 4 Wizard with STR 13; Feat row → Great Weapon Master; Add Item Maul.
1. Stat page: STR. Attack → Maul; Hit; damage: Heavy Weapon Mastery.
2. Attack → Maul; type 20. Bonus Action → Hew → Maul.
3. Bonus Action → Hew → Light Crossbow (Add Item). Attack → Quarterstaff; type 20.

*Expected:* STR 14. "Heavy Weapon Mastery — +2" adds a flat 2 Bludgeoning group once.
The Maul crit's damage opens with "Hew: you can make one attack with this weapon as a
Bonus Action"; Hew attacks with the Maul; the crossbow alerts "Hew needs a Melee
weapon". The Quarterstaff crit alerts Hew but offers no Heavy Weapon Mastery.
*Covers:* `prereq`, `onadd`, `onremove`, `roll.before`, `roll.actions`,
`bonusaction.list`.

### Heavily Armored
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Moderately Armored; Feat row →
Heavily Armored, +1 CON.
1. Add and equip Plate Armor; Effects page.
2. Feat row → ASI; Effects page.

*Expected:* no Untrained Armor row while Heavily Armored is held; after switching, Untrained
Armor appears and CON drops back.
*Covers:* `prereq`, `setup`, `onadd`, `onremove`.

### Heavy Armor Master
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Heavily Armored; Feat row →
Heavy Armor Master; Plate Armor equipped.
1. Take Damage 10 → Melee → Slashing. Take Damage 10 → Ranged → Fire.
2. Take Damage 10 → not an attack. Take Damage 1 → Melee → Piercing.
3. Unequip; Take Damage 10.

*Expected:* the attack question comes first, then the type: Slashing takes 8; Fire 10;
not an attack takes 10 without the type question; 1 Piercing takes 0. Unequipped asks
nothing and takes 10.
*Covers:* `prereq`, `setup`, `onremove`, `damage.before` (each guard).

## Epic Boons

### Boon of Combat Prowess
*Prereq:* Level 5 Wizard; Add Feature → Boon of Combat Prowess, +1 INT.
1. Attack → Fire Bolt: look before rolling; Roll; Peerless Aim.
2. Attack again; Roll. Check → Arcana; Roll.
3. Begin Combat → Take Turn; Attack; Roll.

*Expected:* "Peerless Aim — Turn a miss into a hit" appears only on attacks, after the
d20 rolls; it closes the roll as a Hit and the damage roll follows. It isn't offered again
until a turn starts or combat ends. Switching away: INT −1.
*Covers:* `setup`, `roll.actions`, `onremove`.

### Boon of Dimensional Travel
*Prereq:* Level 5 Wizard; Add Feature → Boon of Dimensional Travel.
1. Cast Magic Missile. Begin Combat → Take Turn; cast Magic Missile; React → Shield;
   Attack → Fire Bolt.

*Expected:* in combat, Magic Missile and Fire Bolt each alert "Blink Steps: after this
Magic action, you can teleport up to 30 ft…"; out of combat and Shield: nothing.
*Covers:* `setup`, `cast.after`, `onremove`.

### Boon of Energy Resistance
*Prereq:* Level 5 Wizard; Add Feature → Boon of Energy Resistance.
1. Damage Types: one pick; then Fire and Cold. Effects page.
2. Take Damage 10 → Fire → Redirect. Take Damage 10 → Fire → No. Take Damage 10 → Acid.
3. Damage Types → Cold and Lightning. Long Rest.

*Expected:* one pick: nothing. Resistance (Fire) and (Cold) rows. Fire takes 5, then asks
"Energy Redirection: take a Reaction to deal 2d12 Fire to a creature within 30 ft?";
Redirect rolls 2d12 Fire and marks the reaction; No ends; Acid takes 10, no question. The
re-pick drops Fire and adds Lightning (Cold once). The long rest shows "Energy Resistance
types: Edit", checked when pressed.
*Covers:* `setup` (both rows), `damage.after`, `longrest.rows`, `onremove`.

### Boon of Fate
*Prereq:* Fresh Wizard; Add Feature → Boon of Fate.
1. Check → Arcana: look before rolling; Roll; Improve Fate → [B]; Improve Fate → Bonus.
2. Saving Throw; Roll. Features: Boon of Fate → Use.
3. Short Rest. Check; Roll; Improve Fate → Penalty. Use.
4. Begin Combat (roll Initiative); then a Check.

*Expected:* pinned. The offer appears after the d20 rolls; [B] spends nothing; Bonus adds
and rolls +2d4. Then no offer and Use says "No uses left". After the short rest Penalty
adds −2d4; Use then is refused too. Begin Combat restores the use: the next check offers
it. (Use with a use left rolls a 2d4 pool "Improve Fate: add or subtract…".)
*Covers:* `setup`, `roll.actions`, `onuse`, `combat.start`, `onremove`.

### Boon of Fortitude
*Prereq:* Fresh Wizard, 20 HP down after the boon; Add Feature → Boon of Fortitude, +1
CON.
1. Max HP. Health → Heal 3.
2. Begin Combat; Heal 3; Heal 3. Take Turn; Heal 3.
3. Stat page: CON 10; Heal 3.

*Expected:* Max HP +40. Out of combat each heal gives 5 (3 + CON 2). In combat the first
gives 5, the second 3, the next turn's 5. With CON modifier 0: 3. Switching away: Max HP
−40.
*Covers:* `setup`, `onadd`, `onremove`, `heal.before` (low CON, used, combat, out).

### Boon of Irresistible Offense
*Prereq:* Fresh Wizard; Add Feature → Boon of Irresistible Offense; [B] its score row.
1. Attack → Quarterstaff; type 20; damage.
2. Score row: STR. Same attack; Overwhelming Strike; look again. A Quarterstaff hit
   without a 20. Attack → Unarmed Strike; type 20.
3. Score row → DEX. Attack → Dagger; type 20.

*Expected:* with no pick, no offer. Then "Overwhelming Strike — If you rolled a 20" adds
a flat 9 Bludgeoning (STR 9), once per roll; none without the crit; Unarmed adds 9
Bludgeoning; DEX adds 13 Piercing on the Dagger.
*Covers:* `setup`, `roll.actions` (no crit, no pick, used, unarmed, typed), `onremove`.

### Boon of Recovery
*Prereq:* Level 5 Wizard, below half HP; Add Feature → Boon of Recovery.
1. Features: Boon of Recovery → Use. Use again.
2. Short Rest → Spend Hit Dice twice. Drink a Potion of Healing.
3. Long Rest; Take Damage 20; Begin Combat → Take Turn → Bonus Action → Restore Health.

*Expected:* pinned. Use heals half Max HP; then "No uses left" and the bonus entry ("Regain
half your HP max") is dimmed. Each Hit Die shows 6; the potion's dice roll normally.
After the long rest Restore Health heals half again.
*Covers:* `setup`, `onuse`, `bonusaction.list`, `roll.after`, `onremove`.

### Boon of Skill
*Prereq:* Fresh Wizard; Add Feature → Boon of Skill.
1. Stat page. Expertise: one pick; then Arcana and Stealth.
2. Expertise → Arcana and Athletics.

*Expected:* every skill proficient. One pick changes nothing; Arcana and Stealth get
Expertise (twice PB), then Stealth drops back to proficient and Athletics gets it.
Switching away: only the original proficiencies remain.
*Covers:* `setup` (both rows), `onadd`, `onremove`.

### Boon of Speed
*Prereq:* Fresh Wizard; Add Feature → Boon of Speed.
1. Speed. Begin Combat → Take Turn → Bonus Action → Disengage (Quickened).
2. Action → Dash (Nimble). End Turn; Take Turn. Dash (Nimble) again; End Combat.

*Expected:* Speed 60. Disengage alerts "Your movement doesn't provoke Opportunity Attacks
this turn". Dash adds a Nimble row, removed when the next turn starts and at End Combat.
Switching away: Speed 30.
*Covers:* `setup`, `onadd`, `onremove`, `bonusaction.list`, `action.list`; Nimble
`turn.start`, `combat.end`.

### Boon of Spell Recall
*Prereq:* Level 9 Wizard; Add Feature → Boon of Spell Recall.
1. Score row (offers INT, WIS, CHA only).
2. Cast Magic Missile at 1st up to eight times, watching L1 used.
3. Cast at 5th; cast Fire Bolt; Detect Magic as a Ritual.

*Expected:* about one 1st-level cast in four alerts "Free Casting: you rolled a 1, so the
level 1 slot isn't expended" and L1 used doesn't rise for it. Level 5, cantrips and
rituals never alert.
*Covers:* `prereq` (sweep), `setup`, `cast.after`, `onremove`.

### Boon of the Night Spirit
*Prereq:* Fresh Wizard; Add Feature → Boon of the Night Spirit.
1. Take Damage 10 → Fire → Yes. Take Damage 10 → Fire → No. Take Damage 10 → Psychic.
2. Begin Combat → Take Turn → Bonus Action → Merge with Shadows; Bonus Action again.
3. Take Damage 10 → Cold. Attack → Fire Bolt; Roll.
4. Features: Boon of the Night Spirit → Use; Effects: Merge with Shadows → Trigger.

*Expected:* "Shadowy Form: in Dim Light or Darkness?" Yes halves (5), No 10; Psychic is
never asked (10). Merging adds Merge with Shadows and Invisible; the entry ("In Dim Light
or Darkness") then dims. While merged Cold takes 5 without asking. The attack roll ends
both rows once the d20 rolls. Use merges again; Trigger ends it.
*Covers:* `setup`, `onuse`, `bonusaction.list`, `damage.before`, `onremove`; Merge
with Shadows `onadd`, `onuse`, `roll.after`.

### Boon of Truesight
*Prereq:* Level 19 Wizard; Epic Boon row → Boon of Truesight, +1 WIS.
1. Effects page. Epic Boon row → another boon.

*Expected:* a Truesight (60 ft) row; switching removes it and WIS returns.
*Covers:* `setup`, `onadd`, `onremove`.

## Data-only cards

None: every card in this range has code.

## Suspected card issues

- **Chef**, `roll.before`: gates on `"Rest" ^Context "Short" =`, but nothing in src sets
  the Rest field (it's only in `flowKeys`, context.c), so Replenishing Meal's extra 1d8
  never applies. Either the engine should set Rest during rests (guide §F.2) or the card
  should rely on the row's slot (already cleared at each short rest's start).
- **Feat** and **Epic Boon**, `setup`: re-picking the current feat runs `^RevokeGrants`
  and regrants it, wiping its picks (ASI's bumps, a boon's score). Human's Versatile
  guards this with `: "feat" ^GetState = [ _ 1 ] ?`; these two don't.
- **Gnome**, `swa: pool [^Variant "Forest Gnome" = PB *]`: the instance is granted with
  variant 0, so the pool fills at 0; after the setup row makes it a Forest Gnome the free
  Speak with Animals casts read 0 until the first long rest.
- **Healer**, `onuse` (Yourself): `^SpendHitDie` already heals die + CON, then `PB ^Heal`
  adds PB; Battle Medic is the roll plus PB, no CON. It's also two heals (heal.before
  riders fire twice).
- **Crafter**, `longrest.start`: removes the previous Fast Crafting item before the
  checklist, so backing out of the long rest still destroys it (and clears `made`).
- **Acolyte, Artisan, Charlatan, Criminal, Entertainer, Farmer, Guard, Guide, Hermit**,
  `onremove`: the Equipment row's items and Gold aren't taken back when the background is
  replaced on the creation rail (same pattern as Sage), against "reverse everything in
  onremove".
- **Boon of Dimensional Travel**, `cast.after`: only Action-time casts are reminded;
  Blink Steps after the Attack action (weapon attacks) never is.
