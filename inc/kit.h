#pragma once

// Hardware

// https://problemkaputt.de/gbatek.htm#gbamemorymap

// BIOS

extern void Reset(void);
extern void Halt(void);
extern void Stop(void);
extern void IntrWait(bool clearIF, u32 interrupts);
extern void VBlankIntrWait(void);



// LCD
#define REG_DISPCNT     *((volatile u16*)0x04000000)
#define GraphicsMode(n) do {REG_DISPCNT = (n) & 7;} while (0)
#define CurrentMode() (REG_DISPCNT & 7)
#define Flip() do {REG_DISPCNT = REG_DISPCNT ^ (1 << 4);} while (0)
#define HBlankFree(n) do {REG_DISPCNT = SetBit(REG_DISPCNT, 5, n);} while (0)

#define ObjMap2D 0
#define ObjMap1D 1
#define ObjMapMode(n) do {REG_DISPCNT = SetBit(REG_DISPCNT, 6, n);} while (0)
#define ForcedBlank(n) do {REG_DISPCNT = SetBit(REG_DISPCNT, 7, n);} while (0)
#define DISP_BG0    (1 << 8)
#define DISP_BG1    (1 << 9)
#define DISP_BG2    (1 << 10)
#define DISP_BG3    (1 << 11)
#define DISP_OBJ    (1 << 12)
#define DISP_WIN1   (1 << 13)
#define DISP_WIN2   (1 << 14)
#define DISP_WINOBJ (1 << 15)
#define ShowLayer(n) do {REG_DISPCNT |= (n);} while (0)
#define HideLayer(n) do {REG_DISPCNT &= ~(n);} while (0)
#define ScreenOff() do {REG_DISPCNT &= ~(0xFF00);} while (0)

#define REG_DISPSTAT    *((volatile u16*)0x04000004)
#define LCD_VBLANK_IRQ  (1 << 3)
#define LCD_HBLANK_IRQ  (1 << 4)
#define LCD_VCOUNT_IRQ  (1 << 5)
#define REG_VCOUNT      *((volatile u16*)0x04000006)
#define REG_BG0CNT      *((volatile u16*)0x04000008)
#define REG_BG1CNT      *((volatile u16*)0x0400000A)
#define REG_BG2CNT      *((volatile u16*)0x0400000C)
#define REG_BG3CNT      *((volatile u16*)0x0400000E)
#define REG_BG0HOFS     *((volatile u16*)0x04000010)
#define REG_BG0VOFS     *((volatile u16*)0x04000012)
#define REG_BG1HOFS     *((volatile u16*)0x04000014)
#define REG_BG1VOFS     *((volatile u16*)0x04000016)
#define REG_BG2HOFS     *((volatile u16*)0x04000018)
#define REG_BG2VOFS     *((volatile u16*)0x0400001A)
#define REG_BG3HOFS     *((volatile u16*)0x0400001C)
#define REG_BG3VOFS     *((volatile u16*)0x0400001E)
#define REG_BG2PA       *((volatile u16*)0x04000020)
#define REG_BG2PB       *((volatile u16*)0x04000022)
#define REG_BG2PC       *((volatile u16*)0x04000024)
#define REG_BG2PD       *((volatile u16*)0x04000026)
#define REG_BG2X        *((volatile u32*)0x04000028)
#define REG_BG2Y        *((volatile u32*)0x0400002C)
#define REG_BG3PA       *((volatile u16*)0x04000030)
#define REG_BG3PB       *((volatile u16*)0x04000032)
#define REG_BG3PC       *((volatile u16*)0x04000034)
#define REG_BG3PD       *((volatile u16*)0x04000036)
#define REG_BG3X        *((volatile u32*)0x04000038)
#define REG_BG3Y        *((volatile u32*)0x0400003C)
#define REG_WIN0H       *((volatile u16*)0x04000040)
#define REG_WIN1H       *((volatile u16*)0x04000042)
#define REG_WIN0V       *((volatile u16*)0x04000044)
#define REG_WIN1V       *((volatile u16*)0x04000046)
#define REG_WININ       *((volatile u16*)0x04000048)
#define REG_WINOUT      *((volatile u16*)0x0400004A)
#define REG_MOSAIC      *((volatile u16*)0x0400004C)
#define REG_BLDCNT      *((volatile u16*)0x04000050)
#define REG_BLDALPHA    *((volatile u16*)0x04000052)
#define REG_BLDY        *((volatile u16*)0x04000054)

