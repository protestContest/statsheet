#include "sprite.h"
#include "kit.h"

#define NUM_OBJS  128

// tile rows of the static sheet kept resident (32 tiles each); the rest of
// OBJ VRAM from tile FIRST_FREE_TILE up is available for dynamic tiles
#define STATIC_SHEET_ROWS 2
#define FIRST_FREE_TILE   (SHEET_TILE_BASE + STATIC_SHEET_ROWS*32)

#define ObjShow   0x0
#define ObjHide   0x2

// OAM attribute writers

static void InitObj(u32 obj)
{
  OAM[obj*4] = 0;
  OAM[obj*4+1] = 0;
  OAM[obj*4+2] = 0;
}

static void PlaceObj(u32 obj, i16 x, i16 y)
{
  OAM[obj*4] = SetBits(OAM[obj*4], 0x00FF, y);
  OAM[obj*4+1] = SetBits(OAM[obj*4+1], 0x01FF, x);
}

static void SetObjDisplay(u32 obj, u32 display)
{
  OAM[obj*4] = SetBits(OAM[obj*4], 0x0300, display << 8);
}

static void SetObjFlipH(u32 obj, bool flip)
{
  OAM[obj*4+1] = SetBits(OAM[obj*4+1], 0x1000, flip << 12);
}

static void SetObjFlipV(u32 obj, bool flip)
{
  OAM[obj*4+1] = SetBits(OAM[obj*4+1], 0x2000, flip << 13);
}

static void SetObjSize(u32 obj, u32 size)
{
  OAM[obj*4] = SetBits(OAM[obj*4], 0xC000, size << 14);
  OAM[obj*4+1] = SetBits(OAM[obj*4+1], 0xC000, size << 12);
}

static void SetObjSprite(u32 obj, u32 tile)
{
  OAM[obj*4+2] = SetBits(OAM[obj*4+2], 0x03FF, tile);
}

static void SetObjPalette(u32 obj, u32 palette)
{
  OAM[obj*4+2] = SetBits(OAM[obj*4+2], 0xF000, palette << 12);
}

// Palettes

static void SetPaletteColor(u32 palette, u32 index, u16 color)
{
  OBJ_PALETTE[16*palette + index] = color;
}

static void SetPalette(u32 n, u8 *colors, u32 numColors, u32 depth)
{
  u16 color = BLACK;
  for (u32 i = 0; i < Min(numColors, 16); i++) {
    if (depth == 16) {
      color = ((u16*)colors)[i];
    } else if (depth == 24) {
      color = RGB(colors[i*3+2], colors[i*3+1], colors[i*3]);
    } else if (depth == 32) {
      color = RGB(colors[i*4+2], colors[i*4+1], colors[i*4]);
    }

    SetPaletteColor(n, i, color);
  }
}

// TGA tile loading (the static sprite sheet)

static void LoadTiles(TGA *tga, Rect *src, u32 tileNum)
{
  // Given a rect describing the source pixels, copies the pixel data into OBJ_VRAM.
  // OBJ_VRAM is laid out in sequential 8x8 tiles.

  u8 *pixels = ((u8*)tga->data) + tga->paletteSize*tga->paletteDepth/8;
  u32 width = tga->width;

  // Calculate number of tiles in the source rect
  u32 tilesWide = (src->right - src->left) / 8;
  u32 tilesHigh = (src->bottom - src->top) / 8;

  u32 *tileWords = (u32*)OBJ_VRAM;
  for (u32 ty = 0; ty < tilesHigh; ty++) {
    for (u32 tx = 0; tx < tilesWide; tx++) {
      u32 destTile = tileNum + ty*tilesWide + tx;
      for (u32 tileRow = 0; tileRow < 8; tileRow++) {
        u8 *row = pixels + (src->top + ty*8 + tileRow)*width + src->left + tx*8;
        u32 word = 0;
        for (u32 i = 0; i < 8; i++) {
          word |= row[i] << 4*i;
        }
        tileWords[destTile*8 + tileRow] = word;
      }
    }
  }
}

// Sprite instances

static Sprite sprites[NUM_OBJS] = {0};

static Sprite *GetSprite(u32 sprite)
{
  Assert(sprite < NUM_OBJS && sprites[sprite].def);
  return &sprites[sprite];
}

void InitSpritesheet(char *tileSheet)
{
  for (u32 i = 0; i < NUM_OBJS; i++) {
    sprites[i].def = 0;
    InitObj(i);
    SetObjDisplay(i, ObjHide);
  }

  // In mode 3 only OBJ tiles 512..1023 exist. Load just the used rows of the
  // static sheet into bank 0; the rest of OBJ VRAM is left free for tiles
  // loaded dynamically at runtime (see SetSpriteTiles), such as the dice.
  TGA *tiles = GetResource(tileSheet);
  Assert(tiles);
  Rect r = {0, 0, tiles->width, STATIC_SHEET_ROWS*8};
  LoadTiles(tiles, &r, SHEET_TILE_BASE);
  SetPalette(0, (u8*)tiles->data, tiles->paletteSize, tiles->paletteDepth);
}

