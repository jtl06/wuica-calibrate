/* SPDX-License-Identifier: MIT */ // Real-loop benchmark harness: calls library functions on L1-resident buffers at two sizes and reports the difference of
// user-mode cycles, instructions and branch mispredictions per call (perf_event_open, one group, pinned to one CPU).
//
//   harness CPU list                      kernels of this binary: name symbol unit_in unit_out n1 n2
//   harness CPU meas [NAME...]            one JSON line per kernel (see measure_kernel)
//   harness CPU spin NAME SECONDS         run one kernel at n2 in a loop (for perf record)
//
// A driver (drivers/<lib>.c) defines KERNELS[] and NKERNELS. Buffers: IN, OUT, AUX (64-byte aligned, OUT and AUX offset by
// 2 KiB mod 4 KiB from IN so that equal-rate streams do not 4K-alias).
#define _GNU_SOURCE
#include "harness.h"
#include <linux/perf_event.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static unsigned char ARENA[3 * 65536 + 8192] __attribute__((aligned(4096)));
unsigned char *IN = ARENA, *OUT = ARENA + 65536 + 2048, *AUX = ARENA + 2 * 65536 + 4096 + 1024;
volatile uint64_t SINK;

static int gfd = -1;
static void open_counters(void) {
  unsigned long long type = PERF_TYPE_HARDWARE;
  FILE *ty = fopen("/sys/devices/cpu_core/type", "r"); // hybrid CPU: the P-core PMU (extended type)
  unsigned long long ext = 0;
  if (ty) {
    if (fscanf(ty, "%llu", &ext) != 1) ext = 0;
    fclose(ty);
  }
  unsigned long long cfg[3] = {PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_INSTRUCTIONS, PERF_COUNT_HW_BRANCH_MISSES};
  for (int i = 0; i < 3; i++) {
    struct perf_event_attr pe;
    memset(&pe, 0, sizeof pe);
    pe.type = type;
    pe.size = sizeof pe;
    pe.config = cfg[i] | (ext << 32);
    pe.exclude_kernel = 1;
    pe.exclude_hv = 1;
    pe.read_format = PERF_FORMAT_GROUP;
    int fd = syscall(__NR_perf_event_open, &pe, 0, -1, i ? gfd : -1, 0);
    if (fd < 0) {
      perror("perf_event_open");
      exit(1);
    }
    if (!i) gfd = fd;
  }
}
static void rd(uint64_t v[3]) {
  uint64_t b[4];
  if (read(gfd, b, sizeof b) != sizeof b || b[0] != 3) exit(2);
  v[0] = b[1], v[1] = b[2], v[2] = b[3];
}
static int cmpd(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

// per-call cycles / instructions / mispredicts at size n: median of TRIALS trials of k calls (instructions and mispredicts of
// the same trials, as medians too)
#define TRIALS 11
static void at(const kernel *K, long n, long k, double out[3]) {
  double c[TRIALS], in[TRIALS], m[TRIALS];
  for (int w = 0; w < 20; w++) K->run(n);
  for (int t = 0; t < TRIALS; t++) {
    uint64_t a[3], b[3];
    rd(a);
    for (long r = 0; r < k; r++) K->run(n);
    rd(b);
    c[t] = (double)(b[0] - a[0]) / k, in[t] = (double)(b[1] - a[1]) / k, m[t] = (double)(b[2] - a[2]) / k;
  }
  qsort(c, TRIALS, sizeof *c, cmpd), qsort(in, TRIALS, sizeof *in, cmpd), qsort(m, TRIALS, sizeof *m, cmpd);
  out[0] = c[TRIALS / 2], out[1] = in[TRIALS / 2], out[2] = m[TRIALS / 2];
}

#define RUNS 7
// one size pair: RUNS interleaved measurements at a and b; prints "key":{...}
static void pair(const kernel *K, long a, long b, long k, const char *key) {
  double d[RUNS], a1[3], a2[3], di = 0, dm = 0;
  for (int r = 0; r < RUNS; r++) {
    at(K, a, k, a1);
    at(K, b, k, a2);
    d[r] = a2[0] - a1[0];
    if (!r) di = a2[1] - a1[1], dm = a2[2] - a1[2];
  }
  qsort(d, RUNS, sizeof *d, cmpd);
  printf("\"%s\":{\"n1\":%ld,\"n2\":%ld,\"dcyc\":[", key, a, b);
  for (int r = 0; r < RUNS; r++) printf("%s%.3f", r ? "," : "", d[r]);
  printf("],\"cyc1\":%.3f,\"dins\":%.3f,\"ins1\":%.3f,\"dmiss\":%.4f,\"miss1\":%.4f}", a1[0], di, a1[1], dm, a1[2]);
}
// size pairs as multiples of n1 (environment RL_PAIRS, default "1:2,1.5:2,0.5:1", keys A, B, C, ...), so that a pair with the
// same number of loop-exit mispredictions at both sizes can be chosen: a predictor learns the exit of short trip counts only.
static void measure_kernel(const kernel *K) {
  if (K->prep) K->prep(K->n2);
  double probe[3];
  at(K, K->n2, 4, probe);
  long k = (long)(300000.0 / (probe[0] > 1 ? probe[0] : 1)) + 1; // about 0.3 M cycles per trial
  if (k < 4) k = 4;
  printf("{\"name\":\"%s\",\"sym\":\"%s\",\"k\":%ld", K->name, K->sym, k);
  const char *p = getenv("RL_PAIRS");
  if (!p) p = "1:2,1.5:2,0.5:1";
  char key[2] = "A";
  while (*p) {
    char *e;
    double x = strtod(p, &e), y = strtod(e + 1, &e);
    printf(",");
    pair(K, (long)(K->n1 * x + 0.5), (long)(K->n1 * y + 0.5), k, key);
    key[0]++;
    p = *e ? e + 1 : e;
  }
  printf("}\n");
  fflush(stdout);
}

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s CPU list|meas [NAME...]|spin NAME SECONDS\n", argv[0]);
    return 1;
  }
  cpu_set_t s;
  CPU_ZERO(&s);
  CPU_SET(atoi(argv[1]), &s);
  if (sched_setaffinity(0, sizeof s, &s)) {
    perror("affinity");
    return 1;
  }
  for (size_t i = 0; i < sizeof ARENA; i++) ARENA[i] = (unsigned char)(i * 131 + (i >> 8) * 7 + 1);
  if (!strcmp(argv[2], "list")) {
    for (int i = 0; i < NKERNELS; i++)
      printf("%s %s %d %d %ld %ld\n", KERNELS[i].name, KERNELS[i].sym, KERNELS[i].unit_in, KERNELS[i].unit_out, KERNELS[i].n1, KERNELS[i].n2);
    return 0;
  }
  if (!strcmp(argv[2], "spin")) {
    for (int i = 0; i < NKERNELS; i++)
      if (!strcmp(KERNELS[i].name, argv[3])) {
        const kernel *K = &KERNELS[i];
        if (K->prep) K->prep(K->n2);
        struct timespec t0, t;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        double secs = atof(argv[4]);
        do {
          for (int r = 0; r < 1000; r++) K->run(K->n2);
          clock_gettime(CLOCK_MONOTONIC, &t);
        } while ((t.tv_sec - t0.tv_sec) + 1e-9 * (t.tv_nsec - t0.tv_nsec) < secs);
        return 0;
      }
    return 3;
  }
  open_counters();
  for (int i = 0; i < NKERNELS; i++) {
    if (argc > 3) {
      int found = 0;
      for (int a = 3; a < argc; a++) found |= !strcmp(argv[a], KERNELS[i].name);
      if (!found) continue;
    }
    measure_kernel(&KERNELS[i]);
  }
  return 0;
}
