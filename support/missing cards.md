# Missing Cards

XPHB content with no card in `res/` yet, by type. Checked against the
5etools XPHB data (2026-07-20). When a card here gets built, delete its
line.

## Feats

8 of 77 XPHB feats exist (Alert, Lucky, Magic Initiate, Tough,
Elemental Adept, Fey Touched, Resilient, War Caster).

### Origin (6 of 10 missing)

Each of these is referenced by background cards, which currently carry
an alert-stub setup row ("has no card yet; track it at the table").
Building the card should also upgrade the stub to a real source-tagged
grant.

- Crafter (Artisan)
- Healer (Hermit)
- Musician (Entertainer)
- Savage Attacker (Soldier)
- Skilled (Charlatan, Noble, Scribe)
- Tavern Brawler (Sailor)

### General (39 of 43 missing)

- Ability Score Improvement (also the L4/8/12/16 class feature — see below)
- Actor
- Athlete
- Charger
- Chef
- Crossbow Expert
- Crusher
- Defensive Duelist
- Dual Wielder
- Durable
- Grappler
- Great Weapon Master
- Heavily Armored
- Heavy Armor Master
- Inspiring Leader
- Keen Mind
- Lightly Armored
- Mage Slayer
- Martial Weapon Training
- Medium Armor Master
- Moderately Armored
- Mounted Combatant
- Observant
- Piercer
- Poisoner
- Polearm Master
- Ritual Caster
- Sentinel
- Shadow-Touched
- Sharpshooter
- Shield Master
- Skill Expert
- Skulker
- Slasher
- Speedy
- Spell Sniper
- Telekinetic
- Telepathic
- Weapon Master

Partial: Resilient exists only as the hard-coded "Resilient:
Constitution"; the real feat chooses the ability.

### Fighting Style (all 12 missing)

No wizard path reaches these; only relevant for scanned cards or a
future multiclass.

- Archery
- Blessed Warrior
- Blind Fighting
- Defense
- Druidic Warrior
- Dueling
- Great Weapon Fighting
- Interception
- Protection
- Thrown Weapon Fighting
- Two-Weapon Fighting
- Unarmed Fighting

### Epic Boon (all 12 missing)

Reachable at level 19, where the ASI can be swapped for a boon.

- Boon of Combat Prowess
- Boon of Dimensional Travel
- Boon of Energy Resistance
- Boon of Fate
- Boon of Fortitude
- Boon of Irresistible Offense
- Boon of Recovery
- Boon of Skill
- Boon of Speed
- Boon of Spell Recall
- Boon of Truesight
- Boon of the Night Spirit

## Items

Items are a curated set (20 cards), not tracked against the full
XPHB/XDMG tables — an item earns a card when the sheet can track its
mechanics (charges, slots, AC, resistances, uses) or it's a likely
hand-out in a wizard campaign. Rough priority: Pearl of Power, the
scrolls, the potion tiers, Wand of the War Mage, the defensive wear,
then the charge wands/staffs.

### Consumables (countable uses)

- Potion of Superior Healing
- Potion of Supreme Healing
- Spell Scroll (Level 1) through (Level 9) — generic per-level cards
  replacing the one hard-coded Fireball scroll; the wizard scribing
  interaction (cast once OR copy into the spellbook) is future
  mechanics worth owning
- Antitoxin
- Potion of Resistance
- Potion of Speed
- Potion of Invisibility
- Potion of Flying

### Slot-and-casting items

- Pearl of Power
- Wand of the War Mage (+1/+2/+3)
- Ring of Spell Storing
- Wand of Web
- Wand of Fireballs
- Wand of Lightning Bolts
- Staff of Fire
- Staff of Frost
- Staff of Power
- Staff of the Magi

### Defensive wear

- Cloak of Displacement
- Brooch of Shielding
- Mantle of Spell Resistance
- Robe of the Archmagi

### Mundane

- Component Pouch
- (Background equipment lists — robe, pouches, tools — stay prose-only:
  no mechanics, pure inventory noise)

## Wizard class features

- Ability Score Improvement (levels 4, 8, 12, 16) — nothing fires at
  these levels today; the level-up flow has no ASI/feat offer at all
- Epic Boon (level 19)

## Wizard subclass features

- Projected Ward (Abjurer 6)
- Spell Breaker (Abjurer 10)
- Greater Portent (Diviner 14)
- Potent Cantrip (Evoker 3)
- Overchannel (Evoker 14)
- Phantasmal Creatures (Illusionist 6)
- Illusory Reality (Illusionist 14)

## Complete types

- Spells: 391/391 XPHB spells present. 140 of them have deferred
  statlang — an alert-only onuse. Find them: `grep -l "statlang
  deferred" res/Spells/*.txt`
- Species: 10/10
- Backgrounds: 16/16
- Conditions: all XPHB conditions have E cards

## Related gaps (not cards)

- The Add Feature menu lists every ungranted F card unfiltered; 69 new
  feat cards would need a `feat: 1`-style marker filter (the
  species/background marker pattern) to stay usable
