#include "../../../inc/kit.h"
#include <sys/stat.h>
#include <libgen.h>
#include <string.h>
#include <stdlib.h>

#include "manifest.h"
#include "huffman.h"
#include "lzss.h"
#include "runlength.h"
#include "pack_sprite.h"
#include "pack_image.h"
#include "pack_stats.h"
#include "strings.h"
#include "descriptions.h"
#include "pack_cards.h"
#include "symbols.h"
#include "util.h"

/*
Reads a manifest file and packs resources into a resource file. The manifest file is a list of
resource specs, one per line. Each resource spec specifies the relative path of the resource
followed by an optional packing method:

  Z: Compress with LZSS
  H: Compress with Huffman, 8-bit
  R: Compress with run-length
  PackStats: Stats file (see pack_stats.h)
  PackSprite: Sprite GIF (see pack_sprite.h)
  PackImage: Direct-color Mode 3 image GIF (see pack_image.h)

*/

typedef void (*PackFn)(ResInfo *info);

typedef struct {
  char *name;
  PackFn pack;
} PackMethod;

static PackMethod methods[] = {
  {"Z", PackLZSS},
  {"H", PackHuffman},
  {"R", PackRunLength},
  {"PackStats", PackStats},
  {"PackSprite", PackSprite},
  {"PackImage", PackImage},
  {"PackCards", PackCards},
};

void Filter(u8 *data, u32 size, u32 dataSize)
{
  if (dataSize == 2) {
    i16 *words = (i16*)data;
    size >>= 1;
    i16 prev = words[0];
    for (u32 i = 1; i < size; i++) {
      i16 cur = words[i];
      words[i] = cur - prev;
      prev = cur;
    }
  } else {
    i8 *bytes = (i8*)data;
    i8 prev = bytes[0];
    for (u32 i = 1; i < size; i++) {
      i8 cur = bytes[i];
      bytes[i] = cur - prev;
      prev = cur;
    }
  }
}

void EncodeItem(ResInfo *info)
{
  // a folder item is traversed by its pack method (e.g. PackCards)
  struct stat st;
  if (stat(info->path, &st) == 0 && S_ISDIR(st.st_mode)) {
    info->size = 0;
  } else {
    info->size = FileSize(info->path);
  }

  if (info->packMethod) {
    for (u32 i = 0; i < ArrayCount(methods); i++) {
      if (strcmp(methods[i].name, info->packMethod) == 0) {
        methods[i].pack(info);
        break;
      }
    }
  }
  if (!info->data) {
    FILE *f = fopen(info->path, "rb");
    info->data = malloc(info->size + sizeof(u32));
    *((u32*)info->data) = info->size << 8;
    fread(info->data + sizeof(u32), info->size, 1, f);
    fclose(f);
    info->size += sizeof(u32);
  }
}

static int CompareItems(const void *a, const void *b)
{
  const ResInfo *itemA = a;
  const ResInfo *itemB = b;
  if (itemA->id < itemB->id) return -1;
  if (itemA->id > itemB->id) return 1;
  return 0;
}

/* item names, null-terminated in map order, as a normal data block with ID 0 */
static ResInfo MakeNamesItem(Manifest *manifest)
{
  ResInfo info = {0};
  u32 namesLen = 0;
  for (u32 i = 0; i < manifest->count; i++) {
    namesLen += strlen(manifest->items[i].name) + 1;
  }

  info.id = 0;
  info.size = sizeof(u32) + namesLen;
  info.data = malloc(info.size);
  WriteHeader(info.data, ResHeader(namesLen, Uncompressed, 0));

  u8 *cur = info.data + sizeof(u32);
  for (u32 i = 0; i < manifest->count; i++) {
    u32 len = strlen(manifest->items[i].name) + 1;
    memcpy(cur, manifest->items[i].name, len);
    cur += len;
  }
  return info;
}

