/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * Vibe::Screen's C side: a display list. Ruby (in the control flow, in slices) records draw commands into the back
 * list; Screen.show makes it the front list, which vibe_on_draw replays every frame – the host wants the whole
 * picture each time, and the VM may not have run this frame.
 *
 * Commands: every vg_* shape and text, bitmaps (RGB565 or 1 bit a pixel, from a Ruby String, drawn straight into the
 * framebuffer), FOCUS (vf_*: DATA + ENTER reach what is drawn) and Link (vibe_link_page / _encoder: a controller's
 * small screen). Both must be said in vibe_on_draw every frame, so they are commands too.
 */
#include <stdint.h>
#include <string.h>
#include "mrubyc.h"
#include "vibe.h"
#include "vibe_gfx.h"
#include "pvf_vibe.h"

enum { DC_CLEAR, DC_RECT, DC_ROUND, DC_FRAME, DC_LINE, DC_CIRCLE, DC_TEXT, DC_RECT_A, DC_TRI, DC_BITMAP565,
       DC_BITMAP1, DC_VF_BEGIN, DC_VF_BUTTON, DC_VF_VALUE, DC_VF_ENCODER, DC_VF_KEY, DC_VF_END, DC_LINK_PAGE,
       DC_LINK_ENCODER };

typedef struct {
  uint8_t op, font, align, pad;
  int16_t a, b, c, d, e, f;
  uint32_t rgb, rgb2;
  float x;                                 /* alpha, line width, step ... */
  uint32_t data;                           /* offset into text / data */
} pvf_dc;

#define DL_CMDS 4096
#define DL_TEXT 32768
#define DL_DATA (160 * 1024)               /* bitmaps: a full screen of RGB565 is 300 KB – use pieces */
typedef struct { pvf_dc cmd[DL_CMDS]; char text[DL_TEXT]; uint8_t data[DL_DATA]; int ncmd, ntext, ndata, full; } pvf_dl;
static pvf_dl dl[2];
static int dl_front = -1, dl_back;         /* -1: Ruby has drawn nothing yet (the console shows) */
static int show_console;

static pvf_dc *dc_add(int op) {
  pvf_dl *b = &dl[dl_back];
  if (b->ncmd >= DL_CMDS) { b->full = 1; return NULL; }
  pvf_dc *c = &b->cmd[b->ncmd++];
  memset(c, 0, sizeof *c);
  c->op = (uint8_t)op;
  return c;
}

static int text_add(const char *s) {        /* -> offset, or -1 when full */
  pvf_dl *b = &dl[dl_back];
  int n = (int)strlen(s);
  if (b->ntext + n + 1 > DL_TEXT) { b->full = 1; return -1; }
  memcpy(b->text + b->ntext, s, (size_t)n + 1);
  int at = b->ntext;
  b->ntext += n + 1;
  return at;
}

static int data_add(const void *p, int n) {
  pvf_dl *b = &dl[dl_back];
  int at = (b->ndata + 3) & ~3;
  if (at + n > DL_DATA) { b->full = 1; return -1; }
  memcpy(b->data + at, p, (size_t)n);
  b->ndata = at + n;
  return at;
}

static float argf(mrbc_value *v, int argc, int i, float def) {
  if (i > argc) return def;
  if (mrbc_type(v[i]) == MRBC_TT_FLOAT) return (float)mrbc_float(v[i]);
  if (mrbc_type(v[i]) == MRBC_TT_INTEGER) return (float)mrbc_integer(v[i]);
  return def;
}

/* Screen._clear(rgb): starts a new picture */
static void c_clear(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_dl *b = &dl[dl_back];
  b->ncmd = 0; b->ntext = 0; b->ndata = 0; b->full = 0;
  pvf_dc *c = dc_add(DC_CLEAR);
  if (c) c->rgb = (uint32_t)MRBC_ARG_I(1, 0);
  SET_NIL_RETURN();
}

/* Screen._shape(op, a, b, c, d, e, rgb, x) – rect, round, frame, line (e unused, x = width), circle, rect_a (x = alpha) */
static void c_shape(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_dc *c = dc_add(MRBC_ARG_I(1));
  if (c) {
    c->a = (int16_t)argf(v, argc, 2, 0); c->b = (int16_t)argf(v, argc, 3, 0); c->c = (int16_t)argf(v, argc, 4, 0);
    c->d = (int16_t)argf(v, argc, 5, 0); c->e = (int16_t)argf(v, argc, 6, 0);
    c->rgb = (uint32_t)MRBC_ARG_I(7, 0xFFFFFF); c->x = argf(v, argc, 8, 1.0f);
  }
  SET_NIL_RETURN();
}

