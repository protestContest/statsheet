#include "harness.h"
#include "card.h"
#include "feature.h"
#include "effect.h"
#include "spells.h"

/*
Reproductions of BUGS.md items. Each is a KNOWN_FAIL until the stage that
fixes it turns it into a TEST.
*/

static Card *Need(u8 kind, char *name)
{
  Card *card = FindCard(kind, HashStr(name));
  if (!card) Fail(__FILE__, __LINE__, "no %c card %s", kind, name);
  return card;
}

KNOWN_FAIL(magic_missile_casts,
    "casting Magic Missile asserts: ^AddGroup outside a roll (stage 6)",
    "ambient.live")
{
  Lenient(true);
  Answer(1);  // cast it though it isn't prepared
  EvalCode("\"Magic Missile\" 1 ^ExpendCast");
}

KNOWN_FAIL(empty_menu,
    "an empty ^Menu asserts (stage 2)",
    "numItems > 0")
{
  Lenient(true);
  EvalCode("{} ^Menu");
}
