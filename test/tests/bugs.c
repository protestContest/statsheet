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

KNOWN_FAIL(arcane_ward_on_abjuration_cast,
    "hooks run with the wrong current entity: Arcane Ward on an Abjuration cast (stage 2)",
    "feature.c")
{
  Lenient(true);
  GrantFeature(Need('F', "Spellcasting"));
  GrantFeature(Need('F', "Arcane Ward"));
  LearnSpell(Need('S', "Shield")->id);
  Answer(0);  // the slot menu: level 1
  Answer(1);  // cast it though it isn't prepared
  EvalCode("\"Shield\" ^Cast");
}

// casts Enlarge/Reduce on yourself, choosing Enlarge
static void CastEnlarge(void)
{
  Lenient(true);
  Answer(1);  // cast it though it isn't prepared
  Answer(1);  // on yourself
  Answer(0);  // Enlarge
  EvalCode("\"Enlarge/Reduce\" 2 ^ExpendCast");
}

static void RemoveEffectTitled(char *name)
{
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    if (ActiveEffectAt(i)->def->id == HashStr(name)) {
      RemoveEffectAt(i);
      return;
    }
  }
  Fail(__FILE__, __LINE__, "no %s effect", name);
}

static void CheckNoEffects(void)
{
  if (NumActiveEffects() == 0) return;
  char names[200] = "";
  for (u32 i = 0; i < NumActiveEffects(); i++) {
    StrCat(names + StrLen(names), " ");
    StrCat(names + StrLen(names), ActiveEffectAt(i)->label);
  }
  Fail(__FILE__, __LINE__, "effects left:%s", names);
}

KNOWN_FAIL(remove_enlarge,
    "removing Enlarge re-enters effect removal: double free (stage 2)",
    "crashed")
{
  CastEnlarge();
  RemoveEffectTitled("Enlarge");
  CheckNoEffects();
}
