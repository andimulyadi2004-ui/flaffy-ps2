#include <stdlib.h>
#include <math.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <iopheap.h>
#include <libpad.h>
#include <audsrv.h>
#include <gsKit.h>
#include <dmaKit.h>
#include "textures.h"
#include "sounds.h"

#ifndef SND
#define SND 0
#endif
#define W 640
#define H 448
#define GROUND 400
#define BX 170
#define GAP 135
#define PW 64
#define NP 3
#define FLAP -7.0f
#define RGBA(r,g,b,a) GS_SETREG_RGBAQ(r,g,b,a,0x00)
#define LT(t,n,f) load_tex(&t,n##_px,n##_w,n##_h,f)

extern unsigned char audsrv_irx[]; extern unsigned int size_audsrv_irx;
extern unsigned char freesd_irx[]; extern unsigned int size_freesd_irx;

static GSGLOBAL *gs;
static GSTEXTURE tB[3], tPipe, tBg, tCloud, tGround, tTitle, tReady, tOver, tPause, tPanel, tMedal;
static char padBuf[256] __attribute__((aligned(64)));
static int snd_ok = 0;

static void load_tex(GSTEXTURE *t, const unsigned char *d, int w, int h, int f) {
  t->Width = w; t->Height = h; t->PSM = GS_PSM_CT32;
  t->Mem = (void *)d; t->Filter = f;
  t->Vram = gsKit_vram_alloc(gs, gsKit_texture_size(w, h, GS_PSM_CT32), GSKIT_ALLOC_USERBUFFER);
  gsKit_texture_upload(gs, t);
}

static void snd_init(void) {
  int id, ret, useLibsd = (SND == 6), lvl = useLibsd ? 5 : SND;
  if (lvl < 1) return;
  SifInitIopHeap();
  SifLoadFileInit();
  if (lvl < 2) return;
  if (useLibsd) id = SifLoadModule("rom0:LIBSD", 0, NULL);
  else id = SifExecModuleBuffer(freesd_irx, size_freesd_irx, 0, NULL, &ret);
  if (id < 0 || lvl < 3) return;
  id = SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, &ret);
  if (id < 0 || lvl < 4) return;
  static SifRpcClientData_t cl __attribute__((aligned(64)));
  int ok = 0;
  for (int i = 0; i < 300 && !ok; i++) {
    if (SifBindRpc(&cl, AUDSRV_IRX, 0) >= 0 && cl.server != NULL) ok = 1;
    else for (volatile int k = 0; k < 200000; k++);
  }
  if (!ok || lvl < 5) return;
  if (audsrv_init() == 0) {
    struct audsrv_fmt_t f; f.bits = 16; f.freq = 22050; f.channels = 1;
    audsrv_set_format(&f); audsrv_set_volume(MAX_VOLUME); snd_ok = 1;
  }
}
static void play(const short *d, int n) {
  if (!snd_ok) return;
  audsrv_stop_audio();
  audsrv_play_audio((const char *)d, n * 2);
}

static void rect(float x1, float y1, float x2, float y2, int z, u64 c) {
  gsKit_prim_sprite(gs, x1, y1, x2, y2, z, c);
}
static void img(GSTEXTURE *t, float x, float y, float w, float h, int z, u64 c) {
  gsKit_prim_sprite_texture(gs, t, x, y, 0, 0, x + w, y + h, t->Width, t->Height, z, c);
}
static void draw_rot(GSTEXTURE *t, float cx, float cy, float w, float h, float a, u64 c) {
  float co = cosf(a), si = sinf(a), hw = w / 2, hh = h / 2;
  float xs[4] = {-hw, hw, -hw, hw}, ys[4] = {-hh, -hh, hh, hh}, X[4], Y[4];
  for (int i = 0; i < 4; i++) { X[i] = cx + xs[i]*co - ys[i]*si; Y[i] = cy + xs[i]*si + ys[i]*co; }
  gsKit_prim_quad_texture(gs, t, X[0],Y[0],0,0, X[1],Y[1],t->Width,0, X[2],Y[2],0,t->Height, X[3],Y[3],t->Width,t->Height, 4, c);
}

