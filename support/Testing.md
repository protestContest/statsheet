# Testing

The verification checklist for v1. Everything here builds, packs, and
parses — the card loader was host-verified field-for-field against the
sources — but statlang only proves out when it *runs*: the packer checks
no stack depths, so a leaked value is a runtime Assert, not a compile
error. This document lists every behavior to exercise, ordered so the
engine mechanisms are proven once before the content that rides on them.

Emulator first (mGBA); the link-cable reader is hardware-only (§H).
Check items off in place as they pass.

> **Setup note (2026-07-17):** the fixed dev loadout is gone — boot runs
> character creation. Tests below that assume a leveled character start
> by creating one and leveling it up as needed.

## A0. Character creation & saves

- [ ] **Splash menu.** Fresh SRAM: only New Game shows. With a save:
  Continue appears; one save loads directly, several list by name.
- [ ] **Keyboard.** QWERTY layout; SHIFT/[Select] flips case and redraws
  letters; DEL/[B] backspace, [B]-on-empty cancels; SPACE; DONE/[Start]
  accepts; 15-char cap; targeted redraws (no full-dialog flicker); the
  name labels the record.
- [ ] **Species & background picks.** Menus list exactly the marked cards;
  [Select] reads one; the pick grants (Elf's Darkvision row, Sage's
  Arcana/History proficiency + bump/feat alert); cancelling a later step
  revokes earlier grants (no residue on re-entry).
- [ ] **Ability picker.** EditNumView rows ([A] activates, arrows adjust,
  commit clamps to 8–15 and the budget), Done row commits, [B] cancels;
  27 points at the 2024 costs; budget reads live.
- [ ] **Level 0 → 1 walk.** Level-1 features grant automatically and
  SILENTLY (no Gain rows, no dialogs sprung); the checklist then offers
  "Choose Spells" — opt-in — whose action runs the multi-select learn
  dialogs (3 cantrips, 6 level-1 spells; checks capped, Done commits,
  known spells absent from the list) and the prepare flow; HP lands at
  max. Backing out before the walk persists nothing (power-cycle check).
- [ ] **First save at completion** — the record exists only after the
  walk finishes.
- [ ] **Multi-save isolation.** Create two characters; states, claims,
  and assignments never bleed; Continue loads each correctly.
- [ ] **Delete.** [Select] on a Continue entry → confirm → record gone,
  remaining saves load, SRAM compacts.
- [ ] **Shared def pool.** Scan a card as character A: B's def lists show
  it (defined for all) but B holds no assignment; re-scanning as B dedups
  (no second pool copy); pool survives A's deletion.
- [ ] **Old-format SRAM** ("BSQ"/v2) reads as empty per the no-migration
  rule — fresh boot goes to New Game, no crash.

## A. Engine mechanisms — do these first

Each scenario is the single proof of a mechanism; everything later is
repetition of these paths.

- [ ] **E/C cast wiring.** Cast Blur (C+E reminder spell): its row AND a
  Concentration row appear; removing either removes the other. Cast Hold
  Person: save alert, conc + row. Cast Fireball: no row (instantaneous).
  Recast Blur over itself: the replacement confirm names Blur, then row +
  conc re-add cleanly.
- [ ] **`^NoConcentration` still works** over the new auto-C (Bestow
  Curse at 5+: row stays, no Concentration row).
- [ ] **preadd immunity.** With Petrified active, Add Effect → Poisoned:
  the confirm appears; declining adds nothing, accepting adds. Re-adding
  the same instance never prompts (idempotent no-op precedes the hook).
- [ ] **preadd mid-cascade (reentrancy — the riskiest edge).** With Mind
  Blank's row active, add an effect that dependently adds Charmed — or
  simplest, Add Effect → Charmed during a roll flow — and confirm the
  modal stacks and returns cleanly. Watch for UI corruption.
