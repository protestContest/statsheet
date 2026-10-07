# Bugs

From the 2026-10-04 crash review (static review of `src/`, `inc/`, the packer and the
card-reader link). Asserts are live in this build, so "asserts" means the game stops
on the error screen.

`make test` reproduces the items marked with a test name (test/tests/bugs.c); they
run as known failures until their stage fixes them.

Tags:
- **[verified]** I traced it against the code myself; everything else was traced by a
  review agent but not re-checked.
- **[statlang]** a symptom of the engine model; better solved by a rule in the statlang
  redesign than by a one-off patch.
- *(stage N)*: the stage of `support/plan.md` that fixes it.

## 0. Real hardware only

- [x] *(stage 2)* **Startup never zeroes `.bss`.** See section 6. Invisible in mGBA, but it can crash
  at boot on a real GBA.

## 1. Crashes in normal play

- [x] *(stage 6)* **Casting Magic Missile, Healing Word, Ice Knife and five other spells asserts** [verified]
  These cards build a roll spec in `onuse`, then call `^AddGroup` for the upcast
  dice before `^Roll`. Since d6661fa, `TrapAddGroup` operates on the ambient roll
  and asserts `ambient.live` (`roll_dialog.c:2090`). The ambient roll is only open
  inside a roll dialog (`SetAmbientRoll` at `:724`, `:777`); a spell's `onuse`
  runs from `spells.c:554`, outside any roll.
  - Affected: Magic Missile, Healing Word, Ice Knife, Ice Storm, Disintegrate,
    Arcane Vigor, Storm of Radiance, and Wish Stress (its `spellcast` hook).
  - Fix: put the upcast dice into the spec list before `^Roll` (or use
    `^DamageRoll`), not `^AddGroup`.
- [x] *(stage 2)* **Two cards named `=E Resistance`** [verified]: `res/Spells/0/resistance.txt:15`
  and `res/Effects/Other/resistance.txt`. The later one loaded wins, so the
  Resistance cantrip's `predamage` probably never runs. Rename one of them.
  - Root cause: the packer's duplicate-name check (`tools/rmake/src/pack_cards.c:629`)
    keeps its `seen` tables local to each `PackCards` call, and the manifest calls it
    once per folder. Names are only checked within a folder. Keep the tables across
    calls, so uniqueness per kind is enforced across the whole ROM.
  - Card identity is (kind, name). A companion `=E` block in a spell's file is a
    separate card that happens to share the file.

- [x] *(stage 2)* **Hooks run with the wrong current entity** [verified] [statlang]
  `src/hooks.c:139`, `:179`. `FireArgs` and `FireDeltas` set `curOwner`, but
  `CurrentEntity()` prefers `curEntity`, so a hook fired while other entity code is
  running resolves `^State` against the initiator.
  - Abjurer casts any Abjuration spell from a slot: Arcane Ward's `spellcast` asserts
    at `feature.c:662`, because the entity is still Spellcasting from `spell_picker.c:78`.
  - Failing the Contact Other Plane save with any `predamage` reactor (Arcane Ward,
    Dragonborn/Tiefling resistance, Resistance, Protection from Energy): asserts at
    `traps.c:484`. Orc's `damage` hook crashes the same way.
  - Silent variants: `^SetState` writes the wrong card's slot, and `StampRollSource`
    stamps the wrong source, which breaks War Caster's Concentration gate.
  - Fix: `prev = SetCurrentEntity(snap[n].owner) … SetCurrentEntity(prev)` around both Evals.

