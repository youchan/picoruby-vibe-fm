/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The audio graph.
 *
 * Two flows (README "Two flows"):
 *   - the topology is big state: the control flow edits its own copy, then publishes it whole as a swap – it writes
 *     the buffer the audio flow does not use, VIBE_RELEASE(), then the index and the sequence number; the audio flow
 *     takes it at the start of a block (VIBE_ACQUIRE()) and acknowledges with a counter of its own. Until that
 *     acknowledge comes the control flow never touches the buffers again (a later change waits in pvf_audio_poll);
 *   - notes and parameters are commands in a single-writer / single-reader ring;
 *   - the control flow never waits for the audio flow.
 * The order nodes run in is worked out in the control flow (a depth-first walk from the output); a connection that
 * would make a cycle is refused.
 */
#include <stdint.h>
#include <string.h>
#include "mrubyc.h"
#include "vibe.h"
#include "pvf_audio.h"

#define MAX_TYPES 8

static const pvf_node_type *types[MAX_TYPES];
static int ntypes, inst_used[MAX_TYPES];
static float sr = 48000.0f;

typedef struct {
  int8_t type, inst, nin, pad;
  int8_t in[PVF_MAX_IN];
} gnode;

typedef struct {
  gnode node[PVF_MAX_NODES];
  int8_t order[PVF_MAX_NODES];
  int8_t norder, out, pad[2];
} graph;

static graph edit;                         /* the control flow's own */
static int nnodes, dirty;
static graph gbuf[2];
static volatile uint32_t pub_seq, pub_idx; /* control writes */
static volatile uint32_t ack_seq;          /* audio writes */
static int active = -1;                    /* audio's own: the buffer it runs */

int pvf_audio_register(const pvf_node_type *t) {
  if (ntypes >= MAX_TYPES) return -1;
  types[ntypes] = t;
  return ntypes++;
}

void pvf_audio_init(float sample_rate) {
  sr = sample_rate;
  memset(&edit, 0, sizeof edit);
  edit.out = -1;
  for (int i = 0; i < PVF_MAX_NODES; i++) edit.node[i].type = -1;
}

float pvf_audio_sample_rate(void) { return sr; }

/* ---- the command ring ---- */

typedef struct { int8_t type, inst; uint8_t kind, a; float x; } acmd;
#define RING 512
static acmd ring[RING];
static volatile uint32_t ring_w, ring_r;
static uint32_t dropped;

static int push(int node, int kind, int a, float x) {
  if (node < 0 || node >= nnodes || edit.node[node].type < 0) return 0;
  uint32_t w = ring_w;
  if (w - ring_r >= RING) { dropped++; return 0; }
  acmd *c = &ring[w % RING];
  c->type = edit.node[node].type; c->inst = edit.node[node].inst; c->kind = (uint8_t)kind; c->a = (uint8_t)a; c->x = x;
  VIBE_RELEASE();
  ring_w = w + 1;
  return 1;
}

/* ---- topology (control flow) ---- */

static int visit(graph *g, int n, uint8_t *state) {   /* 0 new, 1 on the path, 2 done; -1 = a cycle */
  if (state[n] == 1) return -1;
  if (state[n] == 2) return 0;
  state[n] = 1;
  for (int i = 0; i < g->node[n].nin; i++) {
    int s = g->node[n].in[i];
    if (s >= 0 && visit(g, s, state) < 0) return -1;
  }
  state[n] = 2;
  g->order[g->norder++] = (int8_t)n;
  return 0;
}

static int sort(graph *g) {
  uint8_t state[PVF_MAX_NODES] = { 0 };
  g->norder = 0;
  if (g->out < 0) return 0;
  return visit(g, g->out, state);
}

static void publish(void) {
  if (ack_seq != pub_seq) { dirty = 1; return; }   /* the audio has not taken the last one: later */
  uint32_t idx = pub_idx ^ 1u;
  if (pub_seq == 0) idx = 0;
  gbuf[idx] = edit;
  VIBE_RELEASE();
  pub_idx = idx;
  pub_seq = pub_seq + 1;
  dirty = 0;
}

void pvf_audio_poll(void) { if (dirty) publish(); }

int pvf_audio_node_inst(int node) { return (node >= 0 && node < nnodes) ? edit.node[node].inst : -1; }
int pvf_audio_node_type(int node) { return (node >= 0 && node < nnodes) ? edit.node[node].type : -1; }

/* ---- the audio flow ---- */

static float bl[PVF_MAX_NODES][PVF_BLOCK], br[PVF_MAX_NODES][PVF_BLOCK];
static const float *cur_in[2];
static const float zeros[PVF_BLOCK];

static void take(void) {
  uint32_t w = ring_w, r = ring_r;
  if (r != w) {
    VIBE_ACQUIRE();
    for (; r != w; r++) {
      acmd *c = &ring[r % RING];
      if (c->type >= 0 && c->type < ntypes && types[c->type]->cmd) types[c->type]->cmd(c->inst, c->kind, c->a, c->x);
    }
    ring_r = r;
  }
  uint32_t s = pub_seq;
  if (s != ack_seq) {
    VIBE_ACQUIRE();
    active = (int)pub_idx;
    ack_seq = s;
  }
}

