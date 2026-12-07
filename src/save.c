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
#include "prof.h"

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

A payload is the character alone: its strings, sparse stat adjustments, its
proficiencies, the shared instance counter, then the instance list (model.md "The save"). A write rewrites pool + every record (compact-on-write);
SRAM is touched only at checkpoints, so the full rewrite is fine.
*/

#define SAVE_SIZE 0x8000
#define MAGIC0 'B'
#define MAGIC1 'S'
#define MAGIC2 'Q'
#define MAGIC3 '3'      // 3: checksums
#define SAVE_VERSION 1  // a bump converts older records on load (save
                        // format.md "Compatibility")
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
#define AUTOSAVE_TICKS  (30*60)  // 30 seconds
#define SAVE_ICON_TICKS 60       // 1 second

static i32 current = -1;    // the loaded character's dir index
static u32 poolBlocks;      // the card blocks the pool in SRAM was written from
static bool everSaved;      // the save icon has a time to count from
static u32 savedAt;         // when the last save was written
static u32 triedAt;         // when the last one was tried, or the character loaded
static bool autoSaving, fullTold;  // a full chip is told once while auto-saving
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
The proficiency set (save format.md "Proficiencies"): u8 count, then each row:
u8 kind, its name as NUL-terminated text (a homebrew name resolves after a
fresh boot), u8 proficiency grants, u8 expertise grants, i8 hand offset.
*/
static void SaveProfs(void)
{
  u32 n = Min(NumProfRows(), 255);
  PutByte((u8)n);
  for (u32 i = 0; i < n; i++) {
    ProfRow *row = ProfRowAt(i);
    PutByte(row->kind);
    char *name = LookupString(row->name);
    for (char *s = name ? name : ""; *s; s++) PutByte((u8)*s);
    PutByte(0);
    PutByte(row->prof);
    PutByte(row->exp);
    PutByte((u8)row->adj);
  }
}

static void LoadProfs(void)
{
  u8 n = GetByte();
  for (u8 i = 0; i < n; i++) {
    ProfRow row = {0};
    row.kind = GetByte();
    char buf[64];
    u16 k = 0;
    for (u8 b; (b = GetByte()); ) {
      if (k < sizeof(buf) - 1) buf[k++] = (char)b;
    }
    row.name = InternString(buf, k);
    row.prof = GetByte();
    row.exp = GetByte();
    row.adj = (i8)GetByte();
    if (k) RestoreProfRow(row);
  }
}

#define MAX_STATE 32  // per-instance state slots; a generous cap for restore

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
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    for (u32 s = 0; s < inst->def->numSlots; s++) {
      if (CardSlots(inst->def)[s].vtype == VALUE_LIST) {
        i32 *list = SlotList(inst, s);
        ScanStateStrings(list, VecCount(list), &seen, &strs);
      } else {
        ScanStateStrings(&inst->state[s], 1, &seen, &strs);
      }
    }
    // a variant can be a runtime-interned string ("Level 4" from the level
    // sweep) — it must resolve after a fresh boot's load
    ScanStateStrings((i32*)&inst->variant, 1, &seen, &strs);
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

/*
The instance list (model.md "The save"): u16 count, then each instance in
id order — u8 kind, u32 def, u32 id, u32 source, u32 variant, u16 flags,
u16 count, u8 level, [u32 price, u8 time: items], [u32 ttl: effects], u8 slots, then per slot u32 name hash, u8 n, n values. Slots
match by name on restore, so a slot added to a card gets its default and a
removed slot is dropped.
*/
static bool InUserPrepared(u32 id)
{
  u32 *up = UserPrepared();
  for (u32 i = 0; i < VecCount(up); i++) {
    if (up[i] == id) return true;
  }
  return false;
}

