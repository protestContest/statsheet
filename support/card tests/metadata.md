# Card tests: metadata

Manual scenarios for the card **metadata**: every non-code key in "card authoring.md"
Part II that changes what the app does, checked against how the engine reads it
(src/, tools/rmake/src/pack_cards.c). Card code (`onadd`, hooks, `onuse` bodies) is
covered per card elsewhere; here a card is only a vehicle for a key, chosen because it
shows the key plainly.

Fixtures are Testing.md's: **Fresh Wizard** (STR 8, DEX 12, CON 14, INT 17, WIS 14,
CHA 10; PB +2; 13 GP; Lucky from Human's Versatile), **Level N Wizard** ("Level 3
Diviner" names the subclass picked at 3), **Learn a spell** (Start → Learn Spell lists
every spell you don't know, any class), **Give an effect** (Start → Add Effect), and
Add Item / Add Feature from the Items and Features pages. Ability scores are changed
for a scenario from the Stat page's editor. Check a scenario off in place when every
expected outcome holds.

## Keys shared by every kind

### `category` (features)
*Card:* Wizard (`Class`), Sage (`Background`), Human (`Species`), Lucky (`Origin
Feats`), Heroic Inspiration (`Other`), Portent (`Wizard`).
*Prereq:* fresh SRAM.
1. New Game; open Class, then Background, then Species on the rail.
2. Finish creation as for the Fresh Wizard, watching the order of the Features checklist.
3. Features page: look at Level 1's rows; [Select] on Lucky, Sage, Heroic Inspiration.
4. Start → Add Feature; open each category.

*Expected:* the Class picker lists only Wizard, Background the 16 backgrounds, Species
the 10 species (each picker shows exactly the cards of that category). The checklist
puts the background's rows first (Sage), then the species' (Human), then the class
cards (Wizard, Spellcasting…), then the rest (Heroic Inspiration). On the Features page
Wizard, Sage and Human are the last rows of Level 1. Detail headers read "Origin
Feats", "Background", "Other". Add Feature offers Species, Backgrounds, Origin Feats,
General Feats, Fighting Styles, Epic Boons, Wizard; each lists only ungranted cards of
its category; Fighting Styles is dimmed (no cards). Backgrounds should list the 15
backgrounds you don't have (see Suspected issues: it is dimmed).

### `category` (items)
*Card:* Backpack (`Containers`), Antitoxin (`Consumable`), Amulet of Health (`Magical`),
Calligrapher's Supplies (`Tools`).
*Prereq:* Fresh Wizard.
1. Items page: Start → Add Item; open each of the seven categories; [B] out.
2. [Select] on Amulet of Health in the Magical list.

*Expected:* the menu is Weapons, Armor, Tools, Consumable, Containers, Magical,
Adventuring Gear; each list holds exactly the item cards with that `category`
(Backpack under Containers, Antitoxin under Consumable…). The detail header shows
"Magical" and, on a second line, "Wearable, requires attunement".

### `category` (effects)
*Card:* Poisoned (`Conditions`), Cover (`Combat`), Darkvision (`Senses`), Resistance
(`Other`); Heroism's effect (`Spell Effects`, a companion).
*Prereq:* Fresh Wizard.
1. Effects page: Start → Add Effect; open each category.

*Expected:* only categories with a hand-addable card show: Conditions, Combat, Senses,
Other. Concentration and Spell never appear (engine-installed). Per the guide (§J,
§K.1) Heroism, Bane, Manacled and Netted should be addable by hand under Spell / Item
Effects; they aren't (see Suspected issues).

### `policy` (effects)
*Card:* Resistance (`many`), Cover (`unique`).
*Prereq:* Fresh Wizard.
1. Add Effect → Other → Resistance → Fire, twice; then Resistance → Cold.
2. Health → Take Damage 10; answer Fire.
3. Add Cover → Half; then Cover → Three-Quarters; then Cover → Three-Quarters again.

*Expected:* one row "Resistance (Fire) x2" and a separate "Resistance (Cold)" row (a
group is name + variant). The damage is halved once: 5 (only the oldest of the group
reacts). Cover: AC +2, then +5 with the Half row gone (a unique add replaces any
variant); the same variant again opens that row's menu and adds nothing.

### `policy` (items)
*Card:* Potion of Healing (`many`), Dagger (default `unique`), Ammunition (`many`,
variants).
*Prereq:* Fresh Wizard.
1. Add Item → Magical → Potion of Healing (Free), twice.
2. Look at the Daggers from the starting gear.
3. Add Ammunition → Arrows twice, then Ammunition → Bolts.
4. Put the potion stack in the Backpack; add one more Potion of Healing.
5. Drop on the loose potion; then Drop on the Bolts.