- [ ] **`^Immune`.** Mind Blank self-cast → typed Psychic damage → 0
  taken; Concentration's save doesn't fire (no damage). Non-Psychic
  unaffected. Resist+Immune both active on one event: still 0.
- [ ] **Targeting gate.** Mage Armor → "You": +3 AC and the row; remove
  reverses. Mage Armor → "Ally": nothing tracked. Haste → "Ally": conc
  row only; dropping it adds NO Lethargic. Haste → "You": row (+2 AC, DEX
  adv offer); dropping conc removes the row and lands Lethargic with
  Incapacitated + Speed 0.
- [ ] **CastLevel seeding.** Magic Weapon at slot 2 → +1 offer; at 3 →
  +2; at 6 → +3. Recast at a lower slot keeps the higher bonus
  (seed-only-if-higher). Dragon's Breath self-cast at 2 → 3d6 exhale
  offer; at 4 → 5d6; the type menu fires when the row lands.
- [ ] **Save-prof flags.** SaveINT/SaveWIS totals unchanged from before
  (seeded flags). Grant Resilient: SaveCON gains PB, CON +1; grant at
  CON 20: save prof only, no CON change; revoke reverses exactly.
- [ ] **onuse/onedit dispatch.** Third Eye [A] → two-entry Use/Edit menu.
  Scholar [A] → editor directly (onedit only). A no-code feature [A] →
  nothing. Exhaustion row [A] → menu shows Edit (+ Remove). Wand item
  menu shows Edit; fixing a charge works.
- [ ] **levelup hook.** Level Up past a PB break (4→5): Alert's
  Initiative re-adjusts by +1, Tough adds +2 MaxHP; both silent (no
  checklist item). Level Up without a PB break: Tough +2 only.
- [ ] **Versioned grants.** Two Magic Initiate rows labeled (Wiz)/(Clr);
  claims edited independently; both free casts track separately.
- [ ] **Dependent source-scoping.** With the Darkvision *spell* self-cast
  AND Third Eye's Darkvision active (two instances, one row), a rest
  removes only Third Eye's; the spell's persists. Revoking a feature
  mid-effect cascades its dependents away.
- [ ] **Save round-trip.** With all of the above active: save, reboot,
  load. Check: instance versions (both MIs), state (claims, toggles,
  ranks, seeded CastLevels, picked types), stat adjustments (AC deltas,
  save profs), active rows incl. per-file conditions, no lifecycle
  re-runs (no double deltas, no boot-time menus/alerts).
- [ ] **Splash + boot time.** `wiz.gif` (PackImage → direct-color Mode 3
  rows, bit 15 = transparent, drawn via DrawImage) displays immediately
  at boot, holds through init + pool load, then the vertically stacked
  option strip (cursor sprite) waits and the flow proceeds cleanly. Re-export the art with a
  truly transparent background to exercise the bit-15 skip (the current
  file paints its background opaque). If the restore drags, the planned fix is
  batching the adjustment restore into one DAG-ordered recalc.

## B. Rolls & core flows

- [ ] Skill check / save / initiative flows park CurSkill/CurSave;
  Initiative is a check with CurSkill "Initiative" (Alert's swap reminder
  appears after it).
- [ ] Portent: preroll offer replaces a die; foretold dice reroll on long
  rest; onedit rerolls/clears.
- [ ] Bless: +1d4 on attacks and saves, once per roll, label-collapsed.
- [ ] Heroic Inspiration: postroll reroll of any one die, toggle spends.
- [ ] Lucky, Arcane Ward (spellcast accrual + predamage spend), Expert
  Divination (slot regain dialog), Empowered Evocation.
- [ ] Attack flow: weapon listattacks (dagger, quarterstaff grips,
  crossbow), Fire Bolt attack + damage, crit doubling.
- [ ] Damage/Heal action: typed damage, resistance flags one-per-event,
  temp HP order, Concentration CON save on damage taken.