/* Screen.tri(x0, y0, x1, y1, x2, y2, rgb) */
static void c_tri(mrbc_vm *vm, mrbc_value v[], int argc) {
  pvf_dc *c = dc_add(DC_TRI);
  if (c) {
    c->a = (int16_t)argf(v, argc, 1, 0); c->b = (int16_t)argf(v, argc, 2, 0); c->c = (int16_t)argf(v, argc, 3, 0);
    c->d = (int16_t)argf(v, argc, 4, 0); c->e = (int16_t)argf(v, argc, 5, 0); c->f = (int16_t)argf(v, argc, 6, 0);
    c->rgb = (uint32_t)MRBC_ARG_I(7, 0xFFFFFF);
  }
  SET_NIL_RETURN();
}

/* Screen._text(str, x, y, font, rgb, align) -> width */
static void c_text(mrbc_vm *vm, mrbc_value v[], int argc) {
  const char *s = MRBC_ARG_S(1, "");
  int font = MRBC_ARG_I(4, VG_SMALL);
  int at = text_add(s);
  pvf_dc *c = at >= 0 ? dc_add(DC_TEXT) : NULL;
  if (c) {
    c->data = (uint32_t)at;
    c->a = (int16_t)MRBC_ARG_I(2); c->b = (int16_t)MRBC_ARG_I(3);
    c->font = (uint8_t)font; c->rgb = (uint32_t)MRBC_ARG_I(5, 0xE6EAF2); c->align = (uint8_t)MRBC_ARG_I(6, VG_LEFT);
  }
  SET_INT_RETURN(vg_text_width(s, font));
}

static void c_text_width(mrbc_vm *vm, mrbc_value v[], int argc) { SET_INT_RETURN(vg_text_width(MRBC_ARG_S(1, ""), MRBC_ARG_I(2, VG_SMALL))); }
static void c_font_height(mrbc_vm *vm, mrbc_value v[], int argc) { SET_INT_RETURN(vg_font_height(MRBC_ARG_I(1, VG_SMALL))); }
static void c_mix(mrbc_vm *vm, mrbc_value v[], int argc) {
  SET_INT_RETURN((mrbc_int_t)vg_mix((uint32_t)MRBC_ARG_I(1), (uint32_t)MRBC_ARG_I(2), argf(v, argc, 3, 0.5f)));
}

/* Screen._bitmap(x, y, w, h, data, depth, fg, bg) – depth 16: RGB565 little-endian, w*h*2 bytes; depth 1: rows of
 * (w+7)/8 bytes, MSB first, 1 = fg, 0 = bg (bg < 0: transparent). Clipped to the screen. */
static void c_bitmap(mrbc_vm *vm, mrbc_value v[], int argc) {
  int w = MRBC_ARG_I(3), h = MRBC_ARG_I(4), depth = MRBC_ARG_I(6, 16);
  if (argc < 5 || mrbc_type(v[5]) != MRBC_TT_STRING || w <= 0 || h <= 0) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Screen.bitmap(x, y, w, h, string, depth = 16, fg, bg)");
    return;
  }
  int need = depth == 1 ? (w + 7) / 8 * h : w * h * 2;
  if (mrbc_string_size(&v[5]) < need) { mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Screen.bitmap: the string is too short"); return; }
  int at = data_add(mrbc_string_cstr(&v[5]), need);
  pvf_dc *c = at >= 0 ? dc_add(depth == 1 ? DC_BITMAP1 : DC_BITMAP565) : NULL;
  if (c) {
    c->a = (int16_t)MRBC_ARG_I(1); c->b = (int16_t)MRBC_ARG_I(2); c->c = (int16_t)w; c->d = (int16_t)h;
    c->data = (uint32_t)at;
    c->rgb = (uint32_t)MRBC_ARG_I(7, 0xFFFFFF);
    mrbc_int_t bg = MRBC_ARG_I(8, -1);
    c->e = bg < 0; c->rgb2 = (uint32_t)(bg < 0 ? 0 : bg);
  }
  SET_NIL_RETURN();
}

static inline uint16_t to565(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}

static void draw_bitmap(uint16_t *fb, const pvf_dl *f, const pvf_dc *c) {
  const uint8_t *p = f->data + c->data;
  int x0 = c->a, y0 = c->b, w = c->c, h = c->d;
  uint16_t fg = to565(c->rgb), bg = to565(c->rgb2);
  int stride = (w + 7) / 8;
  for (int y = 0; y < h; y++) {
    int sy = y0 + y;
    if (sy < 0 || sy >= VIBE_SCREEN_H) continue;
    for (int x = 0; x < w; x++) {
      int sx = x0 + x;
      if (sx < 0 || sx >= VIBE_SCREEN_W) continue;
      if (c->op == DC_BITMAP565) {
        const uint8_t *q = p + (y * w + x) * 2;
        fb[sy * VIBE_SCREEN_W + sx] = (uint16_t)(q[0] | (q[1] << 8));
      } else {
        int on = (p[y * stride + (x >> 3)] >> (7 - (x & 7))) & 1;
        if (on) fb[sy * VIBE_SCREEN_W + sx] = fg;
        else if (!c->e) fb[sy * VIBE_SCREEN_W + sx] = bg;
      }
    }
  }
}

