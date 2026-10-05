# Batch 07 evaluation (Tools and Weapons, 48 cards)

Scope: 11 tools and 37 weapon files (`authoring-test/batches/batch-07.txt`). No companion
cards were added. Everything is pure data (`category`, `tool:` / `weapon:`, `price`, sometimes
`flags`) except the Net, which has one `attack.list` hook.

Cross-checks done on every card:
- The rules text in `blank/` against the authored data: dice, damage type, simple/martial,
  every property, ranges, ability, Utilize DCs.
- The 2024 PHB prices. Every price is correct, including the sub-GP items rounded down to
  the 1 GP minimum: Club, Dart, Greatclub, Javelin, Quarterstaff, Sling, Playing Cards.
- The `res/` originals. All are stubs (category plus description). Five of them carry
  old-engine `listattacks` (Dagger, Heavy Crossbow, Improvised Weapon, Light Crossbow,
  Quarterstaff). None of the originals has a price or tool data.

Tier note: the model makes weapons and tools data-driven (model.md "Equipment" and "Tool
checks"), so the right `weapon:` / `tool:` line is the highest tier available. Weapons are
Assist: the engine builds the attack entries and rolls to-hit and damage, and the table
decides Hit/Miss. Tools are Assist: Use opens the check with the DC set. Mastery and crafting
have no home in the model (mastery is not even listed as unmodeled), so leaving them as prose
is correct for now.

## Per-card grades

| Card | Grade | Tier | vs original | Issues |
|---|---|---|---|---|
| Playing Cards | A | Assist (tool Use + DC) | better | None. 5 SP → `price: 1` is correct. The Gaming Set kind can't be expressed (no key). |
| Poisoner's Kit | A | Assist | better | None. INT, DC 10, 50 GP correct. Craft is prose (correct: the model says crafting is Track for now). |
| Potter's Tools | A | Assist | better | None. The label was shortened to "…held (past 24 hr)", which is fine. 10 GP. |
| Shawm | A | Assist | better | None. CHA 10/15, 2 GP. |
| Smith's Tools | A | Assist | better | None. STR DC 20, 20 GP. |
| Thieves' Tools | A | Assist | better | None. DEX 15/15, 25 GP. |
| Three-Dragon Ante Set | A | Assist | better | Correct data, 1 GP. The author correctly flagged that the guide's `<ToolName>Prof` rule produces the illegal name `Three-DragonAnteSetProf`. This is a guide gap, not an author error. |
| Tinker's Tools | A | Assist | better | None. DEX DC 20, 50 GP. The 1-minute duration is correctly left as prose. |
| Viol | A | Assist | better | None. CHA 10/15, 30 GP. |
| Weaver's Tools | A | Assist | better | None. DEX 10/10, 1 GP. The notes wrongly say this price was rounded up from below 1 GP; the 2024 price is exactly 1 GP. The card is right. |
| Woodcarver's Tools | A | Assist | better | None. DEX 10, 1 GP. Same notes inaccuracy as Weaver's. |
| Battleaxe | A | Assist (engine attack) | better | None. 1d8 Slashing martial, versatile(1d10), 10 GP. |
| Blowgun | B | Assist | better | `weapon: 1d1 Piercing …` is a workaround for flat damage. On a Crit the engine doubles dice, giving **2** damage; RAW a flat 1 isn't a die and stays 1. Everything else is correct: ranged(25/100), ammunition, loading, 10 GP. This is a model gap (no flat-damage form), and the author documented it. |
| Club | A | Assist | better | None. 1d4 Bludgeoning simple light, 1 SP → 1. |
| Dagger | A | Assist | better | None. finesse light thrown(20/60), 2 GP. The original listed only one melee FinesseMod entry and lost the thrown entry. |
| Dart | B | Assist | better | Wrote `ranged(20/60)` instead of `thrown(20/60)` to avoid an engine-built melee entry. The Thrown identity is lost (Thrown Weapon Fighting can't see it). `ranged(20/60) thrown(20/60)` would at least have kept the property. `stackable` matches the original `countable`. The decision is documented. This is a guide gap: there is no "thrown-only ranged" form. |
| Flail | A | Assist | better | None. |
| Glaive | A | Assist | better | None. heavy reach two-handed, 1d10, 20 GP. The Heavy comment is accurate (model.md confirms the engine derives it). |
| Greataxe | A | Assist | better | None. 1d12, 30 GP. |
| Greatclub | A | Assist | better | None. simple two-handed 1d8, 2 SP → 1. |
| Greatsword | A | Assist | better | None. 2d6, 50 GP. |
| Halberd | A | Assist | better | None. |
| Hand Crossbow | A | Assist | better | None. ranged(30/120) ammunition light loading, 75 GP. |
| Handaxe | A | Assist | better | None. light thrown(20/60), 5 GP. |
| Heavy Crossbow | A | Assist | better | None. ranged(100/400) ammunition heavy loading two-handed, 50 GP. The DEX<13 Heavy comment is correct for ranged weapons. The original's `{1 10 ModDEX}` record is replaced by data. |
| Improvised Weapon | C | Assist | same | Knowingly wrong data: `weapon: 1d4 Bludgeoning martial thrown(20/60)` marks it `martial` so that a Wizard gets no PB. This breaks for a Wizard who takes **Martial Weapon Training** (a 2024 General feat available at level 4), who would wrongly add PB. The detail view and any proficiency-based logic (True Strike's "weapon with which you have proficiency") also see a "martial" weapon. The guide-supported route was `simple` plus a hook gated on this weapon (`"Kind" ^Context "Attack" = "Weapon" ^Context ^Self = &`) that cancels the PB. That route needs either a modifier-only `^AddDice` group, whose legality the guide doesn't state, or an `improvised` property, which doesn't exist. The PB rule is a 2024 general rule outside the text, and the author rightly spotted it. `thrown(20/60)` correctly uses STR for the thrown entry; the original wrongly used ModDEX. Graded "same": the old card got the thrown ability wrong, and the new one gets proficiency wrong for some characters. |
| Javelin | A | Assist | better | None. thrown(30/120), stackable (matches the original `countable`), 5 SP → 1. |
| Lance | A | Assist | better | None. heavy reach two-handed; "unless mounted" is correctly prose (mounts aren't modeled). |
| Light Crossbow | A | Assist | better | None. simple ranged(80/320) ammunition loading two-handed, 25 GP. |
| Light Hammer | A | Assist | better | None. |
| Longbow | B | Assist | better | The data is correct: ranged(150/600) ammunition heavy two-handed, 50 GP. The copy-pasted comment "loading is a per-turn limit the player applies" is wrong, because the Longbow has no Loading. |
| Longsword | A | Assist | better | None (matches the guide's own example). |
| Mace | A | Assist | better | None. |
| Maul | A | Assist | better | None. 2d6 heavy two-handed, 10 GP. |
| Morningstar | A | Assist | better | None. 1d8 Piercing martial, 15 GP. |
| Net | A | Assist (DC computed and alerted) | better | Stack contracts check out. `attack.list` leaves one list. The offer is `{label quote detail 1}`. The action quote consumes `DC` with `%d` in `^Alert` and leaves nothing. The detail is one `^Format` value. DC = `ModDEX PB + 8 +` matches the text, where PB is unconditional. Restrained on another creature, the Huge+ auto-success, escape and Net AC/HP are all in the alert, which is correct for "other creatures". Nits: the alert string is long for a GBA dialog, and the `attack.list` action contract for a non-roll action is unspecified (guide gap). Kept `category: Weapons` and documented that 2024 lists the Net as Adventuring Gear. |
| Pike | A | Assist | better | None. 1d10 Piercing heavy reach two-handed, 5 GP. |
| Quarterstaff | A | Assist | better | None. versatile(1d8) replaces the original's two hand-written grip entries. |
| Rapier | A | Assist | better | None. |
| Scimitar | A | Assist | better | None. |
| Shortbow | B | Assist | better | The data is correct: simple ranged(80/320) ammunition two-handed, 25 GP. Same wrong "loading" boilerplate comment as the Longbow. |
| Shortsword | A | Assist | better | None. |
| Sickle | A | Assist | better | None. |
| Sling | B | Assist | better | The data is correct: simple ranged(30/120) ammunition, 1 SP → 1. Same wrong "loading" boilerplate comment. |
| Spear | A | Assist | better | None. thrown(20/60) versatile(1d8), 1 GP. |
| Trident | A | Assist | better | None. 2024 stats: martial 1d8 Piercing thrown(20/60) versatile(1d10), 5 GP. |
| War Pick | A | Assist | better | None. Uses the 2024 Versatile(1d10). |
| Warhammer | A | Assist | better | None. |

## Grade counts

| Grade | Count |
|---|---|
| A | 42 |
| B | 5 (Blowgun, Dart, Longbow, Shortbow, Sling) |
| C | 1 (Improvised Weapon) |
| F | 0 |

vs original: 47 better, 1 same (Improvised Weapon), 0 worse.

## Patterns

1. **The data keys are under-specified, and almost every question in the batch traces to this (GUIDE).**
   Section 11 gives `tool:` and `weapon:` one line each. Missing:
   - a complete `tool:` example (ability spelling `WIS` vs `Wisdom`; whether the entries form one list);
   - one sentence per weapon property saying what the engine does. model.md has it ("one entry per grip for Versatile, a ranged entry for Thrown"; Heavy derived by the attack), but the guide doesn't;
   - whether weapons and tools need `holdable` or must be equipped to appear in the attack list or Use;
   - which gear gets `stackable`.

   The author made sensible guesses and documented each one. A worked example per key would remove all of these.

2. **Missing data forms forced lossy workarounds (MODEL, with AUTHOR judgment).** Three cards
   encode the wrong data to get the right result:
   - Blowgun: `1d1` for flat 1. Crit gives 2.
   - Dart: `ranged(20/60)` for "thrown-only ranged". The Thrown property is lost.
   - Improvised Weapon: `martial` to suppress PB. Wrong with Martial Weapon Training.

   Missing from the model: a flat-damage form, thrown on a ranged weapon, and an
   `improvised`/no-proficiency marker. The Improvised Weapon is the only case where the
   workaround gives wrong numbers in a reachable configuration. A hook gated on
   `"Weapon" ^Context ^Self =` would have been more honest. model.md documents that pattern
   ("Special weapons"); the guide only lists `Weapon` as a context key and never shows the
   pattern (GUIDE gap).

3. **Mastery and tool kind have no home (MODEL).**
   - Weapon Mastery appears on all 36 standard weapons, and there is no `mastery` key.
   - Tool kind (Gaming Set, Musical Instrument, Artisan's Tools) has no key, though
     backgrounds, Crafter and Musician select by kind.
   - Section 1's "does not model" list should name Weapon Mastery and crafting (GUIDE).

   The author repeated the same 2–3 line Mastery comment on 36 cards. It's correct, but it's
   boilerplate that a guide sentence would make unnecessary.

4. **Copy-paste boilerplate comments (AUTHOR).** The ammunition comment "loading is a
   per-turn limit the player applies" was pasted onto the Longbow, Shortbow and Sling, which
   have no Loading property. The data is right, so these are minor, but a comment that
   contradicts the data misleads the next maintainer.

5. **Contracts and naming rules for edge cases are missing (GUIDE).**
   - The `<ToolName>Prof` derivation doesn't say to strip hyphens: Three-Dragon Ante gives
     `Three-DragonAnteSetProf`, an illegal stat name.
   - The guide doesn't say how `tool:` finds its proficiency stat or what `Skill` context a
     tool check carries.
   - The `attack.list` action contract is only described as "runs the attack". A non-roll
     action like the Net's alert has no stated contract. The author assumed `--`, which is
     plausible.
   - Whether a modifier-only `^AddDice` group (`0 0 mod type`) is legal is unstated. That
     blocked the cleaner Improvised Weapon fix.

6. **Guide and model disagree on the `weapon:` syntax (GUIDE/MODEL docs).** The guide uses
   `1d8 Slashing martial versatile(1d10)`; model.md uses `1 8 Slashing martial …`. The author
   followed the guide, which wins by the guide's own rule. The packer must accept the guide's
   form, or one of the docs should be fixed.

7. **The author's notes are slightly inaccurate.** They say Three-Dragon Ante, Weaver's and
   Woodcarver's prices were rounded from below 1 GP; all three are exactly 1 GP in 2024. The
   cards are correct; only the notes are wrong (AUTHOR, harmless).

### Attribution summary
- **GUIDE:** 1, 2 (missing the special-weapon pattern), 3 (unmodeled list), 5, 6.
- **MODEL:** 2 (no flat damage, thrown-ranged or improvised forms), 3 (no mastery or tool-kind keys).
- **AUTHOR:** 2 (choosing wrong data over a hook for the Improvised Weapon), 4, 7.

Overall the batch is strong. The data is accurate down to 2024 prices and property lists, and
every deviation is documented in a comment. The quality ceiling here is set by the
data-key documentation, not by the author.
