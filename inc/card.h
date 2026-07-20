#pragma once
#include "kit.h"

/*
The resident card layer: the loader for the card binary format (see
"support/card format.md", version 0) and the arena that holds decoded non-ROM
cards. One format serves every kind — a card is a type byte, a name, a flat
list of typed attributes, and a description — so the same loader materializes
a scanned card and (eventually) a ROM-packed one without a branch.

A loaded card is a Card descriptor pointing into a resident copy of its
payload block: type-2 code and the description run/serve in place from that
copy, so the block is kept resident for the session and is exactly what the
save persists (design.md "Data Cards"). Parsing is eval-free — state slots
are copied straight in — so a card reconstitutes without running statlang.

ROM card databases load through the same parser: InitCards registers every
payload in each kind's packed resource (Spells, Features, Effects, Items —
authored in the res/ card files) in place — ROM code and descriptions
run/serve straight from the cartridge, and ROM blocks are never part of the
save's non-ROM block list. FindCard is the single definition index over
every kind, ROM and scanned alike.
*/

// hook scopes: the window a hook is live for. The runtime registers a hook
// when its scope's window opens and unregisters when it closes (design.md
// "Hooks"). `assigned` spans the whole membership; the others are per-kind
// windows. 0 (assigned) when omitted.
enum {
  SCOPE_ASSIGNED = 0,  // onadd..onremove — all kinds
  SCOPE_EQUIPPED,      // onequip..onunequip — items
  SCOPE_ATTUNED,       // onattune..onunattune — items
  SCOPE_PREPARED,      // onprepare..onunprepare — spells
};

typedef struct {
  u32 name;    // attribute name hash (Hash("level"), Hash("school"), ...)
  u8  type;    // 0 integer, 1 string (hash), 2 code
  i32 num;     // type 0: the integer; type 1: the interned string's hash
  char *code;  // type 2: resident statlang, run in place
} CardAttr;

typedef struct {
  u32 name;    // hook-name hash (Hash("listattacks"))
  u8  scope;   // SCOPE_*, from the entry's scope hash
  char *code;  // resident statlang callback, run in place
} CardHook;

typedef struct {
  u32 name;    // slot name hash
  i32 value;   // initial value (a string slot holds the string's hash)
} CardSlot;

typedef struct Card {
  u8  type;         // 'F' feature, 'E' effect, 'S' spell, 'I' item
  u8  companion;    // 1 = an embedded companion (payload position > 0):
                    // it belongs to its primary (a spell's own row) and is
                    // reached by name from code, never offered for manual
                    // add (design.md "Data Cards")
  u32 id;           // Hash(title); GetString(id) is the display name
  CardAttr *attrs;  u32 numAttrs;  // generic metadata + lifecycle code
  CardHook *hooks;  u32 numHooks;  // scoped hooks
  CardSlot *slots;  u32 numSlots;  // private state slots
  u8  *desc;        // resident description block (res header + data), or nil
} Card;

void InitCards(void);

// Parse a card-format v0 payload into the arena, keeping a resident copy and
// registering each card (primary + companions) in the index. Returns the
// primary card's id (card 0), or 0 for an empty payload.
u32 LoadCardPayload(u8 *payload, u32 len);

// Look a card up by kind and id. The kind matters: a spell and its companion
// effect deliberately share a name (=S Mage Armor / =E Mage Armor), so both
// hash to the same id — the index is per-kind, not name-only.
Card *FindCard(u8 type, u32 id);

// A kind's cards in registration order — ROM database order (level, then
// name; the packer sorts), scanned cards after in scan order.
u32 NumCardsOfType(u8 type);
Card *CardOfTypeAt(u8 type, u32 n);

// The card's description text: decompressed into the heap (or served in
// place when stored uncompressed) — Free it when done, per the fetch-show-
// free contract. nil when the card has none.
char *CardDescription(Card *c);

// Generic attribute lookup by name hash (the kind reads what it cares about).
i32   CardInt(Card *c, u32 name, i32 fallback);  // a type-0 integer
u32   CardStringHash(Card *c, u32 name);         // a type-1 string's hash, 0 if none
char *CardCode(Card *c, u32 name);               // a type-2 code pointer, nil if none

// Resident payload blocks — what the save's non-ROM def block stores. A block
// holds one payload (a primary and any companions); the save writes each
// verbatim and reloads it through LoadCardPayload (see save.c).
u32 NumCardBlocks(void);
u8 *CardBlockBytes(u32 n, u32 *len);

/*
A scan preview: the payload parsed into unregistered descriptors for the
detail view, committed or discarded by the player (design.md "Data Cards").
cards[0] is the primary. The block is resident either way once parsed;
commit indexes the new cards (dedup via FindCard) and save-lists the block,
discard frees only the descriptors.
*/
typedef struct {
  u8 *block;
  u32 len;
  Card **cards;  // vec
} CardPreview;

CardPreview PreviewCardPayload(u8 *payload, u32 len);
void CommitPreview(CardPreview *p);
void DiscardPreview(CardPreview *p);

// Round-trips a hand-built payload through the loader and asserts the parse;
// unwired from boot (call it to validate on emulator).
void CardSelfTest(void);