*Expected:* the potions are one row with a count of 2; the two Daggers are two rows;
Arrows stack to one row (count 2) and Bolts are a separate row (a stack is name +
variant). The potion added after the move is a new loose row, apart from the stack in
the Backpack. Drop on a stack takes one unit with no confirm; at one unit the row goes.

### `policy` (features)
*Card:* Magic Initiate (`many`, held from Sage), Lucky (`unique`, held from Human).
*Prereq:* Level 3 Wizard.
1. Level up to 4; open the Feat row's picker.
2. Pick Magic Initiate; fill its rows (Cleric list).
3. Start → Add Feature → Origin Feats.

*Expected:* in the picker Lucky is dimmed (held, not repeatable) and Magic Initiate is
enabled although held. Picking it adds a second "Magic Initiate" instance (nested under
"Feat (Level 4)"), the first is untouched. Add Feature lists neither (it hides every
granted feature, repeatable or not; see Suspected issues).

### `variants`
*Card:* Quarterstaff (items), Darkvision (effects).
*Prereq:* Fresh Wizard.
1. Add Item → Weapons → Quarterstaff; look at the menu; pick "+1" (Free).
2. Add Effect → Senses → Darkvision; look at the menu; pick "120 ft".

*Expected:* the item menu lists the plain item first ("Quarterstaff", "+1", "+2",
"+3"); the row reads "Quarterstaff (+1)". The effect menu lists only the variants
("60 ft", "120 ft", "150 ft"), no plain entry; the row reads "Darkvision (120 ft)".
Cancelling either variant menu adds nothing.

### `state`: plain slots (number, list)
*Card:* Mirror Image's effect (`dups: 3`), Wizard (`skills: {}`).
*Prereq:* Level 3 Wizard; Mirror Image learned and prepared.
1. Cast Mirror Image. Look at its row on the Effects page.
2. Row menu → Edit; set 1.
3. Features: [A] on Level 1; reopen Wizard's Skill Proficiencies.

*Expected:* the new instance starts from the declared initial value: three full pips.
After Edit, one pip. The skills row reopens with the two picks checked (the list slot
holds them). Each new instance starts from its card's initial values, not a previous
instance's (cast Mirror Image again: three pips).

### `state`: pool, `long` reset, live max
*Card:* Lucky (`luck: pool [PB] long`).
*Prereq:* Level 4 Wizard; Lucky unspent.
1. Features → Lucky → Edit: note "Luck 2/2".
2. Use Lucky once on a check (Testing 3.1); Short Rest (Done).
3. Level up to 5; Edit Lucky.
4. Long Rest; Edit Lucky.

