#include "card.h"
#include "calc.h"

/*
The resident card index over the in-place card format. See "support/card
format.md" for the byte layout and inc/card.h for the model.

There is no parser: a card's record is word-aligned by construction, so a
Card* is a pointer into the block (ROM, or a scanned payload's heap copy)
and the tables are cast in place. Loading a card means registering its
strings (map entries against the pool — no copies) and indexing it.
*/

static Card **cards;         // vec: every indexed card (across all blocks)
static HashMap cardIndex[4]; // per kind (see KindSlot): id -> (u32)Card*
static Card **kindCards[4];  // vecs per kind, in registration order
static u8 **blockPtrs;       // vec: resident non-ROM payload blocks,
static u32 *blockLens;       //      parallel; what the save persists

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

static void LoadRomCardSet(char *name);

/*
Crash diagnostics: name the card code that was running when an assert
fired. Eval records its entry code pointer (calc.c); this reverse-maps it
to "Card.attr" by finding the card whose attribute/hook code starts there
— an exact match, since Eval records a code START. A full scan, but it
runs only on the crash path (AssertFail), so it costs nothing in play.
*/
static char *CodeKeyName(u32 hash)
{
  static const char *keys[] = {
    "onadd", "onremove", "onequip", "onunequip", "onattune", "onunattune",
    "onunconcentrate", "onuse", "onedit",
    "viewdef", "onlevelup", "onshortrest", "onlongrest", "preroll", "postroll",
    "listattacks", "castoffers", "spellcast", "damage", "predamage", "preadd",
    "preparedspells", "setup", "levelupactions", "editactions",
    "shortrestactions", "longrestactions", "contains", "featoffers",
  };
  for (u32 i = 0; i < ArrayCount(keys); i++) {
    if (HashStr((char*)keys[i]) == hash) return (char*)keys[i];
  }
  return "?";
}

static char *ResolveCardCode(void)
{
  u8 *pc = CurrentEvalCode();
  if (!pc) return 0;
  static char buf[64];
  buf[0] = 0;  // static: a prior resolve's text would prepend via StrCat
  static u8 kinds[4] = {'F', 'E', 'S', 'I'};
  for (u32 ki = 0; ki < 4; ki++) {
    u32 count = NumCardsOfType(kinds[ki]);
    for (u32 i = 0; i < count; i++) {
      Card *c = CardOfTypeAt(kinds[ki], i);
      CardAttr *attrs = CardAttrs(c);
      for (u32 a = 0; a < c->numAttrs; a++) {
        if (attrs[a].vtype == 2 && (u8*)c + attrs[a].offset == pc) {
          char *end = buf + sizeof buf - 1;
          char *cur = StrAppend(buf, end, GetString(c->id));
          cur = StrAppend(cur, end, ".");
          StrAppend(cur, end, CodeKeyName(attrs[a].name));
          return buf;
        }
      }
      CardHook *hooks = CardHooks(c);
      for (u32 h = 0; h < c->numHooks; h++) {
        if ((u8*)c + hooks[h].codeOffset == pc) {
          char *end = buf + sizeof buf - 1;
          char *cur = StrAppend(buf, end, GetString(c->id));
          cur = StrAppend(cur, end, ".");
          StrAppend(cur, end, CodeKeyName(hooks[h].name));
          return buf;
        }
      }
    }
  }
  return 0;
}

void InitCards(void)
{
  for (u32 k = 0; k < 4; k++) InitHashMap(&cardIndex[k]);
  SetCrashContextFn(ResolveCardCode);  // name card code on an assert

  // the ROM card databases, one packed resource per kind folder
  static char *romSets[] = {"Spells", "Features", "Effects", "Items"};
  for (u32 i = 0; i < ArrayCount(romSets); i++) {
    if (HasResource(romSets[i])) LoadRomCardSet(romSets[i]);
  }
}

/*
Validating foreign payloads (scans, the save's card pool): everything the
loader and the interpreter will trust must hold, or the payload is refused
whole. ROM payloads come from the packer and aren't re-checked.
*/

