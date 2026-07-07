#include "kit/init.h"
#include "kit/hardware.h"
#include "kit/interrupt.h"
#include "kit/time.h"
#include "kit/debug.h"

void InitKit(void)
{
#ifdef DEBUG
  EnableDebug();
#endif
  OnInterrupt(INT_VBLANK, UpdateTime);
  GraphicsMode(3); // full frame bitmap mode
  ObjMapMode(ObjMap1D); // tile map layout
  ShowLayer(DISP_BG2); // enable the only BG layer in mode 3
  ShowLayer(DISP_OBJ); // enable sprite layer
}
