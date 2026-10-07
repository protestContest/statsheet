# Card tests: spells (1 of 4)

Acid Arrow to Dancing Lights.

Conventions: fixtures are `../Testing.md`'s. The spell a Prereq names is learned and
prepared (Start → Learn Spell). "Cast at Nth" is Spells → the spell → Cast, picking that
slot level. The Fresh Wizard's spell save DC is 13 and spell attack +5 (INT 17, PB 2);
elsewhere "DC" and "mod" mean your spell save DC and INT modifier. Rows are on the
Effects page; Trigger and Edit are in a row's menu. Turn lists are Combat → Take Turn →
Action / Bonus Action / React (after Combat → Begin Combat). Several cards in one file
(a spell and its `=E` companion) share one scenario.

## A

### Acid Arrow
*Prereq:* Level 5 Wizard.
1. Combat → Attack → Acid Arrow; cast at 2nd; Roll; Hit.
2. Trigger the Acid Arrow row.
3. Cast at 3rd; Hit; Trigger the row. Then cast at 2nd and Miss; cast again and dismiss the attack roll.
4. Cast at 3rd, Hit; Begin Combat; End Combat.

*Expected:* the attack list offers Acid Arrow; a hit rolls 4d4 Acid and adds an "Acid Arrow" row; its Trigger rolls 2d4 Acid and the row goes. At 3rd: 5d4, then 3d4. A miss alerts "Miss: the target takes half of this damage", rolls 4d4 Acid and adds no row; a dismissed attack does nothing more. End Combat removes the row.
*Covers:* `attack.list`, `onuse` (hit, miss, dismissed, upcast); Acid Arrow (effect) `onadd`, `onuse`, `combat.end`.

### Acid Splash
*Prereq:* Fresh Wizard.
1. Cast Acid Splash. Repeat on a Level 5 Wizard.

*Expected:* alert "DEX save DC 13; no damage on a success", then 1d6 Acid; no slot spent. At level 5, 2d6.
*Covers:* `onuse`.

### Aid
*Prereq:* Level 5 Wizard below max HP; note Max HP and HP.
1. Cast at 2nd; answer Yes.
2. Edit the Aid row: enter 10. Edit again: enter 5. Edit again and dismiss.
3. Long rest.
4. Cast at 3rd; answer Yes. Cast at 2nd; answer No. Long rest.

*Expected:* the confirm reads "Aid: up to 3 creatures gain 5 max and current HP. Are you one of them?". Yes adds an "Aid" row: Max HP +5 and HP +5. Edit to 10: Max HP and HP +5 more; back to 5: Max HP −5 (HP capped at Max HP, no heal); dismissing changes nothing. The long rest removes the row and the bonus. At 3rd the confirm says 10 and both rise by 10 (replacing the old Aid row). No adds "Spell (Aid)" instead, Max HP unchanged; the long rest removes it.
*Covers:* `onuse` (yes, no, upcast); Aid (effect) `onadd`, `onremove`, `onedit`, `longrest.end`.

### Alter Self
*Prereq:* Level 3 Wizard (Speed 30).
1. Cast; pick Aquatic Adaptation; check Swim Speed on the stat page.
2. Begin Combat; Take Turn → Action → "Alter Self: change option" → Claws.
3. Combat → Attack → "Unarmed Strike (Claws)"; Hit.
4. Change the option to Hooves, then Hooves again; attack. Change to Fangs; attack.
5. Change back to Aquatic Adaptation; remove the Concentration row.
6. Cast again and dismiss the option menu.

*Expected:* "Alter Self (Aquatic Adaptation)" row and Swim Speed 30. Claws: Swim Speed back to 0, row reads (Claws); the attack list has "Unarmed Strike (Claws)" with detail "1d6, spellcasting ability", to-hit mod + PB, damage 1d6 + mod Slashing. Hooves: Bludgeoning; picking Hooves again changes nothing and doesn't alert; Fangs: Piercing. Aquatic and Change Appearance offer no Unarmed Strike entry. Removing the Concentration removes the row and the Swim Speed. Step 6 leaves a plain "Alter Self" row with no attack entry.
*Covers:* `onuse` (pick, dismissed); Alter Self (effect) `onadd`, `onremove`, `action.list`, `attack.list`.

### Animal Friendship
*Prereq:* Fresh Wizard.
1. Cast at 1st. Short rest; long rest.

*Expected:* alert "Up to 1 Beasts: WIS save DC 13 or Charmed. Ends if you or an ally damages it"; a "Spell (Animal Friendship)" row that survives the short rest and goes at the long rest.
*Covers:* `onuse`.

### Animal Messenger
*Prereq:* Level 5 Wizard.
1. Cast as a Ritual. Cast at 3rd.

*Expected:* alert "Animal Messenger: CHA save DC (DC) (a Beast above CR 0 succeeds); lasts 24 hours"; the ritual spends no slot. At 3rd: "lasts 72 hours". Each cast adds a "Spell (Animal Messenger)" row.
*Covers:* `onuse` (ritual, upcast).

### Animal Shapes
*Prereq:* Level 15 Wizard.
1. Cast; Yes; enter 37 Hit Points.
2. Cast Fire Bolt; Cancel.
3. Begin Combat; Take Turn → Bonus Action → "End Animal Shapes".
4. Long rest; cast; No. Long rest; cast; Yes; dismiss the number prompt. Long rest.

*Expected:* Temp HP 37; an "Animal Shapes" row and a Can't Cast row. Fire Bolt asks "Can't cast spells". Ending it removes both rows and sets Temp HP to 0. No adds "Spell (Animal Shapes)" and no temp HP. A dismissed prompt gives no temp HP but adds the row. The long rest removes both rows.
*Covers:* `onuse` (yes, no, dismissed); Animal Shapes (effect) `onadd`, `onremove`, `bonusaction.list`, `longrest.end`.

### Animate Dead
*Prereq:* Level 7 Wizard.
1. Cast at 3rd → Animate new Undead.
2. Take Turn → Bonus Action; Edit the row: enter 3; Edit again and dismiss.
3. Cast at 3rd → Reassert control. Cast at 4th and dismiss the menu.
4. Long rest.

*Expected:* alert "Up to 1 Undead, each from a different corpse or pile of bones"; an "Animate Dead" row showing "Undead 1". Bonus Action lists "Command Undead" (detail "within 60 ft"), which only spends the Bonus Action. Edit sets the count to 3; dismissing keeps it. Reassert says "Up to 4"; at 4th a dismissed menu says "Up to 3" (as new); the rows stack to "Animate Dead x3". The long rest removes only the oldest (see issues).
*Covers:* `onuse` (new, reassert, dismissed, upcast); Animate Dead (effect) `onadd`, `onedit`, `viewdef`, `bonusaction.list`, `longrest.end`.

