# Card tests: effects and items

Fixtures and paths are those of `../Testing.md`. Numbers assume the Fresh Wizard's
scores (STR 8, DEX 12, CON 14, INT 17; PB 2; Speed 30; 8 HP; spell save DC 13,
spell attack +5), so an item's "8 + DEX + PB" save DC is 11. The Fresh Wizard
carries two Daggers, two Quarterstaffs, two Books and 10 Oil (Wizard and Sage
equipment A, Scholar's Pack). Add Item offers to pay an item's price or take it
free: take it free. Effects are added from the Effects page (Start → Add Effect)
unless a step says otherwise; a row's menu holds Trigger (its `onuse`), Edit and
Remove.

Each *Expected* is what the card's rules text (or the 2024 rule it refers to)
requires, as the app should show it. Where the code does otherwise, the difference is
listed in the last section.

## Effects

### Blinded
*Prereq:* Fresh Wizard; Blinded added.
1. Combat → Attack → Dagger.
2. Dice Check → Check → Perception; answer Sight; pick Fail. Repeat; pick Roll anyway.
3. Check → Perception again; answer Hearing.
4. Combat → Begin Combat (Initiative). Dice Check → Save → DEX.

*Expected:* your attack rolls have Disadvantage (two d20s, lower kept). A check that
requires sight fails automatically: Perception asks "Does the check rely on..." once,
and Sight (or Both) brings "Blinded: checks that require sight fail automatically";
Fail closes the roll as failed with no dice rolled, Roll anyway (the table's call)
rolls normally. A hearing check, Initiative and saves are unaffected. Advantage on
attacks against you is the attacker's roll (row text only).
*Covers:* `roll.before` (attack branch, non-check exit, Initiative exit, ReliesOn ask,
both Confirm answers).

### Burning
*Prereq:* Fresh Wizard; Burning added (Other); Resistance (Fire) added.
1. Combat → Begin Combat; Take Turn.
2. End Turn; Take Turn; dismiss the roll.
3. Action → "Put out the fire".

*Expected:* at the start of each of your turns you take 1d4 Fire damage: a
"Burning: 1d4 Fire" roll whose total is taken as Fire damage (no type question),
halved by the Resistance (a 1 becomes 0). Dismissing deals nothing. Putting it out
takes an action: the Action list offers "Put out the fire" (detail "drop Prone"),
which ends Burning and leaves you Prone (the Prone row stays). Dousing or
submerging is the table's: remove the row by hand.
*Covers:* `turn.start` (roll, dismissed branch, typed `^Damage`), `action.list`.

### Can't Move
*Prereq:* Fresh Wizard.
1. Add Can't Move twice. Check the stat page's Speed.
2. Remove one; then the other.

*Expected:* "Can't Move ×2"; Speed 0 for as long as anything imposes it: with one
left Speed is still 0; with none it's 30 again.
*Covers:* `onadd`, `onremove` (the `CantWalk` counter).

### Charmed
*Prereq:* Fresh Wizard; Charmed added.
1. Combat → Attack → Dagger; answer Charmer.
2. Attack → Dagger again; answer Other.
3. Dice Check → Check → Persuasion.
4. Cast Magic Missile.

*Expected:* you can't attack the charmer: each attack first asks "Charmed: is the
target your charmer? You can't attack it"; Charmer cancels the roll (no dialog),
Other opens a normal attack. Your own checks are unaffected (the charmer's social
Advantage is its roll). You also can't target the charmer with damaging abilities or
magical effects, so a damaging spell should remind you of that before it resolves.
*Covers:* `roll.before` (non-attack exit, both answers, `^Prevent`).

### Concentration
*Prereq:* Fresh Wizard; cast Detect Magic (a "Concentration (Detect Magic)" row).
1. Health → Take Damage 4; roll the CON save and pass.
2. Use an Antitoxin (Add Item) so a save would ask its condition; Take Damage 4 again.
3. Health → Temp HP 70; Take Damage 66; fail the save.
4. Cast Detect Magic again; Take Damage 2; dismiss the save dialog.
5. Long rest.

*Expected:* taking damage calls for a CON save, DC 10 or half the damage taken,
whichever is higher, up to DC 30. Step 1: DC 10, titled with "Keep Concentration on
Detect Magic"; passing keeps the row. Step 2: the same save asks no "Does the save
impose or end..." question (it isn't against a condition). Step 3: damage absorbed by
temporary HP still counts: HP are untouched, the DC is 30 (33 capped), and failing
ends Concentration and Detect Magic's row. Step 4: dismissing keeps it. The long rest
ends it.
*Covers:* `damage.after` (DC formula, both caps, `^WithContext` preset, fail and
dismiss), `longrest.end`.

### Cover
*Prereq:* Fresh Wizard (AC 11).
1. Add Cover → Half. Dice Check → Save → DEX.
2. Add Cover → Three-Quarters. Save → DEX again; Save → CON.
3. Combat → Begin Combat; End Combat; answer Keep. Begin and End again; answer Remove.

*Expected:* Half Cover is +2 to AC and DEX saves: AC 13, the DEX save shows a flat +2
group. Three-Quarters is +5 and only one degree applies, so it replaces Half (one
Cover row): AC 16, DEX save +5; the CON save gets nothing. Each End Combat asks
"Combat over: remove Cover?"; Keep leaves it, Remove takes it and AC is 11 again.
*Covers:* `onadd` (both variants), `onremove`, `roll.before`, `combat.end`.

### Deafened
*Prereq:* Fresh Wizard; Deafened added.
1. Check → Insight; answer Hearing; pick Fail.
2. Check → Insight; answer Both; pick Roll anyway.
3. Check → Insight; answer Sight. Then Combat → Begin Combat; Save → WIS.

*Expected:* a check that requires hearing fails automatically: Hearing and Both bring
"Deafened: checks that require hearing fail automatically"; Fail ends the roll failed,
Roll anyway rolls normally. A sight-only check, Initiative and saves are unaffected.
*Covers:* `roll.before` (non-check and Initiative exits, ReliesOn, both answers).

### Dodging
*Prereq:* Fresh Wizard.
1. Combat → Begin Combat; Take Turn; Action → Dodge. Save → DEX.
2. Add Grappled; Save → DEX. Remove Grappled; add Incapacitated; Save → DEX. Remove it.
3. End Turn; Take Turn.
4. Dodge again; End Combat.

*Expected:* step 1: a Dodging row; DEX saves have Advantage. The benefit is lost
while your Speed is 0 (Grappled) or you're Incapacitated: no Advantage. It lasts
until the start of your next turn, so the next turn's start removes it; End Combat
removes the second one. Disadvantage on attacks against you is the attacker's roll.
*Covers:* `roll.before` (Speed and Incapacitated gates), `turn.start`, `combat.end`.

### Exhaustion
*Prereq:* Fresh Wizard. Do step 4 last and don't save after it.
1. Add Exhaustion twice. Check Speed; Check → Arcana; Combat → Begin Combat.
2. Health → Long Rest.
3. Save → CON.
4. Add Exhaustion five more times.

*Expected:* each level reduces Speed by 5 and D20 Tests by 2 × the level: "Exhaustion
×2", Speed 20; the check and Initiative each show a single −4 group. A long rest
removes one level: ×1, Speed 25, and the save shows −2. Level 6 is death: the sixth
level opens the death-save screen dead.
*Covers:* `onadd` (Speed, the level-6 `^Die`), `onremove`, `roll.before`, `longrest.end`
(one level per rest).

### Frightened
*Prereq:* Fresh Wizard; Frightened added.
1. Check → Athletics; answer In sight. Again; answer Not in sight.
2. Combat → Attack → Dagger; answer In sight. Save → WIS.
3. Combat → Begin Combat; Take Turn.

*Expected:* Disadvantage on ability checks and attack rolls while the source of fear
is in line of sight: checks and attacks ask "Frightened: Disadvantage while the source
of fear is in sight" (In sight preselected); In sight adds Disadvantage, Not in sight
doesn't. Saves are unaffected. Your turn starts with "Frightened: you can't willingly
move closer to the source of fear".
*Covers:* `roll.before` (both answers, save exit), `turn.start`.

### Grappled
*Prereq:* Fresh Wizard.
1. Add Grappled. Check Speed and the Effects page.
2. Combat → Attack → Dagger; answer Grappler. Again; answer Other.
3. Remove Grappled.

*Expected:* Speed 0: a Can't Move row appears under it and Speed shows 0.
Disadvantage on attacks against anyone but the grappler: each attack asks
"Grappled: is the target your grappler?"; Grappler rolls normally, Other with
Disadvantage. Removing Grappled takes Can't Move; Speed 30.
*Covers:* `onadd`, `roll.before`.

### Hidden
*Prereq:* Fresh Wizard; Message learned (an S, M cantrip: no Verbal).
1. Combat → Begin Combat; Take Turn; Action → Hide; pass the DC 15 Stealth check (repeat
   until you do).
2. Cast Message.
3. Cast Fire Bolt.
4. Add Hidden again; Attack → Dagger; answer Can't; Roll.
5. Add Hidden again; End Combat; answer Keep, then Remove it on the next combat's end.

*Expected:* a successful Hide leaves you Hidden with the Invisible condition (an
Invisible row under it). A spell without a Verbal component doesn't reveal you:
Message leaves both. A Verbal spell does: Fire Bolt alerts "Hidden: the Verbal
component reveals you" and both rows go. Your attack has Advantage (Invisible's
question) and reveals you: once the d20s roll, Hidden and Invisible are gone. End
Combat asks "Combat over: remove Hidden?". Noise louder than a whisper is the table's.
*Covers:* `onadd`, `roll.after`, `cast.after` (V and non-V), `combat.end`.

### Immunity
*Prereq:* Fresh Wizard; Immunity → Fire added.
1. Health → Take Damage 5; answer Fire.
2. Take Damage 2; answer Cold.

*Expected:* the damage type is asked; you take no Fire damage (0), Cold deals 2.
*Covers:* `damage.before`.

### Incapacitated
*Prereq:* Fresh Wizard; cast Detect Magic.
1. Add Incapacitated.
2. Cast Fire Bolt; Cancel.
3. Combat → Begin Combat; Take Turn.
4. Remove Incapacitated.

*Expected:* Concentration is broken: the add alerts "Incapacitated: your
Concentration ends" and Concentration and Detect Magic's rows go. You can't speak or
take actions: Can't Speak and Can't Cast rows appear under Incapacitated, and casting
confirms "Can't cast spells" first. Initiative has Disadvantage (Surprised). The turn
starts with "Incapacitated: you can't take any action, Bonus Action, or Reaction".
Removing it takes both dependents.
*Covers:* `onadd` (dependents, Concentration branch), `roll.before`, `turn.start`.

### Invisible
*Prereq:* Fresh Wizard; Invisible added.
1. Combat → Begin Combat.
2. Attack → Dagger; answer Can't. Again; answer Sees you.
3. Check → Stealth.

*Expected:* Initiative rolls with Advantage. Your attacks have Advantage unless the
target can see you: they ask "Invisible: can the target see you?"; Can't gives
Advantage, Sees you doesn't. Checks are unaffected.
*Covers:* `roll.before` (Initiative branch, attack question both ways, other exit).

### Paralyzed
*Prereq:* Fresh Wizard.
1. Add Paralyzed.
2. Save → STR; pick Fail. Save → DEX; pick Roll anyway. Save → CON.
3. Remove Paralyzed.

*Expected:* you're Incapacitated and your Speed is 0: Incapacitated and Can't Move rows
appear under it; Speed 0. STR and DEX saves fail automatically: they ask "Paralyzed:
STR and DEX saves fail automatically"; Fail closes the roll failed without rolling,
Roll anyway rolls. CON asks nothing. Removal takes both dependents.
*Covers:* `onadd`, `roll.before`.

### Petrified
*Prereq:* Fresh Wizard; Poisoned added.
1. Add Petrified.
2. Health → Take Damage 6.
3. Add Poisoned; answer Immune. Add Poisoned; answer Add.
4. Save → DEX; pick Fail.
5. Remove Petrified.

*Expected:* Petrified brings Incapacitated, Speed 0, Resistance to all damage and
immunity to Poisoned: adding it ends Poisoned and adds Incapacitated, Can't Move and
Resistance rows. The damage asks no type and deals 3. Poisoned is refused first
("Petrified: immune to Poisoned. Add anyway?"): Immune adds nothing, Add adds it. The
DEX save offers the auto-fail confirm. Removal takes the three dependents; the
Poisoned you added stays.
*Covers:* `onadd`, `effect.before` (both answers), `roll.before`.

### Poisoned
*Prereq:* Fresh Wizard; Poisoned added.
1. Attack → Dagger. Check → Arcana. Save → CON.

*Expected:* Disadvantage on attack rolls and ability checks; saves are unaffected.
*Covers:* `roll.before`.

### Prone
*Prereq:* Fresh Wizard.
1. Add Prone twice. Attack → Dagger.
2. Prone row → Trigger; answer Stay. Trigger again; answer Stand.
3. Add Prone and Grappled. Trigger. Combat → Begin Combat; Take Turn.
4. Remove Grappled; End Turn; Take Turn.

*Expected:* "Prone ×2"; your attack has Disadvantage. Righting yourself costs half your
Speed: Trigger asks "Stand up for 15 ft of movement?"; Stay keeps both, Stand ends the
condition (both rows go). With Speed 0 you can't right yourself: Trigger alerts
"Prone: your Speed is 0, so you can't right yourself" and the turn alerts "…so you
can't stand up". At Speed 30 the turn alerts "Prone: crawl, or Trigger to stand up
(15 ft of movement)".
*Covers:* `onuse` (Speed 0, both answers), `turn.start` (both branches), `roll.before`.

### Resistance
*Prereq:* Fresh Wizard; Resistance → Fire added twice.
1. Take Damage 7; answer Fire.
2. Take Damage 3; answer Cold.

*Expected:* Fire is halved, rounding down, and only once however many sources: 3.
Cold deals 3.
*Covers:* `damage.before`.

### Restrained
*Prereq:* Fresh Wizard; Restrained added.
1. Check Speed. Attack → Dagger. Save → DEX; Save → STR.

*Expected:* Speed 0 (a Can't Move row); your attack and the DEX save have
Disadvantage; STR doesn't.
*Covers:* `onadd`, `roll.before`.

### Spell
*Prereq:* Level 3 Wizard; Comprehend Languages (1 hr), Grease (1 min), Alarm (8 hr), Magic
Aura (24 hr) and Arcane Lock (Until dispelled) learned and prepared.
1. Cast Comprehend Languages and Alarm.
2. Combat → Begin Combat; cast Grease; End Combat; answer Keep. Begin and End again;
   answer Remove.
3. Short rest.
4. Cast Magic Aura and Arcane Lock (confirm its gold dust). Long rest.

*Expected:* each cast leaves a "Spell (Name)" row showing its duration, which ends by
itself as the card says: the 1-minute Grease asks at combat end ("Remove Grease?"),
Keep then Remove; the others don't ask. The short rest ends the 1-hour Comprehend
Languages only. The long rest ends the 8-hour Alarm and the 24-hour Magic Aura;
Arcane Lock (until dispelled) stays.
*Covers:* `combat.end` (1 min branch, other durations exit), `shortrest.end`,
`longrest.end`. The 1-round branches of `turn.start` and `combat.end` can't be
reached: the Spell row comes only from E spells (Add Effect hides it), and no E spell
lasts 1 round.

### Stunned
*Prereq:* Fresh Wizard.
1. Add Stunned. Save → DEX; pick Fail. Save → WIS.
2. Remove Stunned.

*Expected:* you're Incapacitated (a row under it; Speed unchanged). STR and DEX saves
fail automatically: the DEX save asks "Stunned: STR and DEX saves fail automatically"
and Fail ends it failed; WIS asks nothing. Removal takes Incapacitated.
*Covers:* `onadd`, `roll.before`.

### Truesight
*Prereq:* Fresh Wizard; Truesight → 60 ft added.
1. Save → WIS; press "Truesight: Pass".
2. Check → Perception.

*Expected:* you automatically succeed on saves against illusions in range: the save
offers "Truesight: Pass" (detail "vs an illusion in range"), which closes the roll as
passed. Checks have no button.
*Covers:* `roll.actions`.

### Unconscious
*Prereq:* Fresh Wizard.
1. Add Unconscious.
2. Save → STR; pick Fail.
3. Remove Unconscious.

*Expected:* you drop what you hold, and are Incapacitated, Prone and at Speed 0: the
add alerts "Unconscious: you drop whatever you're holding"; Incapacitated, Can't Move
and Prone rows appear. STR and DEX saves fail automatically (the auto-fail confirm).
When it ends you remain Prone: removal takes Incapacitated and Can't Move; Prone
stays.
*Covers:* `onadd` (dependents, plain-fact Prone, alert), `roll.before`.

### Untrained Armor
*Prereq:* Fresh Wizard; Add Item Leather Armor.
1. Equip it.
2. Check → Athletics; Save → DEX; Combat → Attack → Dagger; Attack → Fire Bolt; Check → Arcana.
3. Unequip it.

*Expected:* wearing untrained armor adds an Untrained Armor row. Disadvantage on any
check, save or attack that uses STR or DEX: Athletics, the DEX save and the Dagger
attack (finesse, DEX) have it; Fire Bolt's attack (INT) and Arcana don't. You can't
cast: casting Fire Bolt first confirms "You can't cast in armor you aren't trained
with". Taking the armor off removes the row.
*Covers:* `roll.before` (kind exit, STR/DEX test).

### Vulnerability
*Prereq:* Fresh Wizard; Vulnerability → Fire added.
1. Take Damage 3; answer Fire. Take Damage 2; answer Cold.

*Expected:* Fire is doubled: 6. Cold deals 2.
*Covers:* `damage.before`.

## Items

### Acid
*Prereq:* Fresh Wizard; Add Item Acid ×2.
1. Combat → Attack → Throw Acid; Cancel.
2. Throw Acid; Throw. Then throw the second.

*Expected:* the target makes a DEX save, DC 8 + DEX + PB, or takes 2d6 Acid: the
confirm reads "Acid: DEX save DC 11; 2d6 Acid on a failure". Cancel keeps both. Throw
spends a vial (count 1) and opens a 2d6 Acid damage roll; the second throw removes the
row.
*Covers:* `attack.list` (cancel and throw, `^RemoveItem` of Self).

### Alchemist's Fire
*Prereq:* Fresh Wizard; Add Item Alchemist's Fire.
1. Attack → Throw Alchemist's Fire; Cancel. Again; Throw.

*Expected:* DEX save DC 11, or 1d4 Fire and the target starts burning: "Alchemist's
Fire: DEX save DC 11; 1d4 Fire and burning on a failure". Cancel keeps it; Throw spends
the flask and rolls 1d4 Fire. The burning is the target's: no Burning row on you.
*Covers:* `attack.list`.

### Amulet of Health
*Prereq:* Fresh Wizard (CON 14, Max HP 8); Add Item Amulet of Health.
1. Attune it (unequipped). Equip it. Unequip it.

*Expected:* CON is 19 only while you wear it (attuned): attuned but unworn, CON 14;
worn, CON 19 and Max HP 10; off, CON 14 and Max HP 8.
*Covers:* `onattune`, `onunattune`.

### Antitoxin
*Prereq:* Fresh Wizard; Add Item Antitoxin ×2.
1. Use one.
2. Save → CON; answer Poisoned. Save → CON; answer No condition.
3. Use the second. Short rest.

*Expected:* drinking spends a vial and gives Advantage on saves to avoid or end
Poisoned for 1 hour: one Antitoxin row (the second drink replaces it). Saves ask "Does
the save impose or end..."; Poisoned gives Advantage, No condition doesn't. The hour
is over by the rest's end: the short rest removes the row (a long rest would too).
*Covers:* item `onuse`; effect `roll.before`, `shortrest.end`, `longrest.end`.

### Ball Bearings
*Prereq:* Fresh Wizard; Add Item Ball Bearings.
1. Use; dismiss the menu. Use → Spill them.
2. Use → Save: you entered them; until you have both outcomes.

*Expected:* dismissing does nothing. Spilling reminds "A creature entering the area: DC
10 DEX save or Prone". Entering them yourself is a DC 10 DEX save titled "Ball
Bearings": failing adds Prone, passing adds nothing. The bearings are recovered, not
used up: the item stays.
*Covers:* `onuse` (all menu branches, save pass/fail).

### Basic Poison
*Prereq:* Fresh Wizard; Add Item Basic Poison ×2; Combat → Begin Combat.
1. Use one.
2. Attack → Dagger; Hit; on the damage roll press "Basic Poison: +1d4"; answer Ammo left.
3. Attack → Quarterstaff; Hit. Attack → Fire Bolt; Hit.
4. Attack → Dagger; Hit; press it; answer Used up.
5. Use the second; End Combat; answer Remove.

*Expected:* coating spends a vial and adds a Basic Poison row. Piercing or Slashing
damage from the coated weapon deals an extra 1d4 Poison: the Dagger's damage roll
offers the button, which adds a rolled 1d4 Poison group, goes for that roll, and asks
"Is the poison used up?" (Ammo left keeps the row, Used up removes it). The
Quarterstaff (Bludgeoning) and Fire Bolt (a spell) get no button. The poison lasts 1
minute: End Combat asks "Combat over: remove Basic Poison?".
*Covers:* item `onuse`; effect `roll.actions` (each gate, both answers), `combat.end`.

### Bedroll
*Prereq:* Fresh Wizard; Add Item Bedroll.
1. Save → CON; press "Bedroll". Save → DEX.

*Expected:* in it you automatically succeed on saves against extreme cold (CON saves):
the CON save offers "Bedroll" ("in it, extreme cold"), which closes it as passed; the
DEX save has no button.
*Covers:* `roll.actions`.

### Blanket
*Prereq:* Fresh Wizard; Add Item Blanket.
1. Save → CON; press "Blanket" before rolling; Roll.
2. Save → CON; Roll; then press "Blanket".
3. Save → DEX.

*Expected:* Advantage on saves against extreme cold: "Blanket" ("wrapped in it,
extreme cold") sets Advantage and goes away; pressed after the roll it adds and rolls
the second d20 at once. DEX saves have no button.
*Covers:* `roll.actions` (both die states, Advantage gate).

### Book
*Prereq:* Fresh Wizard (two Books).
1. Check → History; press "Book (+5)". Check → Perception.

*Expected:* +5 to INT (Arcana, History, Nature, Religion) checks about its topic: one
"Book (+5)" button ("if you consult it") on History, adding a flat +5 group once.
Perception has none.
*Covers:* `roll.actions` (skill list, the Applied latch).

### Bracers of Defense
*Prereq:* Fresh Wizard (AC 11); Add Item Bracers of Defense, Leather Armor, Shield.
1. Equip and attune the Bracers.
2. Equip the Leather Armor; unequip it.
3. Equip the Shield; unequip it.
4. Unattune the Bracers; equip the Shield; attune; unequip the Shield.
5. Equip the Shield; Drop it (confirm Drop).

*Expected:* +2 AC while worn with no armor and no Shield: AC 13. With the armor on AC
is 12 (11 + DEX, no +2); off, 13 again. Shield: 13 (11 + 2, no bracers), then 13
again. Unattuned: 11; attuning with the Shield on keeps 13, and removing the Shield
gives 13 from the bracers. Dropping the worn Shield gives 13 too (the +2 returns).
*Covers:* `onattune`, `onunattune`, `equip.after` (both directions, and a drop).

### Caltrops
*Prereq:* Fresh Wizard; Add Item Caltrops.
1. Use → Spread them.
2. Use → Save: you entered them; until you fail.
3. Combat → Begin Combat; Take Turn.

*Expected:* spreading reminds of the DC 15 DEX save, 1 Piercing and Speed 0; the
caltrops are recovered later, so the item stays. Entering them yourself is a DC 15
DEX save ("Caltrops"): a failure deals 1 Piercing and Speed 0 until the start of your
next turn (a Caltrops effect row with Can't Move); a pass does nothing. Your turn's
start removes it (End Combat would too).
*Covers:* item `onuse` (all branches); effect `onadd`, `turn.start`, `combat.end`.

### Chain
*Prereq:* Fresh Wizard; Add Item Chain.
1. Use; pass and fail the check on separate tries.
2. Start → Add Effect → Item Effects → Chained. Trigger → Escape; then Burst.
3. Combat → Begin Combat; Take Turn; Action → "Escape the Chain".

*Expected:* binding a creature is a DC 13 Athletics check "Chain: bind a creature"; a
pass alerts "Bound. Escape: DC 18 DEX (Acrobatics); burst: DC 20 STR (Athletics)". The
item stays. Chained is put on you by someone else, so you add it by hand: it brings
Restrained; escaping is a DC 18 Acrobatics check and bursting a DC 20 Athletics check,
either one removing it (and Restrained) on a pass; the Action list offers "Escape the
Chain".
*Covers:* `onuse`; Chained's `onadd`, `onuse`, `action.list`.

### Climber's Kit
*Prereq:* Fresh Wizard; Add Item Climber's Kit.
1. Use; Use again.
2. Combat → Begin Combat; Take Turn; Bonus Action → Undo the anchor.
3. Use; drop the kit.

*Expected:* anchoring leaves one Anchored row (a second Use replaces it; you can't
fall or move more than 25 ft from the anchor). Undoing it is a Bonus Action: the Bonus
Action entry removes it. Dropping the kit takes its Anchored row.
*Covers:* item `onuse`; Anchored `bonusaction.list`.

### Cloak of Elvenkind
*Prereq:* Fresh Wizard; Add Item Cloak of Elvenkind.
1. Check → Stealth. Equip; Stealth. Attune; Stealth; Acrobatics.

*Expected:* Advantage on Stealth checks while you wear it (attuned): only the last
Stealth check. Disadvantage on Perception against you is the observer's roll.
*Covers:* `roll.before, attuned`.

### Cloak of Protection
*Prereq:* Fresh Wizard; Add Item Cloak of Protection.
1. Equip and attune; check AC and the saves. Unattune.

*Expected:* +1 AC and +1 to every save while worn: AC 12 and each save +1; back to 11
and the old saves after.
*Covers:* `onattune`, `onunattune`.

### Costume
*Prereq:* Fresh Wizard; Add Item Costume.
1. Check → Deception. Equip it; Deception; press "Costume".

*Expected:* while wearing it, Advantage on checks to impersonate: no button
unequipped; equipped, any check offers "Costume" ("impersonating"), which sets
Advantage (rolling the extra d20 when pressed after the roll).
*Covers:* `roll.actions, equipped`.

### Crowbar
*Prereq:* Fresh Wizard; Add Item Crowbar.
1. Check → Athletics; press "Crowbar". Check → Arcana. Save → STR.

*Expected:* Advantage on STR checks where leverage applies: only the STR check offers
"Crowbar" ("leverage applies"), which sets Advantage. No button on Arcana or the save.
*Covers:* `roll.actions`.

### Goodberry
*Prereq:* Fresh Wizard below max HP; Goodberry learned and cast (ten berries).
1. Use a berry; answer You. Use one; dismiss the target menu.
2. Long rest.

*Expected:* eating a berry restores 1 HP: a flat 1 heal roll heals 1; the stack drops to
9. Dismissing keeps the count. The berries vanish when the 24-hour spell ends: the long
rest removes the stack.
*Covers:* `onuse` (both paths), `longrest.end`.

### Grappling Hook
*Prereq:* Fresh Wizard; Add Item Grappling Hook.
1. Use.

*Expected:* it catches on a DC 13 Acrobatics check ("Grappling Hook: catch a railing,
ledge or catch"); the hook stays.
*Covers:* `onuse`.

### Headband of Intellect
*Prereq:* Fresh Wizard (INT 17, DC 13); Add Item Headband of Intellect.
1. Equip and attune. Unequip.

*Expected:* INT is 19 while you wear it: INT 19 and spell save DC 14; 17 and 13 after.
*Covers:* `onattune`, `onunattune`.

### Healer's Kit
*Prereq:* Fresh Wizard; Add Item Healer's Kit.
1. Use. Edit the uses to 1. Use.

*Expected:* ten uses (ten pips). Each Use expends one and reminds that it stabilizes an
Unconscious creature at 0 HP with no Medicine check: "...Uses left: 9", kit kept; with
1 left, "Uses left: 0" and the spent kit goes.
*Covers:* `onuse` (both consumed outcomes), the `uses` pool.

### Holy Water
*Prereq:* Fresh Wizard; Add Item Holy Water.
1. Attack → Throw Holy Water; Cancel. Again; Throw.

*Expected:* DEX save DC 11, or a Fiend or Undead takes 2d8 Radiant: "Holy Water: DEX
save DC 11; a Fiend or Undead takes 2d8 Radiant on a failure"; Cancel keeps it; Throw
spends the flask and rolls 2d8 Radiant.
*Covers:* `attack.list`.

### Hunting Trap
*Prereq:* Fresh Wizard; Add Item Hunting Trap.
1. Use → Set it. Use → Sprung: roll damage.
2. Use → Free a creature (try until you fail once).
3. Use → Save: you stepped on it (until you fail); dismiss the damage roll once.
4. Trapped row → Trigger (until you fail, then pass). Re-trap; Combat → Begin Combat;
   Take Turn; Action → Free yourself (DC 13 Athletics).

*Expected:* setting it reminds of the DC 13 DEX save, 1d4 Piercing and Speed 0. Sprung
rolls 1d4 Piercing for the victim and changes nothing on you. Freeing a creature is a
DC 13 Athletics check; a failure alerts "Failed: the trapped creature takes 1
Piercing damage". Stepping on it yourself: a DC 13 DEX save; on a failure you take
the 1d4 as Piercing and have Speed 0 (Trapped with Can't Move; dismissing the damage
roll adds nothing). Freeing yourself takes an action and a DC 13 Athletics check: a
failure deals you 1 Piercing, a pass removes Trapped; the Action list offers it. The
trap is never used up.
*Covers:* item `onuse` (all five branches); Trapped `onadd`, `onuse`, `action.list`.

### Iron Spikes
*Prereq:* Fresh Wizard; Add Item Iron Spikes.
1. Use. Edit the spikes to 1; Use.

*Expected:* a bundle of ten (ten pips); each Use hammers one in (one fewer, silently);
the last Use removes the item.
*Covers:* `onuse`, the `spikes` pool.

### Magnifying Glass
*Prereq:* Fresh Wizard; Add Item Magnifying Glass.
1. Check → Investigation; press "Magnifying Glass". Check → Investigation; Roll.

*Expected:* Advantage on checks to inspect a highly detailed item: before the roll any
check offers it ("detailed item"), setting Advantage; after the roll, or with
Advantage set, there's no button.
*Covers:* `roll.actions`.

### Manacles
*Prereq:* Fresh Wizard; Add Item Manacles.
1. Use.
2. Start → Add Effect → Item Effects → Manacled → Chained. Attack → Dagger. Trigger →
   Escape; then Burst.

*Expected:* binding a creature is a DC 13 Sleight of Hand check "Manacles: bind a
creature"; the item stays. Manacled is put on you by someone else, so you add it by
hand (Unchained or Chained): Chained brings Restrained; bound, your attacks have
Disadvantage; escaping is a DC 20 Sleight of Hand check and bursting a DC 25
Athletics check, a pass removing it; the Action list offers "Escape the Manacles".
*Covers:* `onuse`; Manacled's `onadd`, `roll.before`, `onuse`, `action.list`.

### Map
*Prereq:* Fresh Wizard; Add Item Map.
1. Check → Survival; press "Map +5". Check → Nature.

*Expected:* +5 to Survival checks to find your way: "Map +5" ("finding your way") adds
a flat +5 once; Nature has none.
*Covers:* `roll.actions`.

### Net
*Prereq:* Fresh Wizard; Add Item Net.
1. Combat → Attack; pick Net.
2. Start → Add Effect → Item Effects → Netted. Trigger (until you fail, then pass).

*Expected:* the target makes a DEX save, DC 8 + DEX + PB, or is Restrained: the
entry's detail is "DEX save DC 11"; it alerts "Net: DEX save DC 11 or Restrained; Huge
or larger succeed. Escape: DC 10 STR (Athletics)". The Net stays. Netted is put on you
by someone else, so you add it by hand: it brings Restrained; escaping takes an action
and a DC 10 Athletics check, a pass removing it; the Action list offers "Escape the
Net".
*Covers:* `attack.list`; Netted's `onadd`, `onuse`, `action.list`.

### Oil
*Prereq:* Fresh Wizard (Oil ×10); Combat → Begin Combat.
1. Use; dismiss. Use → Pour on a 5-foot square.
2. Attack → Throw Oil; Throw; answer Saved. Again; answer Failed.
3. Attack → Quarterstaff; Hit. Attack → Fire Bolt; Hit; press "Burning oil: +5 Fire".
4. Throw again (Failed); End Combat; answer Remove.

*Expected:* dismissing keeps 10. Pouring spends a flask (9) and reminds that once lit
it burns for 2 rounds, dealing 5 Fire to a creature that enters or ends its turn
there (once per turn). Each throw ("Oil: DEX save DC 11; covered in oil on a failure")
spends a flask; Saved adds nothing, Failed adds an Oiled Target row. The target's
next Fire damage within 1 minute deals 5 extra: the Quarterstaff's damage has no
button; Fire Bolt's has one, adding a flat 5 Fire group and removing the row. End
Combat asks "Has the oil dried (1 minute)?".
*Covers:* item `onuse`, `attack.list`; Oiled Target `roll.actions`, `combat.end`.

### Perfume
*Prereq:* Fresh Wizard; Add Item Perfume.
1. Use.
2. Check → Persuasion; press "Perfume". Check → Persuasion; Roll. Check → Deception.
3. Short rest.

*Expected:* applying it uses the vial and adds a Perfume row: for 1 hour, Advantage on
Persuasion checks to influence an Indifferent Humanoid. Persuasion offers "Perfume"
("Indifferent Humanoid") before rolling; it sets Advantage. Deception has none. The
hour is over by the rest: the short rest removes the row.
*Covers:* item `onuse`; effect `roll.actions`, `shortrest.end`, `longrest.end`.

### Pole
*Prereq:* Fresh Wizard; Add Item Pole.
1. Check → Athletics; press "Pole vault". Check → Acrobatics.

*Expected:* vaulting gives Advantage on the Athletics check of a High or Long Jump:
"Pole vault" ("High or Long Jump") before the roll sets Advantage; Acrobatics has none.
*Covers:* `roll.actions`.

### Portable Ram
*Prereq:* Fresh Wizard; Add Item Portable Ram.
1. Check → Athletics; press "Portable Ram"; answer No.
2. Check → Athletics; press it; answer Yes. Check → Arcana.

*Expected:* +4 to the STR check to break a door, and Advantage with a helper: the STR
check offers "Portable Ram" ("+4, break a door") before rolling; it adds a flat +4 and
asks "Is someone helping with the ram?"; Yes adds Advantage. Once per roll. Arcana has
none.
*Covers:* `roll.actions` (latch, both answers).

### Potion of Climbing
*Prereq:* Fresh Wizard; Exhaustion added once (Speed 25); Add Item Potion of Climbing.
1. Use. Check the stat page.
2. Check → Athletics; press "Climbing: Advantage".
3. Remove the Exhaustion; check the stat page.
4. Short rest.

*Expected:* for 1 hour a Climb Speed equal to your Speed and Advantage on Athletics
checks to climb: a Potion of Climbing row and Climb Speed 25; Athletics offers the
button before rolling. With Speed back to 30 the Climb Speed is 30. The hour is over
by the rest: the short rest removes the row and Climb Speed is 0.
*Covers:* item `onuse`; effect `onadd`, `onremove`, `roll.actions`, `shortrest.end`,
`longrest.end`.

### Potion of Greater Healing
*Prereq:* Fresh Wizard below max HP; Add Item Potion of Greater Healing ×2.
1. Use; dismiss the target menu. Use; answer You.

*Expected:* dismissing keeps both; then you regain 4d4 + 4: a 4d4+4 heal roll heals you
up to max and the count drops to 1.
*Covers:* `onuse`.

### Potion of Healing
*Prereq:* Fresh Wizard below max HP; Add Item Potion of Healing.
1. Use; answer Someone else.

*Expected:* administered to another creature, it regains 2d4 + 2: a 2d4+2 heal roll;
your HP don't change and the potion is used up.
*Covers:* `onuse`.

### Rations
*Prereq:* Fresh Wizard; Add Item Rations ×3.
1. Use; Cancel. Use; Eat.

*Expected:* "Eat a day of Rations?"; Cancel keeps 3, Eat leaves 2.
*Covers:* `onuse`.

### Ring of Protection
*Prereq:* Fresh Wizard; Add Item Ring of Protection.
1. Equip and attune; check AC and saves. Unattune.

*Expected:* +1 AC and +1 to saves while worn: AC 12, saves +1; back after.
*Covers:* `onattune`, `onunattune`.

### Rope
*Prereq:* Fresh Wizard; Add Item Rope.
1. Use each entry once; Use and dismiss.

*Expected:* tying a knot is a DC 10 Sleight of Hand check, bursting a DC 20 Athletics
check, escaping a DC 15 Acrobatics check, each titled "Rope"; the Rope stays.
*Covers:* `onuse`.

### Spell Scroll
*Prereq:* Fresh Wizard (spell save DC 13).
1. Add Item → Spell Scroll → Level 3; on its row pick Fireball.
2. Add another → Level 3; dismiss the picker; Use it. Edit; pick Fireball.
3. Use the Fireball scroll (repeat with a new Fireball scroll until the check fails once).
4. Edit a fresh Level 3 scroll's row after picking a spell.
5. Add Item → Spell Scroll → Level 1; pick Cure Wounds; Use; Stop. Use; Read.

*Expected:* the picker lists only 3rd-level spells. An unpicked scroll alerts "Choose
the scroll's spell first (Edit)"; picked, it becomes a second "Spell Scroll
(Fireball)". A spell above the level you can cast needs a spellcasting-ability check
DC 10 + its level: Using Fireball rolls an INT check DC 13 "Spell Scroll above your
level"; a failure alerts "The spell disappears from the scroll" and the scroll goes;
a pass casts Fireball at the scroll's numbers ("DEX save DC 15", 8d6 Fire), no slot,
and the scroll crumbles. Re-editing keeps the scroll's level: the picker still lists
only 3rd-level spells. A spell off your class's list is unintelligible: Cure Wounds
asks "Not on your class's spell list..."; Stop keeps it; Read asks "Heal whom?" and
rolls 2d8 + INT mod with no slot, using the scroll up.
*Covers:* `setup` (level filter, cancel, fallback), `onuse` (no spell, class confirm both
ways, above-level check pass/fail/within level, DC/attack table, `^CastAt`).

### Spell Scroll (Cantrip)
*Prereq:* Level 5 Wizard (spell save DC 14+).
1. Add Item Spell Scroll (Cantrip); dismiss the picker; Use.
2. Edit; pick Sacred Flame. Use; Stop. Use; Read.

*Expected:* the blank scroll alerts "Choose the scroll's cantrip first (Edit)". The
picker lists only cantrips; the row then shows Sacred Flame. Off the Wizard list, so
the class confirm: Stop keeps it; Read casts at the scroll's DC 13, not yours: "DEX
save DC 13…", 2d8 Radiant (level 5), and the scroll goes.
*Covers:* `setup`, `onuse` (blank, class confirm both ways, scroll DC).

### Spell Scroll (Level 1)
*Prereq:* Level 5 Wizard (spell attack +6 or more).
1. Add Item Spell Scroll (Level 1); pick Identify; Use.
2. Add another; pick Guiding Bolt; Use; Read.
3. Add another; pick Magic Missile; add Can't Cast; Use; Cancel.

*Expected:* a scroll needs no Material components and no slot: Identify casts with no
"Requires…" confirm for its pearl. Guiding Bolt confirms the class list, then attacks
at the scroll's +5 (4d6 Radiant on a hit). An interrupted casting doesn't lose the
scroll: cancelling the Can't Cast confirm keeps it. Each completed cast uses its scroll
up.
*Covers:* `setup`, `onuse` (`NoMaterial`, class confirm, cancelled `^CastAt`).

### Wand of Magic Missiles
*Prereq:* Fresh Wizard; Add Item Wand of Magic Missiles.
1. Use (not held); Cancel. Use; Use anyway; dismiss the number.
2. Equip it. Add Can't Cast; Use; enter 1; Cancel the cast. Remove Can't Cast.
3. Use; enter 3. Use; enter 3. Use (the max is now 1); enter 1.
4. Use. Long rest.

*Expected:* it works while held: unheld it asks "You aren't holding the wand. Use it
anyway?". Dismissing the "Charges to expend (spell level)" prompt or cancelling the
cast spends nothing. Up to 3 charges, one per spell level: three cast Magic Missile at
level 3, "5 darts…" and 5d4+5 Force, no slot; pips 7 → 4 → 1, and the last Use offers
at most 1. Expending the last charge rolls a d20 ("Last charge: on a 1, the wand
crumbles"): on a 1 it alerts and the wand goes; otherwise the next Use alerts "The
wand has no charges", and the long rest (dawn) restores 1d6 + 1 (2–7).
*Covers:* `onuse` (every branch), the `charges` pool and its `regain`.

## Data-only cards

| Card | Check |
|---|---|
| Blindsight | Add Effect asks 10/15/30/60/120 ft and the row reads "Blindsight (60 ft)"; several stack. |
| Darkvision | Add asks 60/120/150 ft; the row shows the range. |
| Tremorsense | Add asks 10/30/60 ft; the row shows the range. |
| Ammunition | Add asks Arrows/Bolts/Firearm Bullets/Sling Bullets/Needles (3 GP for Firearm Bullets, 1 for the rest); each kind stacks apart. |
| Arcane Focus | Variants Crystal 10, Orb 20, Rod 10, Staff 5, Wand 10 GP; it can be held. The Staff also counts as a Quarterstaff: the attack list should show a Quarterstaff entry for it (1d6 Bludgeoning, two-handed 1d8). |
| Battleaxe | Attack list: 1d8 Slashing and a two-handed (versatile) 1d10 entry; martial (no PB for a Wizard). |
| Blowgun | One ranged entry, flat 1 Piercing + DEX; martial. |
| Breastplate | Equipped: AC 14 + DEX (max 2); no Stealth Disadvantage; no STR requirement. |
| Burglar's Pack | Arrives as a Backpack holding Ball Bearings, Bell, Candle ×10, Crowbar, Hooded Lantern, Oil ×7, Rations ×5, Rope, Tinderbox, Waterskin. |
| Chain Mail | AC 16, no DEX; Speed −10 under STR 13 (20 for the Wizard); Stealth Disadvantage. |
| Chain Shirt | AC 13 + DEX (max 2); no Stealth Disadvantage. |
| Club | 1d4 Bludgeoning, STR, simple (PB applies). |
| Dagger | Melee and thrown entries, 1d4 Piercing, the better of STR/DEX (finesse); simple. |
| Dart | Stacks; ranged entry only, 1d4 Piercing, finesse (DEX for the Wizard); simple. |
| Diplomat's Pack | A Chest holding Fine Clothes, Ink, Ink Pen ×5, Lamp, two Map or Scroll Cases, Oil ×4, Paper ×5, Parchment ×5, Perfume, Tinderbox. |
| Druidic Focus | Variants Sprig of Mistletoe 1, Wooden Staff 5, Yew Wand 10 GP; holdable. The Wooden Staff also counts as a Quarterstaff: the attack list should show a Quarterstaff entry for it. |
| Dungeoneer's Pack | A Backpack holding Caltrops, Crowbar, Oil ×2, Rations ×10, Rope, Tinderbox, Torch ×10, Waterskin. |
| Entertainer's Pack | A Backpack holding Bedroll, Bell, Bullseye Lantern, three Costume rows, Mirror, Oil ×8, Rations ×9, Tinderbox, Waterskin. |
| Explorer's Pack | A Backpack holding Bedroll, Oil ×2, Rations ×10, Rope, Tinderbox, Torch ×10, Waterskin. |
| Flail | 1d8 Bludgeoning, martial. |
| Gaming Set | Use lists "Discern whether someone is cheating (DC 10)" and "Win the game (DC 20)", a WIS check titled with the variant (Dice…), PB with the variant's proficiency (DiceProf). |
| Glaive | 1d10 Slashing, martial; heavy, so STR 8 gives Disadvantage. |
| Greataxe | 1d12 Slashing, martial; heavy Disadvantage at STR 8. |
| Greatclub | 1d8 Bludgeoning, simple, two-handed but not heavy: no Disadvantage. |
| Greatsword | 2d6 Slashing, martial; heavy Disadvantage. |
| Halberd | 1d10 Slashing, martial; heavy Disadvantage. |
| Half Plate Armor | AC 15 + DEX (max 2), Stealth Disadvantage. |
| Hand Crossbow | 1d6 Piercing ranged, DEX; martial; not heavy. |
| Handaxe | Melee (STR) and thrown entries, 1d6 Slashing; simple. |
| Heavy Crossbow | 1d10 Piercing ranged with DEX; martial; heavy Disadvantage at DEX 12. |
| Hide Armor | AC 12 + DEX (max 2); no Stealth Disadvantage. |
| Holy Symbol | Variants Amulet/Emblem/Reliquary at 5 GP; holdable. |
| Javelin | Stacks; melee and thrown entries, 1d6 Piercing; simple. |
| Lance | 1d10 Piercing, martial; heavy Disadvantage. |
| Leather Armor | AC 11 + DEX. |
| Light Crossbow | 1d8 Piercing ranged, DEX, simple (PB applies). |
| Light Hammer | Melee and thrown entries, 1d4 Bludgeoning; simple. |
| Longbow | 1d8 Piercing ranged, martial; heavy Disadvantage at DEX 12. |
| Longsword | 1d8 Slashing and a two-handed 1d10 entry; martial. |
| Mace | 1d6 Bludgeoning, simple. |
| Maul | 2d6 Bludgeoning, martial; heavy Disadvantage. |
| Morningstar | 1d8 Piercing, martial. |
| Musical Instrument | Use lists "Play a known tune (DC 10)" and "Improvise a song (DC 15)", a CHA check; proficiency from the variant's stat (LuteProf). |
| Musket | 1d12 Piercing ranged, DEX; martial. |
| Padded Armor | AC 11 + DEX, Stealth Disadvantage. |
| Pike | 1d10 Piercing, martial; heavy Disadvantage. |
| Pistol | 1d10 Piercing ranged, DEX; martial. |
| Plate Armor | AC 18, no DEX; Speed −10 under STR 15; Stealth Disadvantage. |
| Priest's Pack | A Backpack holding Blanket, Holy Water, Lamp, Rations ×7, Robe, Tinderbox. |
| Quarterstaff | 1d6 Bludgeoning and a two-handed 1d8 entry, simple; the +1 variant adds 1 to hit and damage. |
| Rapier | 1d8 Piercing, martial, finesse (DEX for the Wizard). |
| Ring Mail | AC 14, no DEX, Stealth Disadvantage, no STR requirement. |
| Scale Mail | AC 14 + DEX (max 2), Stealth Disadvantage. |
| Scholar's Pack | A Backpack holding Book, Ink, Ink Pen, Lamp, Oil ×10, Parchment ×10, Tinderbox. |
| Scimitar | 1d6 Slashing, martial, finesse. |
| Shield | AC +2 while equipped; a second is refused; the +1 variant gives +3. |
| Shortbow | 1d6 Piercing ranged, DEX, simple (PB applies). |
| Shortsword | 1d6 Piercing, martial, finesse. |
| Sickle | 1d4 Slashing, simple. |
| Sling | 1d4 Bludgeoning ranged, DEX; simple. |
| Spear | Melee, thrown and two-handed 1d8 entries, 1d6 Piercing; simple. |
| Splint Armor | AC 17, no DEX; Speed −10 under STR 15; Stealth Disadvantage. |
| Studded Leather Armor | AC 12 + DEX. |
| Trident | Melee, thrown and two-handed 1d10 entries, 1d8 Piercing; martial. |
| War Pick | 1d8 Piercing and a two-handed 1d10 entry; martial. |
| Warhammer | 1d8 Bludgeoning and a two-handed 1d10 entry; martial. |
| Whip | 1d4 Slashing, martial, finesse. |

## Where the code differs from the description

- **Spell Scroll, Spell Scroll (Cantrip), Spell Scroll (Level 1)** (`setup`,
  `0 @ ^SetVariant`): the spell is stored as the variant, and `^SetVariant`
  (`TrapSetVariant` in `src/traps.c`) refuses a (name, variant) that already exists.
  So a second scroll of the same spell can't be set: it alerts "You already have Spell
  Scroll (Fireball)" and stays blank, while the row still reads as done (the action
  returns 1).
- **Spell Scroll** (`setup`): the level filter matches the variant against
  `"Cantrip"`…`"Level 9"`; once a spell is picked the variant is the spell, nothing
  matches, and re-editing lists every spell. The description ties the spell to the
  scroll's level (and its price), but the scroll can then become any level.
- **Spell Scroll (Cantrip), Spell Scroll (Level 1)**: these duplicate the generic Spell
  Scroll's `Cantrip` and `Level 1` variants, so Add Item shows the same scroll three
  ways.
- **Charmed** (`roll.before`): the description also says you can't target the charmer
  with damaging abilities or magical effects, but only attack rolls ask; a save or
  auto-hit spell (Magic Missile, Burning Hands) cast at the charmer gets no reminder
  (no `cast.before`).
- **Oil** (`onuse`, "Pour on a 5-foot square"): the description's lit-oil rule (burns
  for 2 rounds, 5 Fire to a creature that enters or ends its turn there, once per
  turn) gets no alert; pouring only spends the flask silently.
- **Potion of Climbing** (effect `onadd`): the description gives a Climb Speed equal to
  your Speed for the hour; the code copies Speed once when you drink (`d`), so a later
  Speed change (Exhaustion removed, Speed 25 → 30) leaves Climb Speed at the old value.
- **Arcane Focus (Staff), Druidic Focus (Wooden Staff)**: the descriptions say the
  staff also counts as a Quarterstaff, but the cards have no `weapon:` data, so it
  never appears in the attack list.
