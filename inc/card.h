#pragma once
#include "kit.h"
#include "cardkeys.h"

/*
The resident card layer: the index over the card binary format (see
"support/card format.md"). One format serves every kind — a card is a type
byte, a name, a flat list of typed attributes, and a description — so the
same path indexes a scanned card and a ROM-packed one without a branch.

The format is read IN PLACE: a Card* points at the card's record inside
its block — a ROM database entry or a scanned payload's resident heap
copy — and the header, the attr/hook/slot tables, the pool strings, the
code, and the description are all read where they sit. No per-card
descriptor is allocated; loading a card costs its index entries (the
id→card map, the kind's order vec, string-map registrations). Loading is
eval-free — state slots are copied straight into instances — so a card
reconstitutes without running statlang.

Scanned blocks stay resident for the session and are exactly what the
save persists (design.md "Data Cards"); ROM blocks are never part of the
save's non-ROM block list. FindCard is the single definition index over
every kind, ROM and scanned alike.
*/

// hook scopes: the window a hook is live for. The runtime registers a hook
// when its scope's window opens and unregisters when it closes (design.md
// "Hooks"). `assigned` spans the whole membership; the others are per-kind
// windows. The packer emits these values directly (0 when omitted).
enum {
  SCOPE_ASSIGNED = 0,  // onadd..onremove — all kinds
  SCOPE_EQUIPPED,      // onequip..onunequip — items
  SCOPE_ATTUNED,       // onattune..onunattune — items
  SCOPE_PREPARED,      // the prepared window — spells (scoped hooks, e.g.
                       // an attack spell's listattacks; no lifecycle keys)
};

// the fixed-size table records, cast onto the block in place (every u32
// naturally aligned; see the format doc for the byte layout)
typedef struct {
  u8  key;     // the attribute's number (inc/cardkeys.h CARD_ATTRS)
  u8  vtype;   // VALUE_INT, _STRING, _CODE, _LIST or _TEXT (inc/cardkeys.h)
  u16 offset;  // pool offset from the card start: the string's text (0 for
               // a string the symbol table holds), the code, the text, a
               // list's elements
  i32 value;   // an integer; a string's hash; a list's length
} CardAttr;

typedef struct {
  u8  hook;        // the hook's number (inc/cardkeys.h CARD_HOOKS)
  u8  scope;       // SCOPE_*
  u16 codeOffset;  // pool offset from the card start: the callback body
} CardHook;

typedef struct {
  u32 name;    // slot name hash
  i32 value;   // the initial value: an integer, a string's hash, a list's
               // length, or a pool's regain quote offset (0 = regain all)
  u16 offset;  // a string's text, a list's elements, a pool's max quote;
               // or 0
  u8  vtype;   // VALUE_INT, _STRING, _LIST or _POOL
  u8  reset;   // a pool's: POOL_TURN, _SHORT, _LONG or _NEVER
} CardSlot;

enum { POOL_TURN = 0, POOL_SHORT = 1, POOL_LONG = 2, POOL_NEVER = 3 };

#define CARD_COMPANION 1  // flags bit 0: an embedded companion (payload
                          // position > 0): it belongs to its primary (a
                          // spell's own row) and is reached by name from
                          // code, never offered for manual add

// the card record header; the tables follow at computed offsets
typedef struct Card {
  u32 length;      // total record bytes incl. this field (multiple of 4)
  u32 id;          // Hash(title); GetString(id) is the display name
  u8  type;        // 'F' feature, 'E' effect, 'S' spell, 'I' item
  u8  flags;       // CARD_*
  u8  numAttrs;
  u8  numHooks;
  u8  numSlots;
  u8  pad;
  u16 descOffset;  // from the card start, 4-aligned; 0 = no description
} Card;

#define CardAttrs(c)  ((CardAttr*)((u8*)(c) + sizeof(Card)))
#define CardHooks(c)  ((CardHook*)((u8*)CardAttrs(c) + (c)->numAttrs*sizeof(CardAttr)))
#define CardSlots(c)  ((CardSlot*)((u8*)CardHooks(c) + (c)->numHooks*sizeof(CardHook)))
#define CardTitle(c)  ((char*)((u8*)CardSlots(c) + (c)->numSlots*sizeof(CardSlot)))
#define CardHookCode(c, n)  ((char*)(c) + CardHooks(c)[n].codeOffset)
#define CardCompanion(c)    (((c)->flags & CARD_COMPANION) != 0)

void InitCards(void);

// Index a card-format payload from a resident copy: the block is kept for
// the session (it is what the save persists) and each card (primary +
// companions) joins the index in place. Returns the primary card's id
// (card 0), or 0 for an empty payload.
u32 LoadCardPayload(u8 *payload, u32 len);

// Look a card up by kind and id. The kind matters: a spell and its companion
// effect deliberately share a name (=S Mage Armor / =E Mage Armor), so both
// hash to the same id — the index is per-kind, not name-only.
Card *FindCard(u8 type, u32 id);

// A kind's cards in registration order — ROM database order (level, then
// name; the packer sorts), scanned cards after in scan order.
u32 NumCardsOfType(u8 type);
Card *CardOfTypeAt(u8 type, u32 n);

// The card's description text: decompressed into the heap (or copied when
// stored uncompressed) — Free it when done, per the fetch-show-free
// contract. nil when the card has none.
char *CardDescription(Card *c);

// The hook's id: the hash of its name, what the hook registry keys by.
u32 CardHookId(Card *c, u32 n);

// The symbol table ("card format.md", "The symbol table"): entry n's kind
// (SYMBOL_*) and hash; false past the end.
bool SymbolAt(u32 n, u8 *kind, u32 *hash);

// Generic attribute lookup by name hash (the kind reads what it cares about).
i32   CardInt(Card *c, u32 name, i32 fallback);  // a type-0 integer
u32   CardStringHash(Card *c, u32 name);         // a type-1 string's hash, 0 if none
char *CardCode(Card *c, u32 name);               // type-2 code in place, nil if none
i32  *CardList(Card *c, u32 name, u32 *n);       // a type-3 list's elements, nil if none

// Resident payload blocks — what the save's non-ROM def block stores. A block
// holds one payload (a primary and any companions); the save writes each
// verbatim and reloads it through LoadCardPayload (see save.c).
u32 NumCardBlocks(void);
u8 *CardBlockBytes(u32 n, u32 *len);

/*
A scan preview: the payload's cards, unindexed, for the detail view —
committed or discarded by the player. cards[0] is the primary; each Card*
points into the preview's block. Commit indexes the new cards (dedup via
FindCard) and save-lists the block; discard (or a commit with nothing new)
unregisters the strings the preview registered and frees the block.
*/
typedef struct {
  u8 *block;
  u32 len;
  Card **cards;    // vec
  u32 *strings;    // vec: hashes registered against the block
} CardPreview;

CardPreview PreviewCardPayload(u8 *payload, u32 len);
// the cards appended for Test in mGBA (card format.md "Sideloading")
void LoadSideloadBlock(u8 *block);
u8 *SideloadBlock(void);  // where the ROM looks (GBA only)
void CommitPreview(CardPreview *p);
void DiscardPreview(CardPreview *p);

// Round-trips a hand-built payload through the loader and asserts the parse;
// unwired from boot (call it to validate on emulator).
void CardSelfTest(void);
