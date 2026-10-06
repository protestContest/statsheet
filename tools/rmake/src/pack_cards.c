#include "pack_cards.h"
#include "../../../inc/kit.h"  // HashMap, Align, the compression-type enum
#include "lzss.h"
#include "strings.h"
#include "util.h"
#include "vec.h"            // last: its host-allocator FreeVec wins
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/*
The general card packer: card files in, card-format v0 payloads out.

A card file (see "support/card authoring.md", Card files) holds one physical
card's definitions: a title line `=<kind> <name>` (kind S/F/I/E), a metadata
block of `key: value` entries (`key, scope: value` for a scoped hook; values
continue across indented lines; `#` comments), then a blank line and the
description. The first definition is the payload's primary; the rest are its
embedded companions.

Each file becomes one payload (see "support/card format.md" for the byte
layout). The folder's payloads are sorted by the primary's (level, name) and
framed into the resource as: u32 payloadCount, then per payload a u32 byte
length and the payload, zero-padded to 4-byte alignment — which keeps every
payload, and so every embedded description header, word-aligned in ROM.

The packer types each entry from two closed vocabularies plus the literal
shape of the value: lifecycle/viewdef keys emit code attrs (vtype 2), hook
keys emit hook records (scope defaulting to assigned), `state` emits the
slot table, and everything else is a generic attribute — an integer if it
looks like one, else a string stored as hash + pool text. One source sugar
folds to an integer: `flags`, its vocabulary per card kind — spell letters
(V1 S2 C4 R8 E16), item words (wearable 1, attunable 2, container 4).

The emitted card is the fixed-offset in-place record: a 16-byte header,
then the attr (12B), hook (8B), and slot (8B) tables, then the pool
(title first, then strings and code), padded to 4, then the description
block at descOffset. Every u32 lands 4-aligned by construction.
*/

// `contains` is a manifest, not statlang, but stores the same way: the
// text verbatim in the pool, not interned into the ROM strings blob
static const char *CODE_KEYS[] = {
  "onadd", "onremove", "onequip", "onunequip", "onattune", "onunattune",
  "onunconcentrate", "onuse", "onedit", "viewdef",
  "onlevelup", "onshortrest", "onlongrest", "contains", "featoffers",
  "abilities",
};

static const char *HOOK_KEYS[] = {
  "preroll", "postroll", "listattacks", "castoffers", "spellcast",
  "damage", "predamage", "preadd", "preparedspells", "setup",
  "levelupactions", "editactions", "shortrestactions", "longrestactions",
};

// index is the SCOPE_* value (matches inc/feature.h); "assigned" the default
static const char *SCOPE_WORDS[] = {"assigned", "equipped", "attuned", "prepared"};

typedef struct {
  char *key;     // entry name, as written (lowercase)
  char *scope;   // scope word, or NULL (normalized to "assigned" for hooks)
  char *value;
} Field;

typedef struct {
  char kind;      // 'S' 'F' 'I' 'E'
  char *name;
  Field *fields;  // vec, in authored order
  char *desc;     // vec of chars
} CardSrc;

typedef struct {
  char *path;     // source file, for errors
  CardSrc *cards; // vec: primary first, then companions
  int level;      // primary's level, 0 when absent (sort key)
  u8 *bytes;      // emitted payload
  u32 len;
} PayloadSrc;

static bool InWords(const char *key, const char **words, u32 count)
{
  for (u32 i = 0; i < count; i++) {
    if (strcmp(key, words[i]) == 0) return true;
  }
  return false;
}

#define IsCodeKey(k)  InWords(k, CODE_KEYS, sizeof(CODE_KEYS)/sizeof(*CODE_KEYS))
#define IsHookKey(k)  InWords(k, HOOK_KEYS, sizeof(HOOK_KEYS)/sizeof(*HOOK_KEYS))
#define IsScopeWord(k) InWords(k, SCOPE_WORDS, sizeof(SCOPE_WORDS)/sizeof(*SCOPE_WORDS))

static char *DupRange(char *start, char *end)
{
  char *s = malloc(end - start + 1);
  memcpy(s, start, end - start);
  s[end - start] = 0;
  return s;
}

static char *TrimDup(char *start, char *end)
{
  while (start < end && (*start == ' ' || *start == '\t')) start++;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
  return DupRange(start, end);
}