### Animate Objects
*Prereq:* Level 11 Wizard.
1. Cast at 5th.
2. Take Turn → Bonus Action.
3. Trigger the row → Medium or smaller; Hit. Trigger → Large; Hit. Trigger → Huge; Hit. Trigger and dismiss.
4. Cast at 6th; Trigger each size again.

*Expected:* alert "Up to (mod) objects (Large counts as 2, Huge as 3)"; an "Animate Objects" row. Bonus Action lists "Command objects" (detail "within 500 ft"). Each Trigger is a "Slam" melee spell attack: 1d4 + 3 Force, 2d6 + 3 + mod, 2d12 + 3 + mod; dismissing does nothing. At 6th: 2d4, 3d6, 3d12.
*Covers:* `onuse`; Animate Objects (effect) `onadd`, `bonusaction.list`, `onuse` (each size, dismissed, upcast).

### Antimagic Field
*Prereq:* Level 15 Wizard.
1. Cast. Cast Fire Bolt; Cancel.
2. Remove the Concentration row.

*Expected:* Concentration, an "Antimagic Field" row and Can't Cast; Fire Bolt asks "Can't cast spells". Removing Concentration removes all three.
*Covers:* `onuse`; Antimagic Field (effect) `onadd`.

### Antipathy/Sympathy
*Prereq:* Level 15 Wizard.
1. Cast; pick Sympathy. Trigger the row.
2. Long rest; cast again; dismiss the menu.
3. Long rest. Add Effect → Antipathy/Sympathy → Antipathy; Trigger it.

*Expected:* an "Antipathy/Sympathy (Sympathy)" row (no Concentration); Trigger alerts "Antipathy/Sympathy: WIS save DC (DC)". The dismissed menu adds a plain "Antipathy/Sympathy" row beside it. Both survive the long rest. The hand-added row's Trigger shows your own DC.
*Covers:* `onuse` (pick, dismissed); Antipathy/Sympathy (effect) `onadd`, `onuse`.

### Arcane Eye
*Prereq:* Level 7 Wizard.
1. Cast. Take Turn → Bonus Action → "Arcane Eye: move". Remove the Concentration row.

*Expected:* an "Arcane Eye" row; the entry (detail "up to 30 ft") only spends the Bonus Action. Removing Concentration removes the row.
*Covers:* `onuse`; Arcane Eye (effect) `bonusaction.list`.

### Arcane Gate
*Prereq:* Level 11 Wizard.
1. Cast. Take Turn → Bonus Action → "Arcane Gate: turn portals".

*Expected:* an "Arcane Gate" row under Concentration; the entry only spends the Bonus Action.
*Covers:* `onuse`; Arcane Gate (effect) `bonusaction.list`.

### Arcane Hand
*Prereq:* Level 11 Wizard.
1. Cast at 5th → Clenched Fist; Hit.
2. Begin Combat; Take Turn → Bonus Action → "Hand: move and act" → Forceful Hand. End Turn; repeat with Grasping Hand, Interposing Hand, Crush, and dismissing the menu.
3. Cast at 6th → Grasping Hand; then the Bonus Action → Clenched Fist; Crush.
4. Long rest; cast at 5th → Forceful Hand; recast at 5th → Interposing Hand.

*Expected:* an "Arcane Hand" row each cast. Clenched Fist: melee spell attack, 5d8 Force (7d8 at 6th). Forceful: "STR save DC (DC), or pushed up to (5 × mod + 5) ft". Grasping: "DEX save DC (DC), or Grappled (escape DC (DC))". Interposing: "You have Half Cover against attacks and effects from or through its space". Crush: 4d6 + mod Bludgeoning (6d6 + mod at 6th). A dismissed menu does nothing but leaves the row.
*Covers:* `onuse` (all four options, dismissed, upcast); Arcane Hand (effect) `onadd`, `bonusaction.list` (all five options, dismissed).

### Arcane Sword
*Prereq:* Level 13 Wizard.
1. Combat → Attack → Arcane Sword; confirm "Requires a miniature sword worth 250+ GP"; Hit.
2. Take Turn → Bonus Action → "Arcane Sword: attack"; Hit.

*Expected:* the attack list offers Arcane Sword; a melee spell attack, 4d12 + mod Force on a hit; an "Arcane Sword" row. The Bonus Action entry (detail "move 30 ft") repeats the same attack.
*Covers:* `attack.list`, `onuse`; Arcane Sword (effect) `onadd`, `bonusaction.list`.

### Arcane Vigor
*Prereq:* Level 5 Wizard below max HP, 5 Hit Dice left.
1. Cast at 2nd; prompt "Arcane Vigor: Hit Point Dice to roll": enter 2; answer the heal.
2. Cast at 3rd; dismiss the prompt.
3. Stat page: Edit NumHitDie to 0. Cast; Cancel. Cast; Cast anyway.

*Expected:* the prompt allows 1–2 (1–3 at 3rd); the heal roll is 2d6 + mod and heals you; NumHitDie drops by 2. Dismissed: nothing healed or spent (the slot is). With no Hit Dice the gate asks "Arcane Vigor: you have no Hit Point Dice to spend. Cast anyway?"; Cancel spends nothing; casting alerts "Arcane Vigor: no Hit Point Dice to spend".
*Covers:* `cast.before` (both answers), `onuse` (roll, dismissed, no dice, upcast).

### Armor of Agathys
*Prereq:* Level 3 Wizard.
1. Cast at 1st.
2. Health → Take Damage 3 → "A melee attack". Take Damage 4 → "A ranged attack".
3. Cast at 2nd. Edit the row: cast level 3. Take Damage 2 → melee. Short rest.

*Expected:* Temp HP 5 and an "Armor of Agathys" row. The melee hit alerts "Armor of Agathys: the attacker takes 5 Cold damage" (Temp HP 2); the ranged hit doesn't alert, empties the temp HP (HP −2) and removes the row. At 2nd: Temp HP 10; after the Edit the alert says 15 Cold. The short rest removes the row.
*Covers:* `onuse`; Armor of Agathys (effect) `onadd`, `onedit`, `damage.after` (melee, other, temp HP gone), `shortrest.end`, `longrest.end`.

