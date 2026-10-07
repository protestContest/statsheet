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
The key vocabularies (inc/cardkeys.h): a record stores a key's number; the
engine reads attributes and fires hooks by the name's hash, so the loader
maps one to the other.
*/
#define ATTR_NAME(n, name, type) [n] = name,
#define HOOK_NAME(n, name) [n] = name,
static const char *attrNames[256] = { CARD_ATTRS(ATTR_NAME) };
static const char *hookNames[256] = { CARD_HOOKS(HOOK_NAME) };
static u32 attrHashes[256], hookHashes[256];

static void HashKeyNames(void)
{
  for (u32 i = 0; i < 256; i++) {
    attrHashes[i] = attrNames[i] ? HashStr((char*)attrNames[i]) : 0;
    hookHashes[i] = hookNames[i] ? HashStr((char*)hookNames[i]) : 0;
  }
}

u32 CardHookId(Card *c, u32 n) { return hookHashes[CardHooks(c)[n].hook]; }

/*
The symbol table: the ROM resource "Symbols" — u32 count, then 8 bytes per
entry (u8 kind, u8 pad, u16 text offset, u32 hash), then the texts. Its
strings are registered at boot, so packed code and cards can name them by
reference without carrying the text.
*/
typedef struct {
  u8 kind;
  u8 pad;
  u16 text;
  u32 hash;
} SymbolEntry;

static u32 numSymbols = 0;
static SymbolEntry *symbolEntries = 0;

static void InitSymbols(void)
{
  if (!HasResource("Symbols")) return;
  u8 *data = GetResource("Symbols");
  numSymbols = *(u32*)data;
  symbolEntries = (SymbolEntry*)(data + 4);
  char *texts = (char*)(symbolEntries + numSymbols);
  for (u32 i = 0; i < numSymbols; i++) {
    // strings, and stat names too: a stat named only in card code still
    // reads by name (a save's stats, the stat page)
    if (symbolEntries[i].kind != SYMBOL_TRAP) RegisterString(texts + symbolEntries[i].text);
  }
}

bool SymbolAt(u32 n, u8 *kind, u32 *hash)
{
  if (n >= numSymbols) return false;
  *kind = symbolEntries[n].kind;
  *hash = symbolEntries[n].hash;
  return true;
}