- [ ] Short/long rest checklists: hit dice, attune, recharges (slots,
  Portent, toggles), Change Prepared Spells offer; every checklist ends
  with Done and dismisses cleanly (page repaints after the action menu).
- [ ] Card descriptions display clean at the tail (Arcane Recovery was
  reported garbled; packed data verified byte-clean, CardDescription now
  force-terminates — if it recurs it's the detail view's draw).
- [ ] **Content menus are uncapped** (2026-07-17: caps removed — Add
  Effect/Feature/Item, prepare-swap, `^Menu`, cast offers, attune picker,
  and the checklists are all content-sized and scroll): Add Feature lists
  every ungranted def (was silently truncated at 24), Add Item all 20
  items (was 16), and a long checklist scrolls.
- [ ] V-attr cast while CantSpeak > 0 confirms; declining cancels fully.

## C. Conditions (17 files)

- [ ] **The Add Effect menu lists exactly the standalone effects** — the
  17 conditions plus Bless, Darkvision, Fire Resistance, Greater
  Comprehension (21 entries) — and never a spell's embedded companion,
  the generic "Spell" tracker, or Concentration (the `companion` flag,
  stamped at parse from payload position; scanned standalone effects
  join the list).

For each: Add Effect → mechanics apply; remove → everything unwinds.

- [ ] Blinded — attack disadv; sight-check reminder on ability checks.
- [ ] Charmed — can't-attack-charmer reminder on attack rolls.
- [ ] Deafened — hearing-check reminder.
- [ ] Dodging — Speed-0 confirm at add; DEX-save adv (CurSave-gated).
- [ ] Exhaustion — rank via Edit; −2×rank on d20 tests; Speed −5/rank;
  longrest decrements; rank 6 alerts death; removal restores Speed.
- [ ] Frightened — disadv on checks+attacks (uncheckable in dialog).
- [ ] Grappled — CantWalk; attack disadv.
- [ ] Hidden — attack adv; attack ends it; Verbal cast reminds.
- [ ] Incapacitated — breaks concentration; CantSpeak counter (V-cast
  confirm); dependent instances coexist and unwind per-source.
- [ ] Invisible — attack adv.
- [ ] Paralyzed / Petrified / Stunned / Unconscious — Incapacitated
  dependent, CantWalk, STR/DEX auto-fail alerts; Petrified resist-all
  + Poisoned preadd; Unconscious +Prone + drop-items alert.
- [ ] Poisoned / Prone / Restrained — disadv sets; Restrained DEX-save
  disadv via CurSave.

## D. Features

- [ ] Alert — +PB Initiative on grant, revoke reverses, levelup
  re-adjusts, swap reminder post-Initiative.
- [ ] Tough — 2×Level on grant, +2 per level, revoke reverses.
- [ ] Resilient: Constitution — see §A save-prof scenario.
- [ ] Scholar — expertise claim moves between skills, never proficiency.
- [ ] Magic Initiate ×2 — see §A versioned grants.
- [ ] Fey Touched — +1 INT; claims; both free casts once per long rest.
- [ ] The Third Eye — Use gates on toggle, sense lands as shared
  dependent, rests clear (only own instance), Edit resets, See
  Invisibility free-cast offer while choice 3 (spell must be known).
- [ ] Spell Mastery — L1/L2 claims always-prepared; at-will free casts.
- [ ] Signature Spells — L3 claims; free casts once per rest, toggles
  reset on both rests.
- [ ] Savants ×4 — grant alert fires (once, at grant).
- [ ] Improved Illusions — Minor Illusion claim prepared; Edit re-picks.
- [ ] Illusory Self — predamage confirm zeroes the hit + spends toggle;
  refusal at spent; rests recharge; Edit fixes the toggle.
- [ ] Sculpt Spells — alert on Evocation casts with the count.
- [ ] Elemental Adept — type claim; reminder on matching damage rolls.
- [ ] Spell Resistance — save-adv offer; predamage spell-damage confirm
  (watch: fires on every typed damage while granted — acceptable?).