// a NUL-terminated string starting at `off`, inside the card
static bool ValidText(Card *c, u32 off)
{
  if (off < sizeof(Card) || off >= c->length) return false;
  for (u8 *s = (u8*)c + off; s < (u8*)c + c->length; s++) {
    if (*s == 0) return true;
  }
  return false;
}

// statlang the interpreter can run without wandering off: every string
// closed, every bracket matched (brackets inside strings are text)
static bool ValidCode(Card *c, u32 off)
{
  if (!ValidText(c, off)) return false;
  i32 quotes = 0, lists = 0;
  for (char *s = (char*)c + off; *s; s++) {
    if (*s == '"') {
      s++;
      while (*s && *s != '"') s++;
      if (!*s) return false;
    } else if (*s == '[') {
      quotes++;
    } else if (*s == ']') {
      if (--quotes < 0) return false;
    } else if (*s == '{') {
      lists++;
    } else if (*s == '}') {
      if (--lists < 0) return false;
    }
  }
  return quotes == 0 && lists == 0;
}

static bool ValidCard(Card *c, u32 avail)
{
  if (c->length < sizeof(Card) || c->length > avail || c->length % 4) return false;
  if (c->type != 'F' && c->type != 'E' && c->type != 'S' && c->type != 'I') return false;
  u32 tables = sizeof(Card) + c->numAttrs * sizeof(CardAttr)
      + c->numHooks * sizeof(CardHook) + c->numSlots * sizeof(CardSlot);
  if (tables >= c->length) return false;
  if (!ValidText(c, tables)) return false;  // the title opens the pool
  CardAttr *attrs = CardAttrs(c);
  for (u32 i = 0; i < c->numAttrs; i++) {
    if (attrs[i].vtype > 2) return false;
    if (attrs[i].vtype == 1 && !ValidText(c, attrs[i].offset)) return false;
    if (attrs[i].vtype == 2 && !ValidCode(c, attrs[i].offset)) return false;
  }
  CardHook *hooks = CardHooks(c);
  for (u32 i = 0; i < c->numHooks; i++) {
    if (hooks[i].scope > SCOPE_PREPARED) return false;
    if (!ValidCode(c, hooks[i].codeOffset)) return false;
  }
  if (c->descOffset) {
    if (c->descOffset % 4 || (u32)c->descOffset + 4 > c->length) return false;
    u32 header = *(u32*)((u8*)c + c->descOffset);
    u32 type = (header >> 4) & 0xF;
    if (type != Uncompressed && type != LZSS) return false;
    if ((header >> 8) > 16 * 1024) return false;
    if (type == Uncompressed && (u32)c->descOffset + 4 + (header >> 8) > c->length) return false;
  }
  return true;
}

/*
Walk a payload's card records: u8 version, u8 count, u16 pad, then each
card at its length-advanced offset. The block must be 4-aligned and
resident. Returns a vec of Card*; caller frees the vec (never the cards —
they ARE the block). With `check`, a payload with any invalid card, or
the wrong version, yields no cards at all.
*/
#define PAYLOAD_VERSION 0

static Card **WalkPayload(u8 *block, u32 len, bool check)
{
  Card **list = 0;
  if (!block || len < 4) return list;
  if (check && block[0] != PAYLOAD_VERSION) return list;
  u32 count = block[1];
  u32 off = 4;
  for (u32 i = 0; i < count; i++) {
    if (off + sizeof(Card) > len) break;
    Card *c = (Card*)(block + off);
    if (check ? !ValidCard(c, len - off)
        : (c->length < sizeof(Card) || c->length > len - off)) {
      if (check) FreeVec(list), list = 0;
      break;
    }
    VecPush(list, c);
    off += c->length;
  }
  return list;
}

// intern the card's pool strings: the title and every string attribute.
// Map entries pointing into the block — no copies, so the block must
// outlive the session (it does: ROM, or a resident scan copy).
// intern every string literal in a code span. Card code is verbatim
// source, so this registers at LOAD exactly what opStr would intern at
// execution — closing the gap where a hash reaches GetString before its
// literal ever ran: a save-restored state slot, a label consumed outside
// the evaluation that pushed it, a conditionally-executed quote.
static void RegisterCodeStrings(char *code)
{
  for (char *s = code; *s; s++) {
    if (*s != '"') continue;
    char *start = ++s;
    while (*s && *s != '"') s++;
    if (!*s) return;
    InternString(start, (u32)(s - start));
  }
}

