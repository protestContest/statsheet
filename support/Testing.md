# Testing

The verification checklist for v1. Everything here builds, packs, and
parses — the card loader was host-verified field-for-field against the
sources — but statlang only proves out when it *runs*: the packer checks
no stack depths, so a leaked value is a runtime Assert, not a compile
error. This document lists every behavior to exercise, ordered so the
engine mechanisms are proven once before the content that rides on them.

Emulator first (mGBA); the link-cable reader is hardware-only (§H).
Check items off in place as they pass.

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
- [ ] **Boot time.** Watch the restore length; if it drags, the planned
  fix is batching the adjustment restore into one DAG-ordered recalc
  (design note; splash screen deferred on art).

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
  Portent, toggles), Change Prepared Spells offer.
- [ ] V-attr cast while CantSpeak > 0 confirms; declining cancels fully.

## C. Conditions (17 files)

For each: Add Effect → mechanics apply; remove → everything unwinds.

- [ ] Blinded — attack disadv; sight-check reminder on ability checks.
- [ ] Charmed — can't-attack-charmer reminder on attack rolls.
- [ ] Deafened — hearing-check reminder.
- [ ] Dodging — Speed-0 confirm at add; DEX-save adv (CurSave-gated).
- [ ] Exhaustion — rank via Edit; −2×rank on d20 tests; Speed −5/rank;
  longrest decrements; rank 6 alerts death; removal restores Speed.
- [ ] Frightened — disadv on checks+attacks (uncheckable in dialog).
- [ ] Grappled — SpeedZeroed; attack disadv.
- [ ] Hidden — attack adv; attack ends it; Verbal cast reminds.
- [ ] Incapacitated — breaks concentration; CantSpeak counter (V-cast
  confirm); dependent instances coexist and unwind per-source.
- [ ] Invisible — attack adv.
- [ ] Paralyzed / Petrified / Stunned / Unconscious — Incapacitated
  dependent, SpeedZeroed, STR/DEX auto-fail alerts; Petrified resist-all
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
  L1/L2/L3 Spells, War Caster, Lucky — regression pass (pre-existing).

## E. Items

- [ ] Amulet of Health / Headband of Intellect — set to 19 only when
  below; unattune restores; attune at 19+ changes nothing and unattune
  after that changes nothing.
- [ ] Bracers of Defense — +2 only when unarmored and shieldless at
  attune (test all four combinations; Shield +1 must count as a shield).
- [ ] Cloak of Elvenkind — advantage offer only on Stealth checks.
- [ ] Shield / Shield +1 — AC and WieldingShield both move.
- [ ] Leather Armor — AC + WornArmor.
- [ ] Wand of Magic Missiles — attune gate, charge spend + cast, empty
  refusal, crumble d20 on last charge (consumes wand), Edit fixes
  charges, longrest regains 1d6+1 capped at 7.
- [ ] Potions (heal + cap), Alchemist's Fire, Spell Scroll of Fireball
  (free cast through the full flow), Bag of Holding, Cloak/Ring of
  Protection (+1 AC and saves).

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

- Splash/boot screen — needs art (Zack); batched adjustment-restore if
  boot drags (§A boot-time item).
- Tier B damage-source dimension; learn-spell + cantrip-cast trigger
  hooks; die-floor and random-table traps — all recorded with revisit
  triggers in design.md "Design Boundaries".
- `RevokeFeature` takes no version (removes a def's first instance);
  add a version pick when a caller needs it.
- `SourceOf` labels a feature-sourced dependent correctly only for
  singleton features; generalize if a *versioned* feature ever sources
  a dependent (effect.c note).
- Wand 2–3-charge upcast needs a cast-free-at-level primitive.
- Physical-card write station (bundles primaries with companions from
  the same `res/` sources).
