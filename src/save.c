#include "save.h"
#include "kit.h"
#include "stats.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"
#include "instance.h"
#include "card.h"
#include "ui.h"

/*
SRAM holds one shared card-def pool and any number of characters (design.md
"Character Creation" / "Data Cards"). The 8-bit bus means every access is
one byte; we read and write sequentially through a running offset.

Layout:
  magic "BSQ3"
  card-def pool         u32 numBlocks, then (u32 rawLen, u32 compLen,
                        u32 checksum, LZSS bytes) - every scanned def,
                        stored once, global
  character records     u16 length (whole record), u8 version,
                        char name[16], u32 checksum, payload - walked; the
                        records are their own directory
  terminator            u16 0 (or erased 0xFFFF)

The checksums are Hash() of the compressed pool and of the payload. A pool
that fails its checksum or its size caps loads as empty; a record that
fails its checksum refuses to load.

A payload is the character alone: sparse stat adjustments, then the active
card set per kind. A write rewrites pool + every record (compact-on-write);
SRAM is touched only at checkpoints, so the full rewrite is fine.
*/

#define SAVE_SIZE 0x8000
#define MAGIC0 'B'
#define MAGIC1 'S'
#define MAGIC2 'Q'
#define MAGIC3 '3'      // 3: checksums
#define SAVE_VERSION 10  // 10: record checksums
                         // 9: 9: instance VERSIONS join the saved string scan —
                         // a runtime-interned version ("Level 4") must
                         // round-trip or GetString dies on a fresh boot's
                         // load; v8 records lack the string, so they refuse
                         // 8: unified instance model — every kind carries its
                         // instance id + Source; the shared counter; countable
                         // count in state, not flags (design.md "The instance
                         // model"). 7: item entry-ids. 3: multi-record + pool
#define NAME_BYTES 16    // 15 chars + NUL
#define RECORD_HEAD (2 + 1 + NAME_BYTES + 4)  // length, version, name, checksum

/*
The save-chip marker: flash carts and emulators scan the ROM image for this
string to size save memory as battery SRAM (design.md "System Limits"). It
has no runtime role, so InitSaves reads it through a volatile pointer to
keep it - and its section - alive under -gc-sections.
*/
static const char saveMarker[12] __attribute__((aligned(4))) = "SRAM_V113";

typedef struct {
  char name[NAME_BYTES];
  u32 offset;   // record start in SRAM (refreshed on every rewrite)
  u16 length;   // whole record
  u8 version;
} SaveDir;

static SaveDir *dir = 0;    // vec: the walked directory
static i32 current = -1;    // the loaded character's dir index
static u32 poolEnd = 4;     // SRAM offset just past the def pool

// The byte cursor. Writes always go to a heap image of the whole save
// (wout), bounded by SAVE_SIZE; the image is copied to SRAM only when it
// all fits. Reads come from SRAM, past-the-end reading as erased (0xFF).
static u32 pos;
static u8 *wout = 0;
static bool overflow = false;

static void PutByte(u8 b)
{
  Assert(wout);
  if (pos >= SAVE_SIZE) {
    overflow = true;
    return;
  }
  wout[pos++] = b;
}
static void PutU16(u16 v) { PutByte(v); PutByte(v >> 8); }
static void PutU32(u32 v)
{
  PutByte(v); PutByte(v >> 8); PutByte(v >> 16); PutByte(v >> 24);
}

static u8 GetByte(void)
{
  if (pos >= SAVE_SIZE) return 0xFF;
  return SAVE_DATA[pos++];
}
static u16 GetU16(void) { u16 v = GetByte(); return (u16)(v | (GetByte() << 8)); }
static u32 GetU32(void)
{
  u32 v = GetByte();
  v |= (u32)GetByte() << 8;
  v |= (u32)GetByte() << 16;
  v |= (u32)GetByte() << 24;
  return v;
}

// sparse: only stats the player has actually adjusted (adj != 0)
static void SaveStatAdjustments(void)
{
  Stat *stats = AllStats();
  u32 n = VecCount(stats);
  u32 countPos = pos;
  PutU16(0);  // reserve; backpatched below
  u16 count = 0;
  for (u32 i = 0; i < n; i++) {
    if (stats[i].adj == 0) continue;
    PutU32(stats[i].id);
    PutU32((u32)stats[i].adj);
    count++;
  }
  if (countPos + 1 < SAVE_SIZE) {
    wout[countPos] = (u8)count;
    wout[countPos + 1] = (u8)(count >> 8);
  }
}

