#include <stdlib.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#include <gsKit.h>
#include <dmaKit.h>
#include "textures.h"

#define W 640
#define H 448
#define BX 150
#define GAP 130
#define PW 64
#define NP 3
#define RGBA(r,g,b,a) GS_SETREG_RGBAQ(r,g,b,a,0x00)

static GSGLOBAL *gs;
static GSTEXTURE tBird, tPipe, tBg;
static char padBuf[256] __attribute__((aligned(64)));

static void load_tex(GSTEXTURE *t, const unsigned char *d, int w, int h, int f) {
  t->Width = w; t->Height = h; t->PSM = GS_PSM_CT32;
  t->Mem = (void *)d; t->Filter = f;
  t->Vram = gsKit_vram_alloc(gs, gsKit_texture_size(w, h, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
  gsKit_texture_upload(gs, t);
}

static void rect(float x1, float y1, float x2, float y2, u64 c) {
  gsKit_prim_sprite(gs, x1, y1, x2, y2, 3, c);
}

static const int seg[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
static void digit(int d, float x, float y, u64 c) {
  int m = seg[d]; float w = 22, h = 20, t = 5;
  if (m & 1)  rect(x, y, x+w, y+t, c);
  if (m & 2)  rect(x+w-t, y, x+w, y+h, c);
  if (m & 4)  rect(x+w-t, y+h, x+w, y+2*h, c);
  if (m & 8)  rect(x, y+2*h-t, x+w, y+2*h, c);
  if (m & 16) rect(x, y+h, x+t, y+2*h, c);
  if (m & 32) rect(x, y, x+t, y+h, c);
  if (m & 64) rect(x, y+h-t/2, x+w, y+h+t/2, c);
}
static void number(int n, float x, float y) {
  u64 c = RGBA(255,255,255,128);
  if (n >= 100) digit((n/100)%10, x-60, y, c);
  if (n >= 10)  digit((n/10)%10, x-30, y, c);
  digit(n%10, x, y, c);
}

static float by, vy, px[NP], gy[NP];
static int pscored[NP], score, state; /* 0 siap, 1 main, 2 mati */

static void reset(void) {
  by = H/2 - 16; vy = 0; score = 0; state = 0;
  for (int i = 0; i < NP; i++) {
    px[i] = W + 100 + i*220; gy[i] = 80 + rand() % 160; pscored[i] = 0;
  }
}

int main(void) {
  SifInitRpc(0);
  SifLoadModule("rom0:SIO2MAN", 0, NULL);
  SifLoadModule("rom0:PADMAN", 0, NULL);
  padInit(0);
  padPortOpen(0, 0, padBuf);
  while (padGetState(0,0) != PAD_STATE_STABLE && padGetState(0,0) != PAD_STATE_FINDCTP1) {}

  dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
  dmaKit_chan_init(DMA_CHANNEL_GIF);
  gs = gsKit_init_global();
  gs->PSM = GS_PSM_CT32;
  gs->ZBuffering = GS_SETTING_OFF;
  gs->DoubleBuffering = GS_SETTING_ON;
  gs->PrimAlphaEnable = GS_SETTING_ON;
  gsKit_init_screen(gs);
  gsKit_mode_switch(gs, GS_PERSISTENT);
  gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0,1,0,1,0), 0);
  gsKit_vram_clear(gs);

  load_tex(&tBird, bird_px, bird_w, bird_h, GS_FILTER_NEAREST);
  load_tex(&tPipe, pipe_px, pipe_w, pipe_h, GS_FILTER_NEAREST);
  load_tex(&tBg,   bg_px,   bg_w,   bg_h,   GS_FILTER_LINEAR);

  u64 white = RGBA(128,128,128,128);
  int oldR1 = 0, oldR2 = 0, paused = 0, frame = 0;
  struct padButtonStatus b;
  reset();

  while (1) {
    int R1 = 0, R2 = 0;
    if (padGetState(0,0) == PAD_STATE_STABLE && padRead(0,0,&b)) {
      u32 p = 0xffff ^ b.btns;
      R1 = (p & PAD_R1) != 0; R2 = (p & PAD_R2) != 0;
    }
    int r1p = R1 && !oldR1, r2p = R2 && !oldR2;
    oldR1 = R1; oldR2 = R2;
    frame++;

    if (r2p && state == 1) paused = !paused;

    if (r1p && !paused) {
      if (state == 0) { state = 1; vy = -6.5f; }
      else if (state == 1) vy = -6.5f;
      else if (state == 2) reset();
    }

    if (state == 0) by = H/2 - 16 + (frame % 60 < 30 ? frame % 30 : 30 - frame % 30) * 0.6f;

    if (state == 1 && !paused) {
      vy += 0.35f; by += vy;
      for (int i = 0; i < NP; i++) {
        px[i] -= 2.5f;
        if (px[i] < -PW) {
          float mx = 0; for (int j = 0; j < NP; j++) if (px[j] > mx) mx = px[j];
          px[i] = mx + 220; gy[i] = 80 + rand() % 160; pscored[i] = 0;
        }
        if (!pscored[i] && px[i] + PW < BX) { pscored[i] = 1; score++; }
        if (BX+28 > px[i] && BX+4 < px[i]+PW && (by+4 < gy[i] || by+28 > gy[i]+GAP)) state = 2;
      }
      if (by > H - 32 || by < -20) state = 2;
    }

    gsKit_clear(gs, RGBA(0,0,0,0));
    gsKit_prim_sprite_texture(gs, &tBg, 0,0, 0,0, W,H, tBg.Width,tBg.Height, 1, white);
    for (int i = 0; i < NP; i++) {
      gsKit_prim_sprite_texture(gs, &tPipe, px[i],0, 0,tPipe.Height, px[i]+PW,gy[i], tPipe.Width,0, 2, white);
      gsKit_prim_sprite_texture(gs, &tPipe, px[i],gy[i]+GAP, 0,0, px[i]+PW,H-20, tPipe.Width,tPipe.Height, 2, white);
    }
    gsKit_prim_sprite_texture(gs, &tBird, BX,by, 0,0, BX+32,by+32, tBird.Width,tBird.Height, 3, white);
    number(score, W/2, 20);
    if (paused) { rect(W/2-30,180,W/2-10,260,RGBA(255,255,255,100)); rect(W/2+10,180,W/2+30,260,RGBA(255,255,255,100)); }
    if (state == 2) rect(W/2-80, H/2-4, W/2+80, H/2+4, RGBA(255,60,60,100));

    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
  }
  return 0;
}
