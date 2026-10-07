# Review notes

Decisions made while you were away, for you to check. Newest last.

## Stage 8 (casting)

- **Stage 8 deletes only the casting traps.** The spell pickers (`^ChooseSpells`,
  `^PrepareSpell`, `^SwapSpell`, `^PreparedList`, `^PickSpell`, `^PickLevel`) stay until
  stage 9, because their replacement (the new `^Choose`) arrives there. The plan's
  stage 8 "Deleted" list still names them; I'll move them to stage 9.
- **`res/Cards.txt` packs every card the current engine runs,** not only the test
  subset: 672 of 728 files. It shrinks as stages break more cards. The plan says "the
  test subset"; this is the same rule, just generous.
- **A card's cast method fixes its level only when it pays,** so `cast.before` sees the
  spell's own level for card methods (Magic Initiate, a wand). Slot rows pass their
  real level.
- **Ritual casting:** the built-in Ritual row appears only for a prepared ritual spell;
  Ritual Adept's card offers rituals from the book that aren't prepared. The model's
  "Other spell flows" table said the built-in covers book rituals "prepared or not",
  which is the wizard's rule, not everyone's.
- **`material` and the M flag** (relayed by Statpack as your decision): `material` holds
  every material component's text, and the packer sets M from it. The gate confirms
  "Requires …" only when the text prices the component in GP; other components show
  only on the card. Our packer still accepts an `M` written in `flags` (harmless).
