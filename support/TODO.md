# TODO

The design for everything below is settled and written up; these are the
implementation tasks, with pointers to the design for details. Sources:

- app design → `support/design.md`
- card binary format → `support/card format.md`
- card authoring, statlang, traps → `support/card authoring.md`
- reader device & link protocol → `../hardware/DESIGN.md`

## 1. State-shape refactor — DONE

Defined + granted instances, uniform 4-byte `flags`, scoped hooks. Committed.

## 2. Save file — DONE

Version byte, sparse stat adjustments, per-kind active records (name hash,
flags, state), and the non-ROM card-def block — now persisted against the
resident card arena (`SaveCardDefs`/`LoadCardDefs`, `src/save.c`). Load
rebuilds each instance with no lifecycle re-run. Committed + arena wiring.
Audit residue → §8 Save (def block uncompressed, no SRAM marker string,
version-mismatch handling).

## 3. Level Up — mostly done

→ design.md "Leveling Up", "Hooks" ("levelup"), "UI Architecture" (checklist).

- ✓ Checklist view type (`src/views/checklist.c`), reused by rests.
- ✓ "Level Up" action and the "levelup" hook.
- ✓ Features gain `level` / `subclass`; `Subclass` stat added.
- ✓ Short/long rests on the checklist: the built-in Spend Hit Dice and Attune
    steps, and the long-rest recharge-vs-offer split (`action_menu.c`).
- Audit all cards for level-up actions (some are just an alert) — **card
  content** (authored in `res/`, not here).
- `Subclass` is never written yet: a level-up offer should set it (the
  Spellcasting "Change Prepared Spells" pattern) — **card content**.

## 4. Card definitions → resource blocks — DONE (emulator pass pending)

Move every ROM card off hard-coded C structs onto the card binary format, so
ROM and scanned cards share one representation and one loader — the "ROM defs
and scanned cards share one structure" of design.md "Cards" / "Data Cards".
→ card format.md, card authoring.md.

- ✓ Resident card arena + v0 loader + per-kind index + generic accessors
    (`src/card.c`, `inc/card.h`); the save persists non-ROM def blocks (§2).
- ✓ **General card packer** — `PackCards` (`tools/rmake/src/pack_cards.c`):
    reads `=S/=F/=I/=E` card files (comma-scope hook keys, `state:` lists,
    attrs/flags sugar) and emits framed card-format v0 payloads with
    embedded LZSS descriptions (see card format.md "ROM packing"). The
    old 60-byte spell record and `pack_spells.c` are deleted; res/Spells
    sources migrated to `name, scope:` hook syntax.
- ✓ **ROM card sets load through the card layer** — `InitCards` registers
    each kind's packed resource in place (no arena copy, not in the save's
    block list); per-kind ordered access (`NumCardsOfType`/`CardOfTypeAt`)
    and `CardDescription` (embedded-block decompress, covers scanned cards
    too).
- ✓ **Spells migrated** — `Spell`/`SpellHook` are gone; spells are 'S'
    cards read through accessors (`SpellLevel`/`SpellAttrs`/…), hooks
    register from `Card->hooks`, onuse/lifecycle from `CardCode`
    (`spells.c`, `spell_picker.c`, `spellbook_page.c`, `card_detail.c`,
    `effect.c`, `traps.c`).
- ✓ **Features/effects/items migrated** — `res/Features`, `res/Effects`,
    `res/Items` card files author the ROM set (with the §8 behavior fixes
    folded in); `FeatureDef`/`EffectDef`/`ItemDef` and `HookDef`/`StatDef`
    are deleted, instances hold `Card *def`, defs resolve through
    `FindCard`, scope windows register via the shared `RegisterCardHooks`,
    and `SCOPE_*` lives in card.h. Features gained their designed
    `onadd`/`onremove` lifecycle. Grant/inventory seeds are name lists;
    the save stores `def->id` directly.
