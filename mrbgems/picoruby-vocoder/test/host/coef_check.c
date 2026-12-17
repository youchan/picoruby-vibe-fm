/* SPDX-License-Identifier: MIT - Copyright (c) 2026 youchan. picoruby-vibe-fm. */
/* Checks the fixed-point band-pass coefficients: for each sample rate and band count, the worst error of the
 * realised centre frequency (the peak of the quantised filter's magnitude response) against the designed one, and the largest
 * pole radius (< 1 = stable). make coef && ./coef_check */
#include <math.h>
#include <stdio.h>
#include "vocoder.h"

#define ONE 268435456.0   /* Q28 */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* |H(e^jw)|^2 of the quantised section */
static double mag2(const vocoder_biquad_t *f, double w) {
  double b0 = f->b0 / ONE, b1 = f->b1 / ONE, b2 = f->b2 / ONE, a1 = f->a1 / ONE, a2 = f->a2 / ONE;
  double c1 = cos(w), s1 = sin(w), c2 = cos(2 * w), s2 = sin(2 * w);
  double nr = b0 + b1 * c1 + b2 * c2, ni = -b1 * s1 - b2 * s2;
  double dr = 1 + a1 * c1 + a2 * c2, di = -a1 * s1 - a2 * s2;
  return (nr * nr + ni * ni) / (dr * dr + di * di);
}

/* the realised centre: the peak of the magnitude response (log-frequency scan, then refined) */
static double peak_hz(const vocoder_biquad_t *f, double sr, double near_hz, double *radius) {
  double best = near_hz, bm = -1;
  for (double k = -1.0; k <= 1.0; k += 0.0005) {          /* +-1 octave around the design centre */
    double hz = near_hz * pow(2, k), m = mag2(f, 2 * M_PI * hz / sr);
    if (m > bm) { bm = m; best = hz; }
  }
  *radius = sqrt(f->a2 / ONE);                              /* complex poles: |p|^2 = a2 */
  return best;
}

int main(void) {
  static const float rates[] = { 44100, 48000, 96000 };
  static const int counts[] = { 8, 16, 20 };
  int bad = 0;
  for (int s = 0; s < 3; s++)
    for (int c = 0; c < 3; c++) {
      static vocoder_t vc;
      double worst = 0, worst_hz = 0, rmax = 0;
      vocoder_init(&vc, rates[s], counts[c]);
      for (int i = 0; i < vc.num_bands; i++) {
        double r, hz = peak_hz(&vc.bands[i].analysis, rates[s], vc.bands[i].center_hz, &r);
        double err = fabs(hz / vc.bands[i].center_hz - 1) * 100;
        if (err > worst) { worst = err; worst_hz = vc.bands[i].center_hz; }
        if (r > rmax) rmax = r;
      }
      printf("sr %5.0f  bands %2d  worst centre error %.3f %% (at %.1f Hz)  max |pole| %.6f\n",
             rates[s], counts[c], worst, worst_hz, rmax);
      if (worst > 1.0 || rmax >= 1.0) bad = 1;
    }
  return bad;
}