- **Spellbook verbs** are in: `^Spells`, `^SpellInfo` (level, school, time, flags,
  classes, known, prepared, castable, plus **duration**, which Shield's row needs and
  the model didn't list), `ability list ^LearnSpells`, `^ForgetSpells`,
  `^PrepareSpells`, `^UnprepareSpells`. The old readers are gone. `spells.prepared`
  replaces `preparedspells`; `classes` (key 26) replaces `bonus`. A spell without
  `classes` falls back to the built-in Cleric/Druid/Wizard table until cards carry it.
- **The cast's spellcasting ability** is implemented without a new stat: the cast
  frame records a learned spell's variant as Ability, and inside such a cast a card
  reading `SpellMod`, `SpellAttackMod` or `SpellSaveDC` gets the value shifted by that
  ability's modifier minus the class's. With variant 0 nothing changes. Caveat: the
  "class's ability" is implicit in the Stats.txt formulas (ModINT today); a non-wizard
  class needs a way to set it (open question 15 from Statpack).
- **The linter and the round-trip check follow `res/Cards.txt`,** so cards the ROM
  doesn't pack can't fail the build.
- **Statpack's 24 doc questions** (answered in the guide; see the commit "Docs: answers
  for Statpack"). Ones that set policy:
  - target questions ("Cast on yourself?") stay in `onuse`; only a question that can
    cancel the cast goes in `cast.before`, handing its answer on with `^SetContext`;
  - a reaction that raises AC alerts the new AC from its own card (the React list is
    engine-built, so it can't show it);
  - `^SpellAttack` keeps its name argument: effects make attacks under their own
    names (Alter Self's Natural Weapons);
  - save-for-half spells keep a separate `^Alert` for the DC (no info argument added
    to `^DamageRoll`);
  - **a new stat, `SpellAbility`** ("INT"…), set by the class card with `^ApplyStats`,
    is the class's spellcasting ability; `SpellMod`/`SpellAttackMod`/`SpellSaveDC`
    derive from it (stage 9 builds it). This is how a non-wizard class works;
  - `HitDieType` is set by the class card, and `MaxHP` derives from it (stage 9);
  - starting equipment option B is no longer deferred: a `setup` row offers the
    choices;
  - `^ForgetSpells` forgets only spells the calling card learned (engine changed).
- **Statpack wave 2 (features), ~70 questions.** Design calls I made:
  - `variant n name ^AddItem` (an arity change), so a background can add "Gaming
    Set (Dice)" or Ammunition as Arrows. A tool with variants reads its variant's
    `…Prof` (`LuteProf`). Ammunition is one card with variants.
  - `name ^HasItem -- count` (new trap), `"ac"` in `^ItemInfo` (armor base / shield
    bonus), and new stats `ImprovisedWeaponProf`, `MaxHPPerLevel` (per-level HP
    bonus: Dwarven Toughness, Tough; it makes lowering the level correct with no
    level-down hook) and **`ReactionUsed`** (cards spend a reaction from a hook;
    React sets it; your turn's start clears it). This revisits the earlier "no
    ReactionUsed" decision: non-spell reactions triggered from hooks need it.
  - **An entry spends what its list spends** (a Bonus Action offer casting an Action
    spell spends the Bonus Action); a feature's row Use spends nothing.
  - **`NoVerbal` mark**: a card's `cast.before` sets it for a cast without Verbal
    (Subtle Spell, Telekinetic's Mage Hand); Can't Speak honors it.
  - Alert's +PB is a delta on the `Initiative` stat (shows on the sheet), not a roll
    rider.
  - **Open for you:** who sets spell slots, `PreparedSpells` and `KnownCantrips` for
    classes other than full casters. Today they're Stats.txt formulas with the
    full-caster tables. A clean answer is probably a class stat (caster type, and
    the class's prepared/cantrip counts per level) that the formulas read; I didn't
    design it.

## Stage 9 (picks), first half

- **Proficiency stats are counters.** `^ApplyStats` adds, so two sources of Arcana
  make `ArcanaProf` 2; the skill formulas read `ArcanaProf 0 >`. Removing one source
  keeps the other's proficiency. This closed the "backgrounds set skills absolutely"
  bug (four known round-trip failures now pass). Documented in the guide's §I.
- **Alert** now adds 1 to a new counter, `InitiativeProf`, and `Initiative` adds PB
  while it's above 0 (same idea as a skill). This replaces "a delta on Initiative",
  which couldn't follow PB as it grows without a level-up hook.
- **`level` lists:** one level packs as an integer, a list (`4 8 12 16`) as a list;
  each listed level ≤ Level grants an instance with variant "Level N". A feature with a
  level and no class, subclass, species or background belongs to everyone (Heroic
  Inspiration is `level: 1`). `universal` and `repeatlevels` are gone.
- **`"prepared" ^SpellInfo` reads your own prepared list,** not the union with
  cantrips and feature answers, so a prepare picker can revert and re-apply it. This
  matches the guide's wording.
- **`^Choose` reuses the existing multi-select dialog** (the Languages one), so its
  info line reads "Choose N".
- **Recurring spell learning** is two new Wizard cards: Wizard Spells (`level: 2 3 …
  20`, two spells of a level you have slots for) and Wizard Cantrip (`level: 4 10`).
  The Savants are `level: 3 5 7 … 17`, two picks at level 3, one after. Their filter
  checks the school but not "classes contains Wizard" (test subset only).
- **Magic Initiate (test copy)** learns its spells with ability 0 (the class's), not
  its own INT/WIS/CHA pick; its Spell List row only enables with no variant (Human's
  Versatile). Statpack's final card can do the ability row.
- **Amulet of Health, Headband of Intellect** use the guide's floor pattern on attune
  only (not equip).
- **Checklists skip disabled rows** when the cursor advances after a completed row.
- **`res/Cards.txt` packs 677 cards.** Excluded now: cards with old-format rows or
  removed traps that I didn't rewrite.


## Statpack waves 3–4 (items, effects, spells): ~155 questions

Answered in the docs (2ce41c4, 9251411). Calls that set policy:

- **Expiry:** "10 minutes" and "1 hour" end at the next rest, "8/24 hours" at the next
  long rest. **The generic Spell row now expires by itself** from its spell's
  `duration`, and a non-Concentration spell's effects take that row as their Source
  (Darkvision for 8 hours needs no card of its own).
- **New traps:** `^EndSpell` ("on a success the spell ends": ends Self's Source
  Concentration, or Self), `^UseSelf` (an offer runs the card's Trigger instead of
  duplicating it), `^SpendHitDie` (Durable). **Arity changes:** `n name
  ^RemoveEffect` (newest first), `variant n name ^RemoveItem`, `name kind … 
  ^SpellAttack` (melee/ranged).
- **Computed stats take no deltas.** New inputs `SpeedBonus`, `SaveBonus`; new
  `BonusActionUsed`. Skill bonuses on some rolls are roll riders.
- **Can't Speak / Can't Cast move into the built-in cast gate** (one confirm, after the
  cards' `cast.before`), fixing double asks and the NoVerbal ordering problem. The
  shared cards become plain rows.
- **Casts spend their casting time** unless a turn-list entry started them (a Reaction
  spell from a hook sets ReactionUsed). Nothing is refused.
- **Spells you don't know** (scrolls) cast as a temporary instance, and a spell's
  `prepared` hooks run during its own cast however it's cast. `prepared` is now the
  default scope for spell hooks.
- **Scroll numbers:** a cast inside a context holding `SpellSaveDC`/`SpellAttackMod`
  reads them; a `NoMaterial` mark skips the material confirm.
- **`"Skill" ^Context` is the display name** ("Sleight of Hand"), not the stat name.
- **One shield at a time is engine-enforced.** Packs are replaced by their items
  (into the Backpack). `price` may be a per-variant list. Ammunition is counted, not
  spent by attacks.
- **Add Effect:** a `many` effect already active gets another instance; a card with
  variants asks which, plain card first.
- **Execution rules added:** a callback that removes its own instance finishes (return
  and marks count); one reacting instance per firing; pools fill after `onadd`; HP
  follows MaxHP down; an instance removed during its own `onadd` finishes it, then
  goes.
- Engine work for all of this is listed in plan.md (stage 9 "Also", stages 10–11).
- **Implemented** (3dd7d61) everything in that list that belongs to done stages, with
  tests in `test/tests/rules.c`. Two changes from the answers: **Add Effect lists only
  `variants`** (the "plain card first" answer would have given Cover a coverless
  entry; a variant-free state is a variant, Manacled's "Unchained"), and **`^Ask`
  reads answers up the chain**, so a card pre-answers with `^WithContext`
  (Concentration's save does).
- **`MaxHPBonus`** (Statpack asked): a flat max-HP input beside `MaxHPPerLevel` (Aid,
  Heroes' Feast, Boon of Fortitude).
- **`price` packs as one integer or a list** (the `level` shape; card format.md key 25).

## Stage 9, second half

- **Levels are instances of a `Level` card** (variant "1", "2"…; `res/Features/level.txt`).
  The sweep makes Level 1…Level and sources each grant to its level; lowering Level
  drops the levels above with what they brought. On the Features page each Level is a
  row for now (stage 12 groups by them); [A] reopens that level's checklist.
- **The sweep never runs inside a stat notification:** origin stats and Level mark it
  pending; creation picks, checklist row actions, level-up and load run it. This
  closed the mid-notify and abandoned-creation bugs.
- **The checklist tree:** headers are info rows (checked, skipped by the cursor;
  [A] shows the card), rows are indented two spaces per level, a single-row card folds
  into its row, and a level-up leads with a Stats node ("Max HP 7 to 12"). Not done:
  collapsing finished subtrees.
- **Cancel level up** = the save taken just before the level-up, reloaded
  (`RestoreCheckpoint`). It also discards unsaved changes made since the last
  checkpoint before the level-up began; acceptable since level-up starts by saving.
- **START jumps to a checklist's Done** (new; the sessions use it).
- **Statpack's touch-up answers:** `+N` prices from rarity, not lists; `^RemoveItem`
  variant 0 takes plain copies first; SaveBonus applies to death saves; Wish's
  duplicate is a `^CastAt` (so it runs the gate; ^Resolve is for stored spells only);
  1-round effects also end at `combat.end`.

## Stage 10 (equipment and attacks)

- **The test subset's weapons, armor and the cards that touched AC are Statpack's**
  end-state cards, copied over (they're data, and they're the baseline anyway).
- **`Untrained Armor`** is a new engine-installed shared effect (guide §J), added while
  you wear armor you lack the training for; the cast gate confirms any spell in it.
  Statpack needs to add the card (told them).
- **One suit of armor at a time** too, like shields: equipping a second is refused.
- **Add Item asks for a variant with the plain item first** (so a plain Dagger is the
  default and +1/+2/+3 follow), unlike Add Effect, which lists only `variants`.
- **The packer accepts bare-word lists** (`classes: Sorcerer Wizard`), as the guide
  writes them.
- **The linter now skips** a `.`-called quote whose paths return at different depths
  (a conditional list element) instead of failing, and models `^Confirm`'s `%`
  arguments.
- **Creation starts Gold at 0**; the class's and background's `"Gold" n` add to it.
- The Wizard card applies `SimpleWeaponProf`.

## Stage 11 (combat and turns)

- **The action menu's "Battle" is now "Combat"**: Begin Combat / Take Turn, Attack,
  React, End Combat. Initiative is rolled by Begin Combat (no separate entry).
- **A used turn row** ([A] on Action or Bonus Action after it's spent) offers "Take
  another" (the DM granted one) or "Mark unused".
- **What an entry pays for:** a cast made directly by a turn-list entry is covered by
  the entry; a cast nested in a roll inside it (a smite on an attack's damage) spends
  its own time. Out of combat nothing is spent.
- **Turn state** (Action used, Movement) isn't saved; the used stats are.
- **The generic Spell row's expiry lives in the shared `Spell` card** (statlang over
  `"duration" ^SpellInfo`), not in C.
- **Origins are marked by `category`** (Class, Background, Species), like Statpack's
  cards; the `type` key is gone, and our background cards say `Background` (they said
  `Backgrounds`).
- **`damage.before` is `amount -- delta`** and Take Damage no longer asks the type:
  `^Resist` asks it (the DamageType question) only when a typed rule is in play.
- More test-subset cards are now Statpack's (Shield, Dodging, Hidden, Misty Step,
  Healing Word, the damage.before cards, Aasimar, Dwarf, Tiefling, Mage Armor).

## Stage 12 (pages)

- **Pin / Unpin is on the card detail** ([Select] on a feature, then [Start]), not in
  the [A] menu: features with one action keep running it directly on [A]. The model
  now says so.
- **A pinned feature shows twice** (Pinned and its level), one view drawn at both rows.
- **Features from no level** (added by hand) close the list, under no header.
- **The spellbook filter is [B]** (the title reads "Prepared Spells" while it's on).
- **Idle sleep** uses the BIOS Stop with the screen blanked; any button wakes it and
  the waking press is swallowed. **Please check on hardware:** waking, and whether the
  GBA SP backlight goes off (mGBA stops producing frames in Stop mode, so the sessions
  can't show the wake).
- **Not done:** a full manual pass of `support/Testing.md`; fly/climb/swim speeds
  aren't on the stat page at all.

## Stage 13 (final cards)

- **`res/` is now Statpack's card set** (as of Guide 9a5e979), plus two engine cards
  it lacked: **`Level`** (now documented in guide §J; told Statpack) and the shared
  **`Spell`** card's expiry hooks (Statpack's copy is the plain row; ours ends it by
  duration, as the model says).
- **Memory:** with the full set the GBA ran out of heap at boot. The loader copied
  every string literal in card code into the heap (138 KB). Literals are now interned
  when their code runs; boot uses 103 KB of the 256 KB heap.
- **Feature rows are the card's name, then its viewdef's widgets** (Statpack's
  viewdefs are widgets only, matching the model's Features page picture). The Level
  header reads "Level 4".
- **The Symbols resource carries stat names** (card format.md), so a stat named only
  in card code still reads by name.
- **The round-trip test ignores resource stats** (HP, TmpHP, ReactionUsed,
  BonusActionUsed, HeroicInspiration, Gold): Aid, Heroes' Feast, Armor of Agathys and
  Slow change them on purpose.
- **Tests now use engine verbs where the final cards' flows differ** (Contingency's
  and Glyph's tests became `^Prepay`/`^Resolve` tests; Contact Backlash's onremove
  test uses a test card).
- **`background` and `species` keys are gone** (unused by the final set): the sweep's
  only membership axis is `class`/`subclass`, plus "a level and no class".
- **Sessions:** re-aimed for the final cards' row order and prompts (Magic
  Initiate's level-up reminder, Aasimar's Use menu, Arcane Recovery's rest row, the
  attack session adds a Dagger since starting equipment is now a setup row).
- **Symbol table:** ours has 220 stats; Statpack's 221 includes a bogus `Prof` (from
  the §I tools row), which I told them about.
