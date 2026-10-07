# Card tests: spells (2 of 4)

Darkvision to Heroes' Feast. Fixtures are those of `../Testing.md`: "Level N Wizard" has
slots up to level (N+1)/2, so a spell of level L needs a Level 2L−1 Wizard (one Level 17
Wizard save serves every high-level scenario; reload it between them). Every spell a
scenario casts is learned and prepared first (Start → Learn Spell). "DC N" is your spell
save DC (`SpellSaveDC` on the stat page); "mod" is your spellcasting modifier. "Stored"
branches (a spell cast from Contingency, which skips the "Cast on yourself?" question)
are checked once, in Mage Armor (spells-3). The Fresh Wizard has about 8 HP: keep damage
small there.

Each *Expected* is what the card's rules text (or the 2024 rule it refers to) requires,
as the app should show it. Where the code does otherwise, the difference is listed in
the last section.

## D

### Darkvision
*Prereq:* Level 3 Wizard.
1. Cast Darkvision; answer You.
2. Cast it again; answer Other.
3. Short rest; then long rest.

*Expected:* step 1: you have Darkvision 150 ft for 8 hours, no Concentration: a "Spell (Darkvision)" row and a "Darkvision (150 ft)" row. Step 2: the other creature has it, not you: only another Spell (Darkvision) row (the group shows ×2). The short rest keeps them; the long rest (8 hours) ends both casts, and the Darkvision row goes with them.
*Covers:* `onuse` (You, Other).

### Death Ward
*Prereq:* Level 7 Wizard.
1. Cast Death Ward; answer You.
2. Health → Take Damage current HP + 5.
3. Cast again; answer You; on the Effects page, Trigger the Death Ward row.
4. Cast again; answer Other. Cast once more; answer You. Long rest.

*Expected:* step 2: the first drop to 0 HP becomes 1 HP and the spell ends: "Death Ward: you drop to 1 Hit Point instead, and the ward ends"; HP 1, no death-save screen, the row is gone. Step 3: an instant-death effect is negated and the spell ends: "Death Ward negates the instant-death effect, and the ward ends"; the row goes. Step 4: Other gives "Spell (Death Ward)" and no ward on you; the long rest (8 hours) removes both rows.
*Covers:* `onuse` (You, Other), E `damage.zero`, `onuse`, `longrest.end`.

### Delayed Blast Fireball
*Prereq:* Level 15 Wizard; in combat.
1. Cast at 7th.
2. Take Turn; End Turn; Take Turn; End Turn.
3. Edit the row; enter 20. Trigger it; answer Roll.
4. Cast at 8th. Remove its Concentration row by hand; answer Skip.
5. Add Effect → Delayed Blast Fireball.