/* ---- FOCUS (vf_*): declared with the picture, values kept here ---- */

#define VF_VALUES 64
static float vf_vals[VF_VALUES];          /* what DATA edits (the control flow's own) */
static float vf_from_ruby[VF_VALUES];     /* the value Ruby last gave: a new one from Ruby wins over the slot */
static uint8_t vf_known[VF_VALUES];

/* Screen._focus(kind, id, x, y, w, h, value, min, max, step) */
static void c_focus(mrbc_vm *vm, mrbc_value v[], int argc) {
  int kind = MRBC_ARG_I(1);
  pvf_dc *c = dc_add(kind);
  if (!c) { SET_NIL_RETURN(); return; }
  c->a = (int16_t)MRBC_ARG_I(2, 0);
  c->b = (int16_t)MRBC_ARG_I(3, 0); c->c = (int16_t)MRBC_ARG_I(4, 0);
  c->d = (int16_t)MRBC_ARG_I(5, 0); c->e = (int16_t)MRBC_ARG_I(6, 0);
  if (kind == DC_VF_END) c->rgb = (uint32_t)MRBC_ARG_I(2, 0xFF8A1F);
  if (kind == DC_VF_VALUE) {
    int id = c->a;
    if (id < 0 || id >= VF_VALUES) { dl[dl_back].ncmd--; mrbc_raise(vm, MRBC_CLASS(ArgumentError), "focus value id 0..63"); return; }
    float val = argf(v, argc, 7, 0);
    if (!vf_known[id] || val != vf_from_ruby[id]) { vf_vals[id] = val; vf_from_ruby[id] = val; vf_known[id] = 1; }
    c->x = argf(v, argc, 10, 0.01f);
    union { float f; uint32_t u; } lo = { argf(v, argc, 8, 0) }, hi = { argf(v, argc, 9, 1) };
    c->rgb = lo.u; c->rgb2 = hi.u;
  }
  SET_NIL_RETURN();
}

static void c_vf_mode(mrbc_vm *vm, mrbc_value v[], int argc) { vf_mode(MRBC_ARG_I(1)); SET_NIL_RETURN(); }
static void c_vf_clicks(mrbc_vm *vm, mrbc_value v[], int argc) { vf_clicks(MRBC_ARG_B(1)); SET_NIL_RETURN(); }
static void c_vf_enable(mrbc_vm *vm, mrbc_value v[], int argc) { vf_enable(MRBC_ARG_B(1)); SET_NIL_RETURN(); }
static void c_vf_focus(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_INT_RETURN(vf_focus()); }
static void c_vf_editing(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_BOOL_RETURN(vf_editing()); }
static void c_vf_active(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_BOOL_RETURN(vf_active()); }

/* vibe_on_event, first: FOCUS takes what is its own. A press or a changed value goes to Ruby as a FOCUS event
 * (type PVF_EV_FOCUS: id, down 1 = pressed / 0 = changed, value). Returns 1 when the event was FOCUS's. */
int pvf_vibe_focus_event(const vibe_event *e) {
  int id = -1, r = vf_event(e, &id);
  if (r == VF_NO) return 0;
  if (r == VF_PRESS || r == VF_CHANGED) {
    vibe_event f = { 0 };
    f.type = PVF_EV_FOCUS; f.id = (uint8_t)(id & 255); f.down = r == VF_PRESS;
    f.value = (r == VF_CHANGED && id >= 0 && id < VF_VALUES) ? vf_vals[id] : 0;
    if (r == VF_CHANGED && id >= 0 && id < VF_VALUES) vf_from_ruby[id] = vf_vals[id];   /* Ruby will hand it back */
    pvf_vibe_event(&f);
  }
  return 1;
}

/* ---- Link: a controller's small screen ---- */

static void c_link_page(mrbc_vm *vm, mrbc_value v[], int argc) {
  int at = text_add(MRBC_ARG_S(1, ""));
  pvf_dc *c = at >= 0 ? dc_add(DC_LINK_PAGE) : NULL;
  if (c) c->data = (uint32_t)at;
  SET_NIL_RETURN();
}
static void c_link_encoder(mrbc_vm *vm, mrbc_value v[], int argc) {
  int a = text_add(MRBC_ARG_S(2, "")), b = text_add(MRBC_ARG_S(3, ""));
  pvf_dc *c = (a >= 0 && b >= 0) ? dc_add(DC_LINK_ENCODER) : NULL;
  if (c) { c->a = (int16_t)MRBC_ARG_I(1); c->data = (uint32_t)a; c->b = (int16_t)b; }
  SET_NIL_RETURN();
}