- ✓ **Duplicate hook entries** — a card may repeat a hook name within one
    scope (a versatile weapon's two `listattacks` grips); the packer,
    format doc, and authoring doc all agree now.
- ✓ Interpreter treats `\n`/`\t`/`\r` as separators (`calc.c`) — authored
    continuation lines join with newlines; previously a latent Assert.

Verified end-to-end on host: the real `card.c` loader compiled against the
real packed archive produces a field-for-field match with the card sources
(286 cards across all four sets — attrs, hook scopes, code, state slots,
descriptions). Note: runtime *behavior* still needs an emulator pass — the
host check proves parsing, not play (Portent still rolls, Bless still
applies, a weapon's attack offers still fire, a save round-trips).

## 5. Magic Initiate consolidation

→ design.md "Features". Needs `^Version`.

- One definition, two instances versioned by class-name hash.

## 6. Card scanning — reader link + scan flow — IMPLEMENTED (hardware pass pending)

→ design.md "Data Cards"; `../hardware/DESIGN.md` §7. The resident-def
foundation (arena, loader, index, save persistence) is §4; this is the
live-scan path on top of it. Implemented 2026-07-16:

- ✓ **SIO link driver** (`src/reader.c`, `inc/reader.h`) — Normal mode
  8-bit master at 256 kHz, the full command set incl. SLEEP, per-frame
  STATUS poll, pipelined burst payload read, CRC16 verify, ACK only after
  the CRC passes (a failed read retries next poll — the reader keeps the
  payload until ACK), reserved-value detection for reader-absent. A C port
  of the natively-tested reference driver (`hardware/gba/card_reader.h`).
- ✓ **"Scan Card" action + scan dialog** (`src/views/scan_dialog.c`) —
  reader-state display, re-SCAN when the reader's window times out (so
  scanning is continuous), SLEEP on dismiss; then the preview: card detail,
  then the commit menu (assign verb by type / Keep Reference / View Card /
  [B] discards). Commit dedups against the resident index (`CommitPreview`
  in card.c: parse-without-indexing, index only new defs, save-list the
  block) and is a save checkpoint. A discarded scan strands its resident
  block (~1-3KB; strings interned against it — bounded by taps/session).
- ✓ **Firmware SLEEP** (0x09) — protocol + main loop
  (`hardware/firmware/gba-card-reader`), reference GBA driver's
  `requestSleep()`, native tests extended (1312 checks green): no-op from
  SLEEPING and READY, closes an open window immediately.

Remaining — **real hardware only** (emulators don't model the link; on
them the line floats and the dialog correctly shows "No reader
connected"): the DESIGN.md §10 bring-up checklist — clock polarity/bit
order, the abuse tests (hot-plug, mid-transfer yank, CRC retry, debounce),
and tuning. Also still open: v2 pod hardware (§4.4).

## 7. Doc coherence fixes — DONE

The 2026-07-13 audit found nine spots of stale text (old `^PickSlots`
signature, pre-scoped-hooks registration prose, The Third Eye's old model,
DESFire capacity numbers, payload-compression wording, a missing "levelup" /
recharge-only "longrest" in card authoring.md Part IV, a spurious quote in
the Fire Bolt example, lifecycle-edge names used as scope names in card
format.md). All fixed in place; the large card is MIFARE Classic 4K ~3.4KB
per `../hardware/DESIGN.md` (DESFire was rejected there).

## 8. Code ↔ design divergences  (audit 2026-07-13)

Design is the source of truth; each of these is implementation work. Verified
against the code at `refactor` head; everything not listed here checked out
(hook scoping/firing, all 61 traps, roll/attack flows, concentration linkage,
prepared-set union, save order/flags, card-format v0 loader, pages/widgets).

Missing cards — update 2026-07-16: the big-pass corpus (formerly
`../card-reader/cards`, briefly `cards/`) is fully merged into `res/` —
441 ROM cards (245 S / 144 E / 32 F / 20 I). All 245 spells adopted from
the corpus (companions and the self-contained Invisibility redesigns
included; the four effects that existed both as spell companions and
standalone defs — Guidance, Mage Armor, Resistance, Witch Bolt — now live
solely as companions in their spell files). Overlapping features/items
kept the res mechanics and gained the corpus descriptions and
`level:`/`subclass:` attributes (Portent corrected to level 3 / Diviner).
The corpus "Magic Initiate: Wizard" def was deliberately not copied — res
carries the working "(Wizard)"/"(Cleric)" pair pending §5. Still open:

- **The Third Eye** (feature + its three effects; only `value_view.c:7`
  remembers it) — in neither tree. → design.md "The Third Eye".
- **Spell Mastery / Signature Spells** — present as prose-only cards
  (level 18/20); the designed claim-slot mechanics are authoring work.
  → design.md "Spell Mastery", "Signature Spells".
- **Nothing answers "levelup" yet** — the hook fires and collects
  (`action_menu.c:458`) but no card registers for it. Card content; folds
  into §3's audit item and the authoring pass.

Behavior fixes:

- ✓ **"Change Prepared Spells"** — Spellcasting's longrest now leaves the
  offer after clearing the nine counters (`res/Features/spellcasting.txt`).
- ✓ **Feature onadd/onremove** — grant runs onadd, revoke runs onremove
  (`feature.c`); restore still runs neither.
- ✓ **Expert Divination** — rows limited to levels with an expended slot
  below the cast's level (zero totals hide), and the dialog is silently
  skipped when nothing qualifies (`res/Features/expert-divination.txt`).
- ✓ **Scholar** — clears only its previous claim (the `ScholarSkill` slot,
  now read and seeded to the sheet's `InvestigationExp`), never another
  source's expertise (`res/Features/scholar.txt`).
- ~~**No result-state "Roll"**~~ — resolved in the code's favor (decision
  2026-07-16): typed rolls end at their verdict; reroll is offered only on
  player-initiated generic rolls, re-rolling in place with postroll only.
  Design amended ("The roll dialog").

Save (decision 2026-07-13: normal SRAM chip only, single save version — no
version migration; a mismatched version reading as "no save" is accepted):

- ✓ **Scanned card-def block compressed** — the blocks concatenate and
  LZSS as one blob (`SaveCardDefs`, save version 2; old saves read as
  no-save per the no-migration decision). The compressor is an on-device
  port of the packer's (`src/kit/lzss.c`), round-trip-tested on host
  against a reference decoder (47 cases incl. incompressible + run
  stress, ASan-clean).
- ✓ **SRAM marker string** — `SRAM_V113` kept in ROM (`save.c`, read
  through a volatile pointer so -gc-sections can't drop it).
- ✓ **Checkpoint autosave** — SaveGame on completing a rest and a Level Up
  (`action_menu.c`), alongside the manual Save entry; the scan-commit
  checkpoint arrives with §6.

Smaller divergences — all resolved 2026-07-16 by amending the design to the
code's behavior:

- ~~Stats page curated 48-stat list~~ — canonized: the curated list is the
  player-facing correction surface; internals (flags, counters,
  intermediates) stay off-page, card-maintained (design "Stats").
- ~~Title bar drawn by each page via DrawPageShell~~ — canonized (design
  "UI Architecture").
- ~~Action menu "Save" entry~~ — canonized as the manual commit point,
  joined by checkpoint autosave (see Save list above).
- ~~"Add Effect" always adds version 0~~ — canonized: manual adds are
  singletons, one manual instance per name; coexistence is for
  card-sourced adds, and same-label offer collapse means nothing
  mechanical is lost (design "Effects").
- ~~`GetDescription` serves ROM resources only~~ — resolved: `CardDescription`
  (`card.c`) decompresses a card's embedded description block, ROM or
  scanned, under the same fetch-show-free contract.

## 9. Card-notes engine work  (design 2026-07-16)

Engine additions from the authored-card review (`support/Card Notes.md`),
now settled in the design; the per-card content fixes stay listed in Card
Notes.md for the authoring pass, and most become authorable once these
land.

All implemented 2026-07-16 (emulator pass pending, with the save items
above):

- ✓ **Dependent effects** — `^AddDependent` (instance versioned by the
  adding instance's identity fold, source resolved live for labels),
  recursive one-way removal cascade at the removal chokepoint
  (Concentration and the spell rows keep their own linkage, excluded),
  re-add of an existing instance is a no-op (state survives — was
  replace), effects-page same-name collapse with a per-instance menu (row
  widgets and Use bind to the oldest live instance), optional effect
  `onuse` surfaced as a Use menu entry, and Add Effect opening the row
  menu when the chosen effect is already active (`effect.c`,
  `effects_page.c`).
- ✓ **Roll context variables** — the check/save/initiative flows, the
  attack flow's damage step, and `^DamageRoll` park `CurSkill` /
  `CurSave` / `CurDamageType` (`SetFlowVar`, calc.c); the damage hook now
  fires inside a flow so Concentration's card parks `CurSave`/`ConcSave`
  for its save (`res/Effects/concentration.txt`).
- ✓ **Group source stamping** — optional 4th group element; `^AddGroup`,
  `^DamageRoll`, `^SpellAttack` stamp the current entity; the dialog
  shows a stamped group's source as its row label.
- ✓ **`^PickSpell` filter** — five plain values `minLevel maxLevel school
  attrs known` (flat, not a list — a list would collide with list ID 0);
  `0 9 0 0 0` = whole database. Magic Initiate's claim editors updated.
- ✓ **Counter stats** — `SpeedZeroed` folded into Speed's formula,
  `CantSpeak` with the V-attr Cast / Don't Cast confirm (`spells.c`
  CastSpell — the gate precedes the slot, "spellcast", and onuse;
  declining cancels, and entry points return the player where they were
  via `LastCastCancelled`; the generic confirm dialog is
  `src/views/confirm.c`), `WieldingShield` on the shield card; `WornArmor`
  defined, authored onto armor cards in the authoring pass. Known wart: an
  offer action's own pre-expenditure (Magic Initiate's Used toggle, a
  wand's charge, a scroll's consumption) precedes the gate — noted in
  authoring Part III; revisit if it bites (^ExpendCast could push a
  cast-happened flag).
- ✓ **"levelup" silent work** — the shared rest/levelup collector already
  tolerated empty returns; verified, no change needed.
- ✓ **Confirm gates** (decision 2026-07-16) — the generic confirm dialog
  (`src/views/confirm.c`, safe out rightmost + pre-selected) guards:
  Verbal cast while mute, Concentration-replacing cast (names what
  breaks), Long Rest, Level Up, and Drop of a stateful/attuned item —
  and is exposed to card code as `^Confirm` (a potion at full HP,
  Dodging at Speed 0; authorable in the content pass). Everything
  reversible stays one press. → design.md "UI Architecture".
- ✓ **First condition slice authored** (`res/Effects/conditions.txt`) —
  Incapacitated (breaks concentration, CantSpeak counter), Paralyzed /
  Petrified / Stunned / Unconscious (dependent adds, save reminders,
  SpeedZeroed; Petrified's resist-all), Grappled / Prone (auto
  disadvantage per the corpus pattern), Exhaustion (ranked singleton,
  −2×rank preroll, Speed −5/rank, longrest decrement). These exercise all
  the new machinery; the remaining conditions and the rest of Card
  Notes.md stay for the authoring pass.

Rejected on purpose, recorded in design.md "Design Boundaries": stat
filter hooks, item versions / generic scrolls & wands, compound hook
scopes (worn+attuned = scope to one window, check the other predicate),
advantage attribution.

Deferred (2026-07-16): an `onreadd` lifecycle edge (re-add of an active
effect runs card code — "each time you receive it, you gain 1 Exhaustion
level") — no corpus card adds Exhaustion programmatically (the 2024
sources are DM-announced hazards), so re-add stays a plain no-op and
ranks adjust through the row's Use menu. Revisit if a cumulative card
ever needs the automatic path.

Deferred (2026-07-16): a splash/boot screen over the save-restore work —
boot is visibly longer now that a checkpoint save always exists (the
restore path cascades each saved stat adjustment through the DAG). Needs
art from Zack. If the delay grows, the algorithmic fix is batching the
adjustment restore into one DAG-ordered recalc sweep with observer
notifications suppressed during load.
