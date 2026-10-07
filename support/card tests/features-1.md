# Card tests: features (1 of 2)

Range: **Aasimar – Illusory Self** (`res/Features/aasimar.txt` … `illusory-self.txt`, 62
files). Companion effects in the same file (Celestial Revelation, Arcane Ward, Nimble,
Merge with Shadows, Crusher Crit, Draconic Flight, Stonecunning, Clockwork Device, Large
Form, Illusory Reality) are tested with their feature.

Format and fixtures are Testing.md's. *Expected* is what the card's rules text (and the
2024 rules it refers to) requires, as the app should show it; where the code does
something else, the scenario still says what the rules say and the difference is listed
at the end. Extra notes for this file:

- **Fresh Wizard scores:** STR 8, DEX 12, CON 14, INT 17, WIS 14, CHA 10; PB 2; 8 HP.
- **Backgrounds and species** are picked at creation: "made with X" means the Fresh
  Wizard with X in place of Sage (background) or Human (species). Going back on the
  rail and picking a different card removes the old one (its `onremove` runs).
- **General feats:** a Level 4 Wizard's Feat row. Switching that row to Ability Score
  Improvement afterwards removes the feat: that is its `onremove` check (its ASI and
  any stats it changed revert).
- **Origin feats:** the Fresh Wizard's Level 1 header → Human's Versatile row; switching
  back to Lucky removes the feat.
- **Epic Boons** need Level 19 (Add Feature and the pickers dim a feat whose
  prerequisite fails). Build a Level 19 Wizard once and save it; for each boon reload it
  and Start → Add Feature → Epic Boons → X. For `onremove`, use the Epic Boon row: pick
  the boon, then switch the row to another one.
- **Armor feats:** a Wizard has no armor training, so Heavily Armored needs Lightly
  Armored and Moderately Armored first (Add Feature → General Feats, in that order).
- Typing a die's value in the roll dialog counts as a fresh roll; "type 20" below means
  that (or roll until it comes up).

## Feat prerequisites

### Prerequisite sweep
*Prereq:* Level 4 Wizard (Fresh scores), Feat row not yet filled.
1. Open the Feat row's picker and read which feats are dimmed.
2. Stat page: raise DEX, STR and CHA to 13. Reopen the picker.
3. Start → Add Feature → General Feats: look at Moderately Armored. Add Lightly
   Armored, then Moderately Armored; reopen the Feat picker. Add Feature → Heavily
   Armored; reopen the picker.
4. On the Level 19 Wizard, open the Epic Boon row's picker.