/*
Crash diagnostics: name the card code that was running when an assert
fired. Eval records its entry code pointer (calc.c); this reverse-maps it
to "Card.attr" by finding the card whose attribute/hook code starts there
— an exact match, since Eval records a code START. A full scan, but it
runs only on the crash path (AssertFail), so it costs nothing in play.
*/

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
        if (attrs[a].vtype == VALUE_CODE && (u8*)c + attrs[a].offset == pc) {
          char *end = buf + sizeof buf - 1;
          char *cur = StrAppend(buf, end, GetString(c->id));
          cur = StrAppend(cur, end, ".");
          StrAppend(cur, end, attrNames[attrs[a].key] ? (char*)attrNames[attrs[a].key] : "?");
          return buf;
        }
      }
      CardHook *hooks = CardHooks(c);
      for (u32 h = 0; h < c->numHooks; h++) {
        if ((u8*)c + hooks[h].codeOffset == pc) {
          char *end = buf + sizeof buf - 1;
          char *cur = StrAppend(buf, end, GetString(c->id));
          cur = StrAppend(cur, end, ".");
          StrAppend(cur, end, hookNames[hooks[h].hook] ? (char*)hookNames[hooks[h].hook] : "?");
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
  HashKeyNames();
  InitSymbols();

  // the ROM card databases, one packed resource per kind folder
  static char *romSets[] = {"Spells", "Features", "Effects", "Items"};
  for (u32 i = 0; i < ArrayCount(romSets); i++) {
    if (HasResource(romSets[i])) LoadRomCardSet(romSets[i]);
  }
#ifdef __GBA__
  LoadSideloadBlock(SideloadBlock());
#endif
}

/*
Validating foreign payloads (scans, the save's card pool): everything the
loader and the interpreter will trust must hold, or the payload is refused
whole. ROM payloads come from the packer and aren't re-checked.
*/

// a NUL-terminated string starting at `off`, inside the card
static bool ValidText(Card *c, u32 off)
{
  // (off is a u16 field everywhere it comes from)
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
    } else if (*s == '\'') {
      if (!s[1] || !s[2]) return false;  // a reference is "'" plus two
      s += 2;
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
    if (!attrNames[attrs[i].key]) return false;
    switch (attrs[i].vtype) {
    case VALUE_INT: break;
    case VALUE_STRING:
      // offset 0: a string the symbol table holds
      if (attrs[i].offset && !ValidText(c, attrs[i].offset)) return false;
      break;
    case VALUE_CODE: if (!ValidCode(c, attrs[i].offset)) return false; break;
    case VALUE_TEXT: if (!ValidText(c, attrs[i].offset)) return false; break;
    case VALUE_LIST:
      // n elements, 4-aligned, inside the record (the texts after them are
      // checked as they're registered)
      if (attrs[i].value == 0) { if (attrs[i].offset) return false; break; }
      if (attrs[i].offset < sizeof(Card) || attrs[i].offset % 4) return false;
      if ((u32)attrs[i].value > 255) return false;
      if ((u32)attrs[i].offset + 4 * (u32)attrs[i].value > c->length) return false;
      break;
    default: return false;
    }
  }
  CardHook *hooks = CardHooks(c);
  for (u32 i = 0; i < c->numHooks; i++) {
    if (!hookNames[hooks[i].hook]) return false;
    if (hooks[i].scope > SCOPE_PREPARED) return false;
    if (!ValidCode(c, hooks[i].codeOffset)) return false;
  }
  CardSlot *slots = CardSlots(c);
  for (u32 i = 0; i < c->numSlots; i++) {
    CardSlot *s = &slots[i];
    switch (s->vtype) {
    case VALUE_INT: if (s->offset) return false; break;
    case VALUE_STRING:
      if (s->offset && !ValidText(c, s->offset)) return false;
      break;
    case VALUE_LIST:
      if (s->value == 0) { if (s->offset) return false; break; }
      if ((u32)s->value > 255 || s->offset < sizeof(Card) || s->offset % 4) return false;
      if ((u32)s->offset + 4 * (u32)s->value > c->length) return false;
      break;
    case VALUE_POOL:
      if (s->reset > POOL_NEVER || !ValidCode(c, s->offset)) return false;
      if (s->value && ((u32)s->value > 0xFFFF || !ValidCode(c, (u32)s->value))) return false;
      break;
    default: return false;
    }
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
#define PAYLOAD_VERSION 1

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
// outlive the session (it does: ROM, or a resident scan copy). A string
// literal in code is interned when it runs (opStr), not at load: copying
// every literal of the full card set would take most of the heap, and a
// hash only exists once its literal has run (a save keeps the texts its
// state needs).

// `added`, when given, collects the hashes registered against the block
// (the code strings are copies, so they don't need tracking)
static void RegisterBlockString(char *s, u32 **added)
{
  if (RegisterString(s) && added) VecPush(*added, HashStr(s));
}

// after a list's elements: the texts of the strings the table lacks, in
// element order; a text belongs to the element whose hash it has
static void RegisterListStrings(Card *c, u32 offset, u32 n, u32 **added)
{
  if (!n) return;
  i32 *elems = (i32*)((u8*)c + offset);
  u32 next = offset + 4 * n;
  for (u32 e = 0; e < n && next < c->length; e++) {
    char *text = (char*)c + next;
    if (!ValidText(c, next) || HashStr(text) != (u32)elems[e]) continue;
    RegisterBlockString(text, added);
    next += StrLen(text) + 1;
  }
}

static void RegisterCardStrings(Card *c, u32 **added)
{
  RegisterBlockString(CardTitle(c), added);
  CardAttr *attrs = CardAttrs(c);
  for (u32 i = 0; i < c->numAttrs; i++) {
    if (attrs[i].vtype == VALUE_STRING && attrs[i].offset) {
      RegisterBlockString((char*)c + attrs[i].offset, added);
    }
    if (attrs[i].vtype == VALUE_LIST) {
      RegisterListStrings(c, attrs[i].offset, (u32)attrs[i].value, added);
    }
  }
  CardSlot *slots = CardSlots(c);
  for (u32 i = 0; i < c->numSlots; i++) {
    CardSlot *s = &slots[i];
    if (s->vtype == VALUE_STRING && s->offset) RegisterBlockString((char*)c + s->offset, added);
    if (s->vtype == VALUE_LIST) RegisterListStrings(c, s->offset, (u32)s->value, added);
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

/*
Sideloaded cards (card format.md "Sideloading"): Statpack's Test in mGBA
appends a block to a copy of the ROM, at the end of the image romfix pads
to a power of two. Its cards are scans checked as usual, defined after the
ROM's: one with the kind and name of a ROM card replaces it in place. The
block stays resident and never joins the save's card pool.
*/
#define SIDELOAD_VERSION 1

// cap on a wrapped payload's claimed uncompressed size — the field is
// foreign input; generous over the worst LZSS ratio of a Classic-4K tag
#define SCAN_BLOCK_MAX (16 * 1024)

#ifdef __GBA__
extern u8 __ROM_END__[];

// where the block would start: the padded image's end, 1 MB at least
u8 *SideloadBlock(void)
{
  u32 used = (u32)__ROM_END__ - 0x08000000;
  u32 size = 1 << 20;
  while (size < used) size <<= 1;
  return size < (32 << 20) ? (u8*)(0x08000000 + size) : nil;
}
#endif

static void DefineOver(Card *c)
{
  Card *old = FindCard(c->type, c->id);
  if (!old) { IndexCard(c); return; }
  u32 slot = KindSlot(c->type);
  HashMapSet(&cardIndex[slot], c->id, (u32)c);
  for (u32 i = 0; i < VecCount(kindCards[slot]); i++) {
    if (kindCards[slot][i] == old) kindCards[slot][i] = c;
  }
  for (u32 i = 0; i < VecCount(cards); i++) {
    if (cards[i] == old) cards[i] = c;
  }
}

void LoadSideloadBlock(u8 *block)
{
  static char magic[] = "SPSIDELD";
  if (!block) return;
  for (u32 i = 0; i < 8; i++) if (block[i] != (u8)magic[i]) return;
  if (*(u32*)(block + 8) != SIDELOAD_VERSION) return;
  u32 count = *(u32*)(block + 12);
  u32 off = 16;
  for (u32 n = 0; n < count && n < 256; n++) {
    u32 len = *(u32*)(block + off);
    off += 4;
    if (len > SCAN_BLOCK_MAX + 4) return;
    CardPreview p = PreviewCardPayload(block + off, len);
    for (u32 i = 0; i < VecCount(p.cards); i++) DefineOver(p.cards[i]);
    FreeVec(p.cards);
    FreeVec(p.strings);
    off += Align(len, 4);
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
    if (attrHashes[attrs[i].key] == name && attrs[i].vtype == vtype) return &attrs[i];
  }
  return nil;
}

i32 CardInt(Card *c, u32 name, i32 fallback)
{
  CardAttr *a = FindAttr(c, name, VALUE_INT);
  return a ? a->value : fallback;
}

u32 CardStringHash(Card *c, u32 name)
{
  CardAttr *a = FindAttr(c, name, VALUE_STRING);
  return a ? (u32)a->value : 0;
}

i32 *CardList(Card *c, u32 name, u32 *n)
{
  CardAttr *a = FindAttr(c, name, VALUE_LIST);
  *n = a ? (u32)a->value : 0;
  return a && a->value ? (i32*)((u8*)c + a->offset) : nil;
}

// code, or text the engine parses (contains)
char *CardCode(Card *c, u32 name)
{
  CardAttr *a = FindAttr(c, name, VALUE_CODE);
  if (!a) a = FindAttr(c, name, VALUE_TEXT);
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
  buf[i++] = PAYLOAD_VERSION;
  buf[i++] = 1;   // card count
  buf[i++] = 0; buf[i++] = 0;  // pad

  u32 cardAt = i;
  // header: length (backpatched), id, type/flags/counts, descOffset
  i += 4;
  i += stW32(buf + i, HashStr("Testcard"));
  buf[i++] = 'F';
  buf[i++] = 0;   // flags
  buf[i++] = 2;   // attrs: level, school
  buf[i++] = 1;   // hooks: shortrest.end
  buf[i++] = 1;   // slots: charges
  buf[i++] = 0;   // pad
  u32 descOffAt = i;
  i += 2;         // descOffset (0: no description)

  u32 attrsAt = i;
  i += 2*sizeof(CardAttr) + 1*sizeof(CardHook) + 1*sizeof(CardSlot);
  u32 poolAt = i;
  i += stStr(buf + i, "Testcard");
  u32 schoolOff = i - cardAt;
  i += stStr(buf + i, "Testschool");
  u32 codeOff = i - cardAt;
  i += stStr(buf + i, "0");
  while ((i - cardAt) % 4) buf[i++] = 0;

  u32 a = attrsAt;
  // int level = 3
  buf[a++] = 16; buf[a++] = VALUE_INT;
  a += stW16(buf + a, 0);
  a += stW32(buf + a, 3);
  // string school = "Testschool", its text in the pool
  buf[a++] = 19; buf[a++] = VALUE_STRING;
  a += stW16(buf + a, schoolOff);
  a += stW32(buf + a, HashStr("Testschool"));
  // hook shortrest.end (27), assigned scope
  buf[a++] = 27; buf[a++] = SCOPE_ASSIGNED;
  a += stW16(buf + a, codeOff);
  // state { charges: 7 }
  a += stW32(buf + a, HashStr("charges"));
  a += stW32(buf + a, 7);
  a += stW16(buf + a, 0);
  buf[a++] = VALUE_INT; buf[a++] = 0;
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
  Assert(CardStringHash(c, HashStr("school")) == HashStr("Testschool"));
  Assert(StrEq(GetString(HashStr("Testschool")), "Testschool"));
  Assert(c->numHooks == 1);
  Assert(CardHookId(c, 0) == HashStr("shortrest.end"));
  Assert(CardHooks(c)[0].scope == SCOPE_ASSIGNED);
  Assert(StrEq(CardHookCode(c, 0), "0"));
  Assert(c->numSlots == 1);
  Assert(CardSlots(c)[0].name == HashStr("charges"));
  Assert(CardSlots(c)[0].value == 7);
  Assert(CardDescription(c) == nil);
}
