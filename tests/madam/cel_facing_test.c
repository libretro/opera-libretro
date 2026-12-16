/*
  Cel engine facing test.

  Draws cels through opera_madam's own CCB path into a cleared 320x240
  framebuffer and checks what the ACW and ACCW flags let through. They
  enable clockwise and counterclockwise source pixels; a source pixel
  whose projection faces the disabled way draws nothing.

  door      The Matinicus wall cel seen from behind (CCB 0024c04c on
            frame 4300 of the door test): every texel counterclockwise,
            ACW only. It must draw no pixel; it used to leave a one
            pixel comb on the door in front of it.
  mirror    The same cel mirrored to face the front: ACW alone draws
            what ACW and ACCW together draw.
  twist     A cel sheared so its first 32 rows face one way and the
            rest the other. With only the first way enabled it draws
            exactly what its first 32 rows draw alone, for each flag.
  culled    A cel that faces away everywhere keeps the CEL engine busy
            only for its CCB, sheared or not.
*/

#include "opera_clock.h"
#include "opera_madam.h"
#include "opera_mem.h"

#include <stdio.h>
#include <string.h>

#define FB_ADDR    0x00200000
#define FB_BYTES   (320 * 240 * 2)
#define FB_WORDS   (FB_BYTES / 2)
#define FB_FILL    0x0842
#define CCB_ADDR   0x00010000
#define PLUT_ADDR  0x00011000
#define TEX_ADDR   0x00012000

#define REG_SPRSTRT  0x100
#define REG_REGCTL0  0x130
#define REG_REGCTL1  0x134
#define REG_REGCTL2  0x138
#define REG_REGCTL3  0x13C
#define REG_NEXTCCB  0x5A4

#define CCB_LAST  0x40000000
#define CCB_ACW   0x00040000
#define CCB_ACCW  0x00020000

/* The door cel's flags without its facing bits, plus LAST:
   NPABS SPABS PPABS LDSIZE LDPRS LDPPMP LDPLUT CCBPRE YOXY ALSC ACE USEAV */
#define CEL_FLAGS  (CCB_LAST | 0x3FE84400)
#define CEL_PIXC   0x1F001F00
/* 64 pixels of 4 bpp coded, 32 bytes a row */
#define CEL_PRE1   0x0600103F

struct cel
{
  uint32_t facing;
  uint32_t rows;
  int32_t  xpos;
  int32_t  ypos;
  int32_t  hdx;
  int32_t  hdy;
  int32_t  vdx;
  int32_t  vdy;
  int32_t  hddx;
  int32_t  hddy;
};

static uint16_t g_fb_a[FB_WORDS];
static uint16_t g_fb_b[FB_WORDS];

static
void
fb_clear(void)
{
  uint32_t a;

  for(a = 0; a < FB_BYTES; a += 2)
    opera_mem_write16(FB_ADDR + a,FB_FILL);
}

static
uint32_t
fb_save(uint16_t *fb_)
{
  uint32_t i;
  uint32_t drawn;

  drawn = 0;
  for(i = 0; i < FB_WORDS; i++)
    {
      fb_[i] = opera_mem_read16(FB_ADDR + (i * 2));
      if(fb_[i] != FB_FILL)
        drawn++;
    }

  return drawn;
}

static
uint32_t
fb_diff(void)
{
  uint32_t i;
  uint32_t n;

  n = 0;
  for(i = 0; i < FB_WORDS; i++)
    if(g_fb_a[i] != g_fb_b[i])
      n++;

  return n;
}

/* The CCB holds HDX, HDY, HDDX and HDDY as 12.20, VDX and VDY as 16.16. */
static
void
ccb_write(const struct cel *cel_)
{
  uint32_t a;

  a = CCB_ADDR;
  opera_mem_write32(a,CEL_FLAGS | cel_->facing); a += 4;
  opera_mem_write32(a,0);                        a += 4;
  opera_mem_write32(a,TEX_ADDR);                 a += 4;
  opera_mem_write32(a,PLUT_ADDR);                a += 4;
  opera_mem_write32(a,(uint32_t)cel_->xpos);     a += 4;
  opera_mem_write32(a,(uint32_t)cel_->ypos);     a += 4;
  opera_mem_write32(a,(uint32_t)cel_->hdx << 4); a += 4;
  opera_mem_write32(a,(uint32_t)cel_->hdy << 4); a += 4;
  opera_mem_write32(a,(uint32_t)cel_->vdx);      a += 4;
  opera_mem_write32(a,(uint32_t)cel_->vdy);      a += 4;
  opera_mem_write32(a,(uint32_t)cel_->hddx << 4); a += 4;
  opera_mem_write32(a,(uint32_t)cel_->hddy << 4); a += 4;
  opera_mem_write32(a,CEL_PIXC);                 a += 4;
  opera_mem_write32(a,((cel_->rows - 1) << 6) | 3); a += 4;
  opera_mem_write32(a,CEL_PRE1);
}