// Mode 3
#define VRAM            ((u16*)0x06000000)
#define VRAM_END        ((u16*)0x06018000)
#define VRAM_WORDS      19200



// Sound
#define REG_SOUND1CNT_L *((volatile u16*)0x04000060)
#define REG_SOUND1CNT_H *((volatile u16*)0x04000062)
#define REG_SOUND1CNT_X *((volatile u16*)0x04000064)
#define REG_SOUND2CNT_L *((volatile u16*)0x04000068)
#define REG_SOUND2CNT_H *((volatile u16*)0x0400006C)
#define REG_SOUND3CNT_L *((volatile u16*)0x04000070)
#define REG_SOUND3CNT_H *((volatile u16*)0x04000072)
#define REG_SOUND3CNT_X *((volatile u16*)0x04000074)
#define REG_SOUND4CNT_L *((volatile u16*)0x04000078)
#define REG_SOUND4CNT_H *((volatile u16*)0x0400007C)
#define REG_SOUNDCNT_L  *((volatile u16*)0x04000080)
#define REG_SOUNDCNT_H  *((volatile u16*)0x04000082)
#define REG_SOUNDCNT_X  *((volatile u16*)0x04000084)
#define REG_SOUNDBIAS   *((volatile u16*)0x04000088)
#define REG_WAVE_RAM    *((volatile u16*)0x04000090)
#define REG_FIFO_A      *((volatile u32*)0x040000A0)
#define REG_FIFO_B      *((volatile u32*)0x040000A4)



// DMA
#define REG_DMA0SAD     *((volatile u32*)0x040000B0)
#define REG_DMA0DAD     *((volatile u32*)0x040000B4)
#define REG_DMA0CNT_L   *((volatile u16*)0x040000B8)
#define REG_DMA0CNT_H   *((volatile u16*)0x040000BA)
#define REG_DMA1SAD     *((volatile u32*)0x040000BC)
#define REG_DMA1DAD     *((volatile u32*)0x040000C0)
#define REG_DMA1CNT_L   *((volatile u16*)0x040000C4)
#define REG_DMA1CNT_H   *((volatile u16*)0x040000C6)
#define REG_DMA2SAD     *((volatile u32*)0x040000C8)
#define REG_DMA2DAD     *((volatile u32*)0x040000CC)
#define REG_DMA2CNT_L   *((volatile u16*)0x040000D0)
#define REG_DMA2CNT_H   *((volatile u16*)0x040000D2)
#define REG_DMA3SAD     *((volatile u32*)0x040000D4)
#define REG_DMA3DAD     *((volatile u32*)0x040000D8)
#define REG_DMA3CNT_L   *((volatile u16*)0x040000DC)
#define REG_DMA3CNT_H   *((volatile u16*)0x040000DE)



// Timers
#define REG_TM0CNT      *((volatile u32*)0x04000100)
#define REG_TM0CNT_L    *((volatile u16*)0x04000100)
#define REG_TM0CNT_H    *((volatile u16*)0x04000102)
#define REG_TM1CNT      *((volatile u32*)0x04000104)
#define REG_TM1CNT_L    *((volatile u16*)0x04000104)
#define REG_TM1CNT_H    *((volatile u16*)0x04000106)
#define REG_TM2CNT      *((volatile u32*)0x04000108)
#define REG_TM2CNT_L    *((volatile u16*)0x04000108)
#define REG_TM2CNT_H    *((volatile u16*)0x0400010A)
#define REG_TM3CNT      *((volatile u32*)0x0400010C)
#define REG_TM3CNT_L    *((volatile u16*)0x0400010C)
#define REG_TM3CNT_H    *((volatile u16*)0x0400010E)



