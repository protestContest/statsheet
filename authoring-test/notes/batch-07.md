# Batch 07 notes (Tools and Weapons, 48 cards)

All 48 files authored under `authoring-test/authored/Items/{Tools,Weapons}/`. Most are
pure data (`category`, `tool:`/`weapon:`, `price`, plus `flags` on a few). Only the
Net has code. Tier: tools and weapons are Assist through the engine's `tool:`/`weapon:`
handling. The Net is Assist (DC shown and alerted).

## Per-card problems

### Tools (all 11)
- **`tool:` syntax is under-specified.** Section 11 gives only
  `ABILITY {"Utilize use" DC} …`. I wrote `tool: WIS {"Win the game" 20} …`. Open
  questions: is ABILITY `WIS` or `Wisdom`? Can a Utilize entry have no DC? How long
  can a label be on a GBA screen? (I shortened Potter's and Tinker's labels.) Are
  the entries a single list or repeated groups? One complete tool example in section 12
  would settle it.
- **No tool-kind key.** "Gaming Set", "Musical Instrument" and "Artisan's Tools" are
  real rules categories. Backgrounds say "choose one kind of Artisan's Tools", the
  Crafter feat targets Artisan's Tools, and Musician targets instruments. Pickers
  need this, but it can only stay in the description. Suggest `tooltype: artisan|gaming|instrument`.
- **Craft lists** (Poisoner's, Potter's, Smith's, Tinker's, Weaver's, Woodcarver's): the
  model has no crafting, so they stay prose with a comment. That's fine for the
  app, but the guide's "doesn't model" list (section 1) should name crafting so
  authors don't hunt for a verb.
- **How tool proficiency links to the card is unstated.** Section 4 names the flag
  (`<ToolName>Prof`), but nothing says whether `tool:` reads it automatically or what
  the `Skill` context value is (the tool's name hash?).
  **Three-Dragon Ante Set** shows the gap: removing spaces and apostrophes gives
  `Three-DragonAnteSetProf`, which isn't a legal stat name (letters/digits only).
  The rule should also say "remove hyphens".
- **Flags for tools:** unclear whether tools should be `holdable`. I left flags off,
  because the guide's examples give no flags to non-wearable gear. The guide should
  say which items need `holdable`.
- **Playing Cards / Three-Dragon Ante / Weaver's / Woodcarver's:** prices below 1 GP
  were rounded down to the 1 GP minimum, per section 11.

### Weapons (general, all 36 weapon files)
- **Mastery has no home.** Every weapon lists a Mastery property, but there's no
  `mastery` key, hook or effect. I commented it as prose on every weapon, since a
  Wizard has no Weapon Mastery anyway. A feat or multiclass that grants mastery
  couldn't be supported. At least a data key (`mastery: Topple`) would let the detail view
  show it and a future feature read it.
- **What the engine does with properties isn't documented.** `heavy` (Disadvantage
  if STR/DEX < 13), `light` (the bonus-action extra attack), `loading`, `thrown` (draw
  as part of the attack; STR for melee weapons) and `versatile` (does the attack list
  show both a one-handed and a two-handed entry?). I assumed all of these are
  engine-side and added comments. If they aren't, the Heavy rule needs a
  `roll.before` on every heavy weapon. One sentence per property in section 11 would
  remove the doubt.
- **Weapons and `equipped`:** the Longsword example has no `flags`, so weapons don't
  seem to need `holdable`/equipping to appear in the attack list. That's implied but
  not stated. If they must be held, the example is wrong.

### Specific cards
- **Blowgun:** "Deals 1 Piercing damage" can't be written in `NdM` syntax. I used
  `1d1`. The guide should allow a flat number (`1 Piercing`) or bless `1d1`.
- **Dart:** a Ranged weapon with Thrown and no ammunition. `thrown(20/60)` on a melee
  weapon presumably means "melee, can also be thrown". The guide has no way to say
  "thrown only". I wrote `ranged(20/60)` (comment explains), which loses the "thrown"
  identity (it matters for, e.g., Thrown Weapon Fighting). Also made it `stackable`,
  since darts are carried in bundles. Is stacking OK for weapons, given that the
  `Weapon` context is the item instance?
- **Javelin:** `stackable` for the same reason. Dagger, Handaxe and Light Hammer were
  left non-stackable as a judgement call. The guide doesn't say which gear should stack.
- **Lance:** "Two-Handed (unless mounted)". Mounts aren't modeled, so it's always
  two-handed, with a comment.
- **Improvised Weapon:** you don't add PB to attack rolls with an improvised weapon
  (a general rule, not in this text). `weapon:` must be `simple|martial` and has no
  "no proficiency" property. I marked it `martial`, so a Wizard (no
  MartialWeaponProf) gets no PB. That's a hack: the result is right for a Wizard,
  but it's semantically wrong and fails for a martial-proficient character. The
  alternative is a `roll.before` that adds a `-PB` modifier group with
  `0 0 <-PB> 0 ^AddDice`, but the guide doesn't say whether a zero-dice group is
  legal. Suggest an `improvised` property, or a documented flat-modifier verb. It
  also has no price, and "DM picks the damage type / treat as a similar weapon"
  stays prose.
- **Net:** 2024 lists it as Adventuring Gear, but it lives in Weapons/, so I kept
  `category: Weapons`. It isn't an attack roll, so the attack-list offer's action
  only alerts the target's DEX save (DC 8 + ModDEX + PB) and the escape and
  destruction numbers. Restrained lands on another creature, so it stays a
  reminder. Questions: (1) is a plain alert an acceptable `attack.list` action? The guide
  says the action "runs the attack" (`^SpellAttack`, `^Attack`) but doesn't give the
  action's stack contract (I assumed `--`). (2) Should the offer only appear while the
  Net is held (`attack.list, equipped:`)? The guide doesn't say whether gear must be
  equipped. (3) Throwing it doesn't remove it from inventory (not tracked, like
  ammunition).

## General

- **This batch is mostly data, and the data keys are the weak point.** `tool:` and
  `weapon:` each get one line in section 11. A worked example of each with every
  property, plus one sentence on what the engine does per property, would have
  answered most of my questions.
- **Missing keys:** `mastery`, tool kind (`tooltype`), a flat-damage form for
  `weapon:`, a "thrown-only ranged" form, and an improvised / no-proficiency marker.
- **Missing guidance:** which items get `holdable` and which get `stackable`; whether
  weapons must be equipped; stat-name derivation for names with hyphens; the
  `attack.list` action contract for non-roll actions such as the Net; and whether a
  modifier-only dice group (`0 0 mod type ^AddDice`) is legal.
- **Section 1's "does not model" list** should add crafting and weapon mastery
  (outside Wizard scope), so authors know to stop looking.
- **Price rounding** (section 11) was clear and easy to apply.
