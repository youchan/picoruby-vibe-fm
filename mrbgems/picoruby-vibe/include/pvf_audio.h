/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/*
 * The audio graph (src/vibe_audio.c): a fixed pool of nodes, each with a stereo block buffer. Ruby builds and
 * changes the graph in the control flow; the audio flow runs it. Node types (Synth, PSG, Vocoder, Mixer, the inputs)
 * register themselves at init with the two functions the audio flow calls.
 */
#ifndef PVF_AUDIO_H
#define PVF_AUDIO_H
#include <stdint.h>

#define PVF_MAX_NODES 16
#define PVF_MAX_IN 8
#define PVF_BLOCK 256                     /* VIBE_MAX_BLOCK */

/* the commands every node type may get (the audio flow, at the start of a block) */
enum { PVF_CMD_PARAM, PVF_CMD_NOTE_ON, PVF_CMD_NOTE_OFF, PVF_CMD_BEND, PVF_CMD_ALL_OFF };

typedef struct {
  const char *name;                       /* "synth", "psg", "vocoder", "mixer", "input" */
  int max_instances;
  /* audio flow: a command for instance inst (kind PVF_CMD_*: param a = id, note a = note, x = value / velocity) */
  void (*cmd)(int inst, int kind, int a, float x);
  /* audio flow: one block; in_l / in_r[i] = input i (NULL when not connected); write all n frames of out_l, out_r */
  void (*process)(int inst, const float *const *in_l, const float *const *in_r, int nin, float *out_l, float *out_r, int n);
} pvf_node_type;

int  pvf_audio_register(const pvf_node_type *t);       /* vibe_on_init: returns the type id */
void pvf_audio_init(float sample_rate);
float pvf_audio_sample_rate(void);

/* the audio flow: run the graph; in1 / in2 = IN 1 / IN 2 (NULL while off) */
void pvf_audio_process(const float *in1, const float *in2, float *l, float *r, int n);
int  pvf_audio_input_on(int i);                        /* audio flow: the host gives IN i+1 this block */

/* the control flow */
void pvf_audio_poll(void);                             /* publish a changed graph the audio has not taken yet */
int  pvf_audio_node_cmd(int node, int kind, int a, float x);   /* a command for a node (the MIDI router) */
int  pvf_audio_node_inst(int node);                    /* the node's instance (for a gem's control side), -1 = none */
int  pvf_audio_node_type(int node);
struct RClass;
void pvf_audio_rb_init(struct RClass *vibe);
#endif