*Expected:* each feat is enabled exactly when its stated prerequisite holds. Step 1
enabled: Ability Score Improvement, Chef, Crusher, Dual Wielder, Durable, Elemental
Adept (the Wizard has Spellcasting), Fey Touched (Level 4+ only), and the origin feats
Alert, Crafter, Healer (no prerequisite); dimmed: Lucky (held, not repeatable), Actor
(CHA 13), Athlete, Charger, Grappler (STR or DEX 13), Crossbow Expert, Defensive Duelist
(DEX 13), Great Weapon Master (STR 13), Heavily Armored (Medium armor training), Heavy
Armor Master (Heavy armor training) and every Boon (Level 19). Step 2 enables Athlete,
Charger, Grappler, Crossbow Expert, Defensive Duelist, Great Weapon Master, Actor. Step 3:
Moderately Armored is dimmed until Lightly Armored is held; then Heavily Armored is
enabled, and after it Heavy Armor Master. Step 4: every Boon enabled, Boon of Spell
Recall included (the Wizard has Spellcasting). (Crusher and Dual Wielder follow their
cards' "Level 4+"; see the differences section for the 2024 prerequisites.)
*Covers:* `prereq` of every feat and boon in this file.

## Wizard features

### Abjuration Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Abjurer.
1. On the checklist's Abjuration Savant (Level 3) row check one spell; Done.
2. Open it again; check Alarm and Arcane Lock; Done.
3. Reopen; swap Arcane Lock for Protection from Evil and Good. Reopen once more; [B].
4. Level Up to 5; fill the Abjuration Savant (Level 5) row.

*Expected:* the list holds only Wizard Abjuration spells of level 1–2 not already in your
book (Alarm, Protection from Evil and Good, Arcane Lock, Arcane Vigor…; never Shield, Mage
Armor or a cantrip like Blade Ward). The level 3 grant is two spells: one pick adds
nothing and leaves the row unchecked; two add both to the spellbook for free and check
it. The swap removes Arcane Lock and adds Protection (Arcane Lock is back in the list on
reopening); [B] keeps the picks. At Level 5 (new 3rd-level slots) the row takes exactly
one Wizard Abjuration spell of level 1–3 (Counterspell, Dispel Magic… now listed).
*Covers:* `setup` (Level 3 and later-level branches, wrong count, cancel, re-pick).

### Arcane Recovery
*Prereq:* Level 3 Wizard, two 1st-level slots and one 2nd-level slot spent.
1. Health → Short Rest. Open Arcane Recovery; Done in the dialog without picking.
2. Open it again; recover two 1st-level slots; Done.
3. Short Rest again; look at the row. Back out.
4. Long Rest; Short Rest.

*Expected:* the budget is half the Wizard level rounded up: the row reads "Up to 2 slot
levels" and the dialog "Recover up to 2 levels of spell slots", with rows only for slot
levels you have (never 6+). Recovering nothing leaves the row unchecked and the use
unspent. Two 1st-level slots come back (L1 used 0, L2 still 1) and the row checks. Once
used, the next short rest shows "Used until a Long Rest", dimmed; after the long rest
it's offered again.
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

*Expected:* the ward can be created only with a slot-cast Abjuration spell: "Create your
Arcane Ward?" for Shield; Not now and the ritual create nothing. Create adds an "Arcane
Ward" row at its maximum, 2 × Wizard level + INT modifier = 9. Damage 5 goes to the ward
(4), HP unchanged; a slot-cast Abjuration spell regains 2 × slot level: Shield → 6; the
Bonus Action recharge spends a 2nd-level slot and regains 4, capped at 9. Damage 12: ward
0, you take the remaining 3; the row stays (its magic remains) and the next Shield
regains 2 without asking again (once per Long Rest). Edit sets 4. The long rest ends the
ward; the next Shield asks again. Projected Ward ("Ward: 4 HP") absorbs 4 and alerts
"Projected Ward: the creature takes 6"; the ward is at 0 and the entry dimmed.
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

*Expected:* the list is the Wizard Divination spells of level 1–2 not in your book
(Comprehend Languages, Identify, Augury, Detect Thoughts, Locate Object, Mind Spike, See
Invisibility; not Detect Magic, which you know, and no cantrips). One pick adds nothing;
two add both for free. The swap removes See Invisibility and adds Augury; [B] keeps them.
Level 5 takes one spell of level 1–3 (Clairvoyance, Sending, Tongues appear).
*Covers:* `setup` (both level branches, wrong count, cancel, re-pick).

### Empowered Evocation
*Prereq:* Level 10 Wizard (Evoker); Chill Touch learned.
1. Cast Magic Missile at 1st.
2. Combat → Attack → Fire Bolt; Hit.
3. Cast Burning Hands; Attack → Chill Touch, Hit.
4. Stat page: INT 10; cast Magic Missile. Restore INT.

*Expected:* each Wizard Evocation spell (Magic Missile, Fire Bolt, Burning Hands) adds
the INT modifier to one damage roll of the cast: one flat +INT-modifier group, once per
cast. Chill Touch (Necromancy) gets none; with INT modifier 0 there's nothing to add.
*Covers:* `cast.after` (resets the once-per-cast flag), `roll.before` (Evocation,
other school, no spell, modifier ≤ 0).

### Epic Boon
*Prereq:* Level 18 Wizard; Level Up to 19.
1. On the Epic Boon row press [B] in the picker.
2. Pick Boon of Truesight; fill its Ability Score row (+1 INT).
3. Reopen; pick Boon of Fate; fill its score row.
4. Reopen; pick Boon of Fate again.

*Expected:* the picker offers the Epic Boons and every other feat you qualify for (Lucky
dimmed: held); [B] leaves the row unchecked. Truesight nests under Epic Boon with a
Truesight (60 ft) row and INT +1; switching removes both and grants Boon of Fate (row
detail shows the feat). Choosing the feat you already have changes nothing: its score
row stays filled and its +1 stays.
*Covers:* `setup` (cancel, pick, re-pick with `^RevokeGrants`, same pick).

### Evocation Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Evoker.
1. Evocation Spells row: one pick; Done. Then Shatter and Thunderwave; Done.
2. Reopen; swap Thunderwave for Chromatic Orb. Reopen; [B].
3. Level Up to 5; fill the Level 5 row.

*Expected:* title "Choose two level 1-2 Evocation spells"; the list is the Wizard
Evocation spells of level 1–2 not in your book (no Magic Missile or Burning Hands, no
cantrips). One pick: unchecked, nothing added; two: added free, detail "Shatter,
Thunderwave". The swap removes Thunderwave. Level 5's title is "Choose an Evocation
spell": one pick up to level 3 (Fireball, Lightning Bolt), detail the one name.
*Covers:* `setup` (both branches, wrong count, cancel, re-pick, 0/1/2-name detail).

### Expert Divination
*Prereq:* Level 6 Wizard (Diviner) with Detect Thoughts learned and prepared.
1. Cast Magic Missile at 1st. Cast Detect Thoughts at 2nd → Level 1.
2. Cast Detect Thoughts at 3rd; [B] the menu.
3. Long Rest. Cast Detect Thoughts at 2nd.
4. Cast Detect Magic at 1st, and as a Ritual.

*Expected:* a Divination spell cast with a level 2+ slot regains one expended slot of a
lower level (5 at most). Step 1: a menu of "Level 1"; picking it alerts "Expert
Divination: regained a level 1 slot" and L1 used drops back. Step 2 offers "Level 2" only
(no 1st-level slot is spent); [B] changes nothing. Step 3: nothing lower is expended, so
"Expert Divination: no lower expended slot to regain". Step 4: nothing (1st-level slot,
or no slot).
*Covers:* `cast.after` (slot < 2, non-Divination, none to regain, cancel, regain).

### Feat
*Prereq:* Level 3 Wizard; Level Up to 4.
1. Feat row: [B] in the picker.
2. Pick Tough. Reopen; pick Ability Score Improvement (+2 INT).
3. Reopen; pick Ability Score Improvement again.

*Expected:* [B] leaves "Feat (Level 4)" unchecked. Tough: Max HP +8 (2 per level);
switching removes it (Max HP back) and nests ASI's row (INT 19). Choosing the feat you
already have changes nothing: INT stays 19 and ASI's row stays checked.
*Covers:* `setup` (cancel, pick, switch, same pick).

### Greater Portent
*Prereq:* Level 14 Wizard (Diviner).
1. Features: note Greater Portent's number N (pinned).
2. Dice Check → Check → Arcana; before rolling pick Greater Portent ("N").
3. Another check: no offer. Greater Portent → Edit → 15.
4. Use. Use again.
5. A check: roll first, then look for the offer. Long Rest.

*Expected:* a third foretelling d20, used like Portent's: chosen before the roll, it
replaces the d20 with N (the dice close) and is then spent (row 0, offer gone). Edit
sets 15. Use (for another creature's roll) alerts "Portent: the creature's d20 roll
becomes 15. Declare it before the roll" and spends it; the second Use alerts "That
foretelling roll is used". No offer once the d20 has rolled. The long rest rolls a new
number (unused ones are lost).
*Covers:* `onadd`, `longrest.end`, `roll.actions` (unrolled, used, rolled), `onuse`
(both branches), `onedit`, `viewdef`.

### Heroic Inspiration
*Prereq:* Fresh Wizard. If the pinned box is checked, Use → Expend first.
1. Features: Heroic Inspiration → Use. Use again → Keep.
2. Dice Check → Check → Arcana: look before rolling; Roll; Heroic Inspiration → pick
   the d20; Roll.
3. Use; Use → Expend.

*Expected:* Use gains it: "You gain Heroic Inspiration" and the box checks. Gaining it
while you have it asks "You have Heroic Inspiration; a new one can go to another player.
Expend yours?": Keep is the rules' case (yours stays, the new one goes to another player
or is lost); Expend clears the box (a correction). On the check the offer ("reroll a
die") appears only after a die rolls; it rerolls the picked die (you must use the new
roll), clears the box, and disappears. Picking an unrolled die alerts "Pick a die that has
been rolled".
*Covers:* `roll.actions`, `onuse` (gain, keep, expend), `viewdef`.

### Illusion Savant
*Prereq:* Level 2 Wizard; Level Up to 3, pick Illusionist.
1. Illusion Spells row: one pick; Done. Then Silent Image and Mirror Image; Done.
2. Reopen; swap Mirror Image for Blur. Reopen; [B].
3. Level Up to 5; fill the Level 5 row.

*Expected:* title "Choose two level 1-2 Illusion spells"; the list is the Wizard Illusion
spells of level 1–2 not in your book (Color Spray … Phantasmal Force; no Minor
Illusion). One pick: unchecked; two: added free, detail "Silent Image, Mirror Image". The
swap removes Mirror Image. Level 5: "Choose an Illusion spell", one pick up to level 3
(Fear, Major Image…).
*Covers:* `setup` (both branches, wrong count, cancel, re-pick).

### Illusory Reality
*Prereq:* Level 14 Wizard (Illusionist) with Silent Image prepared.
1. Combat → Begin Combat → Take Turn. Cast Minor Illusion; open Bonus Action.
2. Cast Silent Image from a slot; Bonus Action → Illusory Reality.
3. Cast Silent Image again; End Turn; Take Turn; open Bonus Action.
4. End Combat → Keep. Begin and End Combat again → Remove.

*Expected:* only an Illusion spell cast with a slot qualifies: no entry after the
cantrip. After Silent Image: "Illusory Reality — Silent Image"; it adds an "Illusory
Reality (Silent Image)" row and alerts "Illusory Reality: one nonmagical object in the
illusion is real for 1 minute…" (it can't deal damage or give conditions), and the entry
is gone. It must be used on that turn: after End Turn the second cast's entry is gone.
The object lasts 1 minute: End Combat asks "Remove Illusory Reality?".
*Covers:* `cast.after` (no slot, non-Illusion, Illusion), `bonusaction.list`,
`turn.end`, `combat.end`; Illusory Reality (E) `combat.end`.

### Illusory Self
*Prereq:* Level 10 Wizard (Illusionist).
1. Combat → React → Illusory Self.
2. React → Illusory Self → [B] the number.
3. React → Illusory Self → 2.
4. Short Rest; React.

*Expected:* first: "when hit" detail, alert "Illusory Self: the attack misses you" (the
reaction is spent). Used, the detail reads "when hit; level 2+ slot" and it asks
"Illusory Self is used. Expend a spell slot of level" (2 to your highest); [B] ends with
"No uses left" and spends nothing; 2 spends a 2nd-level slot and the attack misses. A
short rest restores the use.
*Covers:* `reaction.list` (both details), `onuse` (unused, slot restore, cancel).

## Backgrounds

Each background's rules text lists its ability scores (+2/+1 or +1/+1/+1 among three),
its origin feat, two skills, a tool and Equipment A or B. Replacing the background on
the rail should take back everything it gave, the equipment and Gold included.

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
proficiencies, the bumps, and the kit and its Gold.
*Covers:* `onadd`, `setup` (both rows, A→B→A), `onremove`.

### Artisan
*Prereq:* New Game as the Fresh Wizard, Background → Artisan.
1. Equipment: A. Tool Proficiency: Smith's Tools.
2. Tool Proficiency → Tinker's Tools. Equipment → B. Tool → Mason's Tools. Equipment → A.
3. Ability Scores: +2 STR +1 DEX. Rail: Background → Sage.

*Expected:* Crafter nests under Artisan; Investigation and Persuasion proficient. A adds
2 Pouches, Traveler's Clothes, 32 GP, and the chosen Artisan's Tools once picked:
Smith's Tools (proficient). Switching tools swaps proficiency and item. B removes the
tool, Pouches, Clothes and 32 GP, adds 50 GP; a tool picked under B adds proficiency but
no item; A again adds Mason's Tools with the rest. Scores offer STR, DEX, INT. Switching
to Sage removes Crafter, the proficiencies, the tool proficiency, the bumps, and the
equipment and Gold.
*Covers:* `onadd`, `setup` (three rows, kit/tool in both orders), `onremove`.

### Charlatan
*Prereq:* New Game as the Fresh Wizard, Background → Charlatan.
1. Ability Scores: +2 CHA +1 DEX. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Skilled nests under Charlatan (its rows open); Deception, Sleight of Hand,
Forgery Kit proficient; scores offer DEX, CON, CHA. A: Forgery Kit, Costume, Fine
Clothes, +15 GP; B: those and 15 GP out, +50 GP; A reverses. Sage removes Skilled, the
proficiencies, the bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup`, `onremove`.

### Criminal
*Prereq:* New Game as the Fresh Wizard, Background → Criminal.
1. Ability Scores: +2 DEX +1 INT. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Alert nests under Criminal (Initiative +PB); Sleight of Hand, Stealth,
Thieves' Tools proficient; scores offer DEX, CON, INT. A: 2 Daggers, Thieves' Tools,
Crowbar, 2 Pouches, Traveler's Clothes, +16 GP; B: those out, +50 GP; A reverses. Sage
removes Alert, the proficiencies, the bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup`, `onremove`.

### Entertainer
*Prereq:* New Game as the Fresh Wizard, Background → Entertainer.
1. Equipment: A. Tool Proficiency: Lute. Tool → Flute.
2. Equipment → B; Tool → Drum; Equipment → A.
3. Ability Scores: +2 CHA +1 DEX. Rail: Background → Sage.

*Expected:* Musician nests under Entertainer; Acrobatics, Performance proficient. A
adds the chosen Musical Instrument, 2 Costumes, Mirror, Perfume, Traveler's Clothes, +11
GP (before a pick the instrument is a plain one); Lute makes it "Musical Instrument
(Lute)" (LuteProf); Flute swaps both. B removes the kit and the instrument, +50 GP; Drum
under B adds proficiency only; A again adds "Musical Instrument (Drum)". Scores offer
STR, DEX, CHA. Sage removes Musician, the proficiencies, the instrument proficiency, the
bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup` (three rows, kit/tool in both orders), `onremove`.

### Farmer
*Prereq:* New Game as the Fresh Wizard, Background → Farmer.
1. Ability Scores: +2 CON +1 WIS. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Tough nests under Farmer (Max HP +2); Animal Handling, Nature, Carpenter's
Tools proficient; scores offer STR, CON, WIS. A: Sickle, Carpenter's Tools, Healer's Kit,
Iron Pot, Shovel, Traveler's Clothes, +30 GP; B: those out, +50 GP; A reverses. Sage
removes Tough (Max HP back), the proficiencies, the bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup`, `onremove`.

### Guard
*Prereq:* New Game as the Fresh Wizard, Background → Guard.
1. Equipment: A. Tool Proficiency: Dice; then Playing Cards.
2. Equipment → B; Tool → Dragonchess Set; Equipment → A.
3. Ability Scores: +2 STR +1 WIS. Rail: Background → Sage.

*Expected:* Alert nests under Guard; Athletics, Perception proficient. A: Spear, Light
Crossbow, 20 Bolts (one Ammunition (Bolts) bundle), the chosen Gaming Set (plain before a
pick), Hooded Lantern, Manacles, Quiver, Traveler's Clothes, +12 GP; Dice makes it
"Gaming Set (Dice)", Playing Cards swaps it. B removes the kit, set and Bolts, +50 GP; A
again adds "Gaming Set (Dragonchess Set)". Scores offer STR, INT, WIS. Sage removes
Alert, the proficiencies, the bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup` (three rows), `onremove`.

### Guide
*Prereq:* New Game as the Fresh Wizard, Background → Guide.
1. Ability Scores: +2 WIS +1 DEX. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Magic Initiate (Druid) nests under Guide; Stealth, Survival, Cartographer's
Tools proficient; scores offer DEX, CON, WIS. A: Shortbow, 20 Arrows (one Ammunition
(Arrows) bundle), Cartographer's Tools, Bedroll, Quiver, Tent, Traveler's Clothes, +3 GP;
B: those out, +50 GP; A reverses. Sage removes Magic Initiate (Druid), the
proficiencies, the bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup`, `onremove`.

### Hermit
*Prereq:* New Game as the Fresh Wizard, Background → Hermit.
1. Ability Scores: +2 WIS +1 CON. Equipment: A; then B; then A.
2. Rail: Background → Sage.

*Expected:* Healer nests under Hermit; Medicine, Religion, Herbalism Kit proficient;
scores offer CON, WIS, CHA. A: Quarterstaff, Herbalism Kit, Bedroll, Book, Lamp, 3 Oil,
Traveler's Clothes, +16 GP; B: those out, +50 GP; A reverses. Sage removes Healer, the
proficiencies, the bumps, and the equipment and Gold.
*Covers:* `onadd`, `setup`, `onremove`.

## Species

### Aasimar
*Prereq:* Fresh Wizard made with Aasimar.
1. Effects and Spells pages. Features: Aasimar → Use → Celestial Revelation.
2. Use → Healing Hands; answer Other. Use → Healing Hands again.
3. Level Up to 3. Combat → Begin Combat → Take Turn → Bonus Action: look at Celestial
   Revelation. End Combat; Long Rest. Use → Celestial Revelation → Necrotic Shroud.
4. Begin Combat → Take Turn; Attack → Fire Bolt; Hit; on the damage roll pick
   Celestial Revelation; look at it again. End Turn; Take Turn; End Combat → End.
5. Long Rest. Begin Combat → Take Turn → Bonus Action → Celestial Revelation → Heavenly
   Wings; check Fly Speed. End Combat → Keep; remove the row by hand.
6. Add Effect → Celestial Revelation → Inner Radiance. Begin Combat → Take Turn → End Turn.

*Expected:* Darkvision (60 ft), Resistance (Necrotic), Resistance (Radiant); Light
known (already known through Magic Initiate here, so no duplicate). Step 1 alerts
"Celestial Revelation starts at character level 3". Healing Hands (a Magic action) rolls
PB d4s (2d4) and asks the target; it's once per Long Rest: the second time "No uses left"
and the Action list's Healing Hands is dimmed. Step 3: reaching level 3 makes the
transformation usable at once: the Bonus Action entry is enabled before any rest. Necrotic
Shroud adds "Celestial Revelation (Necrotic Shroud)" and alerts its CHA save, DC 8 + CHA
mod + PB = 10. The damage offer reads "+2, once per turn", adds a flat 2 Necrotic group,
then dims until your next turn. Heavenly Wings: Fly Speed 30 (your Speed), back to 0 when
removed; its extra damage would be Radiant. It lasts 1 minute: End Combat asks "End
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
4. Level Up to 5; Begin Combat → Take Turn → Bonus Action → Draconic Flight (before any
   rest); check Fly Speed.
5. Add Effect → Stunned. Remove Stunned; Long Rest; Use; Short Rest.

*Expected:* Darkvision (60 ft). Red: "Dragonborn (Red)", detail "Red, Fire", Resistance
(Fire); Silver replaces it with Resistance (Cold), "Silver, Cold". Breath Weapon ("2
left": PB uses per Long Rest) alerts "Breath Weapon (15-ft Cone or 30-ft Line): DEX save
DC 12, half damage on a success" (8 + CON 2 + PB 2) and rolls 1d10 Cold; after two the
entry is dimmed ("0 left"). Use at Level 1 alerts "Draconic Flight starts at character
level 5" and the Bonus Action list has no entry. At 5: Breath Weapon DC 13 and 2d10;
Draconic Flight is usable right away: it adds a Draconic Flight row, Fly Speed 30. It ends
with Incapacitated (Stunned brings it): Fly 0. It lasts 10 minutes: the short rest ends
it too.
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

*Expected:* Darkvision (120 ft), Resistance (Poison); Max HP 9 at Level 1 (+1; switching
to Human gave 8 and dropped both rows), and Level 2 adds 1 more than a Human would. The
save asks its condition question; Poisoned adds Advantage, none doesn't. Each Stonecunning
adds a Stonecunning row with Tremorsense (60 ft) ("1 left", then dimmed: PB uses per Long
Rest); the third Use says "No uses left". It lasts 10 minutes: the short rest removes
Stonecunning and its Tremorsense.
*Covers:* `onadd`, `onremove`, `roll.before`, `onuse`, `bonusaction.list`; Stonecunning
`onadd`, `shortrest.end`, `longrest.end`.

### Elf
*Prereq:* Fresh Wizard made with Elf.
1. Elven Lineage: Drow, CHA. Keen Senses: Survival. Level Up to 2.
2. Level Up to 3. Spells page; cast Faerie Fire (before any rest); cast it again. Long
   Rest; cast it again.
3. Saving Throw → WIS → Charmed. Add Effect → Unconscious → Immune; again → Add.
4. Reopen Elven Lineage → High Elf, INT. Long Rest → "High Elf: swap cantrip" →
   Shocking Grasp. Next Long Rest → swap to Acid Splash.
5. Reopen → Wood Elf, WIS. Level Up to 5; cast Pass without Trace.

*Expected:* Drow: Darkvision 120 replaces 60; Dancing Lights learned (CHA); detail
"Drow, CHA"; Survival proficient. Level 3 learns Faerie Fire, always prepared, with one
free cast available at once: "Elven Lineage: free" spends no slot, then dims until a Long
Rest (slot methods remain); after the rest it's free once more. Charmed save: Advantage.
Unconscious confirms "Trance: magic can't put you to sleep…"; Immune adds nothing. High
Elf forgets Dancing Lights and Faerie Fire, Darkvision back to 60; Prestidigitation and
Detect Magic were already known, so nothing new is learned. First swap learns Shocking
Grasp and leaves Prestidigitation (Magic Initiate's); the second forgets Shocking Grasp.
Wood Elf: Speed 35, Druidcraft and Longstrider; Level 5 adds Pass without Trace, always
prepared, with its own free cast available at once.
*Covers:* `onadd`, `setup` (both rows), `levelup.after`, `spells.prepared`,
`cast.methods` (both free pools), `roll.before`, `effect.before`, `longrest.rows`
(High Elf only, cancel, swap); `onremove` by switching Species on the rail (Speed and
skill revert).

### Gnome
*Prereq:* Fresh Wizard made with Gnome.
1. Gnomish Lineage: Forest Gnome, INT. Spells page.
2. Cast Speak with Animals (method menu) twice free; a third time. Long Rest; look again.
3. Saving Throws: INT, then DEX. Features: Gnome → Use.
4. Reopen the lineage → Rock Gnome, INT. Use → Fire Play, four times. Long Rest.

*Expected:* Darkvision (60 ft). Forest: Minor Illusion and Speak with Animals learned
(INT), Speak with Animals always prepared; detail "Forest Gnome, INT". "Forest Gnome:
free" ("2 left") casts without a slot PB times from the start, then dims (slots still
offered); the long rest restores both. INT/WIS/CHA saves get Advantage, DEX doesn't.
Forest Use alerts "Only a Rock Gnome builds clockwork devices". Rock: Minor Illusion and
Speak with Animals forgotten, Mending learned (Prestidigitation already known), no free
method; three "Clockwork Device (Fire Play)" rows (×3), the fourth alerts "You already
have three clockwork devices"; they fall apart after 8 hours: the long rest removes all
three.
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
7. Level Up to 5; Begin Combat → Take Turn → Bonus Action → Large Form (before any
   rest). Check → Athletics. Short Rest.

*Expected:* Speed 35. The ancestry boon has PB uses per Long Rest, shared. Fire's Burn
("2 left") adds and rolls 1d10 Fire, then is gone from that roll; Frost adds 1d6 Cold and
alerts the 10 ft Speed drop; Hill alerts Prone (Large or smaller). Stone asks "Stone's
Endurance: take a Reaction to reduce the 10 damage by 1d12 + CON?"; Reduce rolls 1d12+2,
cuts the damage by it (not below 0) and spends the reaction; No takes 10. Storm asks
"Storm's Thunder…", Strike rolls 1d8 Thunder and spends the reaction. Cloud: the Use menu;
Jaunt alerts the 30 ft teleport (the Bonus Action list shows "Cloud's Jaunt" only for
Cloud); Large Form at Level 1 alerts "Large Form starts at character level 5" (bonus entry
dimmed, detail "Level 5"). Grappled Athletics asks "Powerful Build…", Yes gives
Advantage; Arcana asks nothing. At Level 5 Large Form is usable at once: Speed 45, STR
checks with Advantage; it lasts 10 minutes, so the short rest ends it (Speed 35).
*Covers:* `onadd`, `onremove` (rail switch: Speed 30), `setup`, `onuse`,
`bonusaction.list`, `roll.actions`, `damage.before`, `damage.after`, `roll.before`;
Large Form `onadd`, `onremove`, `roll.before`, `shortrest.end`, `longrest.end`.

### Halfling
*Prereq:* Fresh Wizard made with Halfling.
1. Dice Check → Check → Arcana; type 1 on the d20.
2. Attack → Fire Bolt; Hit; type 1 on the damage die.
3. Saving Throw → WIS → answer Frightened; again → none.

*Expected:* a 1 on a D20 Test's d20 is rerolled at once and the new roll stands: "Luck:
you rolled a 1 and rerolled it: N" (N stands even if 1); the damage die's 1 stays.
Frightened adds Advantage; none doesn't.
*Covers:* `roll.before`, `roll.after`.

### Human
*Prereq:* Fresh Wizard.
1. Level 1 header → Skillful: read the list; change Perception to Stealth.
2. Versatile → Lucky (the current pick); then [B]; then Tough; then back to Lucky.
3. Clear Heroic Inspiration (use it on a roll); Long Rest.

*Expected:* Skillful lists only skills you aren't otherwise proficient in (no Arcana,
History, Investigation, Medicine; Perception listed as the current pick); the change
moves the proficiency. Re-picking Lucky or [B] changes nothing (Lucky's points kept);
Tough adds Max HP +2 and removes Lucky's row; back to Lucky reverses. Resourceful: the
long rest gives Heroic Inspiration (box checked).
*Covers:* `setup` (both rows: same pick, cancel, switch), `longrest.end`, `onremove`
(rail switch to another species: Stealth reverts).

## Origin feats

### Alert
*Prereq:* Fresh Wizard; Versatile → Alert.
1. Stat page: Initiative. Combat → Begin Combat.
2. End Combat; Add Effect → Stunned; Begin Combat.
3. Versatile → Lucky.

*Expected:* Initiative +3 (DEX 1 + PB); right after the Initiative roll an alert "Alert:
you can swap your Initiative with a willing ally's (neither of you Incapacitated)"; while
you're Incapacitated (Stunned) no swap is offered; back to Lucky Initiative is +1.
*Covers:* `onadd`, `onremove`, `combat.start` (both branches).

### Crafter
*Prereq:* Fresh Wizard; Versatile → Crafter.
1. Artisan's Tools row: two picks; Done. Then Smith's Tools, Calligrapher's Supplies,
   Tinker's Tools.
2. Long Rest → Fast Crafting.
3. Add Item Smith's Tools (look at the price prompt). Long Rest → Fast Crafting →
   Caltrops; open it again → Bucket.
4. Long Rest; on its checklist press [B] (look at Items). Long Rest again; Done.
5. Versatile → Lucky.

*Expected:* the row needs three picks: two change nothing; three add the proficiencies.
Step 2 alerts "No tools you can use" (no tools carried; Calligrapher's isn't on the
table) and the row stays open. Step 3: buying nonmagical gear gets the 20% discount (the
price prompt should show it or remind); the menu lists Smith's Tools' items: Ball
Bearings, Bucket, Caltrops, Grappling Hook, Iron Pot; Caltrops is added (row detail
"Caltrops"), the second pick replaces it with Bucket. Step 4: the Bucket lasts until you
finish another Long Rest: backing out keeps it; the completed rest removes it. Lucky:
the three tool proficiencies revert.
*Covers:* `setup`, `longrest.rows` (none usable, cancel, pick, re-pick),
`longrest.start`, `onremove`.

### Healer
*Prereq:* Fresh Wizard, 5 HP down; Versatile → Healer; Cure Wounds learned and prepared.
1. Features: Healer → Use. Combat → Begin Combat → Take Turn → Action (look).
2. Add Item Healer's Kit. Use → Yourself. Use → d8.
3. Spend every Hit Die (Short Rest); Use → Yourself.
4. Cast Cure Wounds; type 1 on a die. Drink a Potion of Healing; type 1.

*Expected:* Battle Medic needs a Healer's Kit: "Battle Medic needs a Healer's Kit", Action
(Utilize) entry dimmed. Yourself: you spend a Hit Die and one heal roll gives the die
plus PB (1d6+2, no CON), then the reminder "Expend one of the Healer's Kit's uses (its
Edit)". d8: a 1d8+2 heal roll for Other (your HP unchanged) and the same reminder. With no
Hit Dice: "You have no Hit Point Dice left". Healing Rerolls: a 1 on Battle Medic's or
Cure Wounds' dice is rerolled at once; the potion's stays.
*Covers:* `action.list`, `onuse` (no kit, menu cancel, Yourself, die), `roll.after`
(spell, own roll, other source).

## General feats

### Ability Score Improvement
*Prereq:* Level 4 Wizard.
1. Feat row → Ability Score Improvement: +2 INT.
2. Reopen ASI's row: +1 INT +1 WIS.
3. Feat row → Durable.

*Expected:* INT 19; the re-pick starts from INT 17/WIS 14 and ends INT 18, WIS 15; no
score can go past 20; switching to Durable removes the row and both bumps (CON +1
instead).
*Covers:* `prereq`, `setup`, `onremove`.

### Actor
*Prereq:* Level 3 Wizard; Stat page CHA 13; Level Up to 4; Feat row → Actor.
1. Stat page: CHA.
2. Check → Deception: pick Impersonation. Check → Performance with Advantage ticked.
   Check → Persuasion.
3. Features: Actor → Use. Feat row → ASI.

*Expected:* CHA 14 with no setup row. Deception and Performance offer "Impersonation —
while disguised" (the table knows if you are), which adds Advantage and rolls; no offer
once Advantage is on, none on Persuasion. Use alerts "Mimicry: a listener needs a DC 12
Insight check to tell it's faked" (8 + CHA 2 + PB 2). ASI: CHA 13.
*Covers:* `prereq`, `onadd`, `onremove`, `roll.actions`, `onuse`.

### Athlete
*Prereq:* Level 3 Wizard, DEX 13; Level Up to 4; Feat row → Athlete, +1 DEX.
1. Stat page: Climb Speed. Add and equip Plate Armor; Climb Speed; unequip.
2. Add Effect → Prone; Combat → Begin Combat → Take Turn. Remove Prone; End Turn; Take
   Turn.
3. Feat row → ASI.

*Expected:* Climb Speed equals Speed: 30; 20 in Plate (Speed 20), 30 again unequipped.
With Prone the turn alerts "Athlete: standing up from Prone costs only 5 ft of movement";
without, nothing. ASI: Climb 0, DEX 13.
*Covers:* `prereq`, `setup`, `onadd`, `onremove`, `equip.after`, `turn.start`.

### Charger
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Charger, +1 STR.
1. Begin Combat → Take Turn → Action → Dash (Charger).
2. Attack → Quarterstaff; Hit; damage: Charge Attack → +1d8 damage. Attack again; Hit.
3. End Turn; Take Turn; Attack → Unarmed Strike; Hit; Charge Attack → Push.
4. Attack → Fire Bolt; Hit.

*Expected:* Dash gains Speed + 10 ft: "Improved Dash: 40 ft of extra movement". Charge
Attack ("moved 10 ft straight first") on a melee hit offers +1d8 / push; +1d8 adds and
rolls 1d8 of the weapon's type (Bludgeoning); once per turn, so the second hit has no
offer. Next turn Push alerts "Charge Attack: push the target up to 10 feet away". Fire
Bolt (not a melee attack): no offer.
*Covers:* `prereq`, `setup`, `onremove`, `action.list`, `roll.actions` (both choices,
once per turn, spell attack).

### Chef
*Prereq:* Level 4 Wizard; Feat row → Chef (+1 CON); 10 HP down.
1. Short Rest: check Replenishing Meal; Spend Hit Dice twice; Done.
2. Begin Combat → Take Turn → Bonus Action → Eat a Bolstering Treat.
3. Features: Chef → Use → Another. Bonus Action list again.
4. Long Rest; Take Damage 2 (clear temp HP); Use → Me.

*Expected:* Cook's Utensils proficient; the meal row reads "feeds up to 6" (4 + PB) and
checks. Eating it, you spend one Hit Die for an extra 1d8: the first Hit Die heal roll
carries an extra 1d8, the second doesn't. A treat gives PB (2) temp HP ("2 left" → "1
left"); Another alerts "Bolstering Treat: the eater gains 2 Temporary HP (Bonus Action to
eat)" and the entry dims at 0. The long rest makes new treats; Me: 2 temp HP, no alert.
*Covers:* `setup`, `onadd`, `onremove`, `shortrest.rows`, `roll.before`,
`bonusaction.list`, `onuse` (Me, Another, none left).

### Crossbow Expert
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Crossbow Expert; Add Item Hand Crossbow.
1. Stat page: DEX.
2. Begin Combat → Take Turn → Bonus Action → Hand Crossbow attack → Hand Crossbow.
3. Again → Dagger. Again → [B].

*Expected:* DEX 14, no setup row. The bonus Hand Crossbow attack runs (DEX, no PB: not
proficient with martial weapons). Dagger alerts "Crossbow Expert: pick a Hand Crossbow";
[B] does nothing. (Ignore Loading and Firing in Melee need nothing: the app doesn't
model Loading or the 5-ft Disadvantage.)
*Covers:* `prereq`, `onadd`, `onremove`, `bonusaction.list`.

### Crusher
*Prereq:* Level 4 Wizard; Feat row → Crusher, +1 STR.
1. Begin Combat → Take Turn; Attack → Quarterstaff; Hit; damage: Crusher: push.
2. Attack → Quarterstaff; type 20 (Hit, Crit).
3. Attack → Dagger; type 20.
4. End Turn; Take Turn; Attack → Unarmed Strike; Hit.

*Expected:* push ("once per turn") alerts "Crusher: move the target 5 ft…" and isn't
offered again that turn. The Quarterstaff crit (Bludgeoning) opens its damage roll with a
"Crusher Crit" row and "Crusher: attack rolls against that creature have Advantage until
the start of your next turn"; the Dagger crit (Piercing) does neither. The new turn
removes Crusher Crit and offers push again, also on the Unarmed Strike.
*Covers:* `setup`, `onremove`, `roll.before`, `roll.actions`; Crusher Crit
`turn.start` (and `combat.end`: End Combat with it present).

### Defensive Duelist
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Defensive Duelist.
1. Stat page: DEX, AC. Combat → React → Parry.

*Expected:* DEX 14, AC 12; Parry ("holding a Finesse weapon") alerts "Parry: your AC is
14 against this attack" (AC + PB) and spends the reaction.
*Covers:* `prereq`, `onadd`, `onremove`, `reaction.list`.

### Dual Wielder
*Prereq:* Level 4 Wizard; Feat row → Dual Wielder, +1 DEX; Add Item Light Crossbow.
1. Begin Combat → Take Turn → Bonus Action → Dual Wielder attack → Dagger; Hit.
2. Next turn: Bonus Action → Dual Wielder attack → Light Crossbow.
3. Bonus Action → Dual Wielder attack → Quarterstaff; Hit.
4. Attack → Dagger (Action); Hit.

*Expected:* the extra attack doesn't add a positive ability modifier: the bonus Dagger
damage shows 1d4 + DEX (+1) and a flat −1 group, net 1d4. The crossbow alerts "Dual
Wielder: pick a melee weapon without Two-Handed". The Quarterstaff (STR −1, negative)
keeps its −1 and gets no extra group; the Action's Dagger keeps its +1.
*Covers:* `setup`, `onremove`, `bonusaction.list`, `roll.before`.

### Durable
*Prereq:* Level 4 Wizard; Feat row → Durable; 10 HP down.
1. Stat page: CON. Begin Combat → Take Turn → Bonus Action → Speedy Recovery.
2. Spend the remaining Hit Dice; Features: Durable → Use.
3. Take Damage to 0; roll a death save.

*Expected:* CON 15, no setup row. Speedy Recovery ("spend 1 Hit Point Die") spends a Hit
Die and heals the roll: a 1d6 heal roll with no CON modifier; dimmed once none are left;
Use then alerts "Speedy Recovery: no Hit Point Dice left". Defy Death: the death save has
Advantage (two d20s).
*Covers:* `onadd`, `onremove`, `roll.before`, `bonusaction.list`, `onuse`.

### Elemental Adept
*Prereq:* Level 4 Wizard; Feat row → Elemental Adept.
1. Ability Score Increase: +1 INT. Energy Mastery: [B]; then Fire.
2. Cast Burning Hands; type 1 on a die. Attack → Fire Bolt; Hit.
3. Cast Magic Missile. Attack → Quarterstaff; Hit.
4. Energy Mastery → Cold; Attack → Ray of Frost; Hit.
5. (Level 8) second Feat row → Elemental Adept → Cold; then Acid.

*Expected:* [B] leaves the row open. "Elemental Adept (Fire)": your Fire spell damage
rolls alert "Fire Resistance ignored" as they open (the target is the table's) and treat
any 1 on a Fire die as 2; Magic Missile (Force) and the staff (not a spell): nothing.
Cold: the row and alerts follow. A second instance must take a different type: Cold
alerts "You already have Elemental Adept (Cold)" and stays unchecked; Acid works.
*Covers:* `prereq`, `setup` (cancel, pick, refused), `onadd` (variant copy; a hand-picked
variant needs a scan), `roll.before`, `roll.after`, `onremove`.

### Fey Touched
*Prereq:* Level 4 Wizard; Feat row → Fey Touched.
1. Fey Magic: Bless. Ability Score Increase: +1 WIS.
2. Spells page. Cast Misty Step → Fey Touched: free; cast it again.
3. Cast Bless → Fey Touched: free.
4. Reopen Ability Score Increase → +1 CHA. Reopen Fey Magic → Command.

*Expected:* the Fey Magic list holds level-1 Divination and Enchantment spells of any
class. Misty Step and Bless are learned and always prepared, with the ability the feat
increased (detail "WIS"; INT before the score row is filled). Each can be cast once free
per Long Rest: the free method spends no slot and then dims ("1/Long Rest") while slot
methods remain. CHA relearns both with CHA; Command replaces Bless.
*Covers:* `setup` (both rows, either order), `spells.prepared`, `cast.methods` (Misty
Step, the pick, other spells), `onremove`.

### Grappler
*Prereq:* Level 4 Wizard with DEX 13; Feat row → Grappler.
1. Begin Combat → Take Turn; Attack → Unarmed Strike: before rolling pick Grappler; Hit;
   damage: Punch and Grab.
2. Attack → Unarmed Strike; Roll, then look; Hit; damage.
3. Attack → Quarterstaff; Hit; damage.

*Expected:* "Grappler — target Grappled by you" adds Advantage before the roll (gone once
the d20 rolls or Advantage is on). Punch and Grab ("once per turn") applies the Grapple
too: "…the target makes a STR or DEX save (its choice), DC N, or is Grappled" with your
Grapple DC (8 + STR mod + PB); not offered on the second unarmed hit that turn; the
Quarterstaff damage has none.
*Covers:* `setup`, `onremove`, `roll.actions` (damage and attack branches).

### Great Weapon Master
*Prereq:* Level 4 Wizard with STR 13; Feat row → Great Weapon Master; Add Item Maul.
1. Stat page: STR. Attack → Maul; Hit; damage: Heavy Weapon Mastery.
2. Attack → Maul; type 20. Bonus Action → Hew → Maul.
3. Bonus Action → Hew → Light Crossbow (Add Item). Attack → Quarterstaff; type 20.

*Expected:* STR 14. A Heavy weapon hit offers "Heavy Weapon Mastery — +2" (PB), which adds
a flat 2 Bludgeoning group once. The Maul crit's damage opens with "Hew: you can make one
attack with this weapon as a Bonus Action"; Hew attacks with the Maul; the crossbow alerts
"Hew needs a Melee weapon". The Quarterstaff (melee, not Heavy) crit alerts Hew but
offers no Heavy Weapon Mastery.
*Covers:* `prereq`, `onadd`, `onremove`, `roll.before`, `roll.actions`,
`bonusaction.list`.

### Heavily Armored
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Lightly Armored, then Moderately
Armored; Feat row → Heavily Armored, +1 CON.
1. Add and equip Plate Armor; Effects page.
2. Feat row → ASI; Effects page.

*Expected:* trained with Heavy armor: no Untrained Armor row while Heavily Armored is
held; after switching, Untrained Armor appears and CON drops back.
*Covers:* `prereq`, `setup`, `onadd`, `onremove`.

### Heavy Armor Master
*Prereq:* Level 4 Wizard; Add Feature → General Feats → Lightly Armored, Moderately
Armored, Heavily Armored; Feat row → Heavy Armor Master; Plate Armor equipped.
1. Take Damage 10 → Melee → Slashing. Take Damage 10 → Ranged → Fire.
2. Take Damage 10 → not an attack. Take Damage 1 → Melee → Piercing.
3. Unequip; Take Damage 10.

*Expected:* only B/P/S damage from an attack while in Heavy armor is reduced by PB: the
attack question comes first, then the type: Slashing takes 8; Fire 10; not an attack
takes 10 without the type question; 1 Piercing takes 0. Unequipped asks nothing and takes
10.
*Covers:* `prereq`, `setup`, `onremove`, `damage.before` (each guard).

## Epic Boons

### Boon of Combat Prowess
*Prereq:* Level 19 Wizard; Add Feature → Boon of Combat Prowess, +1 INT.
1. Attack → Fire Bolt: look before rolling; Roll; Peerless Aim.
2. Attack again; Roll. Check → Arcana; Roll.
3. Begin Combat → Take Turn; Attack; Roll.

*Expected:* "Peerless Aim — Turn a miss into a hit" appears only on attack rolls, after
the d20 rolls; it closes the roll as a Hit and the damage roll follows. It isn't offered
again until the start of your next turn (out of combat, until combat ends). Switching
away: INT −1.
*Covers:* `setup`, `roll.actions`, `onremove`.

### Boon of Dimensional Travel
*Prereq:* Level 19 Wizard; Add Feature → Boon of Dimensional Travel.
1. Cast Magic Missile. Begin Combat → Take Turn; cast Magic Missile; React → Shield;
   Attack → Fire Bolt.
2. Next turn: Attack → Quarterstaff; Hit.

*Expected:* in combat, right after the Attack action or the Magic action you're reminded
"Blink Steps: … you can teleport up to 30 ft…": Magic Missile and Fire Bolt (Magic
actions) and the Quarterstaff attack (Attack action) each alert; Shield (a Reaction)
doesn't. Out of combat nothing (positioning is the table's).
*Covers:* `setup`, `cast.after`, `onremove`.

### Boon of Energy Resistance
*Prereq:* Level 19 Wizard; Add Feature → Boon of Energy Resistance.
1. Damage Types: one pick; then Fire and Cold. Effects page.
2. Take Damage 10 → Fire → Redirect. Take Damage 10 → Fire → No. Take Damage 10 → Acid.
3. Damage Types → Cold and Lightning. Long Rest.

*Expected:* one pick: nothing. Resistance (Fire) and (Cold) rows. Fire takes 5, then asks
"Energy Redirection: take a Reaction to deal 2d12 Fire to a creature within 30 ft?";
Redirect rolls 2d12 Fire and spends the reaction; No ends; Acid takes 10, no question.
The re-pick drops Fire and adds Lightning (Cold once). The long rest reminds that the
types can change ("Energy Resistance types: Edit"), checked when pressed.
*Covers:* `setup` (both rows), `damage.after`, `longrest.rows`, `onremove`.

### Boon of Fate
*Prereq:* Level 19 Wizard; Add Feature → Boon of Fate.
1. Check → Arcana: look before rolling; Roll; Improve Fate → [B]; Improve Fate → Bonus.
2. Saving Throw; Roll. Features: Boon of Fate → Use.
3. Short Rest. Check; Roll; Improve Fate → Penalty. Use.
4. Begin Combat (roll Initiative); then a Check.

*Expected:* pinned. The offer appears after the d20 rolls; [B] spends nothing; Bonus adds
and rolls +2d4. Then no offer and Use says "No uses left". After the short rest Penalty
adds −2d4; Use then is refused too. Rolling Initiative restores the use: the next check
offers it. (Use with a use left, for another creature, rolls a 2d4 pool "Improve Fate:
add or subtract…".)
*Covers:* `setup`, `roll.actions`, `onuse`, `combat.start`, `onremove`.

### Boon of Fortitude
*Prereq:* Level 19 Wizard (CON modifier +2); Add Feature → Boon of Fortitude, +1 CON;
then Take Damage 20.
1. Max HP. Health → Heal 3.
2. Begin Combat; Heal 3; Heal 3. Take Turn; Heal 3.
3. Stat page: CON 10; Heal 3.

*Expected:* Max HP +40. Each heal adds the CON modifier once until the start of your next
turn: out of combat each heal gives 5 (3 + 2); in combat the first gives 5, the second 3,
the next turn's 5. With CON modifier 0: 3. Switching away: Max HP −40.
*Covers:* `setup`, `onadd`, `onremove`, `heal.before` (low CON, used, combat, out).

### Boon of Irresistible Offense
*Prereq:* Level 19 Wizard; Add Feature → Boon of Irresistible Offense; [B] its score row.
1. Attack → Quarterstaff; Hit; damage.
2. Attack → Quarterstaff; type 20; damage.
3. Score row: STR. Same attack; Overwhelming Strike; look again. A Quarterstaff hit
   without a 20. Attack → Unarmed Strike; type 20.
4. Score row → DEX. Attack → Dagger; type 20.

*Expected:* Overcome Defenses: every Bludgeoning, Piercing or Slashing damage roll
reminds that it ignores Resistance (step 1 already). With no score picked, no
Overwhelming Strike offer. Then "Overwhelming Strike — If you rolled a 20" adds a flat
group equal to the increased score (STR 8 + 1 = 9) of the attack's type, Bludgeoning,
once per roll; none without the 20; Unarmed adds 9 Bludgeoning; DEX adds 13 Piercing on
the Dagger (DEX 12 + 1).
*Covers:* `setup`, `roll.actions` (no crit, no pick, used, unarmed, typed), `onremove`.

### Boon of Recovery
*Prereq:* Level 19 Wizard, below half HP; Add Feature → Boon of Recovery.
1. Features: Boon of Recovery → Use. Use again.
2. Short Rest → Spend Hit Dice twice. Drink a Potion of Healing.
3. Long Rest; Take Damage 20; Begin Combat → Take Turn → Bonus Action → Restore Health.

*Expected:* pinned. Use heals half Max HP (rounded down); then "No uses left" and the
bonus entry ("Regain half your HP max") is dimmed until a Long Rest. Draw From the Well:
each Hit Die shows its maximum, 6 (plus CON); the potion's dice roll normally. After the
long rest Restore Health heals half again.
*Covers:* `setup`, `onuse`, `bonusaction.list`, `roll.after`, `onremove`.

### Boon of Skill
*Prereq:* Level 19 Wizard; Add Feature → Boon of Skill.
1. Stat page. Expertise: one pick; then Arcana and Stealth.
2. Expertise → Arcana and Athletics.

*Expected:* every skill proficient. One pick changes nothing; Arcana and Stealth get
Expertise (twice PB), then Stealth drops back to proficient and Athletics gets it.
Switching away: only the original proficiencies remain.
*Covers:* `setup` (both rows), `onadd`, `onremove`.

### Boon of Speed
*Prereq:* Level 19 Wizard; Add Feature → Boon of Speed.
1. Speed. Begin Combat → Take Turn → Bonus Action → Disengage (Quickened).
2. Action → Dash (Nimble). End Turn; Take Turn. Dash (Nimble) again; End Combat.

*Expected:* Speed 60 (+30). Disengage as a Bonus Action alerts "Your movement doesn't
provoke Opportunity Attacks this turn". Dash adds a Nimble row (Opportunity Attacks have
Disadvantage), removed at the start of your next turn and at End Combat. Switching away:
Speed 30.
*Covers:* `setup`, `onadd`, `onremove`, `bonusaction.list`, `action.list`; Nimble
`turn.start`, `combat.end`.

### Boon of Spell Recall
*Prereq:* Level 19 Wizard; Add Feature → Boon of Spell Recall.
1. Score row (offers INT, WIS, CHA only).
2. Cast Magic Missile at 1st up to eight times, watching L1 used; then at 2nd a few times.
3. Cast at 5th; cast Fire Bolt; Detect Magic as a Ritual.

*Expected:* each cast with a 1st–4th-level slot rolls 1d4: about one cast in four at a
given level alerts "Free Casting: you rolled a 1, so the level 1 slot isn't expended" (a
2 for level 2) and that slot's used count doesn't rise for it. Level 5 slots, cantrips and
rituals never alert.
*Covers:* `prereq` (sweep), `setup`, `cast.after`, `onremove`.

### Boon of the Night Spirit
*Prereq:* Level 19 Wizard; Add Feature → Boon of the Night Spirit.
1. Take Damage 10 → Fire → Yes. Take Damage 10 → Fire → No. Take Damage 10 → Psychic.
2. Begin Combat → Take Turn → Bonus Action → Merge with Shadows; Bonus Action again.
3. Take Damage 10 → Cold. Attack → Fire Bolt; Roll.
4. Merge again (Features: Boon of the Night Spirit → Use); cast Magic Missile.
5. Use; Effects: Merge with Shadows → Trigger.

*Expected:* "Shadowy Form: in Dim Light or Darkness?" Yes halves (5), No 10; Psychic is
never asked (10). Merging adds Merge with Shadows and Invisible; the entry ("In Dim Light
or Darkness") then dims. While merged Cold takes 5 without asking. The Invisible ends
immediately after you take an action, Bonus Action or Reaction: the attack roll ends both
rows once the d20 rolls, and so does casting Magic Missile (a Magic action). Trigger ends
it by hand.
*Covers:* `setup`, `onuse`, `bonusaction.list`, `damage.before`, `onremove`; Merge
with Shadows `onadd`, `onuse`, `roll.after`.

### Boon of Truesight
*Prereq:* Level 19 Wizard; Epic Boon row → Boon of Truesight, +1 WIS.
1. Effects page. Epic Boon row → another boon.

*Expected:* a Truesight (60 ft) row; switching removes it and WIS returns.
*Covers:* `setup`, `onadd`, `onremove`.

## Data-only cards

None: every card in this range has code.

## Where the code differs from the description

- **Feat** and **Epic Boon**, `setup`: choosing the feat you already have (^ChooseFeat
  leaves the current pick enabled) runs `^RevokeGrants` and regrants it, wiping its picks
  (ASI's bumps, a boon's score row). The description just grants a feat, so the same
  pick should change nothing; Human's Versatile guards this with
  `: "feat" ^GetState = [ _ 1 ] ?`, these two don't.
- **Level-gated pools** — Aasimar `rev: pool [Level 2 >] long`, Dragonborn
  `flight: pool [Level 4 >] long`, Elf `free3: pool [Level 2 >] long` and
  `free5: pool [Level 4 >] long`, Goliath `large: pool [Level 4 >] long`: the
  descriptions grant the use "when you reach character level 3/5". The pool's max grows
  on level-up, but a pool fills only at grant and at rests (instance.c `FillPools`,
  `RefillPools`), so the use reads 0 (entry dimmed) until the first rest after the
  level, or an Edit.
- **Gnome**, `swa: pool [^Variant "Forest Gnome" = PB *] long`: the instance is granted
  with variant 0, so the pool fills at 0; once the setup row makes it a Forest Gnome the
  max is PB but the free Speak with Animals casts read 0 until the first long rest.
  The description gives PB free casts from the start.
- **Durable**, `onuse`: Speedy Recovery regains "a number of Hit Points equal to the
  roll"; `^SpendHitDie` (roll.c `SpendHitDie`) rolls the Hit Die plus the CON modifier.
- **Healer**, `onuse` (Yourself): Battle Medic heals the Hit Die roll plus PB (no CON).
  The code calls `^SpendHitDie` (die + CON) and then a separate `PB ^Heal`: CON is
  added, and it's two heals, so `heal.before` riders (Boon of Fortitude) fire twice.
- **Healer**, description: "(once per Short or Long Rest per creature)" and "reroll any
  1 rolled on a healing die" don't match the 2024 feat (no per-rest limit; Healing
  Rerolls covers only spells and Battle Medic). The code follows the 2024 feat (no limit
  tracked, a potion's 1 stays), so the card text is what's off; as written, the limit is
  neither tracked nor reminded.
- **Crafter**, `longrest.start`: removes the previous Fast Crafting item before the
  long rest's checklist, so backing out of the rest still destroys it (and clears
  `made`). The item should last until you *finish* another Long Rest.
- **Crafter**: the "20 percent discount on nonmagical purchases" has no code and no
  reminder; Add Item's price prompt (gear.c `ItemPrice`) charges full price.
- **Acolyte, Artisan, Charlatan, Criminal, Entertainer, Farmer, Guard, Guide, Hermit**,
  `onremove`: the Equipment row's items and Gold aren't taken back when the background
  is replaced on the creation rail (items have no Source, so nothing cascades), against
  "reverse everything in onremove"; the replacement background then adds its own kit on
  top.
- **Boon of Dimensional Travel**, `cast.after`: only casts of `time: Action` spells
  remind; Blink Steps after the Attack action (weapon attacks, Unarmed Strike) never
  does.
- **Boon of the Night Spirit**, Merge with Shadows (E) `roll.after`: the Invisible ends
  only after an attack roll; casting a non-attack spell (Magic Missile), Dash, another
  Bonus Action or a Reaction leaves Merge with Shadows and Invisible up with no reminder,
  though the description ends it "immediately after you take an action, a Bonus Action,
  or a Reaction" (the row's text says to Trigger it).
- **Boon of Irresistible Offense**: Overcome Defenses ("Bludgeoning, Piercing, and
  Slashing damage you deal always ignores Resistance") has no code: no reminder on those
  damage rolls, where Elemental Adept alerts its analogous "Resistance ignored" in
  `roll.before`.
- **Crusher**, **Dual Wielder** (description and code): both say "Level 4+" and
  `prereq: Level 3 >`; the 2024 feats also require STR or CON 13+ (Crusher) and STR or
  DEX 13+ (Dual Wielder), so a Fresh Wizard's Dual Wielder should be dimmed. Great Weapon
  Master, Heavily Armored and Heavy Armor Master have no prerequisite line in their
  descriptions (the code's `prereq` follows the 2024 feats).
