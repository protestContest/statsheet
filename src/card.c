#include "card.h"

/*
The resident card arena and the card-format v0 loader. See "support/card
format.md" for the byte layout and inc/card.h for the model.

Multibyte fields in a payload sit at unaligned offsets (a 4-byte name hash
right after a 1-byte type), and unaligned word loads fault on ARM, so every
integer is assembled a byte at a time through the Rd reader below.
*/

static Card **cards;         // vec: every resident card (across all blocks)
static HashMap cardIndex[4]; // per kind (see KindSlot): id -> (u32)Card*
static Card **kindCards[4];  // vecs per kind, in registration order
static u8 **blockPtrs;       // vec: resident payload blocks, parallel to
static u32 *blockLens;       //      blockLens; what the save persists

// the four card kinds get separate index slots so a same-named spell and
// effect don't collide
static u32 KindSlot(u8 type)
{
  switch (type) {
  case 'F': return 0;
  case 'E': return 1;
  case 'S': return 2;
  case 'I': return 3;
  }
  return 0;
}

// scope-name hashes, resolved once, to map a hook entry's scope hash to SCOPE_*
static u32 hAssigned, hEquipped, hAttuned, hPrepared;

static void LoadRomCardSet(char *name);

void InitCards(void)
{
  for (u32 k = 0; k < 4; k++) InitHashMap(&cardIndex[k]);
  hAssigned = HashStr("assigned");
  hEquipped = HashStr("equipped");
  hAttuned  = HashStr("attuned");
  hPrepared = HashStr("prepared");

  // the ROM card databases, one packed resource per kind folder, present as
  // each kind migrates onto the card format
  static char *romSets[] = {"Spells", "Features", "Effects", "Items"};
  for (u32 i = 0; i < ArrayCount(romSets); i++) {
    if (HasResource(romSets[i])) LoadRomCardSet(romSets[i]);
  }
}

static u8 ScopeOf(u32 hash)
{
  if (hash == hEquipped) return SCOPE_EQUIPPED;
  if (hash == hAttuned)  return SCOPE_ATTUNED;
  if (hash == hPrepared) return SCOPE_PREPARED;
  return SCOPE_ASSIGNED;  // "assigned" and anything unrecognized
}

// a bounded little-endian byte cursor over the resident block
typedef struct { u8 *p, *end; } Rd;
static u8  R8 (Rd *r) { return r->p < r->end ? *r->p++ : 0; }
static u32 R24(Rd *r) { u32 a=R8(r),b=R8(r),c=R8(r); return a|(b<<8)|(c<<16); }
static u32 R32(Rd *r) { u32 a=R8(r),b=R8(r),c=R8(r),d=R8(r);
                        return a|(b<<8)|(c<<16)|(d<<24); }
// a NUL-terminated string in place: returns the resident pointer, advances past NUL
static char *RStr(Rd *r)
{
  char *s = (char*)r->p;
  while (r->p < r->end && *r->p) r->p++;
  if (r->p < r->end) r->p++;  // step over the terminator
  return s;
}

// parse one card starting at block[*cursor]; append it and advance the cursor
static Card *ParseCard(u8 *block, u32 blockLen, u32 *cursor)
{
  u32 cardStart = *cursor;
  Rd r = { block + cardStart, block + blockLen };
  u32 len = R24(&r);                       // total card bytes, including len
  u32 cardEnd = cardStart + len;
  if (cardEnd > blockLen) cardEnd = blockLen;
  r.end = block + cardEnd;                  // bound the reader to this card

  Card *c = Alloc(sizeof(Card));
  c->type = R8(&r);
  char *title = RStr(&r);
  c->id = HashStr(title);
  RegisterString(title);                    // GetString(id) is the display name
  c->attrs = 0; c->hooks = 0; c->slots = 0; c->desc = 0;

  u32 attrCount = R8(&r);
  // pre-size: the count is known, and growing three vecs per card by
  // doubling was a measurable slice of boot across the whole ROM set
  VecMakeRoom(c->attrs, attrCount);
  VecMakeRoom(c->hooks, attrCount);
  for (u32 a = 0; a < attrCount; a++) {
    u8 vt = R8(&r);
    u32 name = R32(&r);
    if (vt == 0) {
      CardAttr at = { name, 0, (i32)R32(&r), 0 };
      VecPush(c->attrs, at);
    } else if (vt == 1) {
      char *s = RStr(&r);
      RegisterString(s);                    // interned; referenced by hash after
      CardAttr at = { name, 1, (i32)HashStr(s), 0 };
      VecPush(c->attrs, at);
    } else if (vt == 2) {
      CardAttr at = { name, 2, 0, RStr(&r) };
      VecPush(c->attrs, at);
    } else if (vt == 3) {
      u32 scope = R32(&r);
      CardHook h = { name, ScopeOf(scope), RStr(&r) };
      VecPush(c->hooks, h);
    } else if (vt == 4) {
      u32 n = R8(&r);
      for (u32 s = 0; s < n; s++) {
        CardSlot sl = { R32(&r), (i32)R32(&r) };
        VecPush(c->slots, sl);
      }
    } else {
      break;  // unknown value type: its length is unknown, so stop (v0: n/a)
    }
  }
  c->numAttrs = VecCount(c->attrs);
  c->numHooks = VecCount(c->hooks);
  c->numSlots = VecCount(c->slots);

  // the description follows, 4-byte aligned so its resource header is aligned;
  // a zero header (or no room) means no description
  u32 off = ((u32)(r.p - block) + 3) & ~3u;
  if (off + 4 <= cardEnd) {
    u32 hdr = block[off] | (block[off+1]<<8) | (block[off+2]<<16) | (block[off+3]<<24);
    if (hdr != 0) c->desc = block + off;
  }

  *cursor = cardEnd;
  return c;
}