static void SaveInstances(void)
{
  PutU32(PeekNextInstanceId());  // the shared counter: ids never reused
  PutU16((u16)NumInstances());
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    Card *def = inst->def;
    u16 flags = inst->flags;
    if (def->type == 'S' && InUserPrepared(def->id)) flags |= INST_PREPARED;
    PutByte(def->type);
    PutU32(def->id);
    PutU32(inst->id);
    PutU32(inst->source);
    PutU32(inst->variant);
    PutU16(flags);
    PutU16(inst->count);
    PutByte(inst->level);
    if (def->type == 'E') PutU32(inst->ttl);
    if (def->type == 'I') {
      PutU32(inst->price);
      PutByte(inst->time);
    }
    PutByte(def->numSlots);
    for (u32 s = 0; s < def->numSlots; s++) {
      PutU32(CardSlots(def)[s].name);
      if (CardSlots(def)[s].vtype == VALUE_LIST) {  // one word per element
        i32 *list = SlotList(inst, s);
        u32 n = VecCount(list) < 255 ? VecCount(list) : 255;
        PutByte((u8)n);
        for (u32 e = 0; e < n; e++) PutU32((u32)list[e]);
      } else {
        PutByte(1);
        PutU32((u32)inst->state[s]);
      }
    }
  }
}

typedef struct {
  u8 kind;
  u32 def, id, source, variant;
  u16 flags, count;
  u8 level, numSlots, time;
  u32 price;
  u32 ttl;
  u32 names[MAX_STATE];
  i32 *values[MAX_STATE];  // vecs: one word, or a list's elements
  bool skip;
} SavedInstance;