static bool IsInteger(char *s)
{
  if (*s == '-') s++;
  if (!*s) return false;
  for (; *s; s++) {
    if (*s < '0' || *s > '9') return false;
  }
  return true;
}

static u32 ParseAttrs(char *s, char *file, char *card)
{
  u32 attrs = 0;
  for (; *s; s++) {
    switch (*s) {
    case 'V': attrs |= 1; break;
    case 'S': attrs |= 2; break;
    case 'C': attrs |= 4; break;
    case 'R': attrs |= 8; break;
    case 'E': attrs |= 16; break;  // leaves an ongoing effect row on cast
    default:
      fprintf(stderr, "%s: unknown attr '%c' in \"%s\"\n", file, *s, card);
      exit(99);
    }
  }
  return attrs;
}

// `flags` accepts a bare integer or space-separated words
static u32 ParseFlags(char *s, char *file, char *card)
{
  if (IsInteger(s)) return atoi(s);
  u32 flags = 0;
  char *tok = strtok(s, " \t");
  while (tok) {
    if (strcmp(tok, "wearable") == 0) flags |= 1;
    else if (strcmp(tok, "attunable") == 0) flags |= 2;
    else if (strcmp(tok, "container") == 0) flags |= 4;
    else if (strcmp(tok, "countable") == 0) flags |= 8;
    else {
      fprintf(stderr, "%s: unknown flag \"%s\" in \"%s\"\n", file, tok, card);
      exit(99);
    }
    tok = strtok(NULL, " \t");
  }
  return flags;
}

// find a card's field by key (any scope), NULL when absent
static char *FieldValue(CardSrc *card, const char *key)
{
  for (u32 i = 0; i < VecCount(card->fields); i++) {
    if (strcmp(card->fields[i].key, key) == 0) return card->fields[i].value;
  }
  return NULL;
}

static void AddField(CardSrc *card, char *key, char *scope, char *value,
                     char *file)
{
  // hook entries may repeat freely — under different scopes or the same
  // one; each is an independent callback (a versatile weapon's two
  // listattacks offers). Every other key appears once per card.
  if (IsHookKey(key)) {
    if (!scope) scope = strdup(SCOPE_WORDS[0]);
  } else if (scope) {
    fprintf(stderr, "%s: scope on non-hook key \"%s\" in \"%s\"\n",
            file, key, card->name);
    exit(99);
  } else {
    for (u32 i = 0; i < VecCount(card->fields); i++) {
      if (strcmp(card->fields[i].key, key) == 0) {
        fprintf(stderr, "%s: duplicate field \"%s\" in \"%s\"\n",
                file, key, card->name);
        exit(99);
      }
    }
  }
  Field field = {key, scope, value};
  VecPush(card->fields, field);
}