// Serial 1
#define REG_SIODATA32   *((volatile u32*)0x04000120)
#define REG_SIOMULTI0   *((volatile u16*)0x04000120)
#define REG_SIOMULTI1   *((volatile u16*)0x04000122)
#define REG_SIOMULTI2   *((volatile u16*)0x04000124)
#define REG_SIOMULTI3   *((volatile u16*)0x04000126)
#define REG_SIOCNT      *((volatile u16*)0x04000128)
#define REG_SIOMLT_SEND *((volatile u16*)0x0400012A)
#define REG_SIODATA8    *((volatile u16*)0x0400012A)



// Keypad
#define REG_KEYINPUT    *((volatile u16*)0x04000130)
#define REG_KEYCNT      *((volatile u16*)0x04000132)



// Serial 2
#define REG_RCNT        *((volatile u16*)0x04000134)
#define REG_IR          *((volatile u16*)0x04000136)
#define REG_JOYCNT      *((volatile u16*)0x04000140)
#define REG_JOY_RECV    *((volatile u16*)0x04000150)
#define REG_JOY_TRANS   *((volatile u16*)0x04000154)
#define REG_JOYSTAT     *((volatile u16*)0x04000158)



// Interrupts
#define REG_IME         *((volatile u16*)0x04000208)
#define REG_IE          *((volatile u16*)0x04000200)
#define REG_IF          *((volatile u16*)0x04000202)
#define REG_BIOSIF      *((volatile u16*)0x03007FF8)
#define ISR             *(void* volatile*)0x03007FFC
#define INT_VBLANK      (1 << 0)
#define INT_HBLANK      (1 << 1)
#define INT_VCOUNT      (1 << 2)
#define INT_TIMER0      (1 << 3)
#define INT_TIMER1      (1 << 4)
#define INT_TIMER2      (1 << 5)
#define INT_TIMER3      (1 << 6)
#define INT_SERIAL      (1 << 7)
#define INT_DMA0        (1 << 8)
#define INT_DMA1        (1 << 9)
#define INT_DMA2        (1 << 10)
#define INT_DMA3        (1 << 11)
#define INT_KEYPAD      (1 << 12)
#define INT_GAMEPAK     (1 << 13)



// Objects
#define OAM             ((volatile u16*)0x07000000)
#define OBJ_VRAM        ((volatile u16*)0x06010000)
#define BG_PALETTE      ((volatile u16*)0x05000000)
#define OBJ_PALETTE     ((volatile u16*)0x05000200)



// Save data
#define SAVE_DATA       ((volatile u8*)0x0E000000)





























// Init & Debug

void InitKit(void);

#define Assert(cond)  (void)((cond) || (AssertFail(__FILE__, __LINE__, #cond),0))
#define AssertMsg(cond, msg)  (void)((cond) || (AssertFail(__FILE__, __LINE__, msg),0))

bool EnableDebug(void);
void Log(char *msg);
void LogNum(i32 num);
void LogHex(u32 hex);
void Error(char *msg);

void AssertFail(char *file, u32 line, char *msg);

// The game registers a resolver naming the card code currently running
// ("Card.attr", or nil), shown on the assert screen and logged on failure.
void SetCrashContextFn(char *(*fn)(void));

// Str

#define IsSpace(c)      ((c) == ' ' || (c) == '\t')
#define IsWhitespace(c) (IsSpace(c) || (c) == '\n')
#define IsDigit(c)      ((c) >= '0' && (c) <= '9')
#define IsUppercase(c)  ((c) >= 'A' && (c) <= 'Z')
#define IsLowercase(c)  ((c) >= 'a' && (c) <= 'z')
#define IsAlpha(c)      (IsUppercase(c) || IsLowercase(c))
#define IsSymChar(c)    (IsDigit(c) || IsAlpha(c))

void ClearStr(char *str);
u32 StrLen(char *str);
u32 NumDigits(i32 num, i32 base);
char *NumToString(i32 num, char *str);
char *HexToString(i32 num, char *str);
char *FormatStr(char *buf, char *str, u32 maxLen);
char *FormatInt(char *buf, i32 num, u32 maxLen);
char *StrCat(char *a, char *b);
char *StrAppend(char *cur, char *end, char *s);  // bounded; end = buf + size - 1
u32 ParseInt(char **s);
bool StrEq(char *s1, char *s2);
i32 CompareStr(char *s1, char *s2);

