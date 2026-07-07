#pragma once
#include "canvas.h"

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
  u32 numFrames;
  u16 frames[]; // base tile of each frame
} SpriteDef;

typedef struct {
  u32 next;
  u32 curFrame;
  SpriteDef *def;
} Sprite;

void InitSprites(char *tileSheet);

u32 NewSprite(SpriteDef *def);
void FreeSprite(u32 sprite);

void PlaceSprite(u32 sprite, i16 x, i16 y);
void FlipSprite(u32 sprite, bool x, bool y);
void ShowSprite(u32 sprite);
void HideSprite(u32 sprite);
void AdvanceSprite(u32 sprite);
void SetSpriteTiles(u32 sprite, char *tileSheet);






#if 0

void SetPalette(u32 n, u8 *colors, u32 numColors, u32 depth);
void SetPaletteColor(u32 palette, u32 index, u16 color);

void InitObj(u32 obj);
void PlaceObj(u32 obj, i16 x, i16 y);

#define ObjShow   0x0
#define ObjTfm    0x1
#define ObjHide   0x2
#define ObjTfmDbl 0x3
void SetObjDisplay(u32 obj, u32 display);
#define ShowObj(obj) SetObjDisplay(obj, ObjShow)
#define HideObj(obj) SetObjDisplay(obj, ObjHide)

#define ObjModeNormal 0x0
#define ObjModeAlpha  0x1
#define ObjModeWindow 0x2
void SetObjMode(u32 obj, u32 mode);
void SetObjMosaic(u32 obj, bool enable);
void SetObjColors(u32 obj, bool hicolor);

void SetObjFlipH(u32 obj, bool flip);
void SetObjFlipV(u32 obj, bool flip);

void SetObjTfm(u32 obj, u8 attrNum);


void SetObjSize(u32 obj, u32 size);

void SetObjSprite(u32 obj, u32 tile);
void SetObjPriority(u32 obj, u32 priority);
void SetObjPalette(u32 obj, u32 palette);

void SetTfmScale(u8 tfm, i16 x, i16 y);

void LoadTiles(TGA *tga, Rect *src, u32 tileNum);
void SetTiles(TGA *tga);

void InitSprite(AnimatedSprite *sprite, u32 size, u32 speed, u32 numFrames, SpriteFrame *frames);
void AssignSprite(u32 obj, AnimatedSprite *sprite);
bool UpdateSprite(u32 obj);
void SetSpriteFrame(u32 obj, u32 frame);
void UpdateSprites(void);
#endif