static void LoadStatAdjustments(void)
{
  u16 count = GetU16();
  for (u16 i = 0; i < count; i++) {
    u32 id = GetU32();
    i32 adj = (i32)GetU32();
    RestoreStatAdj(id, adj);
  }
}

/*
Active cards: each kind's instances carry the shared identity — instance
id, version, Source — plus their kind's facts and state[]. Features/effects
store (name, id, version, source, state); items (name, flags, id,
containedIn, state) with flags now only the worn/attuned/open bits (a
countable count rides in state); spells (id, instance, prepared, source).
Restore looks the def up and rebuilds the instance with its scoped hooks,
no lifecycle re-run; the shared counter is restored so ids never collide.
*/
#define MAX_STATE 32  // per-instance state slots; a generous cap for restore

static void PutState(i32 *state, u32 len)
{
  PutU16((u16)len);
  for (u32 i = 0; i < len; i++) PutU32((u32)state[i]);
}

/*
The string pool: strings are stored as hashes everywhere, resolved through
the session-only strMap (a code literal interns when its opStr runs, a
^Format result when it's built). A hash STORED in card state — Scholar's
chosen skill — must still resolve after a fresh load, when the code that
interned it never re-ran. So the save carries the text of every string any
instance's state references, deduped, and interns them all before the
instances restore (design.md "Data Cards").
*/
static void ScanStateStrings(i32 *state, u32 len, HashMap *seen, char ***out)
{
  for (u32 i = 0; i < len; i++) {
    u32 h = (u32)state[i];
    char *s = LookupString(h);  // nil for an int value (not a live string)
    if (!s || HashMapContains(seen, h)) continue;
    HashMapSet(seen, h, 1);
    VecPush(*out, s);
  }
}

static void SaveStrings(void)
{
  HashMap seen = EmptyHashMap;
  char **strs = 0;  // interned pointers, not owned
  Feature **g = GrantedFeatures();
  for (u32 i = 0; i < VecCount(g); i++) {
    ScanStateStrings(g[i]->state, g[i]->def->numSlots, &seen, &strs);
    // the version can be a RUNTIME-interned string ("Level 4" from the
    // repeatlevels sweep) — without it here, GetString(version) dies on
    // the first display after a fresh boot's load
    ScanStateStrings((i32*)&g[i]->version, 1, &seen, &strs);
  }
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    Effect *e = ActiveEffectAt(i);
    ScanStateStrings(e->state, e->def->numSlots, &seen, &strs);
    ScanStateStrings((i32*)&e->version, 1, &seen, &strs);
  }
  for (u32 i = 0; i < NumItems(); i++) {
    Item *it = ItemAt(i);
    ScanStateStrings(it->state, it->def->numSlots, &seen, &strs);
  }
  PutU16((u16)VecCount(strs));
  for (u32 i = 0; i < VecCount(strs); i++) {
    for (char *s = strs[i]; *s; s++) PutByte((u8)*s);
    PutByte(0);
  }
  FreeVec(strs);
  DestroyHashMap(&seen);
}

static void LoadStrings(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    char buf[128];
    u16 k = 0;
    for (u8 b; (b = GetByte()); ) {
      if (k < sizeof(buf) - 1) buf[k++] = (char)b;
    }
    InternString(buf, k);
  }
}

// read a state array into `out` (capped); returns the count actually present
static u16 GetState(i32 *out)
{
  u16 len = GetU16();
  for (u16 i = 0; i < len; i++) {
    i32 v = (i32)GetU32();
    if (i < MAX_STATE) out[i] = v;
  }
  return len < MAX_STATE ? len : MAX_STATE;
}

static void SaveFeatures(void)
{
  Feature **g = GrantedFeatures();
  u32 n = VecCount(g);
  PutU16((u16)n);
  for (u32 i = 0; i < n; i++) {
    PutU32(g[i]->def->id);
    PutU32(g[i]->id);       // the instance id (design.md "The instance model")
    PutU32(g[i]->version);
    PutU32(g[i]->source);
    PutState(g[i]->state, g[i]->def->numSlots);
  }
}