// `added`, when given, collects the hashes registered against the block
// (the code strings are copies, so they don't need tracking)
static void RegisterBlockString(char *s, u32 **added)
{
  if (RegisterString(s) && added) VecPush(*added, HashStr(s));
}

static void RegisterCardStrings(Card *c, u32 **added)
{
  RegisterBlockString(CardTitle(c), added);
  CardAttr *attrs = CardAttrs(c);
  for (u32 i = 0; i < c->numAttrs; i++) {
    if (attrs[i].vtype == 1) RegisterBlockString((char*)c + attrs[i].offset, added);
    if (attrs[i].vtype == 2) RegisterCodeStrings((char*)c + attrs[i].offset);
  }
  CardHook *hooks = CardHooks(c);
  for (u32 i = 0; i < c->numHooks; i++) {
    RegisterCodeStrings((char*)c + hooks[i].codeOffset);
  }
}

static void IndexCard(Card *c)
{
  VecPush(cards, c);
  u32 slot = KindSlot(c->type);
  HashMapSet(&cardIndex[slot], c->id, (u32)c);
  VecPush(kindCards[slot], c);
}

// register a ROM payload's cards: strings interned, every card indexed
static void RegisterPayload(u8 *block, u32 len)
{
  Card **parsed = WalkPayload(block, len, false);
  for (u32 i = 0; i < VecCount(parsed); i++) {
    RegisterCardStrings(parsed[i], 0);
    IndexCard(parsed[i]);
  }
  FreeVec(parsed);
}

/*
A foreign payload (from the save's card pool): validated, then a resident
copy whose new cards are indexed — code and descriptions serve in place
from it, and it is exactly what the save writes back out. Cards already
defined (in ROM, or by an earlier block) are skipped, and a block with no
new card isn't kept. Returns the primary's id, or 0 when nothing loaded.
*/
u32 LoadCardPayload(u8 *payload, u32 len)
{
  u8 *block = Alloc(len);  // Alloc 4-aligns it, which the format requires
  Copy(payload, block, len);
  Card **parsed = WalkPayload(block, len, true);
  bool any = false;
  for (u32 i = 0; i < VecCount(parsed); i++) {
    if (FindCard(parsed[i]->type, parsed[i]->id)) continue;
    RegisterCardStrings(parsed[i], 0);
    IndexCard(parsed[i]);
    any = true;
  }
  u32 primary = any ? parsed[0]->id : 0;
  FreeVec(parsed);
  if (any) {
    VecPush(blockPtrs, block);
    VecPush(blockLens, len);
  } else {
    Free(block);
  }
  return primary;
}

// a ROM card database: u32 payloadCount, then per payload a u32 byte length
// and the payload, zero-padded to 4-byte alignment (tools/rmake PackCards) —
// indexed in place, straight from the cartridge
static void LoadRomCardSet(char *name)
{
  u8 *data = GetResource(name);
  u32 count = *(u32*)data;
  u32 off = sizeof(u32);
  for (u32 i = 0; i < count; i++) {
    u32 len = *(u32*)(data + off);
    RegisterPayload(data + off + sizeof(u32), len);
    off += sizeof(u32) + Align(len, 4);
  }
}

Card *FindCard(u8 type, u32 id)
{
  u32 v;
  return HashMapFetch(&cardIndex[KindSlot(type)], id, &v) ? (Card*)v : nil;
}

static CardAttr *FindAttr(Card *c, u32 name, u8 vtype)
{
  CardAttr *attrs = CardAttrs(c);
  for (u32 i = 0; i < c->numAttrs; i++) {
    if (attrs[i].name == name && attrs[i].vtype == vtype) return &attrs[i];
  }
  return nil;
}