static
uint32_t
draw(const struct cel *cel_,
     uint16_t         *fb_)
{
  fb_clear();
  ccb_write(cel_);
  opera_madam_poke(REG_NEXTCCB,CCB_ADDR);
  opera_madam_cel_handle();

  return fb_save(fb_);
}

/* CPU cycles from SPRSTRT until the CEL engine goes idle. */
static
uint32_t
busy_cycles(const struct cel *cel_)
{
  uint32_t n;

  fb_clear();
  ccb_write(cel_);
  opera_madam_poke(REG_NEXTCCB,CCB_ADDR);
  opera_madam_poke(REG_SPRSTRT,0);
  opera_madam_cel_tick();
  for(n = 0; (opera_madam_fsm_get() != FSM_IDLE) && (n < 1000000); n++)
    {
      opera_clock_push_cycles(1);
      opera_madam_cel_tick();
    }

  return n;
}

static
void
texture_init(void)
{
  uint32_t i;

  /* Rows 0-31 use index 1, rows 32-63 index 2, so a pixel drawn by a
     second-half row never matches one from the first half. */
  for(i = 0; i < (64 * 32); i++)
    opera_mem_write8(TEX_ADDR + i,(i < (32 * 32)) ? 0x11 : 0x22);
  for(i = 0; i < 16; i++)
    opera_mem_write16(PLUT_ADDR + (i * 2),(uint16_t)(0x4000 | (i << 5) | i));
}

static int g_fail = 0;

static
void
check(int         ok_,
      const char *what_,
      uint32_t    got_,
      uint32_t    want_)
{
  printf("%s %s: %lu (want %lu)\n",
         ok_ ? "ok  " : "FAIL",
         what_,
         (unsigned long)got_,
         (unsigned long)want_);
  if(!ok_)
    g_fail = 1;
}

int
main(void)
{
  /* Wall CCB 0024c04c, frame 4300 of the Matinicus door test */
  static const struct cel door =
    {CCB_ACW,64,589 << 16,-8 * 65536,-349184,60416,0,347136,0,-2512};
  /* A shear whose rows shrink through zero length at row 32, so rows
     0-31 are clockwise and rows 32-63 counterclockwise. */
  static const struct cel twist =
    {CCB_ACW,64,150 << 16,40 << 16,131072,32768,0,131072,-4096,-1024};
  struct cel c;
  uint32_t n;
  uint32_t m;

  if(opera_mem_init(DRAM_VRAM_STOCK))
    {
      printf("FAIL opera_mem_init\n");
      return 1;
    }
  opera_clock_reset();
  opera_madam_init();
  opera_madam_poke(REG_REGCTL0,0x1414); /* 320 pixel rows to read and write */
  opera_madam_poke(REG_REGCTL1,(239 << 16) | 319);
  opera_madam_poke(REG_REGCTL2,FB_ADDR);
  opera_madam_poke(REG_REGCTL3,FB_ADDR);
  texture_init();

  n = draw(&door,g_fb_a);
  check(n == 0,"door, back face with ACW only, pixels drawn",n,0);

  c = door;
  c.xpos = -269 * 65536;
  c.hdx  = -door.hdx;
  n = draw(&c,g_fb_a);
  c.facing = CCB_ACW | CCB_ACCW;
  m = draw(&c,g_fb_b);
  check((m > 0) && (n == m) && !fb_diff(),
        "mirror, front face with ACW only, pixels drawn",n,m);

  c = twist;
  draw(&c,g_fb_a);
  c.rows = 32;
  m = draw(&c,g_fb_b);
  n = fb_diff();
  check((m > 0) && !n,"twist, ACW only, pixels off its clockwise rows",n,0);

  c = twist;
  c.facing = CCB_ACCW;
  c.xpos = 170 << 16;
  c.hdx  = -twist.hdx;
  c.hddx = -twist.hddx;
  draw(&c,g_fb_a);
  c.rows = 32;
  m = draw(&c,g_fb_b);
  n = fb_diff();
  check((m > 0) && !n,"twist mirrored, ACCW only, pixels off its counterclockwise rows",n,0);

  c = door;
  c.hddy = 0;
  m = busy_cycles(&c);
  n = busy_cycles(&door);
  check(n == m,"culled, sheared back face busy cycles",n,m);

  opera_mem_destroy();

  if(g_fail)
    return 1;

  printf("cel_facing_test: PASS\n");

  return 0;
}