static void LoadFeatures(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 name = GetU32(), id = GetU32(), version = GetU32(), source = GetU32();
    i32 state[MAX_STATE];
    u16 len = GetState(state);
    Card *def = FindCard('F', name);
    if (def) RestoreFeature(def, id, version, source, state, len);
  }
}

static void SaveEffects(void)
{
  u32 n = NumActiveEffects();
  PutU16((u16)n);
  for (u32 i = 0; i < n; i++) {
    Effect *e = ActiveEffectAt(i);
    PutU32(e->def->id);
    PutU32(e->id);       // instance id + Source rebuild the cascade identically
    PutU32(e->version);
    PutU32(e->source);
    PutState(e->state, e->def->numSlots);
  }
}

static void LoadEffects(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 name = GetU32(), id = GetU32(), version = GetU32(), source = GetU32();
    i32 state[MAX_STATE];
    u16 len = GetState(state);
    Card *def = FindCard('E', name);
    if (def) RestoreEffect(def, id, version, source, state, len);
  }
}

static void SaveItems(void)
{
  u32 n = NumItems();
  PutU16((u16)n);
  for (u32 i = 0; i < n; i++) {
    Item *it = ItemAt(i);
    u32 flags = (it->equipped ? 1u : 0u) | (it->attuned ? 2u : 0u)
              | (it->open ? 4u : 0u);  // count now rides in state, not flags
    PutU32(it->def->id);
    PutU32(flags);
    PutU32(it->id);          // instance id (Source is containedIn, below)
    PutU32(it->containedIn); // the id of its container, or 0 (top level)
    PutState(it->state, it->def->numSlots);
  }
  PutU32(PeekNextInstanceId());  // the shared counter: ids never reused
}

static void LoadItems(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 name = GetU32(), flags = GetU32(), id = GetU32(), containedIn = GetU32();
    i32 state[MAX_STATE];
    u16 len = GetState(state);
    Card *def = FindCard('I', name);
    if (def) RestoreItem(def, flags, id, containedIn, state, len);
  }
  SetNextInstanceId(GetU32());
  // a skipped entry (no def) leaves its would-be contents pointing at a gone
  // id; lift those to top level so they still show (design.md: dangling ids
  // are harmless, but containment must resolve or the entry hides forever)
  for (u32 i = 0; i < NumItems(); i++) {
    Item *it = ItemAt(i);
    if (it->containedIn && !ItemById(it->containedIn)) it->containedIn = 0;
  }
}

static bool InUserPrepared(u32 id)
{
  u32 *up = UserPrepared();
  for (u32 i = 0; i < VecCount(up); i++) {
    if (up[i] == id) return true;
  }
  return false;
}

static void SaveSpells(void)
{
  u32 n = NumKnown();
  PutU16((u16)n);
  for (u32 i = 0; i < n; i++) {
    u32 id = KnownSpellAt(i);
    PutU32(id);
    PutU32(KnownInstanceAt(i));             // the instance id
    PutU32(InUserPrepared(id) ? 1u : 0u);   // flags: the prepared bit
    PutU32(KnownSourceAt(i));
    PutU16(0);  // spells carry no state
  }
}

static void LoadSpells(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 id = GetU32(), instance = GetU32(), flags = GetU32(), source = GetU32();
    GetU16();  // stateLen (0 for spells)
    RestoreSpell(id, instance, (flags & 1) != 0, source);
  }
}

static bool HasMagic(void)
{
  return SAVE_DATA[0] == MAGIC0 && SAVE_DATA[1] == MAGIC1
      && SAVE_DATA[2] == MAGIC2 && SAVE_DATA[3] == MAGIC3;
}

/*
The card-def pool: every non-ROM definition, compressed as one block and
stored once, global to every character (design.md "Data Cards"). The
resident payload blocks concatenate as (u32 len, bytes) records, the lot
is LZSS'd; boot decompresses and reloads each through the card loader
before the splash menu, so the def index is whole for any character.
*/
static void SavePool(void)
{
  u32 n = NumCardBlocks();
  PutU32(n);
  if (n == 0) return;

  u32 rawLen = 0;
  for (u32 i = 0; i < n; i++) {
    u32 len;
    CardBlockBytes(i, &len);
    rawLen += 4 + len;
  }
  u8 *raw = Alloc(rawLen);
  u32 off = 0;
  for (u32 i = 0; i < n; i++) {
    u32 len;
    u8 *b = CardBlockBytes(i, &len);
    raw[off++] = (u8)len;
    raw[off++] = (u8)(len >> 8);
    raw[off++] = (u8)(len >> 16);
    raw[off++] = (u8)(len >> 24);
    Copy(b, raw + off, len);
    off += len;
  }

  u8 *comp = Alloc(LZSSCompBound(rawLen));
  u32 compLen = LZSSComp(raw, rawLen, comp);
  PutU32(rawLen);
  PutU32(compLen);
  PutU32(Hash(comp, compLen));
  for (u32 i = 0; i < compLen; i++) PutByte(comp[i]);
  Free(comp);
  Free(raw);
}