void pvf_audio_process(const float *in1, const float *in2, float *l, float *r, int n) {
  if (n > PVF_BLOCK) n = PVF_BLOCK;
  take();
  cur_in[0] = in1; cur_in[1] = in2;
  if (active < 0 || gbuf[active].out < 0) { memset(l, 0, sizeof(float) * n); memset(r, 0, sizeof(float) * n); return; }
  graph *g = &gbuf[active];
  for (int k = 0; k < g->norder; k++) {
    int id = g->order[k];
    gnode *nd = &g->node[id];
    const float *il[PVF_MAX_IN], *ir[PVF_MAX_IN];
    for (int i = 0; i < nd->nin; i++) {
      int s = nd->in[i];
      il[i] = s >= 0 ? bl[s] : NULL;
      ir[i] = s >= 0 ? br[s] : NULL;
    }
    types[nd->type]->process(nd->inst, il, ir, nd->nin, bl[id], br[id], n);
  }
  for (int i = 0; i < n; i++) {
    float a = bl[g->out][i], b = br[g->out][i];
    l[i] = a > 1 ? 1 : a < -1 ? -1 : a;
    r[i] = b > 1 ? 1 : b < -1 ? -1 : b;
  }
}

/* ---- the inputs: IN 1 / IN 2 as nodes ---- */

static void input_process(int inst, const float *const *il, const float *const *ir, int nin, float *ol, float *orr, int n) {
  (void)il; (void)ir; (void)nin;
  const float *src = cur_in[inst & 1] ? cur_in[inst & 1] : zeros;
  memcpy(ol, src, sizeof(float) * n);
  memcpy(orr, src, sizeof(float) * n);
}
static const pvf_node_type input_type = { "input", 2, NULL, input_process };

/* ---- MIDI routing (control flow): a channel's notes to nodes and to MIDI OUT, without a trip through Ruby ---- */

#define ROUTES 4
static int8_t route_node[16][ROUTES];      /* -1 none */
static int8_t route_out[16];               /* MIDI OUT channel 0..15 for a channel's notes, -1 = not sent */
static int route_ready;

static void routes_init(void) {
  memset(route_node, -1, sizeof route_node);
  memset(route_out, -1, sizeof route_out);
  route_ready = 1;
}

int pvf_audio_midi_event(const void *p) {
  const vibe_event *e = (const vibe_event *)p;
  if (!route_ready) return 0;
  if (e->type == VIBE_EV_NOTE) {
    int ch = e->midi[0] & 15;
    for (int i = 0; i < ROUTES; i++)
      if (route_node[ch][i] >= 0) push(route_node[ch][i], e->down ? PVF_CMD_NOTE_ON : PVF_CMD_NOTE_OFF, e->id & 127, e->down ? e->value : 0);
    if (route_out[ch] >= 0) {
      int vel = (int)(e->value * 127.0f + 0.5f);
      if (vel < 1) vel = 1;
      if (e->down) vibe_midi_send((uint8_t)(0x90 | route_out[ch]), (uint8_t)(e->id & 127), (uint8_t)(vel > 127 ? 127 : vel));
      else vibe_midi_send((uint8_t)(0x80 | route_out[ch]), (uint8_t)(e->id & 127), 0);
    }
  } else if (e->type == VIBE_EV_MIDI && (e->midi[0] & 0xF0) == 0xE0) {   /* pitch bend: +-2 semitones */
    int ch = e->midi[0] & 15;
    float semis = (float)(((e->midi[2] << 7) | e->midi[1]) - 8192) / 8192.0f * 2.0f;
    for (int i = 0; i < ROUTES; i++) if (route_node[ch][i] >= 0) push(route_node[ch][i], PVF_CMD_BEND, 0, semis);
    if (route_out[ch] >= 0) vibe_midi_send((uint8_t)(0xE0 | route_out[ch]), e->midi[1], e->midi[2]);
  }
  return 0;                                /* Ruby hears every note as well (on_note, for the display) */
}

/* ---- Ruby: Vibe::Audio ---- */