/* ---- show / replay ---- */

static void c_show(mrbc_vm *vm, mrbc_value v[], int argc) {
  (void)argc;
  dl_front = dl_back;
  dl_back ^= 1;
  pvf_dl *b = &dl[dl_back];
  b->ncmd = 0; b->ntext = 0; b->ndata = 0; b->full = 0;   /* each picture is drawn whole (Screen.clear first) */
  SET_NIL_RETURN();
}

static void c_full_p(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_BOOL_RETURN(dl[dl_back].full); }
static void c_console(mrbc_vm *vm, mrbc_value v[], int argc) { show_console = MRBC_ARG_B(1); SET_NIL_RETURN(); }

int pvf_vibe_draw(uint16_t *fb) {
  if (dl_front < 0) return 0;
  pvf_dl *f = &dl[dl_front];
  for (int i = 0; i < f->ncmd; i++) {
    pvf_dc *c = &f->cmd[i];
    switch (c->op) {
    case DC_CLEAR:   vg_clear(c->rgb); break;
    case DC_RECT:    vg_rect(c->a, c->b, c->c, c->d, c->rgb); break;
    case DC_RECT_A:  vg_rect_a(c->a, c->b, c->c, c->d, c->rgb, c->x); break;
    case DC_ROUND:   vg_round(c->a, c->b, c->c, c->d, c->e, c->rgb); break;
    case DC_FRAME:   vg_frame(c->a, c->b, c->c, c->d, c->e, c->rgb); break;
    case DC_LINE:    vg_line(c->a, c->b, c->c, c->d, c->x > 0 ? c->x : 1, c->rgb); break;
    case DC_CIRCLE:  vg_circle(c->a, c->b, c->c, c->rgb); break;
    case DC_TRI:     vg_tri(c->a, c->b, c->c, c->d, c->e, c->f, c->rgb); break;
    case DC_TEXT:    vg_text(f->text + c->data, c->a, c->b, c->font, c->rgb, c->align); break;
    case DC_BITMAP565: case DC_BITMAP1: if (fb) draw_bitmap(fb, f, c); break;
    case DC_VF_BEGIN:   vf_begin(); break;
    case DC_VF_BUTTON:  vf_button(c->a, c->b, c->c, c->d, c->e); break;
    case DC_VF_VALUE: {
      union { uint32_t u; float f; } lo = { c->rgb }, hi = { c->rgb2 };
      vf_value(c->a, c->b, c->c, c->d, c->e, &vf_vals[c->a], lo.f, hi.f, c->x);
      break;
    }
    case DC_VF_ENCODER: vf_encoder(c->a, c->b, c->c, c->d, c->e); break;
    case DC_VF_KEY:     vf_key(c->a, c->b, c->c, c->d, c->e); break;
    case DC_VF_END:     vf_end(c->rgb); break;
    case DC_LINK_PAGE:  vibe_link_page(f->text + c->data); break;
    case DC_LINK_ENCODER: vibe_link_encoder(c->a, f->text + c->data, f->text + c->b); break;
    }
  }
  return show_console ? 2 : 1;
}

void pvf_vibe_screen_init(struct RClass *vibe) {
  mrbc_class *s = mrbc_define_module_under(0, vibe, "Screen");
  mrbc_define_method(0, s, "_clear", c_clear);
  mrbc_define_method(0, s, "_shape", c_shape);
  mrbc_define_method(0, s, "tri", c_tri);
  mrbc_define_method(0, s, "_text", c_text);
  mrbc_define_method(0, s, "_text_width", c_text_width);
  mrbc_define_method(0, s, "_font_height", c_font_height);
  mrbc_define_method(0, s, "_bitmap", c_bitmap);
  mrbc_define_method(0, s, "_focus", c_focus);
  mrbc_define_method(0, s, "link_page", c_link_page);
  mrbc_define_method(0, s, "link_encoder", c_link_encoder);
  mrbc_define_method(0, s, "show", c_show);
  mrbc_define_method(0, s, "full?", c_full_p);
  mrbc_define_method(0, s, "console=", c_console);
  mrbc_class *f = mrbc_define_module_under(0, vibe, "Focus");
  mrbc_define_method(0, f, "mode=", c_vf_mode);
  mrbc_define_method(0, f, "clicks=", c_vf_clicks);
  mrbc_define_method(0, f, "enabled=", c_vf_enable);
  mrbc_define_method(0, f, "focus", c_vf_focus);
  mrbc_define_method(0, f, "editing?", c_vf_editing);
  mrbc_define_method(0, f, "active?", c_vf_active);
  mrbc_class *col = mrbc_define_module_under(0, vibe, "Color");
  mrbc_define_method(0, col, "mix", c_mix);
}