// the most a pool can decompress to: the scanned blocks it holds are capped
// at 16 KB each, and the heap can't spare more than this at boot anyway
#define POOL_RAW_MAX (64 * 1024)

// A damaged pool loads as nothing. When only its contents are damaged, the
// cursor still ends past it, so the records after it walk.
static void LoadPool(void)
{
  u32 n = GetU32();
  if (n == 0) return;
  u32 rawLen = GetU32();
  u32 compLen = GetU32();
  u32 checksum = GetU32();
  if (compLen < 4 || pos + compLen > SAVE_SIZE || rawLen > POOL_RAW_MAX) {
    pos = SAVE_SIZE;  // nothing after a damaged header can be trusted
    return;
  }

  u8 *comp = Alloc(compLen);
  for (u32 i = 0; i < compLen; i++) comp[i] = GetByte();
  // the block's own header must agree with the size we allocate for it
  if (Hash(comp, compLen) != checksum || (*(u32*)comp >> 8) != rawLen
      || ((*(u32*)comp >> 4) & 0xF) != LZSS) {
    Free(comp);
    return;  // a damaged pool loads as empty; the records still walk
  }
  u8 *raw = Uncompress(comp, Alloc(rawLen + 16));  // slack for a stream's overrun
  Free(comp);

  u32 off = 0;
  for (u32 i = 0; i < n && off + 4 <= rawLen; i++) {
    u32 len = raw[off] | ((u32)raw[off+1] << 8)
            | ((u32)raw[off+2] << 16) | ((u32)raw[off+3] << 24);
    off += 4;
    if (off + len > rawLen) break;
    LoadCardPayload(raw + off, len);  // the loader keeps its own resident copy
    off += len;
  }
  Free(raw);
}

/*
Boot: verify the magic, decompress the pool into the card arena, and walk
the records into the directory. An old-format or blank chip reads as
empty - the no-migration rule; unknown-version records stay in the
directory (their bytes survive rewrites) but refuse to load.
*/
void InitSaves(void)
{
  volatile const char *marker = saveMarker;  // keep the chip marker resident
  (void)marker[0];

  dir = 0;
  current = -1;
  poolEnd = 4;
  if (!HasMagic()) return;

  pos = 4;
  LoadPool();
  poolEnd = pos;

  while (pos + RECORD_HEAD < SAVE_SIZE) {
    u32 start = pos;
    u16 length = GetU16();
    if (length == 0 || length == 0xFFFF) break;
    if (start + length > SAVE_SIZE || length < RECORD_HEAD) break;
    SaveDir d;
    d.offset = start;
    d.length = length;
    d.version = GetByte();
    for (u32 i = 0; i < NAME_BYTES; i++) d.name[i] = (char)GetByte();
    d.name[NAME_BYTES - 1] = 0;
    VecPush(dir, d);
    pos = start + length;
  }
}

u32 NumSaves(void) { return VecCount(dir); }

char *SaveNameAt(u32 n)
{
  Assert(n < VecCount(dir));
  return dir[n].name;
}

// free SRAM beyond the pool, every record, and the terminator
u32 SaveSpaceFree(void)
{
  u32 used = poolEnd + 2;
  for (u32 i = 0; i < VecCount(dir); i++) used += dir[i].length;
  return used < SAVE_SIZE ? SAVE_SIZE - used : 0;
}

// the live character's payload, written at the cursor
static void SerializeCharacter(void)
{
  SaveStrings();  // first: loaded and interned before any instance restores
  SaveStatAdjustments();
  SaveFeatures();
  SaveEffects();
  SaveItems();
  SaveSpells();
}