/*
Usage:
  rmake Manifest [-n] [-s sizes.txt]   pack the manifest's resources to stdout
  rmake -c card.txt symbols.txt        pack one card file to stdout, against a
                                       fixed symbol table (for NFC tags)

The symbol table lives beside the manifest (symbols.txt); a build appends
the symbols it adds. -s writes each card payload's size.
*/
int main(int argc, char *argv[])
{
  if (argc >= 4 && strcmp(argv[1], "-c") == 0) {
    LoadSymbols(argv[3]);
    FreezeSymbols(true);
    u32 len;
    u8 *payload = PackCardFile(argv[2], &len);
    fwrite(payload, len, 1, stdout);
    return 0;
  }
  if (argc < 2) {
    fprintf(stderr, "Usage: rmake Manifest [-n] [-s sizes.txt] | rmake -c card.txt symbols.txt\n");
    return 1;
  }
  bool emitNames = false;
  char *sizesPath = NULL;
  for (int a = 2; a < argc; a++) {
    if (strcmp(argv[a], "-n") == 0) emitNames = true;
    else if (strcmp(argv[a], "-s") == 0 && a + 1 < argc) sizesPath = argv[++a];
  }

  char symbolsPath[1024];
  snprintf(symbolsPath, sizeof symbolsPath, "%s/symbols.txt", dirname(strdup(argv[1])));
  LoadSymbols(symbolsPath);

  Manifest *manifest = ParseManifest(argv[1]);

  for (u32 i = 0; i < manifest->count; i++) {
    EncodeItem(&manifest->items[i]);
  }

  // each description becomes its own compressed resource
  for (u32 i = 0; i < NumDescriptions(); i++) {
    ResInfo descInfo = {0};
    char *text;
    u32 len;
    GetDescriptionInfo(i, &descInfo.name, &text, &len);
    descInfo.id = Hash(descInfo.name, strlen(descInfo.name));
    descInfo.size = CompressLZSS(text, len, &descInfo.data);
    ManifestAppend(manifest, descInfo);
  }

  ManifestAppend(manifest, SymbolsResource());
  SaveSymbols();
  if (sizesPath) WriteCardSizes(sizesPath);

  char *strs;
  u32 strLen = GetStrings(&strs);
  if (strLen > 0) {
    ResInfo stringInfo = {0};
    stringInfo.name = "Strings";
    stringInfo.id = Hash(stringInfo.name, strlen(stringInfo.name));
    stringInfo.size = sizeof(u32) + strLen;
    stringInfo.data = malloc(stringInfo.size);
    WriteHeader(stringInfo.data, ResHeader(strLen, Uncompressed, 0));
    memcpy(stringInfo.data + sizeof(u32), strs, strLen);
    ManifestAppend(manifest, stringInfo);
  }

  qsort(manifest->items, manifest->count, sizeof(ResInfo), CompareItems);

  for (u32 i = 0; i < manifest->count; i++) {
    if (manifest->items[i].id == 0 || manifest->items[i].id == 0xFFFFFFFF) {
      fprintf(stderr, "\"%s\" hashes to a reserved ID\n", manifest->items[i].name);
      return 1;
    }
    if (i > 0 && manifest->items[i].id == manifest->items[i-1].id) {
      fprintf(stderr, "ID collision between \"%s\" and \"%s\"\n",
              manifest->items[i-1].name, manifest->items[i].name);
      return 1;
    }
  }

  if (emitNames) {
    // names sort first (ID 0), and don't include their own entry
    ResInfo namesInfo = MakeNamesItem(manifest);
    ManifestAppend(manifest, namesInfo);
    qsort(manifest->items, manifest->count, sizeof(ResInfo), CompareItems);
  }

  // lay out the archive: header, map with end-of-file sentinel, data blocks
  u32 count = manifest->count;
  u32 offset = sizeof(ResFile) + sizeof(ResMapItem)*(count + 1);
  u32 *offsets = malloc(sizeof(u32)*count);
  for (u32 i = 0; i < count; i++) {
    offsets[i] = offset;
    offset += Align(manifest->items[i].size, 4);
  }
  u32 total = offset;

  u8 *file = calloc(1, total);
  ResFile *resFile = (ResFile*)file;
  memcpy(resFile->magic, "RES", 4);
  resFile->flags = 0;
  resFile->crc32 = 0;
  resFile->count = count;
  for (u32 i = 0; i < count; i++) {
    resFile->resMap[i].id = manifest->items[i].id;
    resFile->resMap[i].offset = offsets[i];
    memcpy(file + offsets[i], manifest->items[i].data, manifest->items[i].size);
  }
  resFile->resMap[count].id = 0xFFFFFFFF;
  resFile->resMap[count].offset = total;

  resFile->crc32 = CRC32(file, total);
  fwrite(file, total, 1, stdout);

  return 0;
}