- [x] *(stage 2)* **Effect removal re-enters itself: double free and a wild copy** [verified] [statlang]
  `src/effect.c:159` `RemoveEffectAt` runs `onremove` before freeing the effect and
  deleting it from the list. If `onremove` removes the same effect again (or one at a lower
  index), the outer call frees freed memory and calls `VecDelete` with a stale index.
  `DoVecDelete` (`src/kit/vec.c:16`) has no bounds check, so the size underflows and
  about 4 MB of EWRAM gets overwritten.
  - Cast Enlarge/Reduce, then remove Enlarge on the Effects page. Its `onremove` ends
    Concentration, then `onunconcentrate` removes Enlarge, then the outer call uses the freed effect.
  - Contact Backlash's `onremove` (`"Incapacitated" ^RemoveEffect`) does the same on a
    long rest. It also strips other sources' Incapacitated.
  - Same flaw, currently dormant: `src/feature.c:534` `RevokeAt`.
  - Fix: a `removing` flag that removal lookups skip; after `onremove`, find the entry
    again by pointer and delete it at that index; add `Assert(index < count)` in `VecDelete`.

- [x] *(stage 6)* **Roll dialog results drift out of step with the spec, then assert** [verified] [statlang]
  `src/views/roll_dialog.c`. `RecomputeShape` only runs on entry, on Roll (`:1303`) and
  in `^Reopen`. These edits change the shape without recomputing it:
  - the Adv/Disadv/Crit toggle (`:1316`);
  - `CountSet` and `DieSet` (`:1538-1553`);
  - Add Dice and Remove (`:1122-1138`).

  Ways to trigger it:
  - Tick Disadv, then press Keen Mind, War Caster, Grappler or another `^SetAdv`
    offer: asserts at `:1854`.
  - Tick Adv, then press Portent's `^SetDisadv`: asserts at `:1854`.
  - Roll, tick Adv, then press Lucky, Halfling Luck or Heroic Inspiration (`^Reroll`):
    asserts at `:800`.
  - Roll Vampiric Touch, tick Crit or change the count, then press Drain: asserts at `:1773`.

  Fix: call `RecomputeShape` after every spec edit before rolling; after rolling, lock
  the spec or reconcile it before `BuildRollLists`. Consider padding or truncating in
  `ComputeRoll`, `SetModeBit` and `TrapRollTotal` instead of asserting.

- [x] *(stage 2)* **Features page keeps freed `Feature*` rows** [verified]
  `src/views/feature_page.c`. `page->rows` is only rebuilt on activate.
  `RelayoutFeatures` is declared (`inc/views.h:524`) but was never written.
  - Re-pick "Feat (Level 4)" or Human Versatile from the Features page: `^RevokeGrants`
    frees the old feat, then the next repaint calls `DrawView` through the freed
    `feat->view`.
  - Input bounds the cursor with `VecCount(GrantedFeatures())` but indexes
    `page->rows`, so it can read past the end.
  - Related: `TrapToggleFlags` (`:539`) trusts `rows[selected]` and casts its view to
    `HStack*` without checking.
  - Fix: a features version counter (grant, revoke, restore), rebuild rows and clamp
    `selected` on change, the way the Items and Effects pages do; use `VecCount(page->rows)`.

- [x] *(stage 6)* **Nested roll continuations can overflow the IWRAM stack** [statlang]
  Each `CalcState` is about 3.2 KB (three 256-entry arrays, `inc/calc.h:56`).
  `CollectRollOffers` holds two at once, and every `^Reopen`/`^Reroll` nests a new
  `RunFlow` inside the caller's Eval.
  - Skulker Ambush (`skulker.txt:17`) has no `^Applied` gate, so repeated presses nest
    without limit. Halfling Luck chains on repeated 1s.
  - Overflow runs into `.data`; `trapDefs` (`traps.c:51`) is a writable table of function
    pointers, so the likely result is a jump to a garbage address.
  - Fix: shrink the VM stacks (64 entries) or heap-allocate them; make `trapDefs` const;
    put a canary/margin Assert in `Eval`; gate Skulker. Long term, return continuations
    to the flow loop instead of nesting.

- [x] *(stage 2)* **Hook and event snapshots fire for owners that are already gone** [statlang]
  - `src/views/action_menu.c:343`, long rest: the snapshot's Concentration `onlongrest`
    removes the spell's effect row, and the loop then reads the freed `snap[i]->def`.
  - `src/hooks.c:127` `FireArgs`: callbacks still fire after an earlier callback removed
    their owner.
  - Fix: snapshot instance ids or entries, and re-check each one is still live
    before running it.