*Expected:* the pool shows remaining/max ("Luck 2/2"), as pips on its row. After the
use, 1/2; the short rest doesn't refill it. At level 5 the max follows PB live: "1/3"
(the growth isn't granted until a refill). The long rest refills to 3/3. Edit sets any
value 0..max.

### `state`: pool, `short` reset with a `regain` quote
*Card:* Poisoner (`doses: pool [PB] short ["Poisoner's Kit" ^HasItem 0 > PB *]`).
*Prereq:* Level 3 Wizard.
1. Level up to 4; Feat row → Poisoner (+1 INT).
2. Use Poisoner twice from its Features row (doses 0/2).
3. Short Rest (Done); check doses.
4. Add Item → Tools → Poisoner's Kit (Free). Short Rest again.

*Expected:* the first short rest regains 0 (the regain quote answers 0 without the
kit): still 0/2. With the kit the short rest regains PB: 2/2. A short-reset pool also
refills at a long rest, through the same regain quote.

### `state`: pool, `long` reset with a random `regain`
*Card:* Wand of Magic Missiles (`charges: pool [7] long [6 ^Rand 1 +]`).
*Prereq:* Fresh Wizard.
1. Add Item → Magical → Wand of Magic Missiles (Free); Equip it.
2. Use it, expending 3 charges; Use again for 3 (1 left).
3. Short Rest; then Long Rest. Repeat steps 2–3 a few times.

*Expected:* the Items row shows 7 pips (no viewdef: the pool draws its own). Each use
casts Magic Missile at the charges spent, no slot. The short rest regains nothing. Each
long rest regains 1d6+1, capped at 7: from 1 left, between 3 and 7, varying between
runs (not always full).

### `state`: pool, `turn` reset
*Card:* Savage Attacker (`turn: pool [1] turn`).
*Prereq:* Fresh Wizard; Add Feature → Origin Feats → Savage Attacker.
1. Out of combat: attack with the Quarterstaff, hit, use Savage Attacker on the damage
   roll; Edit Savage Attacker.
2. Combat → Begin Combat; Take Turn → Action → Attack → Quarterstaff; on the damage
   roll use Savage Attacker; Edit it.
3. Attack again this turn (Take another); look at the damage roll's offers.
4. End Turn; Take Turn; Edit. Spend it again; Combat → End Combat; Edit.

*Expected:* out of combat the offer is always enabled and spends nothing (1/1). In
combat it spends: 0/1, and the next damage roll that turn shows it dimmed. A new turn
refills it (1/1); End Combat refills it too. Rests don't touch it.

### `state`: pool, `never` reset
*Card:* Healer's Kit (`uses: pool [10] never`).
*Prereq:* Fresh Wizard; Add Item → Adventuring Gear → Healer's Kit (Free).
1. Use it three times.
2. Long Rest.
3. Edit → set 10. Then Drop.

*Expected:* 10 pips, then 7 ("Uses left: 7"). The long rest leaves 7. Edit shows
"Uses 7/10" and sets it. Drop asks "Drop Healer's Kit?" (an item with state confirms).

### `state`: a pool's max reads state `onadd` set
*Card:* Bubbling Cauldron's effect (`mod: 1`, `potions: pool ["mod" ^GetState] never`).
*Prereq:* Level 11 Wizard; Bubbling Cauldron learned and prepared; note SpellMod.
1. Cast it; pick Potion of Healing. Look at its Effects row.

*Expected:* the row shows pips equal to your spellcasting modifier (e.g. 5), all
full, not the slot's initial 1: pools fill after `onadd`.

### `viewdef` (presence)
*Card:* Heroic Inspiration (viewdef `^Check`), Portent (two `^Value`s), Lucky and
Arcane Recovery (pools, no viewdef), Mirror Image's effect (viewdef `^Charges`).
*Prereq:* Level 3 Diviner.
1. Features page: look at each row's right side; Use Heroic Inspiration on a roll.
2. Look at the order of the rows under Level 1.

*Expected:* Heroic Inspiration shows a checkbox that clears when spent; Portent shows
its two numbers; Lucky and Arcane Recovery show pips drawn from their pools; a feature
with neither (Ritual Adept) shows just its name. Within Level 1, rows with an `onuse` or
a widget come before passive ones. Lucky and Arcane Recovery show pips but rank with the
passive rows (see Suspected issues).

### Code keys by presence (`onuse`, `onedit`, `setup`, pools)
*Card:* Mirror Image's effect (onedit, no onuse), Cloudkill's effect (onuse),
Comprehend Languages (no onuse), Backpack (no onuse, no tool), Lucky (pool only).
*Prereq:* Level 9 Wizard; Mirror Image and Cloudkill learned and prepared.
1. Cast Mirror Image and Cloudkill; open each row's menu on the Effects page.
2. Learn Comprehend Languages; cast it.
3. Items: [A] on the Backpack. Features: [A] on Lucky.

*Expected:* Mirror Image's menu has Edit and Remove, no Trigger; Cloudkill's has
Trigger. Comprehend Languages casts and pays a slot with no code of its own. The
Backpack's menu has no Use. Lucky opens its Edit (one pool entry, run directly).

### Hook scopes (`equipped`, `attuned`, `prepared`)
*Card:* Costume (`roll.actions, equipped`), Cloak of Elvenkind (`roll.before,
attuned`, wearable), Ray of Sickness (`attack.list, prepared`).
*Prereq:* Fresh Wizard; Costume and Cloak of Elvenkind added (Free); Ray of Sickness
learned, not prepared.
1. Check → Deception with the Costume carried; then Equip it and check again.
2. Attune the Cloak without equipping it; Check → Stealth. Equip it; Check → Stealth.
   Unequip it.
3. Combat → Attack: look for Ray of Sickness. Prepare it; look again.

*Expected:* the Costume offer appears only while it's worn. The Cloak's Advantage
applies only while attuned and equipped (a wearable's attuned window), and stops when
unequipped. Ray of Sickness is absent from the attack list until prepared, then listed;
Fire Bolt and Ray of Frost (cantrips) are always listed.

## Spells

### `level`
*Card:* Fire Bolt (0), Magic Missile (1), Misty Step (2).
*Prereq:* Level 5 Wizard (slots 4/3/2); Misty Step learned.
1. Spells: Fire Bolt → Cast. Magic Missile → Cast. Misty Step → Cast.
2. Start → Learn Spell: look at the groups. Open Fire Bolt's actions.

*Expected:* a cantrip casts directly with no method menu. Magic Missile's menu lists
Level 1, 2 and 3 (every level you have slots of, from its own); Misty Step's starts at
Level 2. Spent levels show dimmed. Learn Spell groups by level (Cantrips, Level 1…),
spells in (level, name) order. A cantrip's Prepare is dimmed and cantrips don't count
toward the prepared limit. The spellbook's level column shows "-" for cantrips.

### `school`
*Card:* Shield (Abjuration), Magic Missile (Evocation), Arcane Ward (reads it).
*Prereq:* Level 3 Abjurer.
1. [Select] Shield and Fire Bolt in the spellbook.
2. Cast Magic Missile from a slot. Then cast Shield from a slot.

*Expected:* headers read "Level 1 Abjuration" and "Evocation Cantrip". Magic Missile
offers no ward; Shield asks "Create your Arcane Ward?" (the feature tests the spell's
`school`).

### `time`
*Card:* Magic Missile (Action), Misty Step (Bonus Action), Shield (Reaction), Identify
(`1 min`).
*Prereq:* Level 3 Wizard; Misty Step and Identify learned, both prepared.
1. Combat → Begin Combat; Take Turn → Action → Magic; [B]. Bonus Action → Magic; [B].
   React; [B].
2. From the Spells page, cast Identify (Ritual); then Mage Armor.

*Expected:* Action → Magic lists the prepared Action spells (not Shield, Misty Step or
Identify); Bonus Action → Magic lists Misty Step; React lists Shield. Identify appears
in no turn list and casting it marks nothing; Mage Armor cast from the spellbook in
combat marks the Action used (a second Action spell warns "You've already used your
Action"). Out of combat nothing is marked.

### `range`, `duration` (display)
*Card:* Fire Bolt (120 ft), Shield (Self, 1 round), Mage Armor (Touch, 8 hr),
Clairvoyance (1 mile, time 10 min), Sending (Unlimited), Mirage Arcane (Sight), Misty
Step (Bonus Action), Detect Magic.
*Prereq:* Fresh Wizard; the spells learned.
1. Look at the spellbook's columns; [Select] each.

*Expected:* range reads "120ft", "Self", "Touch", "1mi", "Unl", "Sight"; time "Act",
"React", or the text as written ("10 min"; check that "Bonus Action" fits its column).
The detail header's right side packs time, range, duration and components: Detect
Magic "Act Self 10min VSCR", Clairvoyance "10min 1mi 10min VSC".

### `flags`: V and S
*Card:* Magic Missile (VS), Minor Illusion (S only).
*Prereq:* Fresh Wizard; Minor Illusion learned.
1. Add Effect → Other → Can't Speak.
2. Cast Magic Missile; Cancel. Cast Minor Illusion.

*Expected:* Magic Missile confirms "Can't speak: this spell has a Verbal component";
Cancel spends nothing. Minor Illusion casts with no confirm. Headers show "VS" and "S".

### `flags`: C
*Card:* Detect Magic (VSCR), Bless (VSC).
*Prereq:* Level 3 Wizard; Bless learned and prepared.
1. Cast Detect Magic; then Bless.

*Expected:* the spellbook's attrs column shows "C" (and "R"). Casting adds
"Concentration (Detect Magic)" before its own row; Bless asks "Breaks concentration on
Detect Magic", then "Requires a Holy Symbol worth 5+ GP" (its material is priced), and,
cast, replaces it (Testing 6.3 has the rest).

### `flags`: R
*Card:* Detect Magic (prepared ritual), Identify (known, unprepared ritual), Magic
Missile (no R).
*Prereq:* Level 3 Wizard; Identify learned, not prepared.
1. Detect Magic → Cast. Magic Missile → Cast. Identify → Cast.

*Expected:* Detect Magic's menu adds "Ritual" after the slot levels; the ritual spends
no slot. Magic Missile has no Ritual. Identify gets no engine "Ritual" (unprepared):
only Ritual Adept's "Ritual Adept: ritual" and slot levels, which confirm "Identify
isn't prepared!".

### `flags`: E and the `duration`-based Spell row expiry
*Card:* Grease (1 min), Speak with Animals (10 min), Comprehend Languages (1 hr),
Darkvision (8 hr), Magic Aura (24 hr), Arcane Lock (Until dispelled); Magic Missile (no
E).
*Prereq:* Level 5 Wizard; those six learned and prepared (swap others out).
1. Cast each (the two rituals as rituals; Darkvision on yourself). Cast Magic Missile.
2. Combat → Begin Combat; End Combat; answer Keep.
3. Short Rest.
4. Long Rest.
5. Cast Darkvision again on yourself; remove its "Spell (Darkvision)" row by hand.

*Expected:* each E spell adds "Spell (Name)" with its duration on the right ("1 min",
"10 min", "1 hr", "8 hr", "24 hr", "Until dispelled"); Darkvision also adds "Darkvision
(150 ft)"; Magic Missile adds no row. End Combat asks "Remove Grease?" (Keep keeps it).
The short rest removes Speak with Animals and Comprehend Languages only. The long rest
removes Darkvision (and its 150 ft row) and Magic Aura; Grease and Arcane Lock stay
(removed by hand). Removing the Spell row by hand removes the Darkvision effect it owns.

### `material` (costly components and `M`)
*Card:* Identify (`a pearl worth 100+ GP`), Arcane Lock (`gold dust worth 25+ GP…`),
Mage Armor (`a piece of cured leather`), Spell Scroll.
*Prereq:* Level 3 Wizard; Identify and Arcane Lock learned and prepared.
1. Cast Mage Armor. Cast Identify from a slot; Don't Cast. Cast it; Cast. Cast Arcane
   Lock.
2. Add Item → Magical → Spell Scroll → Level 1 (Free); on its "Scroll's spell" row
   pick Identify. Use it.
3. [Select] Mage Armor.

*Expected:* Mage Armor casts with no component confirm. Identify confirms "Requires a
pearl worth 100+ GP"; Don't Cast spends nothing; Arcane Lock confirms its gold dust.
The scroll casts Identify with no "Requires" confirm (it sets NoMaterial). Mage Armor's
header reads "Act Touch 8hr VS": neither `M` nor the plain material text is shown
anywhere (see Suspected issues).

### `classes`
*Card:* Cure Wounds (Bard Cleric Druid Paladin Ranger), Magic Missile (Wizard), Spell
Scroll, Spellcasting Spells (filters on it).
*Prereq:* Fresh Wizard.
1. Level up to 2; open the "learn two spells" row; look for Cure Wounds; finish.
2. Start → Learn Spell → Level 1: look for Cure Wounds.
3. Add two Spell Scrolls (Level 1): one Cure Wounds, one Magic Missile. Use each.

*Expected:* the level-up picker lists only Wizard spells (no Cure Wounds); Learn Spell
lists it. The Cure Wounds scroll asks "Not on your class's spell list: the scroll is
unintelligible. Read it anyway?"; the Magic Missile scroll doesn't.

## Features

### `class`, `subclass`, `level` (single)
*Card:* Portent (Wizard, Diviner, 3), Arcane Ward (Wizard, Abjurer, 3), Scholar
(Wizard, 2), Memorize Spell (Wizard, 5).
*Prereq:* Fresh Wizard.
1. Level up to 2, then 3 picking Diviner; then to 5.
2. Stat page: set Level to 4.

*Expected:* Scholar arrives at 2; Portent and Divination Savant at 3 (no Arcane Ward
or other subclasses' features); Memorize Spell at 5; each under its level's header.
Setting Level 4 removes Level 5 and Memorize Spell with it; Portent stays.

### `subclass` (changing the pick)
*Card:* Wizard Subclass, Portent, Arcane Ward.
*Prereq:* Level 3 Diviner.
1. Features: [A] on Level 3; reopen Wizard Subclass; pick Abjurer.

*Expected:* "Wizard Subclass (Abjurer)"; Arcane Ward and Abjuration Savant arrive, and
Portent and Divination Savant should go (re-picking replaces the subtree). Verify the
Diviner features actually go (see Suspected issues).

### `level` (a list)
*Card:* Feat (`level: 4 8 12 16`, `policy: many`), Divination Savant (`3 5 7 … 17`).
*Prereq:* Level 3 Diviner.
1. Level up to 4 (Feat: Ability Score Improvement), then to 5 and 8 (Feat: Alert).
2. Stat page: set Level to 6.

*Expected:* each listed level grants a new instance named for it: "Feat (Level 4)",
"Feat (Level 8)", "Divination Savant (Level 3)", "(Level 5)", "(Level 7)", each under its
level with its own row and pick. Lowering to 6 removes Level 7 and 8 with "Feat (Level
8)", Alert, and "Divination Savant (Level 7)"; "Feat (Level 4)" and its INT stay.

### `level` with no `class` (every character's)
*Card:* Heroic Inspiration (`level: 1`, `category: Other`, no class).
*Prereq:* fresh SRAM.
1. Create any character; open the Features page.

*Expected:* Heroic Inspiration is granted at Level 1 whatever the class, background
and species, last in the creation checklist (the "other" group).

### `pinned`
*Card:* Heroic Inspiration, Lucky, Portent (`pinned: 1`); Arcane Recovery (none).
*Prereq:* Level 3 Diviner.
1. Features page: look at Pinned. Unpin Lucky ([Select] → [Start]); pin Arcane Recovery.
2. System → Save; power-cycle; Continue.

*Expected:* Pinned lists Heroic Inspiration, Lucky and Portent by default, each also
under its level; Arcane Recovery isn't pinned. The changed pins survive the reload.

### `abilities`
*Card:* Wizard (`abilities: {8 12 13 15 14 10}`).
*Prereq:* fresh SRAM.
1. New Game; open Ability Scores before picking a class; [B].
2. Pick Wizard; open Ability Scores.

*Expected:* without a class the picker starts unassigned; after picking Wizard it
starts seeded STR 8, DEX 12, CON 13, INT 15, WIS 14, CHA 10.

### `prereq`
*Card:* Keen Mind (`Level 3 > INT 12 > &`), Heavily Armored (needs
MediumArmorTraining), Athlete (STR or DEX 13+), Boon of Fate (`Level 18 >`).
*Prereq:* Level 3 Wizard.
1. Level up to 4; open the Feat row's picker; read each.
2. Back out; Stat page: set DEX 14; reopen the Feat picker.

*Expected:* Keen Mind is enabled; Heavily Armored, Athlete (STR 8, DEX 12) and every
Epic Boon are dimmed and can't be picked; [Select] still reads them. With DEX 14
Athlete is enabled. (Add Feature ignores `prereq`; see Suspected issues.)

## Items

### `flags`: `wearable`
*Card:* Leather Armor.
*Prereq:* Fresh Wizard; Leather Armor added (Free).
1. Check AC; open its menu; Equip; check AC; Unequip.

*Expected:* the menu has Equip (then Unequip). AC 11 while carried, 12 while equipped
(armor only works worn), 11 again after.

### `flags`: `holdable`
*Card:* Arcane Focus (holdable), Wand of Magic Missiles (holdable, checks `^Equipped`).
*Prereq:* Fresh Wizard; both added (Free).
1. Open each menu. Use the wand unequipped; Cancel. Equip it; Use it.

*Expected:* both offer Equip/Unequip and neither Attune. The unequipped wand asks "You
aren't holding the wand. Use it anyway?"; equipped, it goes straight to the charges
question.

### `flags`: `attunable`
*Card:* Cloak of Protection, Ring of Protection, Bracers of Defense, Amulet of Health
(all wearable attunable).
*Prereq:* Fresh Wizard; the four added (Free).
1. Attune the Cloak; check AC and saves. Equip it; check again.
2. Attune the Ring and the Amulet; open the Bracers' menu.
3. Unattune the Amulet; Short Rest.
4. Drop the attuned Cloak.

*Expected:* attuned but unequipped, the Cloak does nothing; equipped, AC +1 and saves
+1. With three attuned, the Bracers' Attune is dimmed (MaxAttuned 3). The short rest
checklist offers an "Attune" step (a free slot and an unattuned attunable item). Drop
asks "Drop Cloak of Protection?" and the bonuses go with it.

### `flags`: `container`
*Card:* Backpack, Chest.
*Prereq:* Fresh Wizard (a Backpack with the Scholar's Pack contents).
1. Backpack menu: Close; Open. Put item in → a Dagger; on the Dagger, Take out.
2. Add Item → Containers → Chest (Free). Put the Backpack in the Chest; then try to put
   the Chest in the Backpack.
3. Drop the Chest.

*Expected:* only containers offer Open/Close and Put item in; a contained entry offers
Take out. The Chest takes the Backpack; putting the Chest in the Backpack is refused
("Can't put a container inside itself"). Dropping the non-empty Chest confirms and
removes its contents too. Two Chests added are two rows (a container never stacks).

### `time` (items)
*Card:* Potion of Healing (`Bonus Action`), Healer's Kit (none: Action).
*Prereq:* Fresh Wizard; two Potions of Healing and a Healer's Kit added (Free).
1. Combat → Begin Combat; Take Turn → Bonus Action → Magic; [B]. Action → Magic; [B].
2. From the Items page use a potion, then the other.

*Expected:* the Bonus Action Magic list holds the Potion of Healing; the Action Magic
list holds the Healer's Kit (and other Action items with a Use), not the potion. Using
the potion from the Items page marks the Bonus Action; the second warns "You've already
used your Bonus Action". Out of combat nothing is marked.

### `price`
*Card:* Arcane Focus (`price: 10 20 10 5 10` per variant), Scholar's Pack (40),
Quarterstaff (1; +N from rarity), Leather Armor, Goodberry (no price).
*Prereq:* Fresh Wizard (13 GP).
1. Add Arcane Focus → Rod; Pay.
2. Add Arcane Focus → Orb; Pay.
3. Add Quarterstaff → +1; Leather Armor → +1; Plate Armor → +3; Free each.
4. Add Goodberry. Add Scholar's Pack; Pay.

*Expected:* "Pay 10 Gold?" for the Rod: Gold 13 → 3. "Pay 20 Gold?" for the Orb:
"Not enough Gold", Gold unchanged, the Orb is still added. Quarterstaff (+1) asks 400,
Leather Armor (+1) 4000 (armor one rarity step up), Plate Armor (+3) 200000. Goodberry
asks nothing. The Scholar's Pack asks 40 even though no pack row is kept. Starting gear
added by a card's code never asks.

### `contains`
*Card:* Scholar's Pack, Diplomat's Pack.
*Prereq:* Fresh Wizard.
1. Add Item → Adventuring Gear → Diplomat's Pack (Free). Open the new Chest.
2. Add Scholar's Pack (Free).

*Expected:* no "Diplomat's Pack" row; a Chest holding everything else: Fine Clothes,
Ink, Ink Pen x5, Lamp, two Map or Scroll Cases (each its own row), Oil x4, Paper x5,
Parchment x5, Perfume, Tinderbox (the first container listed takes the rest; quantities
stack `many` items into one row, `unique` ones into separate rows). The Scholar's Pack
gives a second Backpack holding Book, Ink, Ink Pen, Lamp, Oil x10, Parchment x10,
Tinderbox.

### `weapon:` (category, finesse, thrown, ranged, versatile, flat, heavy, +N)
*Card:* Dagger, Handaxe, Spear, Dart, Blowgun, Greataxe, Longbow.
*Prereq:* Fresh Wizard (STR 8, DEX 12, Simple weapons only); add one each (Free).
1. Combat → Attack; read every entry's detail.
2. Attack with the Greataxe and the Longbow.
3. Put a Dagger in the Backpack; Attack again.

*Expected:* Dagger (finesse, DEX) +3, 1d4+1, plus "Dagger (thrown)" the same (one
entry for both Daggers). Handaxe (STR) +1, 1d6-1, and "Handaxe (thrown)" also on STR.
Spear: "Spear" 1d6-1, "Spear (two-handed)" 1d8-1, "Spear (thrown)". Dart: a single
ranged entry, +3, 1d4+1 (no melee, no "(thrown)"). Blowgun: +1 (martial: no PB), "2
Piercing" (a flat 1 plus DEX). Greataxe: -1 to hit, 1d12-1, and the roll opens with
Disadvantage (heavy, STR under 13); Longbow +1, 1d8+1, Disadvantage too (DEX under
13). A Dagger inside the Backpack is still carried: listed.

### `armor:` (light, medium, heavy, shield, str, stealth, +N)
*Card:* Leather Armor (light 11), Hide Armor (medium 12), Ring Mail (heavy 14 stealth),
Chain Mail (heavy 16 str 13 stealth), Padded Armor (light 11 stealth), Shield.
*Prereq:* Fresh Wizard (DEX 12, no armor training); each added (Free).
1. Equip Leather: AC; Check → Stealth. Equip Hide too; then swap to Hide.
2. Stat page: DEX 18. AC with Hide; then with Leather.
3. One at a time (unequip the last first): Ring Mail: AC, Speed, Stealth. Chain Mail:
   AC, Speed. Padded: Stealth.
4. With Leather on, Equip a Shield; add Shield (+2) and swap.

*Expected:* Leather 12 (11+DEX), no Stealth Disadvantage. Equipping Hide while wearing
Leather is refused ("You're already wearing armor"). Hide 13; at DEX 18 Hide 14 (DEX
capped at +2) while Leather gives 15. Ring Mail 14 with no DEX, Speed 30, Stealth with
Disadvantage; Chain Mail 16, Speed 20 (STR 8 under 13), back to 30 when removed. Padded
gives Stealth Disadvantage though light. The Shield adds 2 (Shield (+2) adds 4) and
leaves ArmorType alone (Mage Armor would keep working). Every piece, Shield included,
brings Untrained Armor while worn.

### `tool:`
*Card:* Calligrapher's Supplies (one entry, DEX), Gaming Set (variants, two entries,
WIS).
*Prereq:* Fresh Wizard (Sage: CalligraphersSuppliesProf); Gaming Set → Dice added
(Free).
1. Use Calligrapher's Supplies.
2. Use the Gaming Set (Dice).

*Expected:* neither needs equipping. Calligrapher's Supplies goes straight to a DEX
check DC 15 with +1 DEX +2 PB (one entry: no menu). The Gaming Set opens "Utilize" with
"Discern whether someone is cheating" (10) and "Win the game" (20); the check is WIS
+2 with no PB (no DiceProf), titled "Dice".

## Keys not exercised

- **`variant`** (F, E, I): no ROM card declares it. The engine reads it in Add Item,
  Add Effect, the detail titles and the scan path (`CardVariant`), so it can only be
  seen by scanning a tag that carries one (Testing 13). Add Feature and the grant sweep
  ignore it (always variant 0), so a feature tag's `variant` would only matter on scan.
- **`variants` on features** (Elf, Tiefling): no engine picker reads it. Add Feature
  and the Species picker grant variant 0; the cards' own `setup` rows hard-code their
  lineage lists and call `^SetVariant`. Removing the key would change nothing visible.
- **`contains` on a feature** (an origin card's starting gear, read at creation's Done)
  and **`contains` on a container** (seeding its contents), and **`"Gold" n`** in a
  manifest: no ROM card uses them (the Wizard and backgrounds give gear from `setup`).
- **`state` plain string slot** (`form: "Bear"`): no ROM card declares one.
- **Spell row expiry for `1 round` and `2 hr`**: the generic Spell card handles them,
  but no `E` spell has those durations. `6 rounds` (Tsunami) is Concentration, not E.
- **`weapon:` category `improvised`**: no ROM item uses it. `light`, `two-handed`,
  `reach`, `loading`, `ammunition` have no engine effect (prose; readable only through
  `^ItemInfo`).
- **`flags: attunable` without `wearable`/`holdable`** (attuned window open while
  merely attuned): every attunable ROM item is wearable.
- **`time: Reaction` on an item**: no ROM item uses it (and the React list wouldn't show
  it; see below).
- **`class` as a negative match**: there is one class card, so "not your class" can't
  be shown; re-picking the same class does nothing.
- **`onequip` / `onunequip`**: supported (item.c) but no ROM card uses them.
- **`M` flag**: set by the packer from `material`, readable as `"flags" ^SpellInfo`
  bit 32, but nothing in the engine or UI shows or reads it.

## Suspected issues

1. **Companion effects can't be added by hand.** src/views/effects_page.c:278
   `HandAddable` rejects every companion card, so Add Effect never offers Bane, Heroism
   (Spell Effects), Manacled, Netted, Chained or Caltrops (Item Effects), and those
   categories never appear. The guide says they are hand-added: §J line 982 ("you add
   it by hand"), line 984 (Manacled's "Unchained" from the Add Effect menu), §K.1 line
   1011 (Bane, Heroism from an ally, with a `setup` `^AskNumber`). card format.md
   ("never offered for manual add") agrees with the code, so the two docs disagree.
2. **Add Feature's "Backgrounds" never matches.** src/views/feature_page.c:359 lists
   the category "Backgrounds"; cards use `category: Background` (guide §C.1), so the
   entry is always dimmed.
3. **Add Feature ignores `prereq` and `policy: many`.** src/views/feature_page.c:378
   (`AddFeatureFromCategory`) never calls `FeatQualifies`, so feats failing `prereq` are
   offered undimmed (guide §C.2: "pickers dim feats that fail"), and line 389 hides every
   granted feature, so a repeatable (`many`) feat can't be added again.
4. **An item with `time: Reaction` has no list.** src/views/combat_menu.c:327 `React`
   collects hook offers and Reaction spells only; `MagicPick` is reached only from the
   Action and Bonus Action lists. Guide §C.5 line 259: `time` picks "which turn list
   shows the item's Use".
5. **Material text and `M` are never shown.** src/views/spellbook_page.c:395–398 puts
   V, S, C, R in the header and nothing else reads `material` except the GP confirm
   (src/cast.c:189); the descriptions don't repeat it. Guide §C.3 line 228: non-costly
   components "only show on the card".
6. **Improvised weapons can be proficient.** src/attack.c:69 `Proficient` adds PB for
   `improvised` when `ImprovisedWeaponProf` > 0 (Tavern Brawler sets it). Guide §E.6
   line 423: "improvised (proficiency never applies)".
7. **Pool-only features rank as passive.** src/views/feature_page.c:59 `RowRank` counts
   `onuse` or `viewdef`, not pools, so Lucky and Arcane Recovery (pips, guide §H.14
   "Pools get a charges widget automatically") sort after rows with a widget; model.md
   line 1136 says rows with "a widget" come first.
8. **Re-picking the subclass may leave the old subclass's features.** The grant sweep
   (src/feature.c:312 `RunGrantSweep`) only grants; the old features' Source is the
   Level 3 instance, not Wizard Subclass, and only creation's `RevokeMembersOf` revokes
   by membership. model.md: "re-picking replaces the subtree in place". To confirm with
   the `subclass` scenario.
9. **A list `level` sorts as 0.** tools/rmake/src/pack_cards.c:1023 takes the level only
   when it is a single integer; card format.md line 339 says a list sorts by its first
   element. Visible in a Fresh Wizard's Add Feature → Wizard: Feat, the Savants and
   Spellcasting Spells come before Scholar (level 2).
10. **`abilities` is code, not a list.** inc/cardkeys.h:41 types it CODE (evaluated by
    src/views/ability_picker.c:396); card format.md line 286 documents type 3 (list).
    Harmless, but the docs and the packer differ.
11. **`flags: M` is accepted.** tools/rmake/src/pack_cards.c:126 takes an `M` letter
    silently; the guide (§C.3) and card format.md say M is never written.
12. **The item header reads a key that doesn't exist.** src/views/card_detail.c:261
    reads a `count` attribute (for "x20" on a scanned stack); `count` isn't in
    inc/cardkeys.h, so the packer rejects it and the header never shows a count.
13. **A plain item of a price-list card costs the first variant's price.**
    src/gear.c:322 falls back to `prices[0]`, so a plain Arcane Focus asks 10 (the
    Crystal's) and plain Ammunition 1. The guide (§C.5) only defines prices per variant.