i32 CardInt(Card *c, u32 name, i32 fallback)
{
  CardAttr *a = FindAttr(c, name, 0);
  return a ? a->value : fallback;
}

u32 CardStringHash(Card *c, u32 name)
{
  CardAttr *a = FindAttr(c, name, 1);
  return a ? (u32)a->value : 0;
}

char *CardCode(Card *c, u32 name)
{
  CardAttr *a = FindAttr(c, name, 2);
  return a ? (char*)c + a->offset : nil;
}

u32 NumCardsOfType(u8 type) { return VecCount(kindCards[KindSlot(type)]); }

Card *CardOfTypeAt(u8 type, u32 n)
{
  Assert(n < VecCount(kindCards[KindSlot(type)]));
  return kindCards[KindSlot(type)][n];
}

char *CardDescription(Card *c)
{
  if (c->descOffset == 0) return nil;
  u8 *desc = (u8*)c + c->descOffset;
  // always a fresh heap copy, even for an uncompressed block: an in-place
  // pointer would be block-interior, and the caller's fetch-show-free
  // contract Frees what we return
  u32 size = (*(u32*)desc) >> 8;  // the format 4-aligns the header
  char *text = Uncompress(desc, Alloc(size + 1));
  text[size] = 0;  // the packer includes a NUL, but a foreign (scanned)
                   // payload may not — terminate unconditionally
  return text;
}

u32 NumCardBlocks(void) { return VecCount(blockPtrs); }
u8 *CardBlockBytes(u32 n, u32 *len) { *len = blockLens[n]; return blockPtrs[n]; }

/*
Scan previews (design.md "Data Cards"): a scanned payload arrives wrapped
as a v0 resource data block (res archive.md; written by tools/write-card)
— unwrapped here into a resident copy, then walked for display before the
player commits anything. The copy is resident from the moment cards
parse — previewing interns the card's strings against it, and the intern
map has no removal — so a discarded scan strands its ~1-3KB block
(bounded by taps per session, gone at power-off); a payload that yields
no cards interns nothing and is reclaimed at once. Committing indexes
the cards that aren't already defined (a re-scan of a ROM card defines
nothing) and, when any were new, adds the block to the save's non-ROM
list; discarding just frees the card list.
*/

// cap on a wrapped payload's claimed uncompressed size — the field is
// foreign input; generous over the worst LZSS ratio of a Classic-4K tag
#define SCAN_BLOCK_MAX (16 * 1024)

CardPreview PreviewCardPayload(u8 *payload, u32 len)
{
  CardPreview p = {0};
  if (len < sizeof(u32)) return p;
  u32 size = (*(u32*)payload) >> 8;  // payload is 4-aligned (reader.c buf)
  if (size < 4 || size > SCAN_BLOCK_MAX) return p;
  u32 type = ((*(u32*)payload) >> 4) & 0xF;
  if (type != Uncompressed && type != LZSS) return p;
  if (type == Uncompressed && size + 4 > len) return p;
  p.block = Alloc(size + 16);  // slack for a stream that overruns its size
  Uncompress(payload, p.block);
  p.len = size;
  p.cards = WalkPayload(p.block, size, true);
  if (VecCount(p.cards) == 0) {
    Free(p.block);
    p.block = 0;
    p.len = 0;
    return p;
  }
  for (u32 i = 0; i < VecCount(p.cards); i++) {
    RegisterCardStrings(p.cards[i], &p.strings);  // the detail shows by GetString
  }
  return p;
}

void DiscardPreview(CardPreview *p)
{
  for (u32 i = 0; i < VecCount(p->strings); i++) UnregisterString(p->strings[i]);
  FreeVec(p->strings);
  p->strings = 0;
  FreeVec(p->cards);
  p->cards = 0;
  if (p->block) Free(p->block);
  p->block = 0;
}

void CommitPreview(CardPreview *p)
{
  bool any = false;
  for (u32 i = 0; i < VecCount(p->cards); i++) {
    Card *c = p->cards[i];
    if (FindCard(c->type, c->id)) continue;  // already defined: ROM or a
                                             // prior scan
    IndexCard(c);
    any = true;
  }
  if (!any) {  // nothing new: the block has no reason to stay
    DiscardPreview(p);
    return;
  }
  VecPush(blockPtrs, p->block);
  VecPush(blockLens, p->len);
  FreeVec(p->strings);
  p->strings = 0;
  FreeVec(p->cards);
  p->cards = 0;
}