/* Audio._new(type_name) -> node index */
static void c_new(mrbc_vm *vm, mrbc_value v[], int argc) {
  const char *name = MRBC_ARG_S(1, "");
  int t = -1;
  for (int i = 0; i < ntypes; i++) if (!strcmp(types[i]->name, name)) t = i;
  if (t < 0) { mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Vibe::Audio: no such node type"); return; }
  if (inst_used[t] >= types[t]->max_instances) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Vibe::Audio: no more nodes of this type"); return; }
  if (nnodes >= PVF_MAX_NODES) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Vibe::Audio: the node pool is full (16)"); return; }
  int id = nnodes++;
  edit.node[id].type = (int8_t)t;
  edit.node[id].inst = (int8_t)inst_used[t]++;
  edit.node[id].nin = 0;
  memset(edit.node[id].in, -1, sizeof edit.node[id].in);
  push(id, PVF_CMD_ALL_OFF, 0, 0);
  SET_INT_RETURN(id);
}

/* Audio._input(n) -> node index of IN n (1 or 2), made once */
static int input_node[2] = { -1, -1 };
static void c_input(mrbc_vm *vm, mrbc_value v[], int argc) {
  int n = MRBC_ARG_I(1);
  if (n < 1 || n > 2) { mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Vibe::Input[1] or [2]"); return; }
  if (input_node[n - 1] < 0) {
    if (nnodes >= PVF_MAX_NODES) { mrbc_raise(vm, MRBC_CLASS(RuntimeError), "Vibe::Audio: the node pool is full (16)"); return; }
    int t = -1;
    for (int i = 0; i < ntypes; i++) if (types[i] == &input_type) t = i;
    int id = nnodes++;
    edit.node[id].type = (int8_t)t; edit.node[id].inst = (int8_t)(n - 1); edit.node[id].nin = 0;
    memset(edit.node[id].in, -1, sizeof edit.node[id].in);
    input_node[n - 1] = id;
  }
  SET_INT_RETURN(input_node[n - 1]);
}

/* Audio._connect(node, slot, source) – source -1: disconnect; raises on a cycle */
static void c_connect(mrbc_vm *vm, mrbc_value v[], int argc) {
  int node = MRBC_ARG_I(1), slot = MRBC_ARG_I(2), src = MRBC_ARG_I(3);
  if (node < 0 || node >= nnodes || slot < 0 || slot >= PVF_MAX_IN || src < -1 || src >= nnodes) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Vibe::Audio.connect: bad node or input"); return;
  }
  gnode *nd = &edit.node[node];
  int8_t old = nd->in[slot], old_nin = nd->nin;
  nd->in[slot] = (int8_t)src;
  if (slot + 1 > nd->nin) nd->nin = (int8_t)(slot + 1);
  graph test = edit;
  if (sort(&test) < 0) {
    nd->in[slot] = old; nd->nin = old_nin;
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Vibe::Audio.connect: that would make a loop"); return;
  }
  edit = test;
  publish();
  SET_NIL_RETURN();
}

static void c_output(mrbc_vm *vm, mrbc_value v[], int argc) {
  int node = MRBC_ARG_I(1, -1);
  edit.out = (int8_t)(node >= 0 && node < nnodes ? node : -1);
  sort(&edit);
  publish();
  SET_NIL_RETURN();
}

/* Audio._cmd(node, kind, a, x) */
static void c_cmd(mrbc_vm *vm, mrbc_value v[], int argc) {
  float x = 0;
  if (argc >= 4) x = mrbc_type(v[4]) == MRBC_TT_FLOAT ? (float)mrbc_float(v[4]) : (float)mrbc_integer(v[4]);
  SET_BOOL_RETURN(push(MRBC_ARG_I(1), MRBC_ARG_I(2), MRBC_ARG_I(3, 0), x));
}

/* MIDI._route(channel 0..15, node) / _unroute(channel) / _route_out(channel, out_channel or -1) */
static void c_route(mrbc_vm *vm, mrbc_value v[], int argc) {
  int ch = MRBC_ARG_I(1) & 15, node = MRBC_ARG_I(2);
  for (int i = 0; i < ROUTES; i++) if (route_node[ch][i] == node) { SET_TRUE_RETURN(); return; }
  for (int i = 0; i < ROUTES; i++) if (route_node[ch][i] < 0) { route_node[ch][i] = (int8_t)node; SET_TRUE_RETURN(); return; }
  SET_FALSE_RETURN();
}
static void c_unroute(mrbc_vm *vm, mrbc_value v[], int argc) {
  int ch = MRBC_ARG_I(1) & 15;
  memset(route_node[ch], -1, sizeof route_node[ch]);
  route_out[ch] = -1;
  SET_NIL_RETURN();
}
static void c_route_out(mrbc_vm *vm, mrbc_value v[], int argc) {
  int ch = MRBC_ARG_I(1) & 15, out = MRBC_ARG_I(2, -1);
  route_out[ch] = (int8_t)(out >= 0 && out < 16 ? out : -1);
  SET_NIL_RETURN();
}
static void c_dropped(mrbc_vm *vm, mrbc_value v[], int argc) { (void)argc; SET_INT_RETURN((mrbc_int_t)dropped); }

void pvf_audio_rb_init(struct RClass *vibe) {
  pvf_audio_register(&input_type);
  routes_init();
  mrbc_class *a = mrbc_define_module_under(0, vibe, "Audio");
  mrbc_define_method(0, a, "_new", c_new);
  mrbc_define_method(0, a, "_input", c_input);
  mrbc_define_method(0, a, "_connect", c_connect);
  mrbc_define_method(0, a, "_output", c_output);
  mrbc_define_method(0, a, "_cmd", c_cmd);
  mrbc_define_method(0, a, "dropped", c_dropped);
  mrbc_class *m = mrbc_define_module_under(0, vibe, "MIDI");
  mrbc_define_method(0, m, "_route", c_route);
  mrbc_define_method(0, m, "_unroute", c_unroute);
  mrbc_define_method(0, m, "_route_out", c_route_out);
}