static CardSrc *ParseCardFile(char *path)
{
  u32 size = FileSize(path);
  FILE *f = fopen(path, "rb");
  char *data = malloc(size + 1);
  fread(data, size, 1, f);
  fclose(f);
  data[size] = 0;
  // the ROM font is MacRoman: transcode the whole UTF-8 source before any
  // parsing, so names, code text (stored verbatim and evaluated at
  // runtime), field values, and descriptions all hash and store the same
  // bytes. One site — downstream stages must never transcode again
  // (MacRoman bytes aren't valid UTF-8).
  size = MacRomanize(data, data, size);
  data[size] = 0;

  CardSrc *cards = 0;
  CardSrc cur = {0};
  bool inCard = false, inDesc = false;
  char **lastSlot = 0;  // continuation target: the previous field's value

  char *line = data;
  while (line && *line) {
    char *nl = strchr(line, '\n');
    char *end = nl ? nl : line + strlen(line);

    if (line[0] == '=') {
      // "=<kind> <name>": the kind letter in column two
      char kind = line[1];
      if (kind != 'S' && kind != 'F' && kind != 'I' && kind != 'E') {
        fprintf(stderr, "%s: unknown card kind \"=%c\"\n", path, kind);
        exit(99);
      }
      if (inCard) VecPush(cards, cur);
      memset(&cur, 0, sizeof(cur));
      cur.kind = kind;
      cur.name = TrimDup(line + 2, end);
      if (!cur.name[0]) {
        fprintf(stderr, "%s: card with no name\n", path);
        exit(99);
      }
      inCard = true;
      inDesc = false;
      lastSlot = 0;
    } else if (inCard && !inDesc && line[0] == '#') {
      // comment: stripped at compile, zero payload bytes
    } else if (inCard && !inDesc && line == end) {
      inDesc = true;  // blank line ends the metadata block
      lastSlot = 0;
    } else if (inCard && !inDesc && (line[0] == ' ' || line[0] == '\t')) {
      // indented continuation of the previous field's value
      if (!lastSlot || !*lastSlot) {
        fprintf(stderr, "%s: continuation line with no field in \"%s\"\n",
                path, cur.name);
        exit(99);
      }
      char *add = TrimDup(line, end);
      char *joined = malloc(strlen(*lastSlot) + 1 + strlen(add) + 1);
      sprintf(joined, "%s\n%s", *lastSlot, add);
      free(*lastSlot);
      free(add);
      *lastSlot = joined;
    } else if (inCard && !inDesc) {
      char *colon = memchr(line, ':', end - line);
      if (!colon) {
        fprintf(stderr, "%s: bad field line in \"%s\"\n", path, cur.name);
        exit(99);
      }
      char *key = TrimDup(line, colon);
      char *value = TrimDup(colon + 1, end);
      char *scope = NULL;
      char *comma = strchr(key, ',');
      if (comma) {           // "key, scope"
        char *scopeStart = comma + 1;
        while (*scopeStart == ' ' || *scopeStart == '\t') scopeStart++;
        scope = strdup(scopeStart);
        char *keyEnd = comma;
        while (keyEnd > key && (keyEnd[-1] == ' ' || keyEnd[-1] == '\t')) keyEnd--;
        *keyEnd = 0;
        if (!IsScopeWord(scope)) {
          fprintf(stderr, "%s: unknown scope \"%s\" on \"%s\" in \"%s\"\n",
                  path, scope, key, cur.name);
          exit(99);
        }
      }
      AddField(&cur, key, scope, value, path);
      lastSlot = &cur.fields[VecCount(cur.fields) - 1].value;
    } else if (inDesc) {
      for (char *c = line; c < end; c++) {
        if (*c != '\r') VecPush(cur.desc, *c);
      }
      VecPush(cur.desc, '\n');
    }

    line = nl ? nl + 1 : 0;
  }
  if (inCard) VecPush(cards, cur);
  if (!cards) {
    fprintf(stderr, "%s: no card definitions\n", path);
    exit(99);
  }
  free(data);
  return cards;
}

// emit helpers over a u8 vec ------------------------------------------------

static void W8(u8 **out, u8 v)   { VecPush(*out, v); }
static void W32(u8 **out, u32 v)
{
  VecPush(*out, v & 0xFF);
  VecPush(*out, (v >> 8) & 0xFF);
  VecPush(*out, (v >> 16) & 0xFF);
  VecPush(*out, (v >> 24) & 0xFF);
}
static void W16(u8 **out, u32 v)
{
  VecPush(*out, v & 0xFF);
  VecPush(*out, (v >> 8) & 0xFF);
}
static void WStr(u8 **out, char *s)
{
  do { VecPush(*out, *s); } while (*s++);
}

/*
The state entry: `{ slot: value, … }`, each value a constant — an integer,
or a quoted string stored as its hash (interned into the ROM strings blob so
the hash stays displayable). Parsed into (name hash, value) pairs for the
slot table.
*/
typedef struct { u32 name; u32 value; } SlotPair;