/*
The full rewrite: magic, pool (from the live arena), then every record -
the current character's freshly serialized, the others copied from their
old place in SRAM. Everything is built in a heap image first; SRAM is only
written when the image fits, so a full chip refuses the save (with an
alert) instead of wrapping over the records. Returns whether it saved.
*/
static bool WriteAll(void)
{
  u32 n = VecCount(dir);
  u32 *offsets = n ? Alloc(n * sizeof(u32)) : 0;
  u32 *lengths = n ? Alloc(n * sizeof(u32)) : 0;
  wout = Alloc(SAVE_SIZE);
  pos = 0;
  overflow = false;

  PutByte(MAGIC0); PutByte(MAGIC1); PutByte(MAGIC2); PutByte(MAGIC3);
  SavePool();
  u32 newPoolEnd = pos;
  for (u32 i = 0; i < n; i++) {
    u32 start = pos;
    PutU16(0);  // the length, patched below
    PutByte((i32)i == current ? SAVE_VERSION : dir[i].version);
    for (u32 c = 0; c < NAME_BYTES; c++) PutByte((u8)dir[i].name[c]);
    u32 sumAt = pos;
    PutU32(0);  // the checksum, patched below
    if ((i32)i == current) {
      SerializeCharacter();
    } else {
      u32 src = dir[i].offset + RECORD_HEAD;
      for (u32 b = 0; b < (u32)dir[i].length - RECORD_HEAD; b++) PutByte(SAVE_DATA[src + b]);
    }
    if (overflow) break;
    u32 len = pos - start;
    u32 sum = Hash(wout + sumAt + 4, len - RECORD_HEAD);
    wout[start] = (u8)len;
    wout[start + 1] = (u8)(len >> 8);
    for (u32 b = 0; b < 4; b++) wout[sumAt + b] = (u8)(sum >> (8 * b));
    offsets[i] = start;
    lengths[i] = len;
  }
  PutU16(0);  // terminator

  bool saved = !overflow;
  if (saved) {
    for (u32 b = 0; b < pos; b++) SAVE_DATA[b] = wout[b];
    poolEnd = newPoolEnd;
    for (u32 i = 0; i < n; i++) {
      dir[i].offset = offsets[i];
      dir[i].length = (u16)lengths[i];
      if ((i32)i == current) dir[i].version = SAVE_VERSION;
    }
  } else {
    Alert("Save memory is full. The game wasn't saved.");
  }
  Free(wout);
  wout = 0;
  if (offsets) Free(offsets);
  if (lengths) Free(lengths);
  return saved;
}

void SaveGame(void)
{
  Assert(current >= 0);  // checkpoints only fire with a character loaded
  WriteAll();
}

// registers the finished new character as a record and writes it - the
// creation flow's final step (nothing persists before this)
void CreateSave(char *name)
{
  SaveDir d = {0};
  u32 i = 0;
  for (; name[i] && i < NAME_BYTES - 1; i++) d.name[i] = name[i];
  d.name[i] = 0;
  d.version = SAVE_VERSION;
  VecPush(dir, d);
  current = (i32)VecCount(dir) - 1;
  if (!WriteAll()) {  // no room: the character plays on, unsaved
    VecPop(dir);
    current = -1;
  }
}

bool LoadSaveAt(u32 n)
{
  Assert(n < VecCount(dir));
  if (dir[n].version != SAVE_VERSION) return false;  // no migration
  pos = dir[n].offset + RECORD_HEAD - 4;
  u32 checksum = GetU32();
  u32 len = dir[n].length - RECORD_HEAD;
  if (Hash((void*)(SAVE_DATA + pos), len) != checksum) return false;  // damaged
  LoadStrings();  // first: state hashes resolve before any view builds
  // the restore supplies the granted set (LoadFeatures); hold the grant
  // sweep so restoring the origin stats doesn't grant fresh instances
  // over the ones about to be restored (design.md "Leveling Up")
  HoldGrantSweep(true);
  LoadStatAdjustments();
  // features before spells: feature claims (Magic Initiate) feed the
  // prepared union, though it recomputes lazily either way
  LoadFeatures();
  LoadEffects();
  LoadItems();
  LoadSpells();
  HoldGrantSweep(false);
  RunGrantSweep();  // once on load: the migration catch-up (design.md)
  current = (i32)n;
  return true;
}

void DeleteSaveAt(u32 n)
{
  Assert(n < VecCount(dir) && (i32)n != current);
  VecDelete(dir, n);
  WriteAll();  // compacts; nothing is loaded at the Continue menu
}