- [x] *(stage 2)* **Empty menus assert** (`src/views/menu.c:245`, `Assert(numItems > 0)`)
  - `spellbook_page.c:290` `PrepareWithSwap`: a classless character that prepares
    5 spells crashes on the 5th.
  - `spell_picker.c:448` `RunMemorizeSwap` when the book has no leveled spells.
  - `^Menu` and `^Choose` with an empty list (`menu.c:343-387`).
  - Fix: skip the menu and return -1 or show an alert when `count == 0`.

## 2. Save corruption and slow degradation

- [x] *(stage 2)* **Card scans leak their blocks; heavy scanning runs out of memory and halts**
  `src/card.c:286-331`. Every preview keeps its decoded block (up to 16 KB), even when
  it's discarded or every card in it is a duplicate. About 40–80 taps exhausts the heap,
  and `Error()` hangs. Fix: don't register strings for cards that are already defined,
  and free the block when nothing new was kept.

- [x] *(stage 2)* **Save writes aren't bounds-checked**
  `src/save.c:70` (`PutByte`), `:484-518` (`WriteAll`). The card pool grows with every
  committed scan, and `SaveSpaceFree` is only checked on New Game. Going past 32 KB wraps
  onto offset 0 and destroys every character. Fix: compute the total size first and
  refuse with an alert; bounds-check `PutByte`. `SerializeCharacter` is unbounded too.

- [x] *(stage 4)* **A saved spell with no card crashes on every load**
  `src/spells.c:401-411`. `RestoreSpell` and `LearnSpell` accept unknown ids;
  `GetSpell` asserts (`spells.c:176`) when called from `EnsurePrepared` at boot
  (`main.c:211`), `BuildEffectView` for "Spell" trackers (`effect.c:266`), the long rest
  (`action_menu.c:350`) and `NumPreparedOfKind`. Triggered by renaming or removing a spell
  card, or a truncated pool. Fix: skip unknown ids via `FindSpell`, and drop orphaned
  trackers.

- [x] *(stage 4)* **An effect label can be freed when the effect doesn't own it**
  `src/effect.c:170` decides ownership by comparing against `GetString(def->id)`.
  Re-scanning a physical card re-points that string, so removing the effect frees a
  pointer into the middle of a card block and corrupts its hook and attribute records.
  Fix: store an `ownsLabel` flag.

- [x] *(stage 2)* **Blocks loaded from the save pool aren't deduplicated**
  `src/card.c:170` `RegisterPayload`, reached from `save.c:403`.
  - Scanned copies shadow ROM cards.
  - `kindCards` gets duplicates, so pickers show the card twice.
  - The grant sweep (`feature.c:286`) can add an extra feature instance on every
    save/load cycle.

  Fix: apply `CommitPreview`'s `FindCard` dedup on load.

- [x] *(stage 2)* **No checksum or sanity caps on the pool and records**
  `src/save.c:385-443`. A partial write or bit rot leads to `Alloc(compLen)` failing,
  and the boot halts until SRAM is wiped. If the LZSS size and `rawLen` disagree, the
  heap overflows. Fix: CRC plus caps; on failure, treat the pool as empty.

- [x] *(stage 4)* **`LoadSaveAt` doesn't reset the model first** (`src/save.c:540`). Stat
  adjustments from an abandoned character creation carry into the loaded character.

## 3. Re-entrancy [statlang]

- [x] *(stage 6)* **The roll dialog's static `dialog` gets overwritten by a nested flow**
  (`roll_dialog.c:1203-1226`, `:1262`, `:290`). [Select] → card detail → [Start] → Cast
  runs a second roll that overwrites title, groups, offers and outcome. The outer flow
  then returns the nested roll's results, and `CurOffers(d)[choice]` (`:1293`) can read
  past the new `numOffers`.