### Arms of Hadar
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* alert "STR save DC (DC); half damage on a success. On a failure, no Reactions until the start of its next turn"; 2d6 Necrotic, then 3d6.
*Covers:* `onuse`.

### Astral Projection
*Prereq:* Level 17 Wizard at full HP.
1. Cast (1-hour casting); confirm the "Requires for each of the spell's targets…" component.
2. Take Damage 5. Then Take Damage more than your HP.
3. Long rest; cast again; Take Turn → Action → "Dismiss Astral Projection".

*Expected:* an "Astral Projection" row showing "Body HP" = your HP at cast. Damage lowers HP but not Body HP. Lethal damage leaves you at 1 HP instead, the row goes, and an alert reads "Back in your body, which had (Body HP) Hit Points: set your HP in the Health menu". Dismissing shows the same alert. (The long component text is cut short by the confirm's 80-character buffer.)
*Covers:* `onuse`; Astral Projection (effect) `onadd`, `viewdef`, `action.list`, `damage.zero`, `onremove`.

### Augury
*Prereq:* Level 3 Wizard.
1. Cast as a Ritual; confirm "Requires specially marked sticks…".
2. Cast it four more times. Long rest; cast once.

*Expected:* the first cast always alerts "Augury: the DM gives an omen (Weal, Woe, Weal and woe, or Indifference)". Each later cast before a long rest risks "Augury: no answer (cast again since your last Long Rest)": 25%, 50%, 75%, and the fifth always. After the long rest the first cast answers again. The spell has no Edit entry, so `onedit` can't be reached (see issues).
*Covers:* `onuse` (answer, no answer), `longrest.end`; `onedit` unreachable.

### Aura of Life
*Prereq:* Level 7 Wizard.
1. Cast. Take Damage 10 → Necrotic.
2. Remove the Concentration row. Add Effect → Aura of Life (an ally's aura).
3. Begin Combat. Take Damage equal to your HP; Exit the death-save screen. Take Turn.
4. End Turn; Take Turn.

*Expected:* Concentration, an "Aura of Life" row and Resistance (Necrotic); the damage type is asked and 10 Necrotic becomes 5. (At 0 HP your own cast's Concentration ends, so the 0-HP rule is tested on the hand-added row.) Take Turn at 0 HP: HP 1 and no death save. At HP above 0, turn start changes nothing.
*Covers:* `onuse`; Aura of Life (effect) `onadd`, `turn.start` (0 HP, above 0).

### Aura of Purity
*Prereq:* Level 7 Wizard.
1. Cast. Dice Check → Save → CON; answer Poisoned.
2. Save → WIS; answer No condition. Dice Check → Check → Insight.
3. Take Damage 10 → Poison.

*Expected:* Concentration, an "Aura of Purity" row, Resistance (Poison). The save asks "Does the save impose or end..." once; Poisoned brings Advantage, No condition doesn't; the check asks nothing. Poison damage is halved.
*Covers:* `onuse`; Aura of Purity (effect) `onadd`, `roll.before`.

### Aura of Vitality
*Prereq:* Level 5 Wizard below max HP.
1. Cast at 3rd; answer You.
2. Trigger the row; answer Other.
3. Begin Combat; Take Turn → Bonus Action → "Aura of Vitality: heal"; answer You.

*Expected:* each heal asks You/Other/Both and rolls 2d6; You raises HP, Other doesn't. An "Aura of Vitality" row. The Bonus Action entry (detail "2d6") does the same heal and marks the Bonus Action used (see issues).
*Covers:* `onuse`; Aura of Vitality (effect) `onadd`, `onuse`, `bonusaction.list`.

### Awaken
*Prereq:* Level 9 Wizard.
1. Cast (8-hour casting).

*Expected:* confirm "Requires an agate worth 1,000+ GP, which the spell consumes"; then alert "The target is Charmed by you for 30 days, or until you or your allies damage it". No row.
*Covers:* `onuse`.

## B

### Bane
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.
2. Remove Concentration. Add Effect → Bane twice.
3. Dice Check → Save → DEX. Combat → Attack → Fire Bolt. Dice Check → Check → Arcana.

*Expected:* alerts "Up to 3 creatures: CHA save DC (DC). On a failure they subtract 1d4 from attack rolls and saves", then "Up to 4"; only a Concentration row. With Bane x2 on you, the save and the attack each get one −1d4 group; the check gets none.
*Covers:* `onuse`; Bane (effect) `roll.before`.

### Banishing Smite
*Prereq:* Level 11 Wizard with the Quarterstaff.
1. Combat → Attack → Quarterstaff; Hit. On the damage roll pick "Banishing Smite"; cast at 5th.
2. Attack with Fire Bolt; Hit. Attack with Unarmed Strike; Hit.
3. Spells → Banishing Smite → Cast.

*Expected:* the melee weapon's damage roll offers "Banishing Smite"; casting alerts "At 50 HP or fewer after this attack, the target makes a CHA save DC (DC) or is banished (Incapacitated) until the spell ends" and adds a 5d10 Force group to the open roll; the offer is gone. Fire Bolt's damage doesn't offer it; Unarmed Strike's does. Cast outright: the alert, then its own 5d10 Force roll. Each cast leaves a Concentration row.
*Covers:* `roll.actions` (melee weapon, unarmed, ranged spell, applied), `onuse` (in a damage roll, alone).

### Banishment
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* "Up to 1 creatures: CHA save DC (DC), or banished to a demiplane (Incapacitated) while the spell lasts", then "Up to 2"; a Concentration row.
*Covers:* `onuse`.

### Barkskin
*Prereq:* Level 5 Wizard (AC 11).
1. Cast; answer You. Short rest.
2. Cast; answer Other. Short rest.
3. Cast on Mage Armor (AC 14); answer You; Remove the Barkskin row.

*Expected:* You: AC 17 and a "Barkskin" row; the short rest removes it and AC is 11. Other: a "Spell (Barkskin)" row, AC unchanged, gone at the short rest. With Mage Armor AC goes 14 → 17 → 14.
*Covers:* `onuse` (you, other); Barkskin (effect) `onadd`, `onremove`, `shortrest.end`, `longrest.end`.

### Beacon of Hope
*Prereq:* Level 5 Wizard below max HP; Add Item → Potion of Healing x2.
1. Cast; answer Yes.
2. Dice Check → Save → WIS; Save → DEX.
3. Use a potion; answer You. Use the other; answer Other.
4. Take Damage equal to your HP; roll a death save.
5. Cast; answer No.

*Expected:* a "Beacon of Hope" row. The WIS save and the death save have Advantage, the DEX save doesn't. The You heal's dice land at their maximum (10); the Other heal rolls normally. No: a "Spell (Beacon of Hope)" row, no Advantage.
*Covers:* `onuse` (yes, no); Beacon of Hope (effect) `roll.before`, `roll.after`.

### Befuddlement
*Prereq:* Level 15 Wizard.
1. Cast.

*Expected:* alert "INT save DC (DC); half damage only on a success"; 10d12 Psychic.
*Covers:* `onuse`.

### Bestow Curse
*Prereq:* Level 9 Wizard, concentrating on Detect Magic.
1. Cast at 3rd (confirm the break); answer Cursed; pick Necrotic.
2. Combat → Attack → Fire Bolt; Hit; on the damage roll pick "Bestow Curse".
3. Cast at 3rd; answer Saved.
4. Cast Detect Magic; cast Bestow Curse at 5th; Cursed; dismiss the menu. Long rest.
5. Add Effect → Cursed → WIS. Save → WIS; Check → Insight; Save → INT.
6. Add Effect → Cursed → Attacks. Attack with Fire Bolt; before rolling, pick "Cursed: vs the caster".
7. Add Effect → Cursed → Dodge; on its "Caster's DC" row enter 14. Begin Combat; Take Turn.
8. Add Effect → Cursed → Necrotic; Trigger it. Trigger the WIS row.

*Expected:* the confirm reads "WIS save DC (DC). Is the target cursed?". Step 1: Concentration and a "Bestow Curse (Necrotic)" row; its offer (detail "cursed target") adds 1d8 Necrotic once. Saved ends the Concentration and adds no row. At 5th there is no break confirm, no Concentration, and the row is "Bestow Curse (STR)"; the long rest removes it. Cursed (WIS): Disadvantage on the WIS save and Insight, not on INT. Attacks: the offer shows only before the d20 rolls and sets Disadvantage. Dodge: its row shows "DC 14"; turn start rolls a WIS save "Cursed" vs 14, a failure alerts "Cursed: take the Dodge action this turn". Necrotic: Trigger rolls 1d8 "Cursed: extra Necrotic" and you take that much; the WIS row's Trigger does nothing.
*Covers:* `cast.before` (level 3, 5+), `onuse` (cursed, saved, dismissed); Bestow Curse (effect) `onadd`, `longrest.end`, `roll.actions`; Cursed `setup`, `roll.before`, `roll.actions`, `turn.start`, `onuse`.

### Black Tentacles
*Prereq:* Level 7 Wizard.
1. Cast. Trigger the row.

*Expected:* alert "Each creature in the 20-ft square: STR save DC (DC), or 3d6 Bludgeoning and Restrained. Escape: an action, STR (Athletics) vs DC (DC)"; 3d6 Bludgeoning; a "Black Tentacles" row. Trigger: "STR save DC (DC), or 3d6 Bludgeoning and Restrained" and 3d6 Bludgeoning.
*Covers:* `onuse`; Black Tentacles (effect) `onadd`, `onuse`.

### Blade Barrier
*Prereq:* Level 11 Wizard.
1. Cast. Trigger the row.

*Expected:* alert "DEX save DC (DC); half damage on a success" and 6d10 Force, both on the cast and on each Trigger; a "Blade Barrier" row.
*Covers:* `onuse`; Blade Barrier (effect) `onadd`, `onuse`.

### Blade Ward
*Prereq:* Fresh Wizard.
1. Cast. Trigger the row.

*Expected:* Concentration and a "Blade Ward" row; Trigger opens a 1d4 roll titled "Blade Ward: the attacker subtracts this". No slot spent.
*Covers:* `onuse`; Blade Ward (effect) `onuse`.

### Bless
*Prereq:* Fresh Wizard.
1. Cast; confirm "Requires a Holy Symbol worth 5+ GP"; answer Yes.
2. Dice Check → Save → CON; Combat → Attack → Fire Bolt; Dice Check → Check → Arcana.
3. Add Effect → Bless; roll a save.
4. Cast again; answer No.

*Expected:* the confirm reads "Bless up to 3 creatures. Are you one of them?"; Yes adds a "Bless" row. The save and attack get +1d4, the check doesn't. With Bless x2 still one +1d4. No: "Spell (Bless)" and no dice.
*Covers:* `onuse` (yes, no); Bless (effect) `roll.before`.

### Blight
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* "CON save DC (DC); half damage on a success. A Plant fails automatically"; 8d8 Necrotic, then 9d8.
*Covers:* `onuse`.

### Blinding Smite
*Prereq:* Level 7 Wizard with the Quarterstaff.
1. Attack with the Quarterstaff; Hit; pick "Blinding Smite" on the damage roll; cast at 3rd. Next attack: cast at 4th.
2. Attack with Fire Bolt; Hit.
3. Spells → Blinding Smite → Cast at 3rd.

*Expected:* alert "Target Blinded; CON save DC (DC) at the end of each of its turns ends it", then a 3d8 Radiant group in the open roll (4d8 at 4th); the offer goes once used. No offer on Fire Bolt. Cast outright: its own 3d8 Radiant roll. Concentration each time.
*Covers:* `roll.actions`, `onuse` (in a damage roll, alone, upcast).

### Blindness/Deafness
*Prereq:* Level 5 Wizard.
1. Cast at 2nd → Not you. Cast at 3rd → You: Deafened.
2. Begin Combat; Take Turn; End Turn (repeat until the save succeeds).
3. Add Effect → Blindness/Deafness → Blinded; Caster's DC 12. End Combat.

*Expected:* alerts "Blindness/Deafness: 1 creature(s), CON save DC (DC) or Blinded or Deafened; each repeats it at the end of its turns" (2 at 3rd). Not you: a "Spell (Blindness/Deafness)" row. You: Deafened: a "Blindness/Deafness (Deafened)" row with Deafened; its DC is yours (a Caster's DC row, if shown, reads it). Each End Turn rolls a CON save "Blindness/Deafness"; a success removes the row and Deafened. Hand-added: the row shows "DC 12" and adds Blinded. End Combat asks "Remove Blindness/Deafness?": Remove ends it, Keep keeps it.
*Covers:* `onuse` (not you, you); Blindness/Deafness (effect) `setup`, `onadd` (cast, by hand), `turn.end`, `combat.end`.

### Blink
*Prereq:* Level 5 Wizard.
1. Cast. Begin Combat; Take Turn; End Turn. Repeat until the d6 lands 4–6, then Take Turn.
2. End Combat; Keep. End Combat again (after Begin Combat); Remove.

*Expected:* a "Blink" row, no Concentration. Each End Turn rolls 1d6 "Blink"; 4–6 alerts "Blink: Ethereal until your next turn", and the next Take Turn alerts "Blink: return within 10 ft of where you left"; 1–3 says nothing. End Combat asks "Remove Blink?".
*Covers:* `onuse`; Blink (effect) `turn.end`, `turn.start`, `combat.end`.

### Bubbling Cauldron
*Prereq:* Level 11 Wizard.
1. Cast; confirm "Requires a gilded ladle worth 500+ GP"; pick Potion of Healing.
2. Trigger → You. Trigger → Ally.
3. Begin Combat; Take Turn → Bonus Action → "Bubbling Cauldron: take a potion"; repeat until it's empty.
4. Long rest; cast again; dismiss the menu; Trigger; short rest.

*Expected:* a "Bubbling Cauldron (Potion of Healing)" row with (mod, at least 1) pips. You adds a Potion of Healing to Items; Ally adds nothing; each spends a pip. The last one alerts "That was the last potion: the cauldron disappears" and the row goes. Dismissed: the plain row; Trigger asks nothing and spends a pip. The short rest removes it.
*Covers:* `onuse` (pick, dismissed); Bubbling Cauldron (effect) `state` pool, `onadd`, `onuse` (you, ally, other potion, last), `bonusaction.list`, `shortrest.end`, `longrest.end`.

### Burning Hands
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "DEX save DC (DC); half damage on a success"; 3d6 Fire, then 4d6.
*Covers:* `onuse`.

## C

### Call Lightning
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; "Outdoors in a storm? (+1d10 damage)" → No. Trigger the row.
2. Begin Combat; Take Turn → Action → "Call Lightning: bolt".
3. Cast at 4th; Yes. Trigger.

*Expected:* each bolt alerts "DEX save DC (DC); half damage on a success". No: 3d10 Lightning and a "Call Lightning" row whose Trigger and Action entry roll 3d10. Yes at 4th: 5d10, a "Call Lightning (Storm)" row, Trigger 5d10.
*Covers:* `onuse` (storm, no storm, upcast); Call Lightning (effect) `onadd`, `onuse`, `action.list`.

### Calm Emotions
*Prereq:* Level 3 Wizard.
1. Cast.

*Expected:* "Calm Emotions: each Humanoid in the Sphere makes a CHA save DC (DC)"; a Concentration row only.
*Covers:* `onuse`.

### Chain Lightning
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th.

*Expected:* "Up to 4 targets, DEX save DC (DC); half damage on a success", then "Up to 5"; 10d8 Lightning each time.
*Covers:* `onuse`.

### Charm Monster
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th. Short rest.

*Expected:* "Up to 1 creatures: WIS save DC (DC) (Advantage if you or your allies are fighting it), or Charmed until you or your allies damage it", then "Up to 2"; "Spell (Charm Monster)" rows, gone at the short rest.
*Covers:* `onuse`.

### Charm Person
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "Up to 1 Humanoids: WIS save DC (DC) (Advantage…), or Charmed until you or your allies damage it", then "Up to 2"; a "Spell (Charm Person)" row each.
*Covers:* `onuse`.

### Chill Touch
*Prereq:* Fresh Wizard.
1. Combat → Attack → Chill Touch; Hit. Again; Miss.

*Expected:* a melee spell attack at +5; a hit rolls 1d10 Necrotic, then alerts "Chill Touch: the target can't regain Hit Points until the end of your next turn"; a miss shows nothing. At level 5, 2d10.
*Covers:* `attack.list`, `onuse` (hit, miss).

### Chromatic Orb
*Prereq:* Level 3 Wizard.
1. Combat → Attack → Chromatic Orb; cast at 1st; confirm "Requires a diamond worth 50+ GP"; pick Fire; Hit.
2. On the damage roll, type the d8s 4, 4, 2.
3. Leap; Hit; type a pair again.
4. Cast at 2nd; Cold; Hit with a pair; Leap; Hit with a pair; Leap; Hit with a pair.
5. Cast once more and dismiss the type menu.

*Expected:* 3d8 Fire. A pair asks "Matching d8s: the orb leaps to a creature within 30 ft it hasn't targeted. Attack it?" (Leap/Stop); Leap opens a new attack and 3d8. At 1st the second pair doesn't ask again. At 2nd: 4d8 Cold and two leaps, the third pair doesn't ask. No pair, a miss or Stop ends the cast. A dismissed type menu ends it (slot spent).
*Covers:* `attack.list`, `state`, `onuse` (leap loop, leaps left, stop, miss, dismissed), `roll.after`.

### Circle of Death
*Prereq:* Level 13 Wizard.
1. Cast at 6th; then at 7th.

*Expected:* confirm "Requires the powder of a crushed black pearl worth 500+ GP"; "CON save DC (DC); half damage on a success"; 8d8 Necrotic, then 10d8.
*Covers:* `onuse`.

### Circle of Power
*Prereq:* Level 9 Wizard.
1. Cast.
2. Dice Check → Save → DEX → "A spell". Take Damage 10 → None.
3. Save → "Nothing magical". Take Damage 4 (answer the Concentration save's question "Nothing magical").
4. Save → "Other magic". Take Damage 6 → Take it (Concentration save as above).
5. Save → "A spell". Begin Combat; Take Turn; Take Damage 3.

*Expected:* a "Circle of Power" row. Magical saves get Advantage; the nonmagical one doesn't. After a magical save, the next damage asks "Circle of Power: half damage from a save you succeeded on?": None takes 0, Take it takes all. After the nonmagical save, no question. Turn start clears it: step 5's damage asks nothing.
*Covers:* `onuse`; Circle of Power (effect) `state`, `roll.before`, `damage.before` (none, take it, not pending), `turn.start`.

### Clairvoyance
*Prereq:* Level 5 Wizard.
1. Cast at 3rd (10-minute casting); confirm its focus; pick Hearing.
2. Trigger the row. Take Turn → Bonus Action → "Clairvoyance: switch".
3. Cast again; dismiss the menu.

*Expected:* the confirm starts "Requires a focus worth 100+ GP" (cut at 80 characters). A "Clairvoyance (Hearing)" row; Trigger switches it to (Seeing), the Bonus Action back to (Hearing). Dismissed: (Seeing).
*Covers:* `onuse` (pick, dismissed); Clairvoyance (effect) `onuse`, `bonusaction.list`.

### Cloud of Daggers
*Prereq:* Level 5 Wizard.
1. Cast at 2nd. Trigger the row.
2. Take Turn → Action → "Cloud of Daggers: move" → Yes. Repeat → No.
3. Cast at 3rd; Trigger.

*Expected:* 4d4 Slashing at cast and on Trigger; a "Cloud of Daggers" row. Move (detail "Magic action, 30 ft") asks "Did the Cube move into a creature's space?": Yes rolls 4d4, No only spends the Action. At 3rd, 6d4 both times.
*Covers:* `onuse` (upcast); Cloud of Daggers (effect) `onadd`, `onuse`, `action.list` (yes, no).

### Cloudkill
*Prereq:* Level 11 Wizard.
1. Cast at 5th. Trigger the row.
2. Cast at 6th; Trigger.
3. Remove Concentration; Add Effect → Cloudkill; Trigger.

*Expected:* "CON save DC (DC); half damage on a success" each time; 5d8 Poison at cast and Trigger, 6d8 at 6th; the hand-added row rolls 5d8.
*Covers:* `onuse`; Cloudkill (effect) `onadd`, `onuse` (captured level, fallback).

### Color Spray
*Prereq:* Fresh Wizard.
1. Cast.

*Expected:* "CON save DC 13, or Blinded until the end of your next turn"; no row.
*Covers:* `onuse`.

### Command
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "Up to 1 creatures: WIS save DC (DC), or follow the command on its next turn", then "Up to 2".
*Covers:* `onuse`.

### Commune
*Prereq:* Level 9 Wizard.
1. Cast as a Ritual five times. Long rest; cast once.

*Expected:* the first cast always alerts "Commune: ask up to three yes-or-no questions"; later casts risk "Commune: no answer (cast again since your last Long Rest)" at 25%, 50%, 75%, then always. After the long rest it answers again. No Edit entry (see issues).
*Covers:* `onuse`, `longrest.end`; `onedit` unreachable.

### Compelled Duel
*Prereq:* Level 5 Wizard.
1. Cast; Saved.
2. Cast; Failed.
3. Combat → Attack → Fire Bolt: at "Compelled Duel ends if you cast a spell on an enemy other than its target" pick Keep; on the attack roll pick "End Compelled Duel".
4. Cast; Failed. Cast Magic Missile → End.
5. Cast; Failed. Cast Detect Magic.
6. Cast; Failed. Begin Combat; Take Turn; End Turn → Keep; Take Turn; End Turn → End.

*Expected:* the confirm reads "WIS save DC (DC). On a failure, … Did it fail?". Saved leaves no Concentration. Failed: Concentration and a "Compelled Duel" row. The attack offer (detail "attacking another creature") ends it; End after Magic Missile ends it. Detect Magic (Concentration) asks only "Breaks concentration on Compelled Duel". End Turn asks "Compelled Duel ends if you end your turn more than 30 ft from its target".
*Covers:* `onuse` (failed, saved); Compelled Duel (effect) `roll.actions`, `cast.after` (keep, end, concentration spell), `turn.end`.

### Compulsion
*Prereq:* Level 7 Wizard.
1. Cast. Take Turn → Bonus Action → "Compulsion: direction".

*Expected:* "Creatures of your choice: WIS save DC (DC), or Charmed. Each repeats the save after its forced move"; a "Compulsion" row; the entry (detail "Charmed targets") only spends the Bonus Action.
*Covers:* `onuse`; Compulsion (effect) `bonusaction.list`.

### Cone of Cold
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th.

*Expected:* "CON save DC (DC); half damage on a success"; 8d8 Cold, then 9d8.
*Covers:* `onuse`.

### Confusion
*Prereq:* Level 9 Wizard.
1. Cast at 4th; then at 5th.

*Expected:* "Each creature in a 10-ft-radius Sphere: WIS save DC (DC), or confused (see the 1d10 table). …", then "15-ft-radius".
*Covers:* `onuse`.

### Conjure Animals
*Prereq:* Level 7 Wizard.
1. Cast at 3rd. Dice Check → Save → STR → Yes; again → No. Save → DEX.
2. Trigger the row. Cast at 4th; Trigger.

*Expected:* a "Conjure Animals" row. STR saves ask "Within 5 ft of your pack?": Yes gives Advantage, No doesn't; DEX asks nothing. Trigger: "DEX save DC (DC); no damage on a success", 3d10 Slashing (4d10 at 4th).
*Covers:* `onuse`; Conjure Animals (effect) `onadd`, `roll.before`, `onuse`.

### Conjure Barrage
*Prereq:* Level 7 Wizard.
1. Cast at 3rd; then at 4th.

*Expected:* no component confirm (priced in CP); "DEX save DC (DC); half damage on a success"; 5d8 Force, then 6d8.
*Covers:* `onuse`.

### Conjure Celestial
*Prereq:* Level 15 Wizard below max HP.
1. Cast at 7th. Trigger → Healing Light → You. Trigger → Searing Light. Trigger and dismiss.
2. Cast at 8th; Trigger each light.

*Expected:* alert "Trigger the Conjure Celestial row to bathe each creature in the Cylinder in a light"; a row. Healing Light: 4d12 + mod heal (asks the target); Searing Light: "DEX save DC (DC); half damage on a success" and 6d12 Radiant; dismissed: nothing. At 8th: 5d12 + mod and 7d12.
*Covers:* `onuse`; Conjure Celestial (effect) `onadd`, `onuse` (both lights, dismissed, upcast).

### Conjure Elemental
*Prereq:* Level 11 Wizard.
1. Cast at 5th → "Water: Cold". Trigger → Engulf (8d8). Trigger → "Restrained, fails again (4d8)". Trigger and dismiss.
2. Long rest; recast with Air and Earth at 5th, then Fire at 6th, triggering Engulf each time.
3. Recast and dismiss the element menu.

*Expected:* a "Conjure Elemental (Water)" row; each Trigger alerts "DEX save DC (DC); on a failure, damage and Restrained" and rolls 8d8 / 4d8 Cold. Air: Lightning; Earth: Thunder; Fire at 6th: 9d8 Fire. A dismissed element menu leaves only the Concentration row.
*Covers:* `onuse` (each element, dismissed); Conjure Elemental (effect) `onadd`, `onuse` (both options, each type, dismissed, upcast).

### Conjure Fey
*Prereq:* Level 13 Wizard.
1. Cast at 6th; Hit. Take Turn → Bonus Action → "Conjure Fey: attack"; Miss.
2. Cast at 7th; Hit.

*Expected:* a "Conjure Fey" row; a melee spell attack "Conjure Fey": a hit rolls 3d12 + mod Psychic and alerts "Hit: Frightened until your next turn"; a miss doesn't alert. At 7th, 4d12 + mod.
*Covers:* `onuse` (hit, upcast); Conjure Fey (effect) `onadd`, `bonusaction.list` (hit, miss).

### Conjure Minor Elementals
*Prereq:* Level 9 Wizard with the Quarterstaff.
1. Cast at 4th. Attack with the Quarterstaff; Hit; on the damage roll pick "Minor Elementals" → Cold.
2. Attack with Fire Bolt; Hit; pick the offer and dismiss its menu; pick it again → Acid.
3. Cast Magic Missile.
4. Cast at 5th; attack and pick the offer.

*Expected:* a "Conjure Minor Elementals" row. Attack damage rolls offer "Minor Elementals" (detail "target in the aura"); it adds 2d8 of the picked type and goes; a dismissed menu changes nothing and the offer stays. Magic Missile's damage (not an attack) doesn't offer it. At 5th, 3d8.
*Covers:* `onuse`; Conjure Minor Elementals (effect) `onadd`, `roll.actions` (offer, dismissed, applied, upcast).

### Conjure Volley
*Prereq:* Level 9 Wizard.
1. Cast at 5th.

*Expected:* no component confirm; "DEX save DC (DC); half damage on a success"; 8d8 Force.
*Covers:* `onuse`.

### Conjure Woodland Beings
*Prereq:* Level 9 Wizard.
1. Cast at 4th. Trigger the row. Take Turn → Bonus Action → Disengage.
2. Cast at 5th; Trigger.

*Expected:* a row; Trigger: "WIS save DC (DC); half damage on a success" and 5d8 Force (6d8 at 5th). The Bonus Action list has "Disengage" (detail "Woodland Beings"), which only spends it.
*Covers:* `onuse`; Conjure Woodland Beings (effect) `onadd`, `onuse`, `bonusaction.list`.

### Contact Other Plane
*Prereq:* Level 9 Wizard.
1. Cast as a Ritual; pass the INT save (DC 15, "Failure: 6d6 Psychic, Incapacitated").
2. Cast; fail the save (type a 1); roll the damage.
3. Cast; dismiss the save.
4. Long rest.

*Expected:* a pass alerts "Ask up to five questions; the DM answers each in one word" and adds nothing. A failure adds a "Contact Other Plane" row and Incapacitated, then a 6d6 roll "Psychic damage to you" taken as damage. A dismissed save does nothing. The long rest removes the row and Incapacitated.
*Covers:* `onuse` (pass, fail, dismissed); Contact Other Plane (effect) `onadd`, `longrest.end`.

### Contagion
*Prereq:* Level 11 Wizard.
1. Cast at 5th; Saved.
2. Cast at 5th; Failed; pick CON. Long rest. Cast; Failed; dismiss the ability menu.

*Expected:* the confirm reads "CON save DC (DC). Did the target fail?". Saved: nothing. Failed: 11d8 Necrotic, then a "Contagion (CON)" row; a dismissed menu adds no row. The row survives the long rest (7 days).
*Covers:* `onuse` (saved, failed, dismissed); Contagion (effect) variants.

### Contingency
*Prereq:* Level 11 Wizard (Magic Missile and Shield prepared, Burning Hands not).
1. Cast at 6th; dismiss the "Contingent spell (level 5 or lower, an Action to cast)" picker.
2. Cast at 6th; pick Magic Missile; confirm the statuette; pick 2nd for Magic Missile.
3. Trigger the row → Cancel; Trigger → Trigger.
4. Long rest; cast at 6th; pick Magic Missile; dismiss its slot menu.
5. Add Effect → Contingency; Trigger it.

*Expected:* the picker lists the prepared Action spells of level 5 or lower you can cast now, cantrips included (Magic Missile, Mage Armor, Fire Bolt…), not Shield (a Reaction) nor Burning Hands (unprepared). An empty pick cancels with no slot spent. Step 2 spends a 6th and a 2nd and adds "Contingency (Magic Missile)". "Magic Missile takes effect on you now?": Cancel keeps it; Trigger resolves four darts with no slot, and the row goes. Step 4 alerts "The contingent spell wasn't paid for" (the 6th is spent, no row). The hand-added row alerts "No contingent spell is stored".
*Covers:* `cast.before` (pick, empty), `onuse` (stored, not paid); Contingency (effect) `onadd`, `onuse` (none stored, cancel, trigger).

### Control Water
*Prereq:* Level 9 Wizard.
1. Cast at 4th → Whirlpool. Trigger the row.
2. Take Turn → Action → "Control Water: effect" → Flood; again → Flood; again, dismiss.
3. Cast again; dismiss the menu.

*Expected:* a "Control Water (Whirlpool)" row; Trigger alerts "Whirlpool: STR save DC (DC), half damage on a success. Swimming away takes an action and STR (Athletics) vs DC (DC)" and rolls 2d8 Bludgeoning. The entry (detail "Magic action") turns the row to (Flood); Flood again and a dismissal change nothing, with no alert. A dismissed cast menu adds a plain row.
*Covers:* `onuse` (pick, dismissed); Control Water (effect) `onadd`, `action.list` (change, same, dismissed), `onuse`.

### Control Weather
*Prereq:* Level 15 Wizard.
1. Cast; at "Control Weather: you must be outdoors. Cast anyway?" pick Cancel.
2. Cast; Cast. Trigger the row.

*Expected:* Cancel spends nothing. Casting adds Concentration and a "Control Weather" row, alerts "Change precipitation, temperature or wind by one stage" and rolls 1d4 "Control Weather: tens of minutes until it takes effect"; Trigger repeats both.
*Covers:* `cast.before` (both answers), `onuse`; Control Weather (effect) `onuse`.

### Cordon of Arrows
*Prereq:* Level 5 Wizard.
1. Cast at 2nd. Trigger the row.
2. Edit: enter 1. Trigger.
3. Cast at 3rd. Long rest.

*Expected:* a "Cordon of Arrows" row showing 4. Trigger alerts "DEX save DC (DC); 2d4 Piercing on a failure", rolls 2d4 Piercing and drops it to 3. At 1, the Trigger's roll removes the row. At 3rd it shows 6. The long rest removes it.
*Covers:* `onuse`; Cordon of Arrows (effect) `onadd`, `viewdef`, `onuse` (count down, last), `onedit`, `longrest.end`.

### Counterspell
*Prereq:* Level 5 Wizard; Can't Speak added.
1. Begin Combat; React → Magic → Counterspell.

*Expected:* no Can't Speak confirm (Somatic only); alert "CON save DC (DC); on a failure the spell dissipates and its slot isn't expended"; a 3rd-level slot and the reaction are spent.
*Covers:* `onuse`.

### Create or Destroy Water
*Prereq:* Level 3 Wizard.
1. Cast at 1st; then at 2nd.

*Expected:* "Create or destroy up to 10 gallons of water, or rain or clear fog in a 30-foot Cube", then 20 gallons and 35-foot.
*Covers:* `onuse`.

### Create Undead
*Prereq:* Level 13 Wizard.
1. Cast at 6th; at "You can cast this only at night. Is it night?" pick Cancel.
2. Cast at 6th; Cast; confirm the onyx. Take Turn → Bonus Action.
3. Cast at 7th. Long rest.

*Expected:* Cancel spends nothing. Then "Requires one 150+ GP black onyx stone for each corpse", and "Animate, or reassert control over, up to 3 Ghouls for 24 hours"; a "Create Undead" row; the Bonus Action list has "Create Undead: command". At 7th, "up to 4 Ghouls". The long rest removes the row.
*Covers:* `cast.before` (both answers), `onuse` (6th, 7th); Create Undead (effect) `bonusaction.list`, `longrest.end`.

### Creation
*Prereq:* Level 11 Wizard.
1. Cast at 5th; then at 6th. Long rest.

*Expected:* "An object up to a 5-foot Cube", then 10-foot; "Spell (Creation)" rows that survive the long rest (Special duration: removed by hand).
*Covers:* `onuse`.

### Crown of Madness
*Prereq:* Level 3 Wizard.
1. Begin Combat; Take Turn; cast Crown of Madness; open the Action list; End Turn.
2. Take Turn; End Turn → Keep.
3. Take Turn → Action → "Crown of Madness: maintain"; End Turn.
4. Take Turn; End Turn → End.

*Expected:* alert "Crown of Madness: WIS save DC (DC) or Charmed (non-Humanoids succeed); …"; a row. On the casting turn the entry is dimmed and End Turn asks nothing. On later turns it's enabled (detail "Magic action"); without it End Turn asks "Crown of Madness: you didn't take the Magic action. End the spell?"; Keep keeps, End removes Concentration and the row; after taking it, no question.
*Covers:* `onuse`; Crown of Madness (effect) `state`, `turn.start`, `action.list`, `turn.end` (keep, end, maintained).

### Crusader's Mantle
*Prereq:* Level 5 Wizard with the Quarterstaff.
1. Cast. Attack with the Quarterstaff, Unarmed Strike and Fire Bolt; Hit each.

*Expected:* a "Crusader's Mantle" row; the Quarterstaff and Unarmed Strike damage rolls include a 1d4 Radiant group; Fire Bolt's doesn't.
*Covers:* `onuse`; Crusader's Mantle (effect) `roll.before`.

### Cure Wounds
*Prereq:* Level 3 Wizard below max HP.
1. Cast at 1st → You. Cast at 2nd → Other.

*Expected:* 2d8 + mod, healing you (never past max); at 2nd 4d8 + mod, no HP change for Other.
*Covers:* `onuse`.

## D

### Dancing Lights
*Prereq:* Fresh Wizard.
1. Cast. Take Turn → Bonus Action → "Move Dancing Lights".

*Expected:* Concentration and a "Dancing Lights" row, no slot spent; the entry alerts "Move the lights up to 60 ft; each stays within 20 ft of another and within 120 ft of you".
*Covers:* `onuse`; Dancing Lights (effect) `bonusaction.list`.

## Data-only cards

| Card | Check |
|---|---|
| Contagion (effect) | Add Effect → Contagion offers STR to CHA, and the row reads "Contagion (CON)" (also reached from the spell above). |

## Suspected card issues

- **Augury, Commune** (`onedit: … "casts" ^SetState`): unreachable. Spells have no Edit entry (the spellbook menu is Cast / Prepare / Forget; `RunInstanceEdit` is only wired for features, effects and items), so the casts-since-long-rest counter can't be corrected, even though the guide's §C.2 lists `onedit` for all kinds.
- **Animate Dead (effect)** (`policy: many` with `longrest.end: ^RemoveSelf`): only the oldest instance of a group reacts, so after two casts a long rest removes one and the other survives a second day. The stacked row ("Animate Dead x2") also shows only the oldest's Undead count. The guide's group idiom (`"Animate Dead" ^HasEffect "Animate Dead" ^RemoveEffect`) or `policy: unique` with the count added up would fit.
- **Bestow Curse (effect)** (`longrest.end: "lvl" ^GetState 9 < [ ^RemoveSelf ] ?`, `policy: many`): the same one-reactor problem for two curses of the same variant. Worse, an older 9th-level row (kept) is the reactor, so a newer 5th–8th-level row of that variant is never removed at a long rest.
- **Aura of Vitality (effect)** (`bonusaction.list: { { "Aura of Vitality: heal" [ ^UseSelf ] … } }`): the 2024 text heals "when you create the aura and at the start of each of your turns", which takes no action. The Bonus Action list spends your Bonus Action. A `turn.start` confirm or an Action-free offer would match the rules.
- **Animal Messenger** (flags `VSRE`, `duration: 24 hr`): the alert computes 72+ hours when upcast, but the generic Spell row follows the card's "24 hr" and goes at the next long rest.
- **Blindness/Deafness (effect)** (`turn.end: "CON" "dc" ^GetState … ^SaveRoll 1 = …`) and **Cursed** (`turn.start: "WIS" "dc" ^GetState "Cursed" ^SaveRoll 0 = …`): when the Caster's DC row is left unset (hand-added and dismissed), dc is 0 and `^SaveRoll` returns an unjudged total. Blindness/Deafness then ends only on a total of exactly 1, and Cursed never alerts.
- **Circle of Power (effect)** (`roll.before: … "Advantage" ^SetFlag 1 "pending" ^SetState`): every magical save sets `pending`, including failed saves, saves with no damage, and the Concentration save that follows each hit. Out of combat nothing clears it (`turn.start` only fires in Take Turn), so the next unrelated damage asks "half damage from a save you succeeded on?".
