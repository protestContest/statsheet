#include "pack_cards.h"
#include "../../inc/kit.h"  // HashMap, Align, the compression-type enum
#include "lzss.h"
#include "strings.h"
#include "util.h"
#include "vec.h"            // last: its host-allocator FreeVec wins
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
shape of the value: lifecycle/viewdef keys emit code (type 2), hook keys
emit scoped hooks (type 3, scope defaulting to "assigned"), `state` emits
the slot table (type 4), and everything else is a generic attribute — an
integer if it looks like one, else a string stored as its hash. Two source
sugars fold to integers: `attrs` letters (V1 S2 C4 R8 E16) and `flags`
words (wearable 1, attunable 2).
*/

static const char *CODE_KEYS[] = {
  "onadd", "onremove", "onequip", "onunequip", "onattune", "onunattune",
  "onprepare", "onunprepare", "onunconcentrate", "onuse", "onedit", "viewdef",
};

static const char *HOOK_KEYS[] = {
  "preroll", "postroll", "listattacks", "castoffers", "spellcast",
  "shortrest", "longrest", "damage", "predamage", "preadd", "levelup",
  "preparedspells", "setup",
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
static void WStr(u8 **out, char *s)
{
  do { VecPush(*out, *s); } while (*s++);
}

/*
The state entry: `{ slot: value, … }`, each value a constant — an integer,
or a quoted string stored as its hash (interned into the ROM strings blob so
the hash stays displayable). Emitted pre-parsed as the type-4 slot table.
*/
static void EmitState(u8 **out, char *value, char *file, char *card)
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

  u32 countAt = VecCount(*out);
  W8(out, 0);  // slot count, backpatched
  u32 count = 0;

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
    W32(out, Hash(name, strlen(name)));
    W32(out, (u32)num);
    count++;
    free(name);
    free(val);
    item = comma ? comma + 1 : NULL;
    if (item) { while (*item == ' ' || *item == '\t' || *item == '\n') item++; }
    if (item && !*item) break;  // trailing comma
  }

  if (count > 255) {
    fprintf(stderr, "%s: too many state slots in \"%s\"\n", file, card);
    exit(99);
  }
  (*out)[countAt] = (u8)count;
}

// the description, trimmed, as an embedded resource data block — LZSS when
// that's smaller, else uncompressed; a zero header when empty
static void EmitDescription(u8 **out, CardSrc *card)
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

  if (VecCount(card->desc) == 0) {
    W32(out, 0);
    return;
  }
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
}

static void EmitCard(u8 **out, CardSrc *card, char *file)
{
  u32 lenAt = VecCount(*out);   // 3-byte length counts from here
  W8(out, 0); W8(out, 0); W8(out, 0);
  W8(out, (u8)card->kind);
  WStr(out, card->name);

  u32 numFields = VecCount(card->fields);
  if (numFields > 255) {
    fprintf(stderr, "%s: too many attributes in \"%s\"\n", file, card->name);
    exit(99);
  }
  W8(out, (u8)numFields);

  for (u32 i = 0; i < numFields; i++) {
    Field *f = &card->fields[i];
    if (strcmp(f->key, "state") == 0) {
      W8(out, 4);
      W32(out, Hash(f->key, strlen(f->key)));
      EmitState(out, f->value, file, card->name);
    } else if (IsCodeKey(f->key)) {
      W8(out, 2);
      W32(out, Hash(f->key, strlen(f->key)));
      WStr(out, f->value);
    } else if (IsHookKey(f->key)) {
      W8(out, 3);
      W32(out, Hash(f->key, strlen(f->key)));
      W32(out, Hash(f->scope, strlen(f->scope)));
      WStr(out, f->value);
    } else if (strcmp(f->key, "attrs") == 0) {
      W8(out, 0);
      W32(out, Hash(f->key, strlen(f->key)));
      W32(out, ParseAttrs(f->value, file, card->name));
    } else if (strcmp(f->key, "flags") == 0) {
      W8(out, 0);
      W32(out, Hash(f->key, strlen(f->key)));
      W32(out, ParseFlags(f->value, file, card->name));
    } else if (IsInteger(f->value)) {
      W8(out, 0);
      W32(out, Hash(f->key, strlen(f->key)));
      W32(out, (u32)atoi(f->value));
    } else {
      W8(out, 1);
      W32(out, Hash(f->key, strlen(f->key)));
      AddString(f->value, strlen(f->value));  // displayable via the ROM blob
      WStr(out, f->value);
    }
  }

  // pad so the description's u32 header is 4-byte aligned in the payload
  while (VecCount(*out) % 4) W8(out, 0);
  EmitDescription(out, card);

  u32 len = VecCount(*out) - lenAt;
  if (len >= (1 << 24)) {
    fprintf(stderr, "%s: card \"%s\" too large\n", file, card->name);
    exit(99);
  }
  (*out)[lenAt] = len & 0xFF;
  (*out)[lenAt+1] = (len >> 8) & 0xFF;
  (*out)[lenAt+2] = (len >> 16) & 0xFF;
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
  for (u32 i = 0; i < count; i++) {
    EmitCard(&out, &p->cards[i], p->path);
  }
  return out;
}

static int ComparePayloads(const void *a, const void *b)
{
  const PayloadSrc *pa = a, *pb = b;
  if (pa->level != pb->level) return pa->level - pb->level;
  return strcmp(pa->cards[0].name, pb->cards[0].name);
}

void PackCards(ResInfo *info)
{
  DIR *dir = opendir(info->path);
  if (!dir) {
    fprintf(stderr, "PackCards: can't open folder %s\n", info->path);
    exit(99);
  }

  PayloadSrc *payloads = 0;
  struct dirent *ent;
  while ((ent = readdir(dir))) {
    if (ent->d_name[0] == '.') continue;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", info->path, ent->d_name);
    PayloadSrc p = {0};
    p.path = strdup(path);
    p.cards = ParseCardFile(path);
    char *level = FieldValue(&p.cards[0], "level");
    p.level = level && IsInteger(level) ? atoi(level) : 0;
    VecPush(payloads, p);
  }
  closedir(dir);

  // database order: the primary's (level, name) — what listing pages show
  qsort(payloads, VecCount(payloads), sizeof(PayloadSrc), ComparePayloads);

  // names are interned (the title's the display name) and deduped per kind —
  // a spell and its companion effect share a name by design, two spells don't
  HashMap seen[4] = {EmptyHashMap, EmptyHashMap, EmptyHashMap, EmptyHashMap};
  for (u32 i = 0; i < VecCount(payloads); i++) {
    for (u32 c = 0; c < VecCount(payloads[i].cards); c++) {
      CardSrc *card = &payloads[i].cards[c];
      u32 kindSlot = card->kind == 'F' ? 0 : card->kind == 'E' ? 1
                   : card->kind == 'S' ? 2 : 3;
      u32 id = Hash(card->name, strlen(card->name));
      if (HashMapContains(&seen[kindSlot], id)) {
        fprintf(stderr, "%s: duplicate card \"%s\"\n",
                payloads[i].path, card->name);
        exit(99);
      }
      HashMapSet(&seen[kindSlot], id, 1);
      AddString(card->name, strlen(card->name));
    }
  }
  for (u32 k = 0; k < 4; k++) DestroyHashMap(&seen[k]);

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