/*
Restoring runs no card code: every instance is placed in id order, then
each kind rebuilds its row and hooks. An instance whose definition is gone
is skipped, with everything under it (its Source chain).
*/
static void LoadInstances(void)
{
  SetNextInstanceId(GetU32());
  u16 n = GetU16();
  SavedInstance *saved = Alloc((n ? n : 1) * sizeof(SavedInstance));
  for (u16 i = 0; i < n; i++) {
    SavedInstance *s = &saved[i];
    s->kind = GetByte();
    s->def = GetU32();
    s->id = GetU32();
    s->source = GetU32();
    s->variant = GetU32();
    s->flags = GetU16();
    s->count = GetU16();
    s->level = GetByte();
    s->ttl = s->kind == 'E' ? GetU32() : 0;
    if (s->kind == 'I') {
      s->price = GetU32();
      s->time = GetByte();
    }
    s->numSlots = 0;
    u8 slots = GetByte();
    for (u8 k = 0; k < slots; k++) {
      u32 name = GetU32();
      u8 len = GetByte();
      i32 *values = 0;
      for (u8 v = 0; v < len; v++) VecPush(values, (i32)GetU32());
      if (s->numSlots < MAX_STATE) {
        s->names[s->numSlots] = name;
        s->values[s->numSlots++] = values;
      } else {
        FreeVec(values);
      }
    }
    s->skip = FindCard(s->kind, s->def) == nil;
  }
  bool anySkipped = false;
  for (u16 i = 0; i < n; i++) anySkipped = anySkipped || saved[i].skip;
  for (bool more = anySkipped; more; ) {  // a skipped instance takes its subtree
    more = false;
    for (u16 i = 0; i < n; i++) {
      if (saved[i].skip || !saved[i].source) continue;
      for (u16 j = 0; j < n; j++) {
        if (saved[j].id == saved[i].source && saved[j].skip) {
          saved[i].skip = true;
          more = true;
        }
      }
    }
  }
  for (u16 i = 0; i < n; i++) {
    SavedInstance *s = &saved[i];
    if (s->skip) continue;
    Card *def = FindCard(s->kind, s->def);
    Instance *inst = PlaceInstance(def, s->id, s->variant, s->source);
    inst->flags = s->flags;
    inst->count = s->count ? s->count : 1;
    inst->level = s->level;
    inst->price = s->price;
    inst->time = s->time;
    inst->ttl = s->ttl;
    for (u8 k = 0; k < s->numSlots; k++) {
      i32 slot = SlotIndex(inst, s->names[k]);
      if (slot < 0) continue;  // a slot the card dropped
      if (CardSlots(def)[slot].vtype == VALUE_LIST) {
        SetSlotList(inst, (u32)slot, s->values[k]);
        s->values[k] = 0;
      } else if (VecCount(s->values[k])) {
        inst->state[slot] = s->values[k][0];
      }
    }
  }
  for (u16 i = 0; i < n; i++) {
    for (u8 k = 0; k < saved[i].numSlots; k++) FreeVec(saved[i].values[k]);
  }
  Free(saved);
  for (u32 i = 0; i < NumInstances(); i++) {
    Instance *inst = InstanceAt(i);
    switch (inst->def->type) {
    case 'F': RestoreFeature(inst); break;
    case 'E': RestoreEffect(inst); break;
    case 'I': RestoreItem(inst); break;
    case 'S': RestoreSpell(inst); break;
    }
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
  if (n && n == poolBlocks) {  // nothing scanned since the last save: the same pool
    for (u32 i = pos; i < poolEnd; i++) PutByte(SAVE_DATA[i]);
    return;
  }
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
the records into the directory. A blank chip reads as empty;
unknown-version records stay in the directory (their bytes survive
rewrites) but refuse to load.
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

static bool WriteAll(void);

char *CharacterName(void)
{
  return current >= 0 ? dir[current].name : "";
}

void RenameCharacter(char *name)
{
  if (current < 0 || !name[0]) return;
  u32 i = 0;
  for (; name[i] && i < NAME_BYTES - 1; i++) dir[current].name[i] = name[i];
  dir[current].name[i] = 0;
  WriteAll();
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
  SaveProfs();
  SaveInstances();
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
  triedAt = TickCount();
  if (saved) {
    everSaved = true;
    fullTold = false;
    savedAt = triedAt;
    poolBlocks = NumCardBlocks();
    for (u32 b = 0; b < pos; b++) SAVE_DATA[b] = wout[b];
    poolEnd = newPoolEnd;
    for (u32 i = 0; i < n; i++) {
      dir[i].offset = offsets[i];
      dir[i].length = (u16)lengths[i];
      if ((i32)i == current) dir[i].version = SAVE_VERSION;
    }
  } else if (!autoSaving || !fullTold) {
    fullTold = true;
    Alert("Save memory is full. The game wasn't saved.");
  }
  Free(wout);
  wout = 0;
  if (offsets) Free(offsets);
  if (lengths) Free(lengths);
  return saved;
}

// back to the last checkpoint: the loaded character as last saved
void RestoreCheckpoint(void)
{
  if (current >= 0) LoadSaveAt((u32)current);
}

void SaveGame(void)
{
  Assert(current >= 0);  // checkpoints only fire with a character loaded
  WriteAll();
}

// called each frame the pages have control (so never inside a flow: a Level
// Up's checkpoint stands until it finishes)
void AutoSave(void)
{
  if (current < 0 || TickCount() - triedAt < AUTOSAVE_TICKS) return;
  autoSaving = true;
  WriteAll();
  autoSaving = false;
}

bool JustSaved(void) { return everSaved && TickCount() - savedAt < SAVE_ICON_TICKS; }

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

// an empty character: no instances, no adjustments, an empty spellbook
void ResetCharacter(void)
{
  ClearInstances();
  ResetSpellbook();
  ResetStatAdjustments();
  ClearProfs();
  ForgetLevel();
}

/*
A record with no instances is built on its first load (save format.md "A
record built on load"): a tool's test character names its Class,
Background and Species by stat, and the cards' grants fill in the rest up to
its Level, as creation does. HP starts full.
*/
static void BuildCharacter(void)
{
  GrantCharacter();
  char *origins[] = {"Class", "Background", "Species"};
  for (u32 i = 0; i < ArrayCount(origins); i++) {
    Card *def = FindCard('F', (u32)StatValue(origins[i]));
    if (def) GrantFeatureFrom(def, 0, 0);
  }
  UpdateStat(GetStat("HP"), StatValue("MaxHP"));
}

bool LoadSaveAt(u32 n)
{
  Assert(n < VecCount(dir));
  if (dir[n].version != SAVE_VERSION) return false;  // not one we know
  pos = dir[n].offset + RECORD_HEAD - 4;
  u32 checksum = GetU32();
  u32 len = dir[n].length - RECORD_HEAD;
  if (Hash((void*)(SAVE_DATA + pos), len) != checksum) return false;  // damaged
  ResetCharacter();  // whatever an abandoned creation left behind goes first
  LoadStrings();  // first: state hashes resolve before any view builds
  LoadStatAdjustments();
  LoadProfs();
  LoadInstances();
  RunPendingLevelChange();  // the restored Level is no change
  current = (i32)n;
  triedAt = TickCount();
  if (NumInstances() == 0) BuildCharacter();
  return true;
}

void DeleteSaveAt(u32 n)
{
  Assert(n < VecCount(dir) && (i32)n != current);
  VecDelete(dir, n);
  WriteAll();  // compacts; nothing is loaded at the Continue menu
}