- [ ] Wizard Subclass — seeded Diviner applies at boot; Edit changes
  Subclass and the row label. **Edge:** choose a subclass during the same
  Level Up that granted it — do that level's subclass features (savants)
  reach the checklist, or does the scan order miss them? Decide/fix.
- [ ] Arcane Recovery, Memorize Spell, Ritual Adept, Spellcasting,
  War Caster, Lucky — regression pass (pre-existing; the L1/L2/L3
  Spells features are removed — slots live on the spellbook page).

## E. Items

- [ ] Amulet of Health / Headband of Intellect — set to 19 only when
  below; unattune restores; attune at 19+ changes nothing and unattune
  after that changes nothing.
- [ ] Bracers of Defense — +2 only when unarmored and shieldless at
  attune (test all four combinations; Shield +1 must count as a shield).
- [ ] Cloak of Elvenkind — advantage offer only on Stealth checks.
- [ ] Shield / Shield +1 — AC and WieldingShield both move.
- [ ] Leather Armor — AC + WearingArmor.
- [ ] Wand of Magic Missiles — attune gate, charge spend + cast, empty
  refusal, crumble d20 on last charge (consumes wand), Edit fixes
  charges, longrest regains 1d6+1 capped at 7.
- [ ] Potions (heal + cap), Alchemist's Fire, Bag of Holding, Cloak/Ring of
  Protection (+1 AC and saves).
