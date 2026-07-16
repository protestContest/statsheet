#include "save.h"
#include "kit.h"
#include "stats.h"
#include "feature.h"
#include "effect.h"
#include "item.h"
#include "spells.h"
#include "card.h"

/*
The save image lives in SRAM, which is an 8-bit bus: every access is one
byte. We read and write sequentially through a running offset, so there is
no staging buffer — the structure's counts bound the parse.

Layout (design.md "Data Cards"):
  magic "BSQ", version byte
  u32 numDefs           non-ROM card defs (none until card scanning)
  stat adjustments      u16 count, then (u32 id, i32 adj) — non-zero only
  active cards          per kind — next increment
*/

#define MAGIC0 'B'
#define MAGIC1 'S'
#define MAGIC2 'Q'
#define SAVE_VERSION 2  // 2: the card-def block is LZSS-compressed

/*
The save-chip marker: flash carts and emulators scan the ROM image for this
string to size save memory as battery SRAM (design.md "System Limits"). It
has no runtime role, so HasSave reads it through a volatile pointer to keep
it — and its section — alive under -gc-sections.
*/
static const char saveMarker[12] __attribute__((aligned(4))) = "SRAM_V113";

static u32 pos;  // running SRAM byte offset

static void PutByte(u8 b) { SAVE_DATA[pos++] = b; }
static void PutU16(u16 v) { PutByte(v); PutByte(v >> 8); }
static void PutU32(u32 v)
{
  PutByte(v); PutByte(v >> 8); PutByte(v >> 16); PutByte(v >> 24);
}

static u8 GetByte(void) { return SAVE_DATA[pos++]; }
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
  SAVE_DATA[countPos] = (u8)count;
  SAVE_DATA[countPos + 1] = (u8)(count >> 8);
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
Active cards: each kind's instances as (name hash, flags, state[]). flags
carries the kind's identity — version (features, effects), quantity + worn/
attuned bits (items), the prepared bit (spells). Restore looks the def up
and rebuilds the instance with its scoped hooks, no lifecycle re-run.
*/
#define MAX_STATE 32  // per-instance state slots; a generous cap for restore

static void PutState(i32 *state, u32 len)
{
  PutU16((u16)len);
  for (u32 i = 0; i < len; i++) PutU32((u32)state[i]);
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
    PutU32(g[i]->version);
    PutState(g[i]->state, g[i]->def->numSlots);
  }
}

static void LoadFeatures(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 name = GetU32(), version = GetU32();
    i32 state[MAX_STATE];
    u16 len = GetState(state);
    Card *def = FindCard('F', name);
    if (def) RestoreFeature(def, version, state, len);
  }
}

static void SaveEffects(void)
{
  u32 n = NumActiveEffects();
  PutU16((u16)n);
  for (u32 i = 0; i < n; i++) {
    Effect *e = ActiveEffectAt(i);
    PutU32(e->def->id);
    PutU32(e->version);
    PutState(e->state, e->def->numSlots);
  }
}

static void LoadEffects(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 name = GetU32(), version = GetU32();
    i32 state[MAX_STATE];
    u16 len = GetState(state);
    Card *def = FindCard('E', name);
    if (def) RestoreEffect(def, version, state, len);
  }
}

static void SaveItems(void)
{
  u32 n = NumItems();
  PutU16((u16)n);
  for (u32 i = 0; i < n; i++) {
    Item *it = ItemAt(i);
    u32 flags = ((u32)it->quantity << 16)
              | (it->equipped ? 1u : 0u) | (it->attuned ? 2u : 0u);
    PutU32(it->def->id);
    PutU32(flags);
    PutState(it->state, it->def->numSlots);
  }
}

static void LoadItems(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 name = GetU32(), flags = GetU32();
    i32 state[MAX_STATE];
    u16 len = GetState(state);
    Card *def = FindCard('I', name);
    if (def) RestoreItem(def, flags, state, len);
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
    PutU32(InUserPrepared(id) ? 1u : 0u);  // flags: the prepared bit
    PutU16(0);  // spells carry no state
  }
}

static void LoadSpells(void)
{
  u16 n = GetU16();
  for (u16 i = 0; i < n; i++) {
    u32 id = GetU32(), flags = GetU32();
    GetU16();  // stateLen (0 for spells)
    RestoreSpell(id, (flags & 1) != 0);
  }
}

bool HasSave(void)
{
  volatile const char *marker = saveMarker;  // keep the chip marker resident
  if (marker[0] != 'S') return false;
  return SAVE_DATA[0] == MAGIC0 && SAVE_DATA[1] == MAGIC1
      && SAVE_DATA[2] == MAGIC2 && SAVE_DATA[3] == SAVE_VERSION;
}

/*
The non-ROM (scanned) card definitions, compressed as one block (design.md
"Data Cards" — the ~28KB budget is figured on the compressed size): the
resident payload blocks concatenate as (u32 len, bytes) records, the lot is
LZSS'd, and boot decompresses and reloads each through the card loader
before instances rebuild. None until a scan or a restore populates the
arena, so a fresh or ROM-only game writes just a zero count.
*/
static void SaveCardDefs(void)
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
  for (u32 i = 0; i < compLen; i++) PutByte(comp[i]);
  Free(comp);
  Free(raw);
}

static void LoadCardDefs(void)
{
  u32 n = GetU32();
  if (n == 0) return;
  u32 rawLen = GetU32();
  u32 compLen = GetU32();

  u8 *comp = Alloc(compLen);
  for (u32 i = 0; i < compLen; i++) comp[i] = GetByte();
  u8 *raw = Uncompress(comp, Alloc(rawLen));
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

void SaveGame(void)
{
  pos = 0;
  PutByte(MAGIC0);
  PutByte(MAGIC1);
  PutByte(MAGIC2);
  PutByte(SAVE_VERSION);
  SaveCardDefs();
  SaveStatAdjustments();
  SaveFeatures();
  SaveEffects();
  SaveItems();
  SaveSpells();
}

bool LoadGame(void)
{
  if (!HasSave()) return false;  // absent or unknown version: fresh game
  pos = 4;    // past magic + version
  LoadCardDefs();
  LoadStatAdjustments();
  // features before spells: feature claims (Magic Initiate) feed the
  // prepared union, though it recomputes lazily either way
  LoadFeatures();
  LoadEffects();
  LoadItems();
  LoadSpells();
  return true;
}