*Expected:* step 1: Concentration (Delayed Blast Fireball) and a bead row whose widget reads "12 d6" (the base 12d6); "A creature that touches the bead makes a DEX save DC N. Trigger the row to detonate it". Step 2: +1d6 each time your turn ends: 14. Step 3: the widget shows 20; detonating ends the spell (both rows go) and the bead explodes: "The bead explodes: roll 20d6 Fire?"; Roll shows "DEX save DC N; half damage on a success" and opens 20d6 Fire. Step 4: at 8th the bead starts at 13 (+1d6 per slot level above 7); ending Concentration ends the spell, so the bead explodes: the same question with 13d6 (Skip is the player's override: nothing rolls). Step 5: a hand-added bead starts at 12.
*Covers:* `onuse`, E `onadd` (cast level, hand-added fallback), `turn.end`, `onuse`, `onremove` (Roll, Skip), `onedit`, `viewdef`.

### Destructive Wave
*Prereq:* Level 9 Wizard.
1. Cast; pick Necrotic.
2. Cast again; dismiss the menu ([B]).

*Expected:* "CON save DC N; half damage on a success, Prone on a failure", then one damage roll with two groups: 5d6 Thunder and 5d6 of the chosen type, Necrotic. Step 2 falls back to Radiant (the other allowed type). No row (Instantaneous).
*Covers:* `onuse` (pick, dismiss).

### Detect Magic
*Prereq:* Fresh Wizard.
1. Cast Detect Magic.
2. Combat → Begin Combat; Take Turn → Action → "See magic auras".
3. Remove the Concentration row.

*Expected:* Concentration (Detect Magic) and a Detect Magic row. Seeing auras is a Magic action: it alerts "You see an aura on each visible creature or object within 30 ft that bears magic, and learn the school of any spell effect" and checks Action. Step 3 ends the spell: the Detect Magic row goes too.
*Covers:* `onuse`, E `action.list`.

### Detect Thoughts
*Prereq:* Level 3 Wizard; in combat.
1. Cast Detect Thoughts.
2. Take Turn → Action → "Detect Thoughts: probe"; answer No.
3. Trigger the row; answer "Yes, ends".

*Expected:* no material confirm (1 Copper Piece isn't a GP cost). Concentration and a Detect Thoughts row. Probing is a Magic action: the target makes a WIS save against your DC, and can later end the spell with INT (Arcana) against it: "Probe: WIS save DC N (…). It can then try INT (Arcana) vs DC N to end the spell. Did the save succeed?" with your DC in both places. No (a failed save) keeps the rows; "Yes, ends" (a success ends the spell) removes both.
*Covers:* `onuse`, E `onadd`, `onuse` (both answers), `action.list`.

### Disguise Self
*Prereq:* Fresh Wizard.
1. Cast Disguise Self; Trigger its row.
2. Short rest. Cast again; long rest.

*Expected:* a Disguise Self row, no Concentration. Trigger: "Seeing through it: Study, INT (Investigation) vs DC N". The spell lasts 1 hour: each rest removes the row.
*Covers:* `onuse`, E `onuse`, `shortrest.end`, `longrest.end`.

### Disintegrate
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th.

*Expected:* "DEX save DC N; no damage on a success. At 0 HP the target is dust", then 10d6+40 Force; at 7th, 13d6+40 (+3d6 per slot level above 6).
*Covers:* `onuse` (upcast).

### Dispel Evil and Good
*Prereq:* Level 9 Wizard; in combat.
1. Cast Dispel Evil and Good.
2. Take Turn → Action → "Break Enchantment/Dismissal" (detail "ends the spell") → Dismissal.
3. Cast again; Trigger the row → Break Enchantment.
4. Cast again; Trigger; dismiss the menu.

*Expected:* step 1: Concentration and a Dispel Evil and Good row (its text: Celestials, Elementals, Fey, Fiends and Undead have Disadvantage on attacks against you). Step 2: Dismissal is a Magic action that ends the spell: "CHA save DC N or it's sent home", then Concentration and the row go. Step 3: Break Enchantment ends the spell too: both rows go (freeing the touched creature is the table's). Step 4: nothing changes.
*Covers:* `onuse`, E `onadd`, `action.list`, `onuse` (both options, dismiss).

### Dispel Magic
*Prereq:* Level 7 Wizard.
1. Cast at 3rd. At "Dispel Magic: level of a spell on the target", enter 2.
2. Enter 5; Roll.
3. Cancel the prompt ([B]).
4. Cast at 4th; enter 4; then cancel.

*Expected:* a spell of level 3 or lower ends: 2 alerts "The level 2 spell ends" and the prompt asks for the next one. A level 4+ spell needs an ability check with your spellcasting ability (INT for a Wizard), DC 10 + its level: 5 opens an INT check, DC 15, info "Dispel a level 5 spell" (Pass: it ends); after it closes the prompt returns. Cancel ends the cast. At 4th, a level 4 spell ends without a check.
*Covers:* `onuse` (at or below the cast level, above it, cancel).

### Dissonant Whispers
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "WIS save DC N. Fail: it uses its Reaction to move away from you. Success: half damage", then 3d6 Psychic; at 2nd, 4d6 (+1d6 per slot level above 1).
*Covers:* `onuse` (upcast).

### Divination
*Prereq:* Level 7 Wizard.
1. Cast Divination; accept "Requires incense and a sacrificial offering… 25+ GP…".
2. Cast it again (Ritual is fine); Roll.
3. Edit the spell; enter 4; cast again.
4. Unprepare Divination; long rest; prepare it; cast twice.

*Expected:* step 1: the first cast since a long rest always gets an answer: nothing beyond the cast (no roll). Step 2: each later cast adds a 25% chance of no answer: a d100 pool titled "Divination: no answer on 25 or lower"; over 25 alerts "Divination: you get an answer", else "Divination: no answer this time". Dismissing the roll alerts nothing. Step 3: this is the fifth cast: "no answer on 100 or lower", always no answer. Step 4: finishing a long rest resets the count though the spell is unprepared: the first cast rolls nothing, the second "25 or lower" again.
*Covers:* `onuse` (first cast, answer, no answer, dismiss), `longrest.end` (assigned), `onedit`.

### Divine Favor
*Prereq:* Fresh Wizard; in combat.
1. Cast Divine Favor (Bonus Action).
2. Combat → Attack → Quarterstaff; Hit. Then Fire Bolt; Hit.
3. Combat → End Combat; answer Keep. Begin and end combat again; answer Remove.

*Expected:* a Divine Favor row, no Concentration. Weapon attacks deal an extra 1d4 Radiant on a hit: the Quarterstaff damage roll has a 1d4 Radiant group; Fire Bolt's (not a weapon) doesn't. The spell lasts 1 minute: End Combat asks "Remove Divine Favor?"; Keep keeps, Remove removes.
*Covers:* `onuse`, E `roll.before`, `combat.end`.

### Divine Smite
*Prereq:* Level 3 Wizard; Light Crossbow added; in combat.
1. Attack → Quarterstaff; Hit. On the damage roll pick "Divine Smite"; cast at 1st; answer No.
2. Again; cast at 2nd; answer Yes.
3. Attack → Light Crossbow; Hit.
4. Out of an attack: Spells → Divine Smite → Cast; answer No.

*Expected:* step 1: the offer appears on the damage roll of a melee weapon hit; casting spends the Bonus Action and a slot, asks "Is the target a Fiend or an Undead?", adds a 2d8 Radiant group to the same roll, and the offer goes. Step 2: 4d8 (2d8, +1d8 for the slot level above 1, +1d8 for a Fiend or Undead). Step 3: no offer (ranged). Step 4: the same question, then its own 2d8 Radiant damage roll.
*Covers:* `roll.actions` (melee gate, once), `onuse` (inside a damage roll, standalone, Fiend answer).

### Divine Word
*Prereq:* Level 13 Wizard.
1. Cast Divine Word.

*Expected:* it spends the Bonus Action in combat; "CHA save DC N. On a failure, use the Divine Word Effects table (current HP); a Celestial, Elemental, Fey or Fiend is sent home for 24 hours". No row (Instantaneous).
*Covers:* `onuse`.

### Dominate Beast
*Prereq:* Level 7 Wizard; in combat.
1. Cast Dominate Beast.
2. Trigger the row; answer Failed.
3. Take Turn → React → "Command the beast's Reaction".
4. Trigger; answer Saved.

*Expected:* "WIS save DC N (Advantage if you or your allies are fighting it) or Charmed"; Concentration and a Dominate Beast row. On damage the beast repeats the save: Trigger asks "The beast took damage and repeats the WIS save (DC N). Did it succeed?"; Failed keeps the rows. Commanding its Reaction costs yours: React spends the reaction. A success ends the spell: Saved removes both rows.
*Covers:* `onuse`, E `onadd`, `onuse` (both answers), `reaction.list`.

### Dominate Monster
*Prereq:* Level 17 Wizard; in combat.
1. Cast at 8th. Trigger; answer Failed. React → "Command its Reaction".
2. Cast at 9th. Trigger; answer Saved.

*Expected:* step 1: the WIS save alert, Concentration and a row; "It took damage and repeats the WIS save (DC N). Did it succeed?"; the reaction is spent and alerts "Your dominated creature takes its Reaction". Step 2: a level 9 slot extends Concentration: "Level 9 slot: your Concentration can last up to 8 hours"; Saved ends the spell.
*Covers:* `onuse` (8th, 9th), E `onadd`, `onuse`, `reaction.list`.

### Dominate Person
*Prereq:* Level 9 Wizard; in combat.
1. Cast Dominate Person. Trigger; Failed. React → "Dominate: command its Reaction". Trigger; Saved.

*Expected:* "WIS save DC N (Advantage if you or allies fight it), or Charmed; it repeats the save on taking damage"; the same Trigger question as Dominate Monster; the reaction is spent and alerts "The dominated creature takes the Reaction you command"; Saved ends the spell.
*Covers:* `onuse`, E `onadd`, `onuse`, `reaction.list`.

### Dragon's Breath
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd; answer You; pick Fire.
2. Take Turn → Action → "Dragon's Breath: exhale".
3. Cast at 3rd; answer Other.
4. Cast; You; dismiss the type menu.
5. Remove the Concentration row; Add Effect → Dragon's Breath → Cold; Trigger it.

*Expected:* step 1: Concentration and "Dragon's Breath (Fire)". Step 2: exhaling is a Magic action: "15-ft Cone: DEX save DC N; half damage on a success", then 3d6 Fire. Step 3: +1d6 per slot level above 2: "Dragon's Breath: a Magic action exhales a 15-ft Cone: DEX save DC N, 4d6, half on a success" and a "Spell (Dragon's Breath)" row. Step 4: Concentration only. Step 5: 3d6 Cold.
*Covers:* `onuse` (You, Other, dismiss), E `onadd`, `onuse` (cast level, hand-added fallback), `action.list`.

### Dream
*Prereq:* Level 9 Wizard.
1. Cast Dream; answer You to "Are you the dream messenger?".
2. Trigger the row; answer Failed. Trigger again; answer Saved.
3. Long rest. Cast again; answer Other.

*Expected:* step 1: the messenger is in a trance, Incapacitated with Speed 0: "Dream (You)" with Incapacitated and Can't Move (Speed 0), no Concentration. Failed: "Terrifying message: WIS save DC N. Did it fail? …" then 3d6 Psychic (taken on waking); Saved: no roll. The long rest (8 hours) removes all three rows. Other: "Dream (Other)" alone, nothing on you.
*Covers:* `onuse` (both answers), E `onadd` (both variants), `onuse` (both answers), `longrest.end`.

## E

### Earthquake
*Prereq:* Level 15 Wizard; in combat.
1. Cast Earthquake.
2. Take Turn; End Turn.
3. Trigger the row.

*Expected:* step 1: "Earthquake: creatures on the ground make a DEX save DC N or are Prone and lose Concentration. Structures take 50 Bludgeoning", then a 1d6 pool "Earthquake: fissures (each 1d10 x 10 ft deep)"; Concentration and an Earthquake row. Step 2: the save and structure damage repeat at the end of each of your turns: the same alert at End Turn. Step 3: a collapse: "Collapse: DEX save DC N. Fail: Prone and buried (DC 20 Athletics to escape). Success: half damage", then 12d6 Bludgeoning.
*Covers:* `onuse`, E `onadd`, `turn.end`, `onuse`.

### Eldritch Blast
*Prereq:* Fresh Wizard; then Level 5 Wizard.
1. Combat → Attack → Eldritch Blast; Roll; Hit.
2. As Level 5: attack again; Hit the first beam. Attack again and dismiss the first attack roll.

*Expected:* a ranged spell attack, 1d10 Force on a hit. At Level 5 there are two beams: a second attack roll follows the first (each with its own damage). Dismissing a beam's roll ends the cast with no further beams.
*Covers:* `attack.list`, `onuse` (beam loop, dismiss).

### Elemental Weapon
*Prereq:* Level 9 Wizard; in combat.
1. Cast at 3rd; answer Yours; pick the Quarterstaff; pick Fire.
2. Attack → Quarterstaff; Hit. Attack → Dagger; Hit.
3. Edit the row; pick the Dagger. Attack with each again.
4. Cast at 5th: Yours, Quarterstaff, Cold; attack with it.
5. Cast; answer Other.

*Expected:* step 1: Concentration and "Elemental Weapon (Fire)". Step 2: the Quarterstaff has +1 to attack rolls (a +1 group on the attack roll, none on damage) and 1d4 Fire extra on a hit; the Dagger gets nothing. Step 3: now only the Dagger gets them. Step 4: a level 5–6 slot gives +2 and 2d4 Cold. Step 5: no weapon or type question, a "Spell (Elemental Weapon)" row.
*Covers:* `onuse` (Yours, Other), E `onadd` (weapon, bonus by level), `onedit`, `roll.before` (attack, damage, other weapon).

### Enhance Ability
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; answer Yes; pick DEX.
2. Dice Check → Check → Stealth; then Athletics.
3. Cast at 3rd; answer No.
4. Cast; Yes; dismiss the ability menu.

*Expected:* step 1: one target at 2nd: "Enhance Ability: 1 creature(s), an ability each. Are you one of them?"; Concentration and "Enhance Ability (DEX)". Step 2: Advantage on checks with the chosen ability: Stealth (DEX) has it, Athletics (STR) doesn't. Step 3: one more target per slot level above 2: "2 creature(s)"; a "Spell (Enhance Ability)" row. Step 4: Concentration only.
*Covers:* `onuse` (count, Yes, No, dismiss), E `roll.before`.

### Enlarge/Reduce
*Prereq:* Level 3 Wizard; in combat.
1. Cast; You; Enlarge. Attack → Quarterstaff; Hit. Attack → Unarmed Strike; Hit. Attack → Fire Bolt; Hit. Check → Athletics; Save → STR.
2. Cast; You; Reduce. Repeat the Quarterstaff attack (repeat until the damage dice roll low) and the STR save.
3. Cast; answer Other.

*Expected:* Enlarge: weapon and Unarmed Strike hits deal 1d4 extra: the Quarterstaff damage gets a 1d4 Bludgeoning group, the Unarmed Strike too; Fire Bolt nothing; STR checks (Athletics) and STR saves have Advantage. Reduce: 1d4 less (a −1d4 group), but never below 1 damage (the Fresh Wizard's 1d6−1 Quarterstaff rolling 1 against a 4 still deals 1); the STR save has Disadvantage. Other: "Enlarge/Reduce: an unwilling creature makes a CON save DC N; on a success, no effect" and a "Spell (Enlarge/Reduce)" row.
*Covers:* `onuse` (You, Other), E `roll.before` (Enlarge, Reduce, weapon type, unarmed, STR checks and saves).

### Ensnaring Strike
*Prereq:* Level 3 Wizard; in combat.
1. Attack → Quarterstaff; Hit. On the damage roll pick "Ensnaring Strike"; cast at 1st; answer Failed.
2. Trigger the row.
3. Remove the Concentration row. Attack again; pick it; cast at 2nd; answer Failed; Trigger.
4. Remove the Concentration row. Attack again; pick it; cast at 1st; answer Saved.

*Expected:* the offer appears on weapon damage rolls only, once. The cast asks "STR save DC N (Large+: Advantage) or Restrained; escape: STR (Athletics) vs DC N. Did it save?". Failed: Concentration and an Ensnaring Strike row; the Trigger (start of the target's turn) rolls 1d6 Piercing; at 2nd, 2d6 (+1d6 per slot level above 1). Saved: the vines shrivel and the spell ends: the Concentration row disappears as the cast ends; no Ensnaring row.
*Covers:* `roll.actions`, `onuse` (both answers), E `onadd`, `onuse` (cast level).

### Entangle
*Prereq:* Fresh Wizard.
1. Cast Entangle.

*Expected:* "Each creature in the 20-ft square but you: STR save DC N or Restrained. Escape: an action, STR (Athletics) vs DC N" (your DC twice); Concentration (Entangle) only.
*Covers:* `onuse`.

### Enthrall
*Prereq:* Level 3 Wizard; in combat.
1. Cast Enthrall. End Combat; answer Remove.

*Expected:* "Enthrall: chosen creatures make a WIS save DC N (any you're fighting succeed); on a failure, -10 to Wisdom (Perception) checks and Passive Perception"; a "Spell (Enthrall)" row, no Concentration. The spell lasts 1 minute: End Combat asks "Remove Enthrall?" and Remove removes the row.
*Covers:* `onuse`.

### Etherealness
*Prereq:* Level 15 Wizard.
1. Cast at 7th.
2. Remove the Etherealness row; enter 5.
3. Cast at 8th. Long rest; enter 0.

*Expected:* step 1: an Etherealness row, no alert. Step 2: on return, being shunted out of an occupied space deals 2 Force per foot: "Etherealness ends. Feet shunted out of an occupied space (0 = none)?"; 5 deals 10 Force damage to you. Step 3: three willing creatures per slot level above 7: "Up to 3 willing creatures, you included, within 10 ft of you"; the long rest (8 hours) removes the row and asks the same; 0 deals nothing.
*Covers:* `onuse` (7th, upcast), E `longrest.end`, `onremove` (damage, none).

### Expeditious Retreat
*Prereq:* Fresh Wizard; in combat.
1. Take Turn → Bonus Action → Magic → Expeditious Retreat.
2. End Turn; Take Turn → Bonus Action → "Dash (Expeditious Retreat)".

*Expected:* casting takes the Dash action: "You take the Dash action: +30 ft of movement this turn" (your Speed); Concentration and an Expeditious Retreat row; on later turns Dash is a Bonus Action: the offer alerts "Dash: +30 ft of movement this turn" and checks Bonus Action.
*Covers:* `onuse`, E `bonusaction.list`.

### Eyebite
*Prereq:* Level 11 Wizard; in combat.
1. Cast Eyebite. Take Turn → Action → "Eyebite: new target".

*Expected:* "WIS save DC N or Asleep, Panicked or Sickened"; Concentration and an Eyebite row; a new target is a Magic action: it alerts "WIS save DC N or Asleep, Panicked or Sickened (not a creature that saved)" and checks Action.
*Covers:* `onuse`, E `onadd`, `action.list`.

## F

### Faerie Fire
*Prereq:* Fresh Wizard; in combat.
1. Cast Faerie Fire.
2. Attack → Fire Bolt; before rolling pick "Faerie Fire" (detail "outlined target"); Roll.
3. Attack again; Roll first.
4. Dice Check → Save → DEX.

*Expected:* "Each creature in the 20-ft Cube: DEX save DC N or outlined"; Concentration and a Faerie Fire row. Attacks against an outlined creature have Advantage: the offer adds Advantage (a second d20) and goes; it's absent once dice are rolled, when Advantage is already ticked, and on the save.
*Covers:* `onuse`, E `roll.actions` (attack gate, unrolled, Advantage).

### Faithful Hound
*Prereq:* Level 7 Wizard; in combat.
1. Cast Faithful Hound.
2. Take Turn; answer Bite. End Turn; Take Turn; answer No.
3. Action → "Move Faithful Hound".
4. Long rest.

*Expected:* a Faithful Hound row, no Concentration. At the start of each of your turns the hound bites an enemy within 5 ft: "Faithful Hound: is an enemy within 5 ft of the hound?"; Bite alerts "The hound bites: DEX save DC N or 4d8 Force" and rolls 4d8 Force; No does nothing. Moving it is a Magic action: it just checks Action. The long rest (8 hours) removes the row.
*Covers:* `onuse`, E `onadd`, `turn.start` (both answers), `action.list`, `longrest.end`.

### False Life
*Prereq:* Level 3 Wizard, no temp HP.
1. Cast at 1st; Roll.
2. Health → Temp HP 0 (or long rest); cast at 2nd; Roll. Cast again and dismiss the roll.

*Expected:* a "False Life" pool of 2d4+4; the total becomes Temp HP. At 2nd, 2d4+9 (+5 per slot level above 1; temporary HP don't stack, so it's kept only if larger). Dismissing grants nothing.
*Covers:* `onuse` (upcast, dismiss).

### Fear
*Prereq:* Level 5 Wizard.
1. Cast Fear.

*Expected:* "Each creature in the Cone: WIS save DC N or drop what it holds and be Frightened"; Concentration (Fear) only.
*Covers:* `onuse`.

### Feather Fall
*Prereq:* Fresh Wizard at full HP.
1. Cast Feather Fall; answer Yes.
2. Take Damage 1; answer Fire. Take Damage 1; Bludgeoning; answer No to "Feather Fall: is this falling damage?".
3. Take Damage 3; Bludgeoning; answer Yes.
4. Cast again; answer No.
5. Cast; Yes. Begin Combat; End Combat; answer Remove.

*Expected:* "Up to five falling creatures. Are you one of them?"; a Feather Fall row. Every damage asks its type. Fire and the "No" Bludgeoning hit apply normally. Landing: no damage from the fall, and the spell ends for you: no HP lost, and the row goes. Step 4: a "Spell (Feather Fall)" row. Step 5: the spell lasts 1 minute: End Combat asks "Remove Feather Fall?" and Remove removes the row.
*Covers:* `onuse` (Yes, No), E `damage.before` (other type, not falling, falling).

### Feign Death
*Prereq:* Level 5 Wizard.
1. Cast Feign Death (Ritual is fine); answer You.
2. Take Damage 6; answer Fire. Take Damage 6; answer Psychic.
3. Add Effect → Poisoned; answer Immune. Again; answer Add.
4. Short rest. Cast; answer Other.

*Expected:* step 1: Feign Death with Blinded, Incapacitated and Can't Move (Speed 0). Resistance to all damage but Psychic: Fire takes 3, Psychic 6. Immunity to Poisoned: "Immune to Poisoned. Add anyway?": Immune adds nothing, Add adds it. The spell lasts 1 hour: the short rest removes Feign Death and its three conditions (the hand-added Poisoned stays). Other: "Spell (Feign Death)".
*Covers:* `onuse` (You, Other), E `onadd`, `damage.before` (Psychic, other), `effect.before`, `shortrest.end`, `longrest.end` (same as short).

### Find Familiar
*Prereq:* Fresh Wizard; in combat.
1. Spells → Find Familiar → Cast → Ritual; accept "Requires burning incense worth 10+ GP, which the spell consumes".
2. Take Turn → Bonus Action → "Familiar's senses".
3. Cast it again.

*Expected:* a Find Familiar row (Instantaneous: it stays). Seeing through it is a Bonus Action: the offer alerts "Until the start of your next turn, you see and hear through your familiar, with its special senses" and checks Bonus Action. One familiar only: recasting leaves one row.
*Covers:* `onuse`, E `bonusaction.list`.

### Find Steed
*Prereq:* Level 5 Wizard.
1. Cast at 2nd; pick Fey.
2. Cast at 3rd; pick Fiend.
3. Cast; dismiss the menu.

*Expected:* the stat block uses the slot's level: "Find Steed: use spell level 2 in the Otherworldly Steed stat block", then "Find Steed (Fey)". Step 2: "level 3"; a new steed replaces the old: the row becomes "Find Steed (Fiend)". Step 3: a plain "Find Steed" row replaces it.
*Covers:* `onuse` (pick, dismiss); E Find Steed's `variants`.

### Finger of Death
*Prereq:* Level 15 Wizard.
1. Cast at 7th; then at 8th.

*Expected:* "CON save DC N; half damage on a success. A Humanoid it kills rises as your Zombie at the start of your next turn", then 7d8+30 Necrotic both times (no higher-level clause).
*Covers:* `onuse`.

### Fire Bolt
*Prereq:* Fresh Wizard; then Level 5 Wizard.
1. Combat → Attack → Fire Bolt; Roll; Hit.
2. As Level 5, attack again; Hit. Then cast it from the Spells page.

*Expected:* a ranged spell attack at INT + PB; 1d10 Fire on a hit, 2d10 at Level 5. The Spells-page cast makes the same attack.
*Covers:* `attack.list`, `onuse`.

### Fire Shield
*Prereq:* Level 7 Wizard.
1. Cast Fire Shield; pick Warm.
2. Take Damage 6; answer Cold, then Melee.
3. Take Damage 6; answer Fire, then Ranged.
4. Short rest. Cast again; pick Chill. Take Damage 6; Fire; Melee.
5. Long rest. Cast; dismiss the menu.

*Expected:* step 1: Fire Shield (Warm) and Resistance (Cold), no Concentration. Step 2: 3 damage; a melee hit makes the shield erupt: "Fire Shield: if the attacker is within 5 ft, it takes 2d8 Fire" and a 2d8 Fire roll. Step 3: 6 damage, no alert (ranged). Step 4: the spell lasts 10 minutes, so the rest removes both rows; Chill gives Resistance (Fire), 3 damage, and 2d8 Cold. Step 5: Warm.
*Covers:* `onuse` (pick, dismiss), E `onadd` (both variants), `damage.after` (melee, not), `shortrest.end`, `longrest.end`.

### Fire Storm
*Prereq:* Level 13 Wizard.
1. Cast Fire Storm.

*Expected:* "DEX save DC N; half damage on a success", then 7d10 Fire.
*Covers:* `onuse`.

### Fireball
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; then at 4th.

*Expected:* "DEX save DC N; half damage on a success", then 8d6 Fire; at 4th, 9d6 (+1d6 per slot level above 3).
*Covers:* `onuse` (upcast).

### Flame Blade
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd.
2. Take Turn → Action → "Flame Blade: attack"; Hit.
3. Cast at 3rd; Trigger the row; Hit.

*Expected:* Concentration and a Flame Blade row. The attack is a Magic action: a melee spell attack named Flame Blade; a hit rolls 3d6 + mod Fire; at 3rd, 4d6 + mod (+1d6 per slot level above 2).
*Covers:* `onuse`, E `onadd`, `onuse`, `action.list`.

### Flame Strike
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th.

*Expected:* "DEX save DC N; half damage on a success", then one roll of 5d6 Fire and 5d6 Radiant; at 6th, 6d6 and 6d6 (each +1d6 per slot level above 5).
*Covers:* `onuse` (upcast).

### Flaming Sphere
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd; Trigger the row.
2. Take Turn → Bonus Action → "Flaming Sphere: move"; answer Yes. Next turn, the same; answer No.
3. Cast at 3rd; Trigger.

*Expected:* Concentration and a Flaming Sphere row. Trigger (a creature ends its turn near it): "Flaming Sphere: DEX save DC N; half damage on a success" and 2d6 Fire. Moving is a Bonus Action: "Roll the sphere up to 30 ft. Into a creature's space?"; Yes does the same save and roll; No only checks Bonus Action. At 3rd, 3d6.
*Covers:* `onuse`, E `onadd`, `onuse`, `bonusaction.list` (both answers).

### Flesh to Stone
*Prereq:* Level 11 Wizard.
1. Cast Flesh to Stone.
2. Trigger the row → "Target failed", three times.
3. Edit: Successes 2, Failures 0. Trigger → "Target saved".
4. Cast again; Trigger; dismiss the menu.

*Expected:* "CON save DC N (Constructs succeed). Fail: Restrained. Success: Speed 0 until your next turn starts"; Concentration and a row reading "Saved 0 Failed 0". Failures count up; the third alerts "Three failures: the target is Petrified" and the rows stay (Petrified for the duration). After the Edit the widget shows 2 and 0; a third success ends the spell: "Three successes: the spell ends" and both rows go. Dismissing changes nothing.
*Covers:* `onuse`, E `onuse` (save, fail, both thresholds, dismiss), `onedit`, `viewdef`.

### Fly
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; answer Yes.
2. Remove the Concentration row.
3. Cast at 4th; Yes. Long rest.
4. Cast; answer No.

*Expected:* "Fly: up to 1 creatures. Are you one of them?"; a Fly row and Fly Speed 60. Step 2: when the spell ends you fall if aloft: "Fly ends: you fall if you're still aloft"; Fly Speed back to 0. Step 3: one more creature per slot level above 3: "up to 2"; the long rest ends it with no alert (no one is aloft after a rest). Step 4: a "Spell (Fly)" row under the Concentration.
*Covers:* `onuse` (count, Yes, No), E `onadd`, `onremove` (by hand, at a rest).

### Fog Cloud
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "A 20-foot-radius Sphere of fog, Heavily Obscured", then 40 (+20 ft per slot level above 1); Concentration only.
*Covers:* `onuse` (upcast).

### Forbiddance
*Prereq:* Level 11 Wizard.
1. Cast Forbiddance; accept "Requires ruby dust worth 1,000+ GP"; answer Necrotic.
2. Trigger the row. Long rest.
3. Cast; Radiant. Edit → Permanent. Long rest.
4. Cast again elsewhere; Necrotic.
5. Edit the Radiant row → 24 hours. Long rest.

*Expected:* "Forbiddance (Necrotic)"; Trigger rolls 5d10 Necrotic (no save); the long rest (24 hours) removes it. "Forbiddance (Radiant)" survives the rest while Permanent (cast daily for 30 days). Step 4: wards in different places coexist: "Forbiddance (Necrotic)" joins the Radiant one. Step 5: both go at the long rest.
*Covers:* `onuse` (both answers), E `onadd`, `onuse`, `onedit`, `longrest.end` (both branches).

### Forcecage
*Prereq:* Level 13 Wizard.
1. Cast Forcecage; accept "Requires ruby dust worth 1,500+ GP…". Short rest.

*Expected:* "A trapped creature that uses teleportation or interplanar travel to leave first makes a CHA save DC N"; a "Spell (Forcecage)" row, no Concentration; the spell lasts 1 hour, so the short rest removes it.
*Covers:* `onuse`.

### Foresight
*Prereq:* Level 17 Wizard.
1. Cast Foresight; answer You.
2. Check → Arcana; Save → WIS; Attack → Fire Bolt; Begin Combat (Initiative).
3. Cast again; answer Other.
4. Cast; You. Long rest.

*Expected:* a Foresight row; Advantage on D20 Tests: every roll in step 2 has Advantage. Step 3: casting again ends the earlier casting: your Foresight row goes and "Spell (Foresight)" appears. Step 4 replaces that Spell row with a Foresight row; the long rest (8 hours) removes it.
*Covers:* `onuse` (removing the old cast, You, Other), E `roll.before`, `longrest.end`.

### Fount of Moonlight
*Prereq:* Level 7 Wizard.
1. Cast Fount of Moonlight. Out of combat, Take Damage 2; answer Radiant.
2. Begin Combat. Attack → Quarterstaff; Hit. Attack → Fire Bolt; Hit.
3. Take Damage 2 (keep Concentration); answer React.
4. Take Damage 2.

*Expected:* Concentration, Fount of Moonlight and Resistance (Radiant). Step 1: 1 damage, no reaction offer (out of combat). Step 2: melee hits deal 2d6 Radiant extra: the Quarterstaff damage has it; Fire Bolt (ranged) doesn't. Step 3: "Fount of Moonlight: use your Reaction on the creature that damaged you?"; React spends the reaction and alerts "CON save DC N or Blinded until the end of your next turn". Step 4: no offer (reaction used).
*Covers:* `onuse`, E `onadd`, `roll.before`, `damage.after` (out of combat, React, reaction used).

### Freedom of Movement
*Prereq:* Level 9 Wizard.
1. Cast at 4th; answer Yes.
2. Add Effect → Slow (caster's DC 10); check Speed; remove Slow.
3. Add Restrained; answer Magical. Add Restrained; answer Not. Add Grappled.
4. Trigger the row; answer Escape. Trigger again.
5. Short rest. Cast at 5th; answer No.

*Expected:* "Freedom of Movement: 1 creature(s). Are you one of them?"; a row; Swim Speed 30 (your Speed). Step 2: magic can't reduce your Speed: under Slow it stays 30 (Slow's other penalties apply). Step 3: magic can't Restrain you: "Freedom of Movement: is it from a spell or other magical effect?": Magical adds nothing, Not adds it. Step 4: Trigger (5 ft of movement) removes Grappled, then "Also escape nonmagical restraints (Restrained)?"; Escape removes Restrained; the second Trigger asks nothing. The spell lasts 1 hour: the rest removes the row (Swim Speed 0). Step 5: one more creature per slot level above 4: "2 creature(s)"; a "Spell (Freedom of Movement)" row.
*Covers:* `onuse` (count, Yes, No), E `onadd`, `onremove`, `effect.before`, `onuse` (with and without Restrained), `shortrest.end`, `longrest.end`.

### Freezing Sphere
*Prereq:* Level 13 Wizard.
1. Cast at 6th; answer Fire.
2. Cast at 6th; Hold. Cast at 7th; Hold.
3. Trigger the row; then Trigger it again.
4. Cast at 6th; Hold. Begin Combat; End Combat.

*Expected:* Fire: "CON save DC N; half damage on a success", then 10d6 Cold. Hold: no roll; "Freezing Sphere ×2". Each Trigger shows the same alert and rolls that globe's own level (10d6 for the 6th, 11d6 for the 7th: +1d6 per slot level above 6), and that globe goes (×1, then none). Step 4: a held globe explodes after 1 minute: End Combat offers to detonate it (or remove the row).
*Covers:* `onuse` (Fire, Hold), E `onadd`, `onuse` (cast level kept, removal).

### Friends
*Prereq:* Fresh Wizard; in combat.
1. Cast Friends.
2. Cast Magic Missile; answer Keep; on its damage roll answer Keep.
3. Attack → Fire Bolt; answer End.

*Expected:* "WIS save DC N or Charmed. Succeeds if not Humanoid…"; Concentration (Friends) and a Friends row. The spell ends early if you force a save, attack or deal damage: casting asks "Friends ends if this spell forces a saving throw. End it?"; a damage or attack roll asks "Friends ends if you attack or deal damage. End it?". End removes both rows. (The target taking damage is the table's: remove the row.)
*Covers:* `onuse`, E `cast.after`, `roll.before` (attack, damage).

## G

### Gaseous Form
*Prereq:* Level 5 Wizard.
1. Cast at 3rd; answer Yes.
2. Take Damage 4; answer Slashing. Save → DEX. Add Prone; answer Immune.
3. Attack → Fire Bolt; answer Stop. Cast Magic Missile; answer Cancel.
4. Begin Combat; Take Turn → Action → "End Gaseous Form".
5. Remove the Concentration row. Add Effect → Gaseous Form; Take Damage current HP.

*Expected:* "Gaseous Form: up to 1 creatures. Are you one of them?"; Gaseous Form, Can't Speak and Can't Cast rows; Speed 0, Fly Speed 10. Resistance to Bludgeoning, Piercing and Slashing: damage halved to 2; Advantage on STR, DEX and CON saves: the DEX save has it; immune to Prone: Prone is refused. You can't attack: "Gaseous Form: you can't attack" (Stop ends the roll as a miss); or cast: the gate asks "Can't cast spells". Step 4: a Magic action ends it on you: the three rows go, Speed 30 and Fly Speed 0 return; Concentration (Gaseous Form) stays. Step 5: it ends at 0 HP: the hand-added row goes.
*Covers:* `onuse` (count, Yes), E `onadd`, `onremove`, `damage.before`, `damage.after`, `effect.before`, `roll.before` (attack, saves), `action.list`.

### Geas
*Prereq:* Level 9 Wizard.
1. Cast Geas; answer Failed. Trigger the row.
2. Cast again; answer Saved. Cast again; answer Failed.

*Expected:* "WIS save DC N (it succeeds if it can't understand you). Did it fail?"; Failed adds a Geas row (no Concentration; 30 days, so it stays until removed by hand); Trigger (acting against the command) rolls 5d10 Psychic. Saved adds nothing. Two failed casts show "Geas ×2".
*Covers:* `onuse` (both answers), E `onadd`, `onuse`.

### Giant Insect
*Prereq:* Level 9 Wizard.
1. Cast at 4th; pick Spider.
2. Cast at 5th (confirm breaking Concentration); pick Wasp.
3. Edit the row; enter 7.
4. Cast; dismiss the menu. Remove Concentration; Add Effect → Giant Insect → Centipede.

*Expected:* Concentration and "Giant Insect (Spider)" with "Level 4"; the stat block uses the slot level: "Giant Insect (Wasp)", "Level 5"; Edit shows 7. Dismissed: "Giant Insect (Centipede)". Hand-added: "Level 4".
*Covers:* `onuse` (pick, dismiss), E `onadd` (cast level, minimum 4), `onedit`, `viewdef`.

### Glibness
*Prereq:* Level 15 Wizard.
1. Cast Glibness.
2. Check → Persuasion; Roll (repeat until a d20 shows under 15). Check → Arcana.
3. Short rest.

*Expected:* a Glibness row, no Concentration. On a CHA check the rolled number can be replaced with 15: on the Persuasion check any rolled d20 under 15 shows 15 (a Heroic Inspiration reroll too); Arcana (INT) is unaffected. The spell lasts 1 hour: the rest removes the row.
*Covers:* `onuse`, E `roll.after`, `shortrest.end`, `longrest.end`.

### Globe of Invulnerability
*Prereq:* Level 13 Wizard.
1. Cast at 6th.
2. Take Damage 5; Spell; Blocked. Take Damage 5; Spell; No. Take Damage 5; Nonmagical.
3. Save → WIS; Spell; "No effect". Save → WIS; Magic.
4. Cast at 7th; Take Damage 5; Spell.

*Expected:* Concentration and a Globe row. Spells of level 5 or lower cast from outside have no effect: damage asks its source; Spell asks "Globe: from a spell of level 5 or lower cast outside the barrier?": Blocked takes 0, No takes 5; Nonmagical takes 5 without asking. The Spell-source save asks "Globe: a spell of level 5 or lower cast outside the barrier has no effect on you"; "No effect" ends the roll as a success unrolled; Magic rolls normally. At 7th the questions say level 6 (one higher per slot level above 6).
*Covers:* `onuse`, E `onadd` (cast level), `damage.before` (both answers, not a spell), `roll.before` (both answers, not a spell).

### Glyph of Warding
*Prereq:* Level 7 Wizard; Glyph of Warding and Fly learned and prepared; concentrating on Detect Magic.
1. Cast at 3rd; accept "Requires powdered diamond…"; Explosive Rune: Fire. Trigger it.
2. Cast at 4th; Explosive Rune: Cold; Trigger.
3. Cast at 3rd; Spell Glyph; pick Magic Missile; pay from a 1st-level slot. Trigger.
4. Cast at 3rd; Spell Glyph; pick Fly. Trigger.
5. Cast; Spell Glyph; pick nothing. Cast; dismiss the first menu.

*Expected:* step 1: "Glyph of Warding (Fire)"; Trigger alerts "DEX save DC N; half damage on a success", rolls 5d8 Fire, and the row goes (a triggered glyph ends). Step 2: 6d8 Cold (+1d8 per slot level above 3). Step 3: the chooser "Store which prepared spell?" lists your prepared spells of level 3 or lower (up to the Glyph's slot level); Magic Missile's slot menu spends a 1st-level slot; a "Glyph of Warding (Spell)" row; Trigger resolves Magic Missile with no slot spent, and the row goes. Step 4: the stored spell has no immediate effect, so storing Fly asks nothing about Concentration (Detect Magic stays). On Trigger Fly targets the creature that triggered the glyph, not you: no Fly Speed or Fly row on you, and no Concentration (it lasts its full duration; Detect Magic stays). Step 5: nothing is added either way.
*Covers:* `onuse` (each menu branch, upcast, cancel, dismiss), E `onadd`, `onuse` (explosive, stored spell with NoConcentration).

### Goodberry
*Prereq:* Fresh Wizard.
1. Cast Goodberry.

*Expected:* ten berries: the Items page gains "Goodberry ×10". (Eating one, a Bonus Action for 1 HP, and the berries vanishing when the 24-hour spell ends at the long rest belong to the Goodberry item.)
*Covers:* `onuse`.

### Grasping Vine
*Prereq:* Level 9 Wizard; in combat.
1. Cast at 4th (Bonus Action); Hit.
2. Next turn: Bonus Action → "Vine attack"; Hit. Trigger the row; Miss.
3. Cast at 5th; Hit.

*Expected:* Concentration and a Grasping Vine row; a melee spell attack with 4d8 Bludgeoning, then "Hit: pull it up to 30 ft toward the vine; Grappled if Huge or smaller (escape DC N). The vine holds up to 1". The repeat attack (a Bonus Action) alerts without the count; a miss alerts nothing. At 5th, "up to 2" (one more per slot level above 4); the damage stays 4d8.
*Covers:* `onuse` (hit, miss, upcast), E `onadd`, `onuse`, `bonusaction.list`.

### Grease
*Prereq:* Fresh Wizard; in combat.
1. Cast Grease. End Combat; answer Remove.

*Expected:* "Grease: DEX save DC N or Prone, for each creature in the area, …"; a "Spell (Grease)" row, no Concentration. The spell lasts 1 minute: End Combat asks "Remove Grease?" and Remove removes it.
*Covers:* `onuse`.

### Greater Invisibility
*Prereq:* Level 7 Wizard; in combat.
1. Cast; answer You. Attack → Fire Bolt; answer Can't.
2. Remove the Concentration row. Cast; answer Other.

*Expected:* Concentration and Invisible (it doesn't end when you attack); "Invisible: can the target see you?": Can't gives Advantage. Removing Concentration removes Invisible. Other: "Spell (Greater Invisibility)".
*Covers:* `onuse` (You, Other).

### Greater Restoration
*Prereq:* Level 9 Wizard; Exhaustion added twice, Charmed, Petrified.
1. Cast; accept "Requires diamond dust…"; You; "1 Exhaustion level".
2. Cast: Charmed; then Petrified; then "Curse or reduction".
3. Cast; You; dismiss the menu. Cast; Other.

*Expected:* one effect removed per cast: Exhaustion ×1; Charmed gone; Petrified gone (with its Incapacitated); a curse or a reduction of an ability score or the HP maximum is the player's to undo: "Remove the curse or reduction by hand (its row, or the stat's Edit)". Dismissed and Other change nothing.
*Covers:* `onuse` (each option, dismiss, Other).

### Guardian of Faith
*Prereq:* Level 7 Wizard.
1. Cast Guardian of Faith.
2. Trigger; enter 20. Trigger; enter 10.
3. Edit; enter 50. Trigger; enter 20.
4. Cast again; long rest.

*Expected:* a row reading "Dealt 0/60"; the prompt reads "DEX save DC N. Damage dealt (20, or 10 on a success)?"; 20/60, then 30/60; Edit 50/60; it vanishes after dealing 60 in all: the next 20 alerts "The guardian has dealt 60 damage and vanishes" and the row goes. The long rest (8 hours) removes the new one.
*Covers:* `onuse`, E `onadd`, `viewdef`, `onuse` (below and at 60), `onedit`, `longrest.end`.

### Guards and Wards
*Prereq:* Level 11 Wizard.
1. Cast; accept "Requires a silver rod worth 10+ GP"; pick Magic Mouth. Trigger.
2. Long rest. Cast; dismiss the menu.

*Expected:* "Guards and Wards (Magic Mouth)"; Trigger alerts "Webs, Stinking Cloud and Suggestion: save DC N"; the long rest (24 hours) removes it. Dismissed: a plain "Guards and Wards" row.
*Covers:* `onuse` (pick, dismiss), E `onadd`, `onuse`, `longrest.end`.

### Guidance
*Prereq:* Fresh Wizard.
1. Cast Guidance; You; Arcana. Check → Arcana; Check → History.
2. Cast; Other. Cast; You; dismiss the menu.
3. Remove Concentration. Add Effect → Guidance → Sleight of Hand; Check → Sleight of Hand.

*Expected:* Concentration and "Guidance (Arcana)"; checks with the chosen skill add 1d4: Arcana gets a 1d4 group, History doesn't. Other and dismissed each give "Spell (Guidance)". The hand-added row adds 1d4 to Sleight of Hand.
*Covers:* `onuse` (You, Other, dismiss), E `roll.before` (skill match with a spaced name).

### Guiding Bolt
*Prereq:* Level 3 Wizard; in combat.
1. Attack → Guiding Bolt; cast at 1st; Hit.
2. Again at 2nd; Hit. Again at 1st; Miss.

*Expected:* a ranged spell attack; a hit rolls 4d6 Radiant, then "Guiding Bolt: the next attack roll against the target before the end of your next turn has Advantage". At 2nd, 5d6 (+1d6 per slot level above 1). A miss alerts nothing. No row (1 round).
*Covers:* `attack.list`, `onuse` (hit, miss, upcast).

### Gust of Wind
*Prereq:* Level 3 Wizard.
1. Cast Gust of Wind.

*Expected:* "Gust of Wind: each creature in the 60-ft Line makes a STR save DC N or is pushed 15 ft; …"; Concentration only.
*Covers:* `onuse`.

## H

### Hail of Thorns
*Prereq:* Level 3 Wizard; Light Crossbow added; in combat.
1. Attack → Light Crossbow; Hit. On the damage roll pick "Hail of Thorns"; cast at 1st.
2. Attack → Quarterstaff; Hit.
3. Crossbow again; pick it; cast at 2nd.

*Expected:* step 1: the offer appears on a ranged weapon's damage roll; the cast spends the Bonus Action and alerts "The target and each creature within 5 ft of it: DEX save DC N; half damage on a success", then opens its own 1d10 Piercing roll with no Hail of Thorns offer; back on the crossbow roll the offer is gone. Step 2: no offer (melee). Step 3: 2d10 (+1d10 per slot level above 1).
*Covers:* `roll.actions` (ranged weapon gate, own roll, once), `onuse`.

### Hallucinatory Terrain
*Prereq:* Level 7 Wizard.
1. Cast; short rest; long rest.

*Expected:* "Disbelieve: Study action, INT (Investigation) DC N"; a "Spell (Hallucinatory Terrain)" row (24 hours) that survives the short rest and goes at the long rest.
*Covers:* `onuse`.

### Harm
*Prereq:* Level 11 Wizard.
1. Cast Harm.

*Expected:* "CON save DC N. Fail: its HP maximum drops by the damage (not below 1). Success: half damage", then 14d6 Necrotic.
*Covers:* `onuse`.

### Haste
*Prereq:* Level 5 Wizard; in combat.
1. Cast Haste; answer You. Check AC and Speed; Save → DEX; Take Turn.
2. Remove the Concentration row. End Turn; Take Turn; End Turn.
3. Cast; answer Other.
4. Cast; You. Remove the Concentration row; End Combat.
5. Cast; You. Long rest.

*Expected:* step 1: a Haste row; AC +2, Speed doubled to 60, the DEX save has Advantage; the turn shows "Action (Haste)" offering Attack (one attack), Dash, Disengage, Hide, Utilize. Step 2: AC and Speed return; when the spell ends you're Incapacitated with Speed 0 until the end of your next turn: a Lethargic row with Incapacitated and Can't Move (Speed 0) survives this End Turn and goes at the next one. Step 3: "Spell (Haste)". Step 4: End Combat removes Lethargic. Step 5: the rest ends Haste with no Lethargic (the lethargy is long over by morning).
*Covers:* `onuse` (You, Other), E Haste `onadd`, `onremove` (by hand, at a rest), `roll.before`, `turn.rows`; E Lethargic `onadd`, `turn.start`, `turn.end`, `combat.end` (End Combat with it up).

### Heal
*Prereq:* Level 13 Wizard below max HP; Blinded, Poisoned ×2 added.
1. Cast at 6th; answer You.
2. Cast at 7th; answer Other.

*Expected:* step 1: a heal roll of a flat 70 heals you (to max); Blinded and both Poisoned go. Step 2: a flat 80 roll (+10 per slot level above 6) that doesn't heal you, then "Heal also ends Blinded, Deafened and Poisoned on the target".
*Covers:* `onuse` (You, Other, upcast).

### Healing Word
*Prereq:* Level 3 Wizard below max HP.
1. Cast at 1st; answer You.
2. Cast at 2nd; answer Other.

*Expected:* a heal roll of 2d4 + mod that asks the target; You heals you. At 2nd, 4d4 + mod (+2d4 per slot level above 1); Other leaves your HP.
*Covers:* `onuse` (upcast).

### Heat Metal
*Prereq:* Level 5 Wizard; in combat.
1. Cast at 2nd.
2. Take Turn → Bonus Action → "Heat Metal: again".
3. Cast at 3rd; Trigger the row.

*Expected:* "Heat Metal: CON save DC N or drop it; if it doesn't, Disadvantage on attacks and checks until your next turn" and 2d8 Fire, then Concentration and a Heat Metal row. The Bonus Action on later turns repeats both. At 3rd, 3d8 both times (+1d8 per slot level above 2).
*Covers:* `onuse`, E `onadd`, `onuse`, `bonusaction.list`.

### Hellish Rebuke
*Prereq:* Level 3 Wizard.
1. Out of combat: Take Damage 1.
2. Begin Combat; Take Damage 1; Cast at 2nd.
3. Take Damage 1.
4. Take Turn; Take Damage of current HP.

*Expected:* step 1: no offer. Step 2: "Hellish Rebuke the creature that damaged you?"; Cast shows "DEX save DC N; half damage on a success", rolls 3d10 Fire (2d10, +1d10 per slot level above 1), spends the reaction and the slot. Step 3: no offer (reaction used). Step 4: no offer at 0 HP (you can't take a Reaction).
*Covers:* `damage.after` (out of combat, reaction used, 0 HP, Cast), `onuse` (upcast).

### Heroes' Feast
*Prereq:* Level 11 Wizard; Poisoned added.
1. Cast; accept "Requires a gem-encrusted bowl…"; answer Yes; Roll the 2d10.
2. Add Frightened; answer Immune. Take Damage 6; answer Poison.
3. Edit; enter 20. Edit; enter 2.
4. Long rest. Cast; answer No. Cast; Yes; dismiss the roll.

*Expected:* step 1: a "Hit Point maximum increase" pool; Max HP and HP rise by its total; Heroes' Feast and Resistance (Poison) rows; immunity to Poisoned ends the one you had. Step 2: "Immune to Frightened and Poisoned. Add anyway?" — Immune adds nothing; 3 damage. Step 3: Max HP becomes base + 20 (HP rises by the difference), then base + 2 (HP never above max). Step 4: the benefits last 24 hours: the rest restores the base Max HP and removes both rows; No adds nothing; a dismissed roll still adds the effect with a random 2d10.
*Covers:* `onuse` (Yes, No, dismissed roll), E `onadd`, `onremove`, `onedit` (up, down), `effect.before`, `longrest.end`.

## Data-only cards

| Card | Check |
|---|---|
| Find Steed (effect) | Variants Celestial, Fey, Fiend and no code; its text matches the spell's (the steed's type, gone at 0 HP or your death, replaced by a recast). Checked in Find Steed's scenario. |

The spells in this range without code (Daylight, Demiplane, Detect Evil and Good,
Detect Poison and Disease, Dimension Door, Druidcraft, Elementalism, Fabricate, Find
the Path, Find Traps, Floating Disk, Gate, Gentle Repose, Hallow) cast and pay with
no card code; their keys are metadata.md's.

## Where the code differs from the description

- **Feather Fall** (=E Feather Fall, which has only `damage.before`): the spell lasts
  1 minute and isn't Concentration, but the effect leaves only when you take falling
  damage. A landing without damage, or a cast that never ends in a fall, leaves the
  row forever: there's no `combat.end` "Remove Feather Fall?" (guide §K.2's 1-minute
  idiom, which the generic Spell row from the Other answer does get).
- **Freezing Sphere** (=E Freezing Sphere): "After 1 minute, if the globe hasn't
  already shattered, it explodes", but the held globe's row has no `combat.end` or
  other reminder; it stays until Triggered or removed by hand, and nothing rolls the
  explosion.
- **Glyph of Warding** (`onuse`, Spell Glyph branch, `0 @ : ) ^Prepay`): the stored
  spell "has no immediate effect" and a Concentration spell "lasts until the end of
  its full duration", but `^Prepay` runs the stored spell's gate (`Gate` in
  src/cast.c) before anything sets NoConcentration (only the Trigger sets it). So
  storing a Concentration spell while you concentrate asks "Breaks concentration on
  …": Cast ends your Concentration for nothing, and Don't Cast cancels the store after
  the Glyph's slot and diamond are spent.
- **Glyph of Warding** (=E `onuse`, `"slvl" ^GetState ^Resolve`): "If the spell has a
  target, it targets the creature that triggered the glyph", but `^Resolve` sets
  Stored, which the touch-buff spells read as Contingency's "on you" and skip their
  target question: a glyph holding Fly, Darkvision, Death Ward, Feign Death, Freedom
  of Movement or Gaseous Form puts the effect on you (Fly Speed 60) when the intruder
  sets it off.
- **Enhance Ability, Enlarge/Reduce, Greater Invisibility, Greater Restoration,
  Guidance, Haste** (`onuse`, line 1): all are Action spells of level 5 or lower that
  Contingency can store, whose stored spell takes effect on you, but all ask "Cast on
  yourself?" or "Are you one of them?" even when Stored (an Other answer then wastes
  the spell). Guide §K.1 says to skip the question then, as Darkvision, Death Ward,
  Feign Death, Fly, Freedom of Movement and Gaseous Form in this range do.
- **Enlarge/Reduce** (=E `roll.before`, `0 1 - 4 0 0 ^AddDice`): Reduce deals "1d4
  less damage … (this can't reduce the damage below 1)", but the −1d4 group has no
  floor (`RollTotal` in src/roll.c just sums signed dice), so a low roll shows 0 or
  less: the Fresh Wizard's Quarterstaff (1d6 − 1) rolling 1 with a 4 on the d4 shows −4.
- **Freedom of Movement** (=E `effect.before`): "spells and other magical effects can
  neither reduce the target's Speed nor cause the target to have the Paralyzed or
  Restrained conditions", but only Paralyzed and Restrained are checked. A hand-added
  Slow (a spell) still halves your Speed, with no question.
- **Forbiddance** (=E Forbiddance, default `policy: unique`): separate wards can
  coexist (only their areas can't overlap, and a ward cast daily for 30 days is
  permanent), but adding the effect again ends the old one: a second Forbiddance
  removes the first row, even a Permanent one.
- **Guards and Wards** (=E `longrest.end: ^RemoveSelf`): "If you cast the spell every
  day for 365 days on the same area, the spell thereafter lasts until all its effects
  are dispelled", but unlike Forbiddance there's no Permanent Edit: every long rest
  removes the row, and the player has to re-add it by hand.