// interned strings: hash → address of the string's bytes, wherever they live
bool RegisterString(char *str);  // true when new; known strings keep their text
void UnregisterString(u32 hash);
u32 InternString(char *str, u32 len);
char *LookupString(u32 hash);  // GetString without the assert; nil if unknown
void FreezeStrings(u32 extra);  // after boot: the boot strings packed, room for extra more
char *GetString(u32 hash);

// Hashmap

typedef struct {
  u32 capacity;
  u32 count;
  struct MapBucket *buckets;
} HashMap;

#define EmptyHashMap {0, 0, 0}

void InitHashMap(HashMap *map);
void DestroyHashMap(HashMap *map);
void HashMapSet(HashMap *map, u32 key, u32 value);
bool HashMapContains(HashMap *map, u32 key);
u32 HashMapGet(HashMap *map, u32 key);
bool HashMapFetch(HashMap *map, u32 key, u32 *value);
void HashMapDelete(HashMap *map, u32 key);
void HashMapReserve(HashMap *map, u32 count);  // size for count entries
u32 HashMapKey(HashMap *map, u32 n);
bool HashMapNext(HashMap *map, u32 *cursor, u32 *key, u32 *value);  // cursor from 0

// Graphics

typedef enum {dirV, dirH} VHSelect;
typedef enum {dirUp, dirDown, dirLeft, dirRight} Direction;

typedef struct {
  i16 v;
  i16 h;
} Point;

typedef struct {
  i16 left;
  i16 top;
  i16 right;
  i16 bottom;
} Rect;

typedef struct {
  Point pos;
  Point size;
  u16 color;
} PenState;

typedef struct __attribute__((packed)) {
  u8 header[5];
  u16 paletteSize;
  u8 paletteDepth;
  u16 x;
  u16 y;
  u16 width;
  u16 height;
  u8 depth;
  u8 description;
  u16 data[];
} TGA;

#define SCREEN_W 240
#define SCREEN_H 160

#define PixelAt(x, y)     VRAM[(x) + (y)*SCREEN_W]
#define RGB(r, g, b) ((((r)>>3) & 0x1F) | ((((g)>>3) & 0x1F) << 5) | ((((b)>>3) & 0x1F) << 10))
#define BLACK   RGB(0, 0, 0)
#define DK_GRAY RGB(64, 64, 64)
#define GRAY    RGB(128, 128, 128)
#define LT_GRAY RGB(192, 192, 192)
#define WHITE   RGB(255, 255, 255)
#define RED     RGB(255, 0, 0)
#define GREEN   RGB(0, 255, 0)
#define BLUE    RGB(0, 0, 255)

void ClearScreen(void);

// draw a PackImage resource at (x, y), clipped to the screen; pixels with
// bit 15 set are transparent (the existing frame shows through)
void DrawImage(char *name, i16 x, i16 y);

Point GetPen(void);
void GetPenState(PenState *pen);
void PenSize(u16 h, u16 v);
void SetColor(u16 color);
void SetBackground(u16 color);
void MoveTo(i16 x, i16 y);
void Move(i16 dx, i16 dy);
void LineTo(i16 x, i16 y);
void Line(i16 dx, i16 dy);
void SetRect(Rect *rect, i16 left, i16 top, i16 right, i16 bottom);
void FillRect(Rect *rect, u16 color);
void FrameRect(Rect *rect);
void EraseRect(Rect *rect);

void SectRect(Rect *rect, Rect *obj);
void UnionRect(Rect *rect, Rect *obj);
void OffsetRect(Rect *rect, i16 x, i16 y);
void InsetRect(Rect *rect, i16 x, i16 y);
bool PtInRect(Rect *rect, Point p);

i16 PtToAngle(Rect *r, Point pt);
void FrameArc(Rect *rect, i16 startAngle, i16 arcAngle);
void FillArc(Rect *rect, i16 startAngle, i16 arcAngle, u16 color);

void FrameRoundRect(Rect *rect, i16 ovalWidth, i16 ovalHeight);
void FillRoundRect(Rect *rect, i16 ovalWidth, i16 ovalHeight, u16 color);

void WritePixel(i16 x, i16 y, u16 color);

void ShowImage(TGA *image, i16 x, i16 y);