static SlotPair *ParseState(char *value, char *file, char *card)  // vec
{
  char *s = value;
  while (*s == ' ' || *s == '\t' || *s == '\n') s++;
  if (*s != '{') {
    fprintf(stderr, "%s: state must be { slot: value, ... } in \"%s\"\n",
            file, card);
    exit(99);
  }
  s++;
  char *close = strrchr(s, '}');
  if (!close) {
    fprintf(stderr, "%s: unterminated state list in \"%s\"\n", file, card);
    exit(99);
  }
  *close = 0;

  SlotPair *pairs = 0;
  char *item = s;
  while (item) {
    char *comma = strchr(item, ',');
    char *itemEnd = comma ? comma : item + strlen(item);
    char *colon = memchr(item, ':', itemEnd - item);
    char *name = colon ? TrimDup(item, colon) : NULL;
    if (!name || !name[0]) {
      fprintf(stderr, "%s: bad state slot in \"%s\"\n", file, card);
      exit(99);
    }
    char *val = TrimDup(colon + 1, itemEnd);
    i32 num;
    if (IsInteger(val)) {
      num = atoi(val);
    } else if (val[0] == '"' && val[strlen(val)-1] == '"' && strlen(val) >= 2) {
      val[strlen(val)-1] = 0;
      AddString(val + 1, strlen(val + 1));
      num = (i32)Hash(val + 1, strlen(val + 1));
    } else {
      fprintf(stderr, "%s: state value for \"%s\" must be an integer or "
              "quoted string in \"%s\"\n", file, name, card);
      exit(99);
    }
    SlotPair pair = { Hash(name, strlen(name)), (u32)num };
    VecPush(pairs, pair);
    free(name);
    free(val);
    item = comma ? comma + 1 : NULL;
    if (item) { while (*item == ' ' || *item == '\t' || *item == '\n') item++; }
    if (item && !*item) break;  // trailing comma
  }

  if (VecCount(pairs) > 255) {
    fprintf(stderr, "%s: too many state slots in \"%s\"\n", file, card);
    exit(99);
  }
  return pairs;
}

// the description, trimmed, as an embedded resource data block — LZSS when
// that's smaller, else uncompressed. Returns false (emitting nothing)
// when empty: no description is a descOffset of 0.
static bool EmitDescription(u8 **out, CardSrc *card)
{
  // trim surrounding blank lines and terminate
  u32 lead = 0;
  while (lead < VecCount(card->desc) && card->desc[lead] == '\n') lead++;
  if (lead) {
    memmove(card->desc, card->desc + lead, VecCount(card->desc) - lead);
    RawVecCount(card->desc) -= lead;
  }
  while (VecCount(card->desc) > 0 && card->desc[VecCount(card->desc)-1] == '\n') {
    RawVecCount(card->desc)--;
  }

  if (VecCount(card->desc) == 0) return false;
  VecPush(card->desc, 0);  // GetDescription serves a C string
  u32 rawLen = VecCount(card->desc);

  u8 *packed;
  u32 packedSize = CompressLZSS(card->desc, rawLen, &packed);
  if (packedSize < sizeof(u32) + rawLen) {
    for (u32 i = 0; i < packedSize; i++) VecPush(*out, packed[i]);
  } else {
    W32(out, ResHeader(rawLen, Uncompressed, 0));
    for (u32 i = 0; i < rawLen; i++) VecPush(*out, (u8)card->desc[i]);
  }
  free(packed);
  return true;
}

// backpatch a u16 at an absolute vec position
static void P16(u8 *out, u32 at, u32 v)
{
  out[at] = v & 0xFF;
  out[at+1] = (v >> 8) & 0xFF;
}

// a pool offset, checked against the record's u16 reach
static u32 PoolOffset(u8 **out, u32 cardAt, char *file, char *card)
{
  u32 off = VecCount(*out) - cardAt;
  if (off > 0xFFFF) {
    fprintf(stderr, "%s: card \"%s\" too large (64KB offsets)\n", file, card);
    exit(99);
  }
  return off;
}