- [x] *(stage 2)* **The card detail is a static singleton** (`card_detail.c:45`, `RunDetail` `:167`).
  A nested detail leaves the outer one with `metaLeft`/`metaRight` pointing into a
  dead stack frame, freed `lineStarts`, a leaked description, and a [Start] action that
  belongs to the wrong card.
- [x] *(stage 2)* **`dismissMask` keeps stale bits** (`src/view.c:87-95`, `:115`). A handler that
  dismisses and also returns true leaves its bit set, so the next modal at that depth
  closes immediately. Latent today. Fix: clear the bit on `Run` entry and exit.
- [ ] *(stage 8)* **`CollectPrepared` can re-enter itself** (`spells.c:256-307`). Hooks get
  registered twice, and an invalidation that happens during collection is lost.
- [ ] *(stage 9)* **A stat observer runs full grants mid-notify** (`feature.c:687`,
  `stats.c:236`). `onadd` code, including Dragonborn's `^Menu`, runs before dependent
  stats recalculate; an unobserve mid-loop skips an observer.
- [x] *(stage 4)* **`preadd` can recurse forever** (`effect.c:298`). A `preadd` that adds
  the same effect name.
- [x] *(stage 2)* **Borrowed pointers held across a flow**: `HookOffer.owner`
  (`roll_dialog.c:727`, `:749`), `d->title = effect->label` (`:1945`), and
  `EntryDetail` (`offers.c:311`) can all point at removed effects.

## 4. Gameplay bugs (no crash)

- [ ] *(stage 10)* **Backgrounds set skill proficiencies absolutely** [verified by
  `make test`]: Artisan, Noble, Sage and Scribe `^SetStat` their skills to 1 in `onadd`
  and to 0 in `onremove`, so removing one clears a proficiency the character already
  had from another source. Picks become `^ApplyStats` deltas in stage 10.
- [ ] *(stage 10)* **Armor AC by stash-and-overwrite** [verified] (`res/Items/Armor/plate-armor.txt`
  and the medium/heavy armor cards): equip saves the current AC and sets a flat
  value. Shield then Plate gives AC 18, not 20; unequipping restores a stale AC; medium
  armor freezes the DEX cap at equip time. The model's fix: AC as a formula over armor
  stats (support/model.md "Equipment").
- [ ] *(stage 10)* **33 of 38 weapons have no attack entry** (no `listattacks`), so Longsword,
  Shortbow and the rest can't be used from the attack list. The model's fix: weapons
  as data.
- [x] *(stage 6)* Postroll offers that don't dismiss can be pressed repeatedly; Vampiric Touch
  Drain heals on every press (`roll_dialog.c:1300`). Re-collect offers after a
  non-dismissing action.
- [x] *(stage 6)* Stale `groups[0].flat` after an Unarmed Strike: a later `^SaveRoll`/`^DamageRoll`
  shows no die fields (`roll_dialog.c:1955`, `:2001`).
- [ ] *(stage 10)* `ContainerTrailer` never NUL-terminates, so "Empty"/"N items" runs into stack
  junk and shifts the row layout (`items_page.c:96`) [verified]. Simplest fix: make
  `CopyStr` (`inc/kit.h:499`) copy `StrLen + 1` bytes. Its four current callers are
  all fine with that.
- [x] *(stage 2)* `FeatureMeta` leaves `meta[44]` unterminated (`card_detail.c:316`). Opening the
  detail of any class or subclass feature without a `category` reads stack garbage,
  possibly past the buffer. Fix: `*StrCat(cur, GetString(who)) = 0`, and bound the length.
- [ ] *(stage 9)* Abandoning character creation leaves Heroic Inspiration granted
  (`create_character.c:403`). Fix: `HoldGrantSweep(true)` around the scrub.
- [x] *(stage 2)* Offers row shift: when a row's action revokes its own owner, the next row
  (possibly Done) inherits its value (`offers.c:339-350`).