static const int seg[10] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F};
static void digit(int d, float x, float y, float s, u64 c) {
  int m = seg[d]; float w = 22*s, h = 20*s, t = 5*s; int z = 6;
  if (m & 1)  rect(x, y, x+w, y+t, z, c);
  if (m & 2)  rect(x+w-t, y, x+w, y+h, z, c);
  if (m & 4)  rect(x+w-t, y+h, x+w, y+2*h, z, c);
  if (m & 8)  rect(x, y+2*h-t, x+w, y+2*h, z, c);
  if (m & 16) rect(x, y+h, x+t, y+2*h, z, c);
  if (m & 32) rect(x, y, x+t, y+h, z, c);
  if (m & 64) rect(x, y+h-t/2, x+w, y+h+t/2, z, c);
}
static void number_r(int n, float xr, float y, float s, u64 c) {
  do { digit(n % 10, xr - 22*s, y, s, c); xr -= 30*s; n /= 10; } while (n > 0);
}
static void number(int n, float xr, float y, float s) {
  number_r(n, xr + 2, y + 2, s, RGBA(0,0,0,100));
  number_r(n, xr, y, s, RGBA(255,255,255,128));
}
static int digits(int n) { int c = 1; while (n >= 10) { n /= 10; c++; } return c; }

static float by, vy, ang, px[NP], gy[NP], cxs[3] = {60, 300, 520}, cys[3] = {40, 120, 70};
static float gx, speed, panelY, flash, shake;
static int pscored[NP], score, best, state, timer; /* 0 siap, 1 main, 2 mati, 3 game over */

static void reset(void) {
  by = H/2 - 30; vy = 0; ang = 0; score = 0; state = 0; timer = 0;
  speed = 2.5f; panelY = H + 10; flash = 0; shake = 0;
  for (int i = 0; i < NP; i++) { px[i] = W + 150 + i*230; gy[i] = 80 + rand() % 160; pscored[i] = 0; }
}
static void die(void) {
  state = 2; flash = 1.0f; shake = 8; vy = -5; timer = 0;
  if (score > best) best = score;
  play(snd_hit, SND_HIT_N);
}