static void EmitCard(u8 **out, CardSrc *card, bool companion, char *file)
{
  u32 cardAt = VecCount(*out);  // all offsets measure from here

  // classify the fields: hooks and state to their tables, the rest attrs
  Field **attrFields = 0;  // vecs of Field*
  Field **hookFields = 0;
  SlotPair *slots = 0;
  for (u32 i = 0; i < VecCount(card->fields); i++) {
    Field *f = &card->fields[i];
    if (strcmp(f->key, "state") == 0) {
      slots = ParseState(f->value, file, card->name);
    } else if (IsHookKey(f->key)) {
      VecPush(hookFields, f);
    } else {
      VecPush(attrFields, f);
    }
  }
  u32 numAttrs = VecCount(attrFields);
  u32 numHooks = VecCount(hookFields);
  u32 numSlots = VecCount(slots);
  if (numAttrs > 255 || numHooks > 255) {
    fprintf(stderr, "%s: too many attributes in \"%s\"\n", file, card->name);
    exit(99);
  }

  // countable items: the count is the sole state slot (design.md
  // "Inventory"). A countable def must declare no other state; the packer
  // gives it the one implicit count slot it needs (read as state[0]).
  if (card->kind == 'I') {
    char *fv = FieldValue(card, "flags");
    bool countable = fv &&
        (IsInteger(fv) ? (atoi(fv) & 8) : strstr(fv, "countable") != NULL);
    if (countable) {
      if (numSlots > 0) {
        fprintf(stderr, "%s: countable \"%s\" must declare no state\n",
                file, card->name);
        exit(99);
      }
      SlotPair count = { Hash("count", 5), 0 };
      VecPush(slots, count);
      numSlots = 1;
    }
  }

  // the 16-byte header; length and descOffset backpatched
  W32(out, 0);
  W32(out, Hash(card->name, strlen(card->name)));
  W8(out, (u8)card->kind);
  W8(out, companion ? 1 : 0);  // flags: CARD_COMPANION
  W8(out, (u8)numAttrs);
  W8(out, (u8)numHooks);
  W8(out, (u8)numSlots);
  W8(out, 0);
  u32 descOffAt = VecCount(*out);
  W16(out, 0);

  // the tables; pool offsets backpatched as the pool is written
  u32 attrsAt = VecCount(*out);
  for (u32 i = 0; i < numAttrs; i++) {
    Field *f = attrFields[i];
    u32 value = 0, vtype;
    if (IsCodeKey(f->key)) {
      vtype = 2;
    } else if (strcmp(f->key, "flags") == 0) {
      vtype = 0;
      value = card->kind == 'S' ? ParseAttrs(f->value, file, card->name)
                                : ParseFlags(f->value, file, card->name);
    } else if (strcmp(f->key, "attrs") == 0) {
      fprintf(stderr, "%s: \"attrs\" is now \"flags\" in \"%s\"\n",
              file, card->name);
      exit(99);
    } else if (IsInteger(f->value)) {
      vtype = 0;
      value = (u32)atoi(f->value);
    } else {
      vtype = 1;
      value = Hash(f->value, strlen(f->value));
      AddString(f->value, strlen(f->value));  // displayable via the ROM blob
    }
    W32(out, Hash(f->key, strlen(f->key)));
    W32(out, value);
    W16(out, 0);  // pool offset, backpatched for vtypes 1/2
    W8(out, (u8)vtype);
    W8(out, 0);
  }
  u32 hooksAt = VecCount(*out);
  for (u32 i = 0; i < numHooks; i++) {
    Field *f = hookFields[i];
    u32 scope = 0;
    for (u32 s = 0; s < sizeof(SCOPE_WORDS)/sizeof(*SCOPE_WORDS); s++) {
      if (strcmp(f->scope, SCOPE_WORDS[s]) == 0) scope = s;
    }
    W32(out, Hash(f->key, strlen(f->key)));
    W16(out, 0);  // code offset, backpatched
    W8(out, (u8)scope);
    W8(out, 0);
  }
  for (u32 i = 0; i < numSlots; i++) {
    W32(out, slots[i].name);
    W32(out, slots[i].value);
  }

  // the pool: the title first (by convention — the loader's CardTitle),
  // then each attr's string/code, then each hook's code
  WStr(out, card->name);
  for (u32 i = 0; i < numAttrs; i++) {
    Field *f = attrFields[i];
    u8 vtype = (*out)[attrsAt + i*12 + 10];
    if (vtype == 0) continue;
    P16(*out, attrsAt + i*12 + 8, PoolOffset(out, cardAt, file, card->name));
    WStr(out, f->value);
  }
  for (u32 i = 0; i < numHooks; i++) {
    P16(*out, hooksAt + i*8 + 4, PoolOffset(out, cardAt, file, card->name));
    WStr(out, hookFields[i]->value);
  }

  // pad so the description's header is 4-aligned (the card start is)
  while ((VecCount(*out) - cardAt) % 4) W8(out, 0);
  u32 descOff = PoolOffset(out, cardAt, file, card->name);
  if (EmitDescription(out, card)) P16(*out, descOffAt, descOff);
  while ((VecCount(*out) - cardAt) % 4) W8(out, 0);

  u32 len = VecCount(*out) - cardAt;
  P16(*out, cardAt, len & 0xFFFF);
  P16(*out, cardAt + 2, len >> 16);

  FreeVec(attrFields);
  FreeVec(hookFields);
  FreeVec(slots);
}