/*
Round-trip a hand-built payload through the loader and assert the walk.
Authoring the encoder against the format spec catches a layout mistake by
symmetry even without running it; call from boot on an emulator to
exercise it live.
*/
static u8 stW32(u8 *p, u32 v)
{
  p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
  return 4;
}

static u8 stW16(u8 *p, u32 v)
{
  p[0] = v; p[1] = v >> 8;
  return 2;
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
  static u8 buf[160] __attribute__((aligned(4)));  // the format's block
                                                   // precondition
  u32 i = 0;
  buf[i++] = 0;   // version
  buf[i++] = 1;   // card count
  buf[i++] = 0; buf[i++] = 0;  // pad

  u32 cardAt = i;
  // header: length (backpatched), id, type/flags/counts, descOffset
  i += 4;
  i += stW32(buf + i, HashStr("Testcard"));
  buf[i++] = 'F';
  buf[i++] = 0;   // flags
  buf[i++] = 2;   // attrs: level, school
  buf[i++] = 1;   // hooks: shortrestactions
  buf[i++] = 1;   // slots: charges
  buf[i++] = 0;   // pad
  u32 descOffAt = i;
  i += 2;         // descOffset (0: no description)

  u32 attrsAt = i;
  i += 2*12 + 1*8 + 1*8;  // tables; filled below
  u32 poolAt = i;
  u32 titleOff = i - cardAt;
  i += stStr(buf + i, "Testcard");
  u32 schoolOff = i - cardAt;
  i += stStr(buf + i, "Divination");
  u32 codeOff = i - cardAt;
  i += stStr(buf + i, "0");
  while ((i - cardAt) % 4) buf[i++] = 0;
  (void)poolAt; (void)titleOff;

  u32 a = attrsAt;
  // int level = 3
  a += stW32(buf + a, HashStr("level"));
  a += stW32(buf + a, 3);
  a += stW16(buf + a, 0);
  buf[a++] = 0; buf[a++] = 0;
  // string school = "Divination"
  a += stW32(buf + a, HashStr("school"));
  a += stW32(buf + a, HashStr("Divination"));
  a += stW16(buf + a, schoolOff);
  buf[a++] = 1; buf[a++] = 0;
  // hook shortrestactions, assigned scope
  a += stW32(buf + a, HashStr("shortrestactions"));
  a += stW16(buf + a, codeOff);
  buf[a++] = SCOPE_ASSIGNED; buf[a++] = 0;
  // state { charges: 7 }
  a += stW32(buf + a, HashStr("charges"));
  a += stW32(buf + a, 7);
  Assert(a == poolAt);

  stW16(buf + descOffAt, 0);
  stW32(buf + cardAt, i - cardAt);  // length

  u32 before = NumCardBlocks();
  u32 primary = LoadCardPayload(buf, i);
  Assert(primary == HashStr("Testcard"));
  Assert(NumCardBlocks() == before + 1);

  Card *c = FindCard('F', HashStr("Testcard"));
  Assert(c && c->type == 'F');
  Assert(!CardCompanion(c));
  Assert(StrEq(CardTitle(c), "Testcard"));
  Assert(CardInt(c, HashStr("level"), -1) == 3);
  Assert(CardStringHash(c, HashStr("school")) == HashStr("Divination"));
  Assert(c->numHooks == 1);
  Assert(CardHooks(c)[0].name == HashStr("shortrestactions"));
  Assert(CardHooks(c)[0].scope == SCOPE_ASSIGNED);
  Assert(StrEq(CardHookCode(c, 0), "0"));
  Assert(c->numSlots == 1);
  Assert(CardSlots(c)[0].name == HashStr("charges"));
  Assert(CardSlots(c)[0].value == 7);
  Assert(CardDescription(c) == nil);
}