/*
All canvas drawing goes through a global draw state: an origin, added to every
coordinate, and a clip rect, outside which pixels are dropped. Callers that
change the state must save and restore it around their drawing:

  DrawState saved;
  GetDrawState(&saved);
  ClipRect(&bounds);
  OffsetOrigin(bounds.left, bounds.top);
  ... draw children in local coordinates ...
  SetDrawState(&saved);

ClipRect takes a rect in the current local coordinates and intersects, so a
child's clip can never escape its parent's. ClearScreen ignores the state.
*/

typedef struct {
  Point origin;
  Rect clip;
} DrawState;

void GetDrawState(DrawState *state);
void SetDrawState(DrawState *state);
void OffsetOrigin(i16 dx, i16 dy);
void ClipRect(Rect *rect);

/*
Update region: InvalRect marks a rect (in current local coordinates) as
needing repaint; the accumulated dirty rect is their screen-space union.
UpdateScreen (see view.h) repaints it, clipped, and clears it. RectVisible
tests whether any of a rect survives the current origin and clip — use it to
skip drawing whole views during a clipped repaint.
*/

void InvalRect(Rect *rect);
bool RectVisible(Rect *rect);
bool GetInvalRect(Rect *rect);
void ClearInvalRect(void);

// Shifts rect's pixels by (dx, dy) in the framebuffer and invalidates the
// uncovered area, so scrolling repaints only what the shift exposed.
void ScrollRect(Rect *rect, i16 dx, i16 dy);

// Input

#define BTN_A       (1 << 0)
#define BTN_B       (1 << 1)
#define BTN_SELECT  (1 << 2)
#define BTN_START   (1 << 3)
#define BTN_RIGHT   (1 << 4)
#define BTN_LEFT    (1 << 5)
#define BTN_UP      (1 << 6)
#define BTN_DOWN    (1 << 7)
#define BTN_R       (1 << 8)
#define BTN_L       (1 << 9)
#define BTN_DPAD    (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)
#define BTN_ANY     0x03FF

void SleepUntil(u16 keys);
void WaitForInput(void);
u16 GetInput(void);
void IdleSleep(u16 input);     // after 2 idle minutes: sleep until a button
void HoldIdleSleep(bool on);   // an info dialog is open: don't sleep

bool KeyPressed(u16 btn);
bool KeyReleased(u16 btn);
bool KeyFired(u16 btn);
void FlushInput(void);

// Interrupts

#define EnableInterrupts(enable) do {\
  REG_IME = (enable);\
} while (0)

void OnInterrupt(u16 interrupts, FnPtr handler);
void DisableInterrupts(u16 interrupts);
void VSync(void);

// Math

// BIOS
extern u16 Sqrt(u32 n);
extern u16 Atan(u16 tan);
extern u16 Atan2(u16 x, u16 y);

#define MAX_UINT  0xFFFFFFFF
#define MAX_INT   0x7FFFFFFF
#define MIN_INT   0x80000000

u32 Hash(void *data, u32 size);
u32 UDivMod(u32 n, u32 d, u32 *rem);  // unsigned divide; d = 0 gives 0
#define HashStr(s) Hash(s, StrLen(s))

void SeedRandom(u32 seed);
u32 Random(void);
u32 RandomBetween(u32 low, u32 high);

i32 Sin(i16 angle);
#define Cos(angle) Sin((angle) + 90)

// Mem

/*
numWords is rounded up to a multiple of 8
numWords is a 20-bit uint
src and dst must be word aligned
*/
extern void BlockFill(void *src, void *dst, u32 numWords);
extern void BlockCopy(void *src, void *dst, u32 numWords);

void *Alloc(u32 size);
u32 HeapUsed(void);  // bytes allocated, headers included
void *Realloc(void *ptr, u32 size);
void Free(void *ptr);
void Copy(void *src, void *dst, u32 size);
#define CopyStr(s, dst) Copy(s, dst, StrLen(s) + 1)  // with its NUL

// Res

/*
Binary resources are embedded in the ROM by including them in a resource file. The resource file is
generated at build time from all files in the "res" folder by the `rmake` command. See "res
archive.md" for the file format.
*/

enum {
  Uncompressed = 0,
  LZSS = 1,
  Huffman = 2,
  RunLength = 3,
  SubFilter = 8
};