// parse every card in a resident payload into descriptors, without
// indexing — the shared parse for registration and scan previews
static Card **ParseCards(u8 *block, u32 len)  // vec; caller owns
{
  Rd r = { block, block + len };
  R8(&r);                    // version (v0)
  u32 count = R8(&r);
  u32 cursor = 2;            // past version + count
  Card **parsed = 0;
  VecMakeRoom(parsed, 1);
  for (u32 i = 0; i < count && cursor < len; i++) {
    Card *c = ParseCard(block, len, &cursor);
    c->companion = i > 0;  // card 0 is the payload's primary
    VecPush(parsed, c);
  }
  return parsed;
}

static void IndexCard(Card *c)
{
  VecPush(cards, c);
  u32 slot = KindSlot(c->type);
  HashMapSet(&cardIndex[slot], c->id, (u32)c);
  VecPush(kindCards[slot], c);
}

static void FreeCardDesc(Card *c)
{
  FreeVec(c->attrs);
  FreeVec(c->hooks);
  FreeVec(c->slots);
  Free(c);
}

// parse a resident payload and index its cards; block must stay resident
// (a ROM database block, or an arena copy the caller owns)
static u32 RegisterPayload(u8 *block, u32 len)
{
  Card **parsed = ParseCards(block, len);
  u32 primary = VecCount(parsed) ? parsed[0]->id : 0;
  for (u32 i = 0; i < VecCount(parsed); i++) IndexCard(parsed[i]);
  FreeVec(parsed);
  return primary;
}

u32 LoadCardPayload(u8 *payload, u32 len)
{
  // a resident copy: code and description run/serve in place from it, and it
  // is exactly what the save writes back out (ROM blocks skip this — they're
  // already resident and never saved)
  u8 *block = Alloc(len);
  Copy(payload, block, len);
  VecPush(blockPtrs, block);
  VecPush(blockLens, len);
  return RegisterPayload(block, len);
}

// a ROM card database: u32 payloadCount, then per payload a u32 byte length
// and the payload, zero-padded to 4-byte alignment (tools/rmake PackCards) —
// registered in place, straight from the cartridge
static void LoadRomCardSet(char *name)
{
  u8 *data = GetResource(name);
  Rd r = { data, data + ResourceSize(name) };
  u32 count = R32(&r);
  u32 off = sizeof(u32);
  for (u32 i = 0; i < count; i++) {
    r.p = data + off;
    u32 len = R32(&r);
    RegisterPayload(data + off + sizeof(u32), len);
    off += sizeof(u32) + Align(len, 4);
  }
}

Card *FindCard(u8 type, u32 id)
{
  u32 v;
  return HashMapFetch(&cardIndex[KindSlot(type)], id, &v) ? (Card*)v : nil;
}

static CardAttr *FindAttr(Card *c, u32 name, u8 type)
{
  for (u32 i = 0; i < c->numAttrs; i++) {
    if (c->attrs[i].name == name && c->attrs[i].type == type) return &c->attrs[i];
  }
  return nil;
}

i32 CardInt(Card *c, u32 name, i32 fallback)
{
  CardAttr *a = FindAttr(c, name, 0);
  return a ? a->num : fallback;
}

u32 CardStringHash(Card *c, u32 name)
{
  CardAttr *a = FindAttr(c, name, 1);
  return a ? (u32)a->num : 0;
}

char *CardCode(Card *c, u32 name)
{
  CardAttr *a = FindAttr(c, name, 2);
  return a ? a->code : nil;
}

u32 NumCardsOfType(u8 type) { return VecCount(kindCards[KindSlot(type)]); }

Card *CardOfTypeAt(u8 type, u32 n)
{
  Assert(n < VecCount(kindCards[KindSlot(type)]));
  return kindCards[KindSlot(type)][n];
}