- [x] *(stage 2)* Hooks beyond 16 are dropped silently (`hooks.c:74`, `maxFire`).
- [x] *(stage 12)* Feature page `LayoutRows` doesn't clamp `scroll.offset` when rows shrink.

## 5. Untrusted card data and authoring hardening

Not reachable with the current ROM cards, but reachable from a scanned tag, a future
card or an authoring slip.

- [x] *(stage 2)* Scanned payloads are barely validated (`card.c:111-125` `WalkPayload`).
  - Check the format version, type byte, `length % 4`, attribute/hook/slot table bounds,
    u16 offsets, NUL termination and `descOffset`.
  - A bad compression nibble asserts in `Uncompress`.
  - Unknown kind bytes get indexed as features (`scan_dialog.c:153`); refuse anything
    other than S/I/F/E.
- [x] *(stage 2)* Division by zero hangs forever with no error screen; BIOS `swi 6` loops on a zero
  divisor (`calc.c:297-306`, `gba_crt0.s:213`). The unsigned divides also use the signed
  BIOS call.
- [x] *(stage 2)* An unterminated string reads past `opHalt` (`calc.c:392`). The linter silently
  skips such strings (`lintcards.py:560`), there's no pack-time bracket check, and the
  build runs lint with `|| true`.
- [x] *(stage 2)* `MatchBracket`/`MatchPrevBracket` count brackets inside string literals
  (`calc.c:5-35`).
- [x] *(stage 2)* `?` and `.` jump to any address left on the stack; no check that it's a quote
  (`calc.c:323`, `:362`).
- [x] *(stage 2)* VM pushes can overflow by one entry into `aux[0]` (`calc.c:450`, `traps.c:16`,
  `:341`, `:460`).
- [x] *(stage 2)* Fixed-size buffers that overflow on long names or numbers:
  - `spells.c:512-531` (48/64-byte static buffers)
  - `card.c:62` `buf[64]`
  - `feature.c:272` `buf[16]`
  - `card_detail.c:300` `meta[44]`
  - `spellbook_page.c:348` `left`/`right[48]`
  - `ability_picker.c:302` `labels[6][12]`
  - `checklist.c:437` `info[40]`
  - `char buf[8]` for numbers in `value_view.c:20`, `spent_view.c:19` and
    `roll_dialog.c:506`, `:900`
  - `FormatArgs` with `INT_MIN`
- [x] *(stage 2)* A spell level above 9 indexes past arrays (`spellbook_page.c:541`,
  `spell_picker.c:666`, `:236`, `:417`).
- [x] *(stage 6)* Roll authoring asserts:
  - `DieIndex` on an unlisted die size (`roll_dialog.c:633`)
  - `^Reroll`/`^Reopen` from a callback, which double-claims the list
  - more than 8 groups or a count above 40, which `ClaimRollArgs` clamps but the results
    list doesn't
- [ ] *(stage 10)* Items: a `contains:` manifest that lists itself recurses until the stack
  overflows (`item.c`). (Its partner, `countable` reading address 0 with no state slot,
  went in stage 4: the count is a field.)
- [x] *(stage 2)* `Mod` stores a quote address as a stat value (`Stats.txt:29`); any adjustment to
  it turns every modifier read into a jump to a garbage address.
- [x] *(stage 2)* Stat propagation doesn't de-duplicate (`stats.c:197-224`); a stat with k changed
  parents recalculates k times. Performance only.

## 6. Core framework (`src/kit`, `src/sys`)