u32 NewSprite(SpriteDef *def)
{
  Assert(def && def->numFrames > 0);

  for (u32 i = 0; i < NUM_OBJS; i++) {
    if (sprites[i].def) continue;

    sprites[i].def = def;
    sprites[i].curFrame = 0;
    sprites[i].numFrames = def->numFrames;
    sprites[i].next = TickCount() + def->speed;

    InitObj(i);
    SetObjDisplay(i, ObjHide);
    SetObjSize(i, def->size);
    SetObjSprite(i, def->frames[0]);
    SetObjPalette(i, def->palette);
    return i;
  }

  Assert(false);
  return 0;
}

void FreeSprite(u32 sprite)
{
  GetSprite(sprite)->def = 0;
  SetObjDisplay(sprite, ObjHide);
}

void PlaceSprite(u32 sprite, i16 x, i16 y)
{
  GetSprite(sprite);
  PlaceObj(sprite, x, y);
}

void FlipSprite(u32 sprite, bool x, bool y)
{
  GetSprite(sprite);
  SetObjFlipH(sprite, x);
  SetObjFlipV(sprite, y);
}

void ShowSprite(u32 sprite)
{
  GetSprite(sprite);
  SetObjDisplay(sprite, ObjShow);
}

void HideSprite(u32 sprite)
{
  GetSprite(sprite);
  SetObjDisplay(sprite, ObjHide);
}

void SetSpriteFrame(u32 sprite, u32 frame)
{
  Sprite *s = GetSprite(sprite);
  s->curFrame = frame % s->numFrames;
  s->next = TickCount() + s->def->speed;
  SetObjSprite(sprite, s->def->frames[s->curFrame]);
}

void AdvanceSprite(u32 sprite)
{
  Sprite *s = GetSprite(sprite);
  u32 now = TickCount();
  if (now < s->next) return;

  s->next = now + s->def->speed;
  s->curFrame = (s->curFrame + 1) % s->numFrames;
  SetObjSprite(sprite, s->def->frames[s->curFrame]);
}

/*
Loads a packed sprite resource's tiles and palette for an existing sprite. The resource (see
tools/rmake/inc/pack_sprite.h) is:

- u32 flags: shape/size, bpp, color count, frame count
- u16 palette colors (entry 0/transparent omitted)
- padding to align to 4 bytes
- tile data blob, prefixed with a compression header (see res.h)

The tiles decompress directly into VRAM at the def's first base tile; frames are consecutive, so
the def's frame tiles must be contiguous with the resource's frame stride. The resource's frame
count becomes the sprite's live frame count (up to the def's reserved capacity), so one sprite can
be repointed at different animations. The palette loads into the def's bank, entries 1..numColors.
*/
void SetSpriteTiles(u32 sprite, char *tileSheet)
{
  Sprite *s = GetSprite(sprite);
  SpriteDef *def = s->def;

  u32 *res = GetResource(tileSheet);
  u32 flags = res[0];
  u32 size = flags & 0x0F;
  bool is8bpp = flags & 0x10;
  u32 numColors = (flags >> 8) & 0xFF;
  u32 numFrames = flags >> 16;

  Assert(size == def->size);
  Assert(numFrames <= def->numFrames);  // reserved capacity
  Assert(!is8bpp && numColors <= 15);

  u16 *palette = (u16*)(res + 1);
  for (u32 i = 0; i < numColors; i++) {
    SetPaletteColor(def->palette, i+1, palette[i]);
  }

  u8 *blob = ((u8*)palette) + Align(2*numColors, 4);
  Uncompress(blob, (u8*)OBJ_VRAM + def->frames[0]*32);

  // adopt the new animation and restart it on frame 0
  s->numFrames = numFrames;
  s->curFrame = 0;
  s->next = TickCount() + def->speed;
  SetObjSprite(sprite, def->frames[0]);
}

// Draws a 4bpp tile from the OBJ tilesheet directly onto the mode 3 bitmap,
// using OBJ palette bank 0 (the static sheet's). Color 0 is transparent.
// tileNum uses the same numbering as OAM (the static sheet starts at 512).
// Drawing goes through the canvas, so the draw state's origin and clip apply.
void DrawTile(u16 tileNum, i16 x, i16 y)
{
  u32 *tile = ((u32*)OBJ_VRAM) + tileNum*8;

  for (u32 row = 0; row < 8; row++) {
    u32 word = tile[row];
    for (u32 i = 0; i < 8; i++) {
      u32 color = (word >> 4*i) & 0xF;
      if (color == 0) continue;

      WritePixel(x + i, y + row, OBJ_PALETTE[color]);
    }
  }
}
