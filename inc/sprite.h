#pragma once

#define SpriteSize8x8    0x0
#define SpriteSize16x16  0x4
#define SpriteSize32x32  0x8
#define SpriteSize64x64  0xC
#define SpriteSize16x8   0x1
#define SpriteSize32x8   0x5
#define SpriteSize32x16  0x9
#define SpriteSize64x32  0xD
#define SpriteSize8x16   0x2
#define SpriteSize8x32   0x6
#define SpriteSize16x32  0xA
#define SpriteSize32x64  0xE

typedef struct {
  u32 size;
  u32 palette;  // OBJ palette bank this sprite's colors live in
  u32 speed;
  u32 numFrames; // reserved capacity; frames[] must have this many entries
  u16 frames[]; // base tile of each frame (contiguous for dynamically loaded tiles)
} SpriteDef;

typedef struct {
  u32 next;
  u32 curFrame;
  u32 numFrames;  // frames actually loaded (<= def->numFrames)
  SpriteDef *def;
} Sprite;

void InitSpritesheet(char *tileSheet);

u32 NewSprite(SpriteDef *def);
void FreeSprite(u32 sprite);

void PlaceSprite(u32 sprite, i16 x, i16 y);
void FlipSprite(u32 sprite, bool x, bool y);
void ShowSprite(u32 sprite);
void HideSprite(u32 sprite);
void AdvanceSprite(u32 sprite);
void SetSpriteFrame(u32 sprite, u32 frame);
void SetSpriteTiles(u32 sprite, char *tileSheet);

// the static spritesheet loads into OBJ VRAM starting here (mode 3 exposes
// only OBJ tiles 512..1023); DrawTile numbers are absolute from this base
#define SHEET_TILE_BASE 512

void DrawTile(u16 tileNum, i16 x, i16 y);