- [ ] Spell Scroll — Edit inscribes it: Choose Spell (level-grouped picker)
  then Scroll Level (spell's level up to 9); blank scroll refuses Use; Use
  free-casts the stored spell at the written level through the full flow
  (Concentration, ongoing effect, upcast damage scale) and consumes one
  scroll; a cancelled cast (Verbal while muted) leaves the scroll. Two
  scrolls of different spells coexist as separate entries.
- [ ] `contains:` manifest (2026-07-23, replaced the `contents` code
  attribute) — adding Scholar's Pack seeds ONE top-level Backpack with
  the gear inside it (no pack entry); Wizard's `^AddItem "Scholar's
  Pack"` grant does the same; Diplomat's Pack nests in its Chest.
  Stacking is per-container: 10 loose Oil then a pack's Oil stay two
  entries (inside vs out); two packs → two Backpacks, each with its own
  contents. Dropping the Backpack drops the gear with it (non-empty
  confirm). A manifest name with no card alerts and skips.

## F. Spells

The gated 24 — each: cast → "You" applies row+mechanics, "Ally" applies
nothing (and the C ones still concentrate either way):

- [ ] Group A: Enhance Ability, Enlarge/Reduce (variant menu only on
  You; unwilling-save alert always), Foresight, Gaseous Form, Greater
  Invisibility, Guidance (d4 spends the row and the spell ends),
  Haste (§A), Invisibility (attack/cast terminators drop row AND
  concentration), Longstrider, Mage Armor, Protection from Evil and Good.
- [ ] Group B: Darkvision (adds the SHARED def), Dragon's Breath (§A),
  Feign Death (Blinded+Incap dependents, resist-all-but-Psychic,
  Poisoned preadd), Fly, Jump (generic row), Mind Blank (§A), Protection
  from Energy (type menu → typed ^Resist), Resistance (2024: type menu →
  1d4 reduction, floors at 0), Spider Climb, Stoneskin (B/P/S resist),
  Tongues (generic row), True Seeing, Water Breathing.

Spot checks across the rest:

- [ ] A thin-wrapper C+E spell per school lands its row/tracker.
- [ ] Save-forcing alerts show live DC values (incl. Dream's).
- [ ] Attack spells: Chromatic Orb, Melf's Acid Arrow, Vampiric Touch
  (heal-half postroll), Witch Bolt (arc + onunconcentrate), Sword.
- [ ] Upcast damage folds: Fireball, Lightning Bolt, Magic Missile.
- [ ] Contact Other Plane backlash; Wish stress; Fire Shield variants;
  Mislead (Invisible add + onunconcentrate cleanup).

## G. Scan flow (emulator: absence only)

- [ ] Emulators float the link: Scan Card shows "No reader connected"
  and dismisses cleanly. Everything else is §H.

## H. Hardware pass (real device)

The reader bring-up checklist lives in `../hardware/DESIGN.md` §10:
clock polarity/bit order, hot-plug, mid-transfer yank, CRC retry,
debounce, tuning. Then the full scan flow end-to-end (scan → preview →
commit dedup → save checkpoint), and a re-run of §A's save round-trip on
real SRAM. v2 pod hardware: `../hardware/DESIGN.md` §4.4.

## Deferred work (not test items — the surviving backlog)

- Batched adjustment-restore if boot drags behind the splash (§A).
- Tier B damage-source dimension; learn-spell + cantrip-cast trigger
  hooks; die-floor and random-table traps — all recorded with revisit
  triggers in design.md "Design Boundaries".
- `RevokeFeature` takes no version (removes a def's first instance);
  add a version pick when a caller needs it. Related: Add Feature grants
  version 0 only, so a repeatable feat's second instance (Magic Initiate
  taken twice) is unreachable in-game since the dev seeds retired — needs
  a version-aware grant picker.
- Switching characters means rebooting — the splash flow runs once; an
  in-game "quit to menu" would need teardown of every live instance.
- `SourceOf` labels a feature-sourced dependent correctly only for
  singleton features; generalize if a *versioned* feature ever sources
  a dependent (effect.c note).
- Wand 2–3-charge upcast needs a cast-free-at-level primitive.
- Six origin feats have no cards yet (Crafter, Skilled, Musician, Healer,
  Tavern Brawler, Savage Attacker) — their background offers alert
  instead of granting; author them and the generator picks them up.
- Boot time between splash and menu is the init block (cards + stats +
  pool); vecs now pre-size, but if it still drags, time InitCards vs
  InitStats vs InitSaves on-device before optimizing further.
- Two engine *collection* buffers remain fixed (distinct from the removed
  menu caps): a roll's offer pool (`maxOffers` 10/roll, roll_dialog) and
  the hook-snapshot buffer (hooks.c). Both are per-event and generous;
  grow them if a build ever fields >10 simultaneous roll offers.
- Physical-card write station (bundles primaries with companions from
  the same `res/` sources).


## Refactor regression points (2026-07-19 overnight consolidation)

The source/cascade unification, widget kit, offer-engine extraction,
picker unification, and stack linter landed together. Highest-value
manual checks:

- **Cascade revokes**: Versatile → pick a feat → re-pick a DIFFERENT feat
  (old one and its claims gone); switch Background (its feat + bumps
  unwind; the species and its choices survive); abandon creation (clean
  slate — features page empty on next New Game).
- **Remembered learns without slots**: Spellcasting's Cantrips/Spellbook
  re-open pre-checked; swapping a cantrip out unlearns it (spellbook
  page); the "Cantrips" row seeds checked after any learn.
- **Setup as editor**: features page → [A] on Magic Initiate / Spell
  Mastery opens the setup checklist (onedit is gone from those cards);
  Fey Touched's Misty Step is fixed, its L1 pick is a setup row.
- **Save v4**: older saves refuse to load (no-migration rule — expected);
  create → save → Continue → verify claims, learned spells, and a
  granted feat's cascade all restore (revoke the background after a load
  and watch the feat go with it).
- **Shared widgets**: cursor appears/hides correctly across nested
  dialogs (one sprite now); menu + checklist scrollbars and truncation
  look identical; long Alert text wraps instead of overflowing.
- **Known-cantrip rename**: stats page "Cantrips" row shows the
  KnownCantrips count.
- **Linter**: `make lint` is clean; a deliberate stack error in a card
  fails it.
