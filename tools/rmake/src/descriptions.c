#include "descriptions.h"
#include "vec.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
  char *name;
  char *text;
  u32 len;
} Description;

static Description *descs = 0;

void AddDescription(char *name, char *text, u32 len)
{
  Description d;
  d.name = malloc(strlen(name) + 1);
  strcpy(d.name, name);
  d.text = malloc(len);
  memcpy(d.text, text, len);
  d.len = len;
  VecPush(descs, d);
}

u32 NumDescriptions(void)
{
  return VecCount(descs);
}

void GetDescriptionInfo(u32 n, char **name, char **text, u32 *len)
{
  *name = descs[n].name;
  *text = descs[n].text;
  *len = descs[n].len;
}