static u8 *EmitPayload(PayloadSrc *p)
{
  u8 *out = 0;
  u32 count = VecCount(p->cards);
  if (count > 255) {
    fprintf(stderr, "%s: too many cards in one payload\n", p->path);
    exit(99);
  }
  W8(&out, 0);          // format version
  W8(&out, (u8)count);  // card 0 is the primary
  W8(&out, 0);          // pad: card 0 starts 4-aligned
  W8(&out, 0);
  for (u32 i = 0; i < count; i++) {
    EmitCard(&out, &p->cards[i], i > 0, p->path);
  }
  return out;
}

static int ComparePayloads(const void *a, const void *b)
{
  const PayloadSrc *pa = a, *pb = b;
  if (pa->level != pb->level) return pa->level - pb->level;
  return strcmp(pa->cards[0].name, pb->cards[0].name);
}

// collect every card file under dirPath, recursing into category subfolders
// (res/Items/Weapons, res/Spells/3, …) — the folder tree is source-side
// organization only; the packed order is the (level, name) sort below, so it
// is independent of how the files are foldered
static void CollectCards(const char *dirPath, PayloadSrc **payloads)
{
  DIR *dir = opendir(dirPath);
  if (!dir) {
    fprintf(stderr, "PackCards: can't open folder %s\n", dirPath);
    exit(99);
  }
  struct dirent *ent;
  while ((ent = readdir(dir))) {
    if (ent->d_name[0] == '.') continue;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dirPath, ent->d_name);
    struct stat st;
    if (stat(path, &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      CollectCards(path, payloads);
      continue;
    }
    PayloadSrc p = {0};
    p.path = strdup(path);
    p.cards = ParseCardFile(path);
    char *level = FieldValue(&p.cards[0], "level");
    p.level = level && IsInteger(level) ? atoi(level) : 0;
    VecPush(*payloads, p);
  }
  closedir(dir);
}

void PackCards(ResInfo *info)
{
  PayloadSrc *payloads = 0;
  CollectCards(info->path, &payloads);

  // database order: the primary's (level, name) — what listing pages show
  qsort(payloads, VecCount(payloads), sizeof(PayloadSrc), ComparePayloads);

  // names are interned (the title's the display name) and unique per kind
  // across the whole ROM (every PackCards call shares `seen`) — a spell and
  // its companion effect share a name by design, two effects don't
  static HashMap seen[4] = {EmptyHashMap, EmptyHashMap, EmptyHashMap, EmptyHashMap};
  for (u32 i = 0; i < VecCount(payloads); i++) {
    for (u32 c = 0; c < VecCount(payloads[i].cards); c++) {
      CardSrc *card = &payloads[i].cards[c];
      u32 kindSlot = card->kind == 'F' ? 0 : card->kind == 'E' ? 1
                   : card->kind == 'S' ? 2 : 3;
      u32 id = Hash(card->name, strlen(card->name));
      if (HashMapContains(&seen[kindSlot], id)) {
        fprintf(stderr, "%s: duplicate card \"%s\" (names are unique per "
                "kind across the ROM)\n", payloads[i].path, card->name);
        exit(99);
      }
      HashMapSet(&seen[kindSlot], id, 1);
      AddString(card->name, strlen(card->name));
    }
  }

  u32 contentSize = sizeof(u32);  // payload count
  for (u32 i = 0; i < VecCount(payloads); i++) {
    payloads[i].bytes = EmitPayload(&payloads[i]);
    payloads[i].len = VecCount(payloads[i].bytes);
    contentSize += sizeof(u32) + Align(payloads[i].len, 4);
  }

  info->size = sizeof(u32) + contentSize;
  info->data = calloc(1, info->size);
  WriteHeader(info->data, ResHeader(contentSize, Uncompressed, 0));

  u8 *out = info->data + sizeof(u32);
  u32 count = VecCount(payloads);
  memcpy(out, &count, sizeof(u32));
  out += sizeof(u32);
  for (u32 i = 0; i < count; i++) {
    memcpy(out, &payloads[i].len, sizeof(u32));
    out += sizeof(u32);
    memcpy(out, payloads[i].bytes, payloads[i].len);
    out += Align(payloads[i].len, 4);  // calloc'd: padding is already zero
  }
}