char *CardDescription(Card *c)
{
  if (!c->desc) return nil;
  // always a fresh heap copy, even for an uncompressed block: an in-place
  // pointer into an arena block would be heap-interior, and the caller's
  // fetch-show-free contract Frees what we return
  u32 size = (*(u32*)c->desc) >> 8;  // the format 4-aligns the header
  char *text = Uncompress(c->desc, Alloc(size + 1));
  text[size] = 0;  // the packer includes a NUL, but a foreign (scanned)
                   // payload may not — terminate unconditionally
  return text;
}

u32 NumCardBlocks(void) { return VecCount(blockPtrs); }
u8 *CardBlockBytes(u32 n, u32 *len) { *len = blockLens[n]; return blockPtrs[n]; }

/*
Scan previews (design.md "Data Cards"): a scanned payload is parsed for
display before the player commits anything. The copy is resident from the
moment it parses — parsing interns the card's strings against it, and the
intern map has no removal — so a discarded scan strands its ~1-3KB block
(bounded by taps per session, gone at power-off). Committing indexes the
cards that aren't already defined (a re-scan of a ROM card defines
nothing) and, when any were new, adds the block to the save's non-ROM
list; discarding just frees the descriptors.
*/
CardPreview PreviewCardPayload(u8 *payload, u32 len)
{
  CardPreview p;
  p.block = Alloc(len);
  Copy(payload, p.block, len);
  p.len = len;
  p.cards = ParseCards(p.block, len);
  return p;
}

void CommitPreview(CardPreview *p)
{
  bool any = false;
  for (u32 i = 0; i < VecCount(p->cards); i++) {
    Card *c = p->cards[i];
    if (FindCard(c->type, c->id)) {  // already defined: ROM or a prior scan
      FreeCardDesc(c);
      continue;
    }
    IndexCard(c);
    any = true;
  }
  if (any) {
    VecPush(blockPtrs, p->block);
    VecPush(blockLens, p->len);
  }
  FreeVec(p->cards);
  p->cards = 0;
}

void DiscardPreview(CardPreview *p)
{
  for (u32 i = 0; i < VecCount(p->cards); i++) FreeCardDesc(p->cards[i]);
  FreeVec(p->cards);
  p->cards = 0;
  // p->block stays resident: parsing interned strings against it
}

/*
Round-trip a hand-built payload: an encoder that mirrors the format spec, then
the loader, then asserts the parse. Authoring both halves against the same spec
catches a layout mistake by symmetry even without running it; call from boot on
an emulator to exercise it live.
*/
static u8 stW32(u8 *p, u32 v)
{
  p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
  return 4;
}

static u32 stStr(u8 *p, char *s)  // copy s and its NUL; return bytes written
{
  u32 n = 0;
  while (*s) p[n++] = *s++;
  p[n++] = 0;
  return n;
}

void CardSelfTest(void)
{
  u8 buf[128];
  u32 i = 0;
  buf[i++] = 0;   // version
  buf[i++] = 1;   // card count

  u32 lenAt = i;  // 3-byte card length, backpatched
  i += 3;
  u32 bodyStart = lenAt;   // length counts from here
  buf[i++] = 'F';
  i += stStr(buf + i, "Testcard");

  buf[i++] = 4;   // attribute count
  // int level = 3
  buf[i++] = 0; i += stW32(buf + i, HashStr("level")); i += stW32(buf + i, 3);
  // string school = "Divination"
  buf[i++] = 1; i += stW32(buf + i, HashStr("school"));
  i += stStr(buf + i, "Divination");
  // hook shortrest, assigned scope, trivial code
  buf[i++] = 3; i += stW32(buf + i, HashStr("shortrest"));
  i += stW32(buf + i, HashStr("assigned"));
  i += stStr(buf + i, "0");
  // state { charges: 7 }
  buf[i++] = 4; i += stW32(buf + i, HashStr("state"));
  buf[i++] = 1; i += stW32(buf + i, HashStr("charges")); i += stW32(buf + i, 7);

  u32 len = i - bodyStart;
  buf[lenAt] = len; buf[lenAt+1] = len >> 8; buf[lenAt+2] = len >> 16;

  u32 before = NumCardBlocks();
  u32 primary = LoadCardPayload(buf, i);
  Assert(primary == HashStr("Testcard"));
  Assert(NumCardBlocks() == before + 1);

  Card *c = FindCard('F', HashStr("Testcard"));
  Assert(c && c->type == 'F');
  Assert(CardInt(c, HashStr("level"), -1) == 3);
  Assert(CardStringHash(c, HashStr("school")) == HashStr("Divination"));
  Assert(c->numHooks == 1);
  Assert(c->hooks[0].name == HashStr("shortrest"));
  Assert(c->hooks[0].scope == SCOPE_ASSIGNED);
  Assert(c->numSlots == 1);
  Assert(c->slots[0].name == HashStr("charges") && c->slots[0].value == 7);
  Assert(c->desc == nil);  // no description block in this payload
}