static void stage(int r, int g, int b) {
  for (int i = 0; i < 90; i++) {
    gsKit_clear(gs, RGBA(r,g,b,0));
    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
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
  gsKit_mode_switch(gs, GS_ONESHOT);
  gsKit_set_primalpha(gs, GS_SETREG_ALPHA(0,1,0,1,0), 0);
  gsKit_vram_clear(gs);

  LT(tB[0], bird0, GS_FILTER_LINEAR); LT(tB[1], bird1, GS_FILTER_LINEAR); LT(tB[2], bird2, GS_FILTER_LINEAR);
  LT(tPipe, pipe, GS_FILTER_NEAREST); LT(tBg, bg, GS_FILTER_LINEAR);
  LT(tCloud, cloud, GS_FILTER_LINEAR); LT(tGround, ground, GS_FILTER_NEAREST);
  LT(tTitle, title, GS_FILTER_LINEAR); LT(tReady, ready, GS_FILTER_LINEAR);
  LT(tOver, over, GS_FILTER_LINEAR); LT(tPause, pause, GS_FILTER_LINEAR);
  LT(tPanel, panel, GS_FILTER_LINEAR); LT(tMedal, medal, GS_FILTER_LINEAR);

  u64 white = RGBA(128,128,128,128);
  static const int ws[4] = {0,1,2,1};
  int oldR1 = 0, oldR2 = 0, paused = 0, frame = 0;
  struct padButtonStatus b;
  for (int i = 0; i < 2; i++) {
    gsKit_clear(gs, RGBA(0,0,0,0));
    img(&tBg, 0, 0, W, H, 1, white);
    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
  }
  snd_init();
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
      if (state == 0) { state = 1; vy = FLAP; play(snd_flap, SND_FLAP_N); }
      else if (state == 1) { vy = FLAP; play(snd_flap, SND_FLAP_N); }
      else if (state == 3 && timer > 40) reset();
    }

    if (!paused) {
      timer++;
      for (int i = 0; i < 3; i++) { cxs[i] -= 0.4f; if (cxs[i] < -128) cxs[i] = W + rand() % 120; }
      if (state <= 1) { gx -= speed; if (gx <= -64) gx += 64; }

      if (state == 0) { by = H/2 - 30 + sinf(frame * 0.1f) * 8; ang = 0; }

      if (state == 1) {
        vy += 0.38f; if (vy > 9) vy = 9;
        by += vy;
        ang = vy * 0.07f; if (ang < -0.5f) ang = -0.5f; if (ang > 1.2f) ang = 1.2f;
        speed = 2.5f + score * 0.06f; if (speed > 4.5f) speed = 4.5f;
        if (by < 14) { by = 14; vy = 0; }
        for (int i = 0; i < NP; i++) {
          px[i] -= speed;
          if (px[i] < -PW) {
            float mx = 0; for (int j = 0; j < NP; j++) if (px[j] > mx) mx = px[j];
            px[i] = mx + 230; gy[i] = 80 + rand() % 160; pscored[i] = 0;
          }
          if (!pscored[i] && px[i] + PW < BX) { pscored[i] = 1; score++; play(snd_score, SND_SCORE_N); }
          if (BX+13 > px[i] && BX-13 < px[i]+PW && (by-11 < gy[i] || by+11 > gy[i]+GAP)) die();
        }
        if (state == 1 && by + 14 >= GROUND) { by = GROUND - 14; die(); }
      } else if (state == 2) {
        vy += 0.5f; by += vy;
        ang += 0.15f; if (ang > 1.57f) ang = 1.57f;
        if (by + 14 >= GROUND) { by = GROUND - 14; state = 3; timer = 0; shake = 5; }
      } else if (state == 3) {
        panelY += (150 - panelY) * 0.2f;
      }
      flash *= 0.9f; shake *= 0.85f;
    }

    float ox = shake > 0.3f ? ((rand() % 100) / 50.0f - 1) * shake : 0;
    float oy = shake > 0.3f ? ((rand() % 100) / 50.0f - 1) * shake : 0;

    gsKit_clear(gs, RGBA(0,0,0,0));
    img(&tBg, 0, 0, W, H, 1, white);
    for (int i = 0; i < 3; i++) img(&tCloud, cxs[i] + ox, cys[i] * 1.5f + oy, 128, 64, 1, white);
    for (int i = 0; i < NP; i++) {
      float x = px[i] + ox;
      gsKit_prim_sprite_texture(gs, &tPipe, x, oy, 0, gy[i], x+PW, gy[i]+oy, tPipe.Width, 0, 2, white);
      gsKit_prim_sprite_texture(gs, &tPipe, x, gy[i]+GAP+oy, 0, 0, x+PW, GROUND+oy, tPipe.Width, GROUND-gy[i]-GAP, 2, white);
    }
    for (float x = gx; x < W; x += 64)
      gsKit_prim_sprite_texture(gs, &tGround, x+ox, GROUND+oy, 0, 0, x+64+ox, H+oy+8, 64, 48, 3, white);

    int wf = (state >= 2) ? 1 : ws[(frame / 5) % 4];
    draw_rot(&tB[wf], BX + ox, by + oy, 40, 40, ang, white);

    if (state == 0) {
      img(&tTitle, W/2 - 192, 70, 384, 96, 5, white);
      img(&tReady, W/2 - 128, 250 + sinf(frame*0.15f)*4, 256, 64, 5, white);
    }
    if (state == 1 || state == 2) number(score, W/2 + digits(score)*15, 24, 1.0f);
    if (state == 3) {
      float x0 = W/2 - 128;
      img(&tOver, x0, panelY - 80, 256, 64, 5, white);
      img(&tPanel, x0, panelY, 256, 128, 5, white);
      number(score, x0 + 240, panelY + 16, 0.6f);
      number(best,  x0 + 240, panelY + 72, 0.6f);
      if (score >= 10) {
        u64 mc = score >= 30 ? RGBA(128,108,0,128) : score >= 20 ? RGBA(105,108,120,128) : RGBA(128,80,30,128);
        img(&tMedal, x0 + 96, panelY + 40, 48, 48, 6, mc);
      }
    }
    if (paused) {
      rect(0, 0, W, H, 5, RGBA(0,0,0,60));
      img(&tPause, W/2 - 128, H/2 - 32, 256, 64, 6, white);
    }
    if (flash > 0.02f) rect(0, 0, W, H, 7, RGBA(255,255,255,(int)(flash * 110)));

    gsKit_queue_exec(gs);
    gsKit_sync_flip(gs);
  }
  return 0;
}