- [x] *(stage 2)* **Startup RAM clears do nothing, so zero-initialised globals start as junk on
  real hardware** [verified code; BIOS behaviour per GBATEK]
  `src/sys/gba_crt0.s:57-61`, `:77-81`. `BlockFill` passes `r0 = 0`, which tells
  CpuFastSet to read its fill value from address 0, in BIOS memory. The BIOS ignores
  copies whose source is in BIOS memory, so neither `.bss` nor `.sbss` is ever zeroed.
  - This doesn't show in emulators, which zero RAM. A flash cart or soft reset can leave
    `strMap`, `cardIndex`, `statMap`, `handlers[]`, `keys`, `ticks` and the rest holding
    junk, so the first `GetString` crashes or hangs.
  - Don't "fix" it by pointing `r0` at a zero word: the 32 KB IWRAM fill would also wipe
    0x03007FA0–0x03007FFF (the SVC stack the SWI is running on, plus the BIOS IRQ
    vector), so the SWI would return to address 0.
  - Fix: zero only `__IWRAM_BSS_START__..END` and the `.sbss` range, with a word loop
    or CpuFastSet using a `.word 0` source in ROM and a size that's a multiple of 32 bytes.
- [x] *(stage 2)* **`HashMapDelete` leaves a duplicate after backward-shifting**
  (`src/kit/hashmap.c:146-157`). No callers yet. Once used, `count` drifts, the table
  fills, and lookups of missing keys loop forever. Fix: set
  `map->buckets[index].probe = -1` after the shift loop.
- [x] *(stage 2)* **`SetTimeout` insertion overwrites entries** (`src/kit/time.c:40-42`): the shift
  loop runs forwards, and there's no capacity check against 256. No callers yet.
- [x] *(stage 2)* **`REG_IF |= fired` can drop interrupts** (`src/kit/interrupt.c:9`): it also
  acknowledges any IRQ that arrives between the read and the write, so a tick can be lost.
  Use `REG_IF = fired`.
- [x] *(stage 2)* **The assert screen can come up blank** (`src/kit/debug.c:43-66`): `Error` draws
  with whatever origin and clip were active, so an assert fired inside a clipped child
  view shows a plain gray screen. Reset the draw state to the full screen first.
- [x] *(stage 2)* **The string table needs ever larger single blocks** (`hashmap.c:22-43`). It
  doubles with 12-byte buckets, so it's likely already about 48 KB after boot
  registration. Crossing about 3,072 strings needs one 96 KB block while the old one is
  still live, which fails on a fragmented 256 KB heap. `WriteAll`'s 32 KB plus LZSS
  tables has the same exposure. Fix: pre-size `strMap` once after boot; shrink the buckets.
- [x] *(stage 2)* **The new `GetString` placeholder makes every hash ever looked up count as a
  "live string"** (`str.c:187-203`), so `ScanStateStrings` (`save.c:155`) writes
  "#00000000"-style placeholders into saves. Harmless, but noisy, and each distinct
  unknown hash leaks 16 bytes.
- [x] *(stage 2)* **Minor:**
  - `HexToString`/`LogHex` print garbage for values ≥ 0x80000000 (`str.c:55`),
    including the "Stat not found" hash.
  - `Copy` copies its tail byte by byte, which corrupts it when the destination is
    VRAM, OAM or palette memory (`mem.c:180`).
  - `Alloc` alignment overflows for sizes near 4 GB (`mem.c:101`).
  - The DMA/SIO/FIFO registers in `kit.h` are declared `u16*` but are 32-bit.
  - If `main` returns, crt0 runs it again instead of soft-resetting (`crt0:105`).
- Also see section 1 (stack overflow) and section 5 (division by zero, `Uncompress`
  asserts). The kit review also found that an LZSS or RL stream that overshoots its
  header size writes past `Alloc(size)`.

Checked and found OK: the uncommitted `res.c`/crt0 decompression split (SWI numbers are
correct) and the `debug.c` terminator fix.

## Notes

- `SAVE_VERSION` 9 makes every v8 character refuse to load, with no migration. This is
  intentional, but note it before shipping a ROM to anyone with an existing save.
- Fixed during the review: `tools/rmake/src/*.c` includes now use `../../../inc/` (the
  old path only worked with older clang), and `tools/romfix` was rebuilt from source
  (the stale binary got SIGKILLed).