typedef struct {
  u32 id;
  u32 offset;
} ResMapItem;

typedef struct {
  u8 magic[4];  // "RES\0"
  u32 flags;    // version and encryption; always 0 in version 0
  u32 crc32;    // standard CRC32 of the whole file, computed with this field set to 0
  u32 count;    // number of items, excluding the end-of-file sentinel
  ResMapItem resMap[];  // count entries sorted by id; resMap[count] is the end-of-file sentinel
  /* item data follows the map */
} ResFile;

/*
GetResource returns a resource's data. Uncompressed resources are returned as a pointer directly
into ROM; compressed resources are decompressed into a heap allocation. Either way the caller may
Free the result when done (Free ignores pointers outside the heap).

LoadResource does the same, but copies/decompresses into dst instead of allocating. When loading
into VRAM, the caller is responsible for knowing that its resource suits VRAM's write behavior
(halfword-aligned dst, even sizes; byte writes to OBJ VRAM are dropped).

Decompression is a single pass: the payload is returned verbatim. A caller whose resource was
packed with multiple passes (e.g. filtered then compressed) receives the inner blob - headers and
all - and runs the remaining passes itself.
*/
bool HasResource(char *name);
void *GetResource(char *name);
char *GetDescription(u32 descId);
void *LoadResource(char *name, void *dst);
u32 ResourceSize(char *name);
void *Uncompress(void *src, void *dst);

/*
On-device LZSS: compresses src into dst as a standard resource blob (u32
header, then the BIOS-format stream LZSSUnComp/Uncompress reads back).
dst must hold CompressBound(len) bytes; returns the blob's total size.
The save uses it to store the scanned card-def block compressed
(design.md "Data Cards").
*/
#define LZSSCompBound(len) ((len) + (len)/8 + 16)
u32 LZSSComp(u8 *src, u32 len, u8 *dst);


// BIOS

typedef struct {
  u16 srcLength;
  u8 srcBits; // 1, 2, 4, or 8
  u8 dstBits; // 1, 2, 4, 8, 16, or 32
  u32 dataOffset; // bit 31 is zero flag
} UnpackInfo;
extern void BitUnPack(void *src, void *dst, UnpackInfo *info);

/*
src is a pointer to a 32-bit header, followed by data.
Header format:
  Bit 0-3   Data size (must be 1 for Diff8bit, 2 for Diff16bit)
  Bit 4-7   Type (must be 8 for DiffFiltered)
  Bit 8-31  24bit size after decompression
*/
// Diff8bitUnFilter (SWI 16h) is byte-exact; the VRAM variant (SWI 17h)
// writes 16-bit units for display memory and drops an odd trailing byte.
// Diff16bit operates on halfword data — even sizes by construction —
// so it has no such split.
extern void Diff8bitUnFilter(void *src, void *dst);
extern void Diff8bitUnFilterVRAM(void *src, void *dst);
extern void Diff16bitUnFilter(void *src, void *dst);

typedef struct {
  u32 header;
    // Bit0-3   Data size in bit units (normally 4 or 8)
    // Bit4-7   Compressed type (must be 2 for Huffman)
    // Bit8-31  24bit size of decompressed data in bytes
  u8 treeSize; // Bit0-7   Size of Tree Table/2-1 (ie. Offset to Compressed Bitstream)
  u8 nodes[];
    // Root Node and Non-Data-Child Nodes are:
    //   Bit0-5  Offset to next child node,
    //           Next child node0 is at (CurrentAddr AND NOT 1)+Offset*2+2
    //           Next child node1 is at (CurrentAddr AND NOT 1)+Offset*2+2+1
    //   Bit6    Node1 End Flag (1=Next child node is data)
    //   Bit7    Node0 End Flag (1=Next child node is data)
    // Data nodes are (when End Flag was set in parent node):
    //   Bit0-7  Data (upper bits should be zero if Data Size is less than 8)
  // u32 bitstream[]; // Bit0-31  Node Bits (Bit31=First Bit)  (0=Node0, 1=Node1)
} HuffData;
extern void HuffUnComp(HuffData *src, void *dst);

