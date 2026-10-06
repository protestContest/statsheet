# Missing Cards

2024 PHB content with no card in `res/` yet, checked by file name and `=K Name`
header on 2026-10-05. Only content printed in the 2024 PHB is in scope; 2024 DMG
magic items are out, even though `res/Items/Magical/` holds a few. Delete a line
when its card lands, and build it to `support/model.md`.

## Wizard class features (1 of 10 missing)

- Epic Boon (level 19): no card grants it. In model.md the Feat slot covers it
  (`level: 4 8 12 16 19`, "Granting"), but `res/Features/Wizard/feat.txt` stops
  at 16. The 12 Epic Boon cards exist.

## Wizard subclass features (5 of 20 missing)

- Projected Ward (Abjurer 6)
- Spell Breaker (Abjurer 10)
- Greater Portent (Diviner 14)
- Phantasmal Creatures (Illusionist 6)
- Illusory Reality (Illusionist 14)

## Damage-type effects (2 of 3 missing)

model.md "Conditions and effects": Resistance, Immunity and Vulnerability are one
card each with damage-type variants, marking damage in `damage.before`.

- Immunity
- Vulnerability

## Existing cards not yet in model shape

Not missing, but they need rework to match model.md:

- **Cover:** two cards (Half Cover, Three-Quarters Cover), rules text only. The
  model has one Cover card with Half / Three-Quarters variants.
- **Resistance:** `resistance.txt` is rules text only, with no variants;
  `fire-resistance.txt` is a hard-coded copy that becomes the Fire variant.
- **Senses** (Blindsight, Darkvision, Tremorsense, Truesight): rules text only.
  The model gives each range variants ("Darkvision (120 ft)").
- **Resilient:** still "Resilient: Constitution". The model has one Resilient
  card with the ability as its variant.

## Not cards

- Unarmed Strike, Grapple and Shove are built into the attack list, and the
  standard actions into the Action list (model.md "Combat").

## Complete

- Feats: Origin 10/10, General 43/43, Fighting Style 12/12, Epic Boon 12/12
- Weapons 36/36 (plus Improvised Weapon)
- Armor 13/13
- Tools 37/37
- Adventuring Gear: every row, including packs, containers (`res/Items/Containers/`),
  Net (under `Weapons/`) and Spellbook
- Consumables: Acid, Alchemist's Fire, Antitoxin, Basic Poison, Holy Water, Oil,
  Rations, Potion of Healing (the PHB's only healing potion)
- Spells 391/391; 140 are still unimplemented stubs
  (`grep -rl "statlang deferred" res/Spells`)
- Species 10/10, Backgrounds 16/16, Conditions 15/15
- Shared effects: senses, cover, Resistance, Dodging, Hidden, Bless,
  Concentration, the generic Spell row

`authoring-test/authored/` adds 154 companion cards that aren't in `res/` (153
effects, mostly spell rows plus a few like Stonecunning and Large Form, and a
Goodberry item). They aren't counted here: a spell without a companion uses the
generic Spell row.