typedef struct {
  u32 header;
    // Bit 0-3   Reserved (0)
    // Bit 4-7   Compressed type (must be 1 for LZSS)
    // Bit 8-31  Size of decompressed data
  struct {
    u8 blockTypes; // type of each block, MSB-first
    u8 blocks[8];
      // Block Type 0 - Uncompressed - Copy 1 Byte from Source to Dest
      //   Bit 0-7   One data byte to be copied to dest
      // Block Type 1 - Compressed - Copy N+3 Bytes from Dest-Disp-1 to Dest
      //   Bit 0-3   Disp MSBs
      //   Bit 4-7   Number of bytes to copy (minus 3)
      //   Bit 8-15  Disp LSBs
  } groups[];
} LZSSData;
// LZSSUnComp (SWI 11h) is byte-exact — the default. The VRAM variant
// (SWI 12h) writes 16-bit units for display memory, which takes no byte
// writes; it never flushes a lone trailing byte, so an ODD-size stream
// through it comes up one byte short — display destinations only
extern void LZSSUnComp(LZSSData *src, void *dst);
extern void LZSSUnCompVRAM(LZSSData *src, void *dst);

typedef struct {
  u32 header;
    // Bit 0-3   Reserved
    // Bit 4-7   Compressed type (must be 3 for run-length)
    // Bit 8-31  Size of decompressed data
  struct {
    u8 flag;
      // Bit 0-6   Expanded Data Length (uncompressed N-1, compressed N-3)
      // Bit 7     Flag (0=uncompressed, 1=compressed)
    u8 data[];  // N uncompressed bytes, or 1 byte repeated N times
  } data[];
} RLData;
// byte-exact (SWI 14h) / VRAM (SWI 15h): the same split as LZSS above
extern void RLUnComp(RLData *src, void *dst);
extern void RLUnCompVRAM(RLData *src, void *dst);

// Text

typedef struct {
  i16 ascent;
  i16 descent;
  i16 widMax;
  i16 leading;
} FontInfo;

void SetFont(char *name);
void GetFontInfo(FontInfo *info);
i16 LineHeight(void);
void Print(char *str);
void DrawChar(char c);
u32 CharWidth(char c);
u32 TextWidth(char *str);
u32 TextHeight(char *str);

// Time

u32 TickCount(void);
void UpdateTime(void);
void CheckTimeouts(void);
void SetTimeout(u32 dt, FnPtr fn);
void Delay(u32 ms);

// Vec

#define NewVec(type, max)     ResizeVec(0, max, sizeof(type))
#define FreeVec(vec)          ((vec) ? Free(RawVec(vec)),0 : 0)
#define VecCapacity(vec)      ((vec) ? RawVecCap(vec) : 0)
#define VecCount(vec)         ((vec) ? RawVecCount(vec) : 0)
#define VecPush(vec, val)     (VecMakeRoom(vec, 1), (vec)[RawVecCount(vec)++] = val)
#define VecPop(vec)           ((vec)[--RawVecCount(vec)])
#define GrowVec(vec, num)     (VecMakeRoom(vec, Max(1, num)), RawVecCount(vec) += num)
#define VecEnd(vec)           &(vec[RawVecCount(vec)])
#define VecTrunc(vec,n)       ((vec) ? RawVecCount(vec) = (n),0 : 0)
#define VecDelete(vec,i)      (DoVecDelete((u8*)vec, i, sizeof(*(vec))), RawVecCount(vec)--)
#define VecAt(vec,i)          (VecCount(vec) > 0 ? (vec) + i : 0)

#define RawVec(vec)           (((u32 *)vec) - 2)
#define RawVecCap(vec)        RawVec(vec)[0]
#define RawVecCount(vec)      RawVec(vec)[1]
#define VecHasRoom(vec, n)    (VecCount(vec) + (n) <= VecCapacity(vec))
#define VecMakeRoom(vec, n)   (VecHasRoom(vec, n) ? 0 : DoVecGrow(vec, n))
#define DoVecGrow(vec, n)     (*((void **)&(vec)) = ResizeVec((vec), (n), sizeof(*(vec))/* NOLINT */))

void *ResizeVec(void *vec, u32 numItems, u32 itemSize);
void DoVecDelete(u8 *vec, u32 index, u32 itemSize);
