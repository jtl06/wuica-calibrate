/* SPDX-License-Identifier: MIT */
// The probe harness: runs the generated probe loops (probes.s, from gen.py) and prints their cycles and instructions per
// iteration (the slope from 256 to 512 iterations, median of the slopes of 31 trials of 100 calls at each size, user-mode
// counters, one group, pinned to one CPU), plus raw events named in PROBE_EV (comma-separated hex configs; on a hybrid CPU they are opened on the P-core PMU).
//
//   probe CPU list                  name of every probe
//   probe CPU run [NAME...]         one JSON line per probe: {"name", "cyc", "ins", "ev": {"0x...": per iteration}}
//   probe CPU freq SECONDS          the clock: user-mode cycles of a dependent add chain over the CPU time it got (so that
//                                   preemption does not look like a lower clock), with the wall time beside it
//   probe CPU check                 opens the counters, prints {"ok": 1, "cycles": ..., "instructions": ...} (exit 0) or the
//                                   error (exit 1)
//
// The runner decides which probes the CPU can execute (probes.json: the ISA each needs) and never asks for others.
#define _GNU_SOURCE
#include <errno.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

typedef void (*fn)(void *, void *, long);
typedef struct {
  const char *name;
  fn f;
} probe;
extern const probe PROBES[];
extern const int NPROBES;

static unsigned char A[65536 + 8192] __attribute__((aligned(4096)));
static unsigned char O[65536 + 8192] __attribute__((aligned(4096)));

#define MAXEV 8
static int gfd = -1, nev = 0;
static char evname[MAXEV][24];

static unsigned long long read_ull(const char *path, int *ok) {
  unsigned long long v = 0;
  FILE *f = fopen(path, "r");
  *ok = 0;
  if (f) {
    *ok = fscanf(f, "%llu", &v) == 1;
    fclose(f);
  }
  return v;
}

static int open_one(unsigned type, unsigned long long config) {
  struct perf_event_attr pe;
  memset(&pe, 0, sizeof pe);
  pe.type = type;
  pe.size = sizeof pe;
  pe.config = config;
  pe.exclude_kernel = 1;
  pe.exclude_hv = 1;
  pe.read_format = PERF_FORMAT_GROUP;
  return syscall(__NR_perf_event_open, &pe, 0, -1, gfd, 0);
}

// cycles and instructions (required), then the raw events of PROBE_EV that open (others are reported as failed)
static int open_counters(int quiet) {
  int ok;
  unsigned long long core = read_ull("/sys/devices/cpu_core/type", &ok);  // hybrid CPU: the P-core PMU
  unsigned long long ext = ok ? core : 0;
  unsigned rawtype = ok ? (unsigned)core : PERF_TYPE_RAW;
  int fd = open_one(PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES | (ext << 32));
  if (fd < 0) {
    if (!quiet) printf("{\"ok\":0,\"error\":\"cycles\",\"errno\":%d}\n", errno);
    return -1;
  }
  gfd = fd;
  nev = 1;
  strcpy(evname[0], "cyc");
  if (open_one(PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS | (ext << 32)) < 0) {
    if (!quiet) printf("{\"ok\":0,\"error\":\"instructions\",\"errno\":%d}\n", errno);
    return -1;
  }
  nev = 2;
  strcpy(evname[1], "ins");
  const char *p = getenv("PROBE_EV");
  while (p && *p && nev < MAXEV) {
    char *e;
    unsigned long long c = strtoull(p, &e, 16);
    if (e == p) break;
    if (open_one(rawtype, c) >= 0) snprintf(evname[nev++], sizeof evname[0], "0x%04llx", c);
    else fprintf(stderr, "probe: raw event 0x%llx did not open (errno %d)\n", c, errno);
    p = *e ? e + 1 : e;
  }
  return 0;
}

static void rd(uint64_t *v) {
  uint64_t b[MAXEV + 1];
  if (read(gfd, b, sizeof(uint64_t) * (nev + 1)) != (ssize_t)(sizeof(uint64_t) * (nev + 1)) || (int)b[0] != nev) exit(2);
  for (int i = 0; i < nev; i++) v[i] = b[i + 1];
}

static int cmpd(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return x < y ? -1 : x > y;
}

#define TRIALS 31
#define CALLS 100
// one probe: TRIALS trials, each CALLS calls at 256 iterations then CALLS calls at 512, back to back; the trial's slope is the
// difference over 256 iterations, and the value is the median of the trials' slopes (per event). Measuring both sizes within one
// trial keeps them in the same state: some loops (a small loop across two cache lines on Alder Lake) run at one of several speeds
// that change from time to time, and slopes taken from medians of two separate series could mix two speeds into an impossible value.
static void measure(const probe *p) {
  static double s[MAXEV][TRIALS];
  for (int w = 0; w < 30; w++) {
    p->f(A, O + 2048, 256);
    p->f(A, O + 2048, 512);
  }
  for (int tr = 0; tr < TRIALS; tr++) {
    uint64_t a[MAXEV], b[MAXEV], c[MAXEV];
    rd(a);
    for (int r = 0; r < CALLS; r++) p->f(A, O + 2048, 256);
    rd(b);
    for (int r = 0; r < CALLS; r++) p->f(A, O + 2048, 512);
    rd(c);
    for (int j = 0; j < nev; j++) s[j][tr] = ((double)(c[j] - b[j]) - (double)(b[j] - a[j])) / CALLS / 256;
  }
  double v[MAXEV];
  for (int j = 0; j < nev; j++) {
    qsort(s[j], TRIALS, sizeof(double), cmpd);
    v[j] = s[j][TRIALS / 2];
  }
  printf("{\"name\":\"%s\",\"cyc\":%.4f,\"ins\":%.4f,\"ev\":{", p->name, v[0], v[1]);
  for (int j = 2; j < nev; j++) printf("%s\"%s\":%.4f", j > 2 ? "," : "", evname[j], v[j]);
  printf("}}\n");
  fflush(stdout);
}

static double now(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + 1e-9 * t.tv_nsec;
}

static double cputime(void) {
  struct timespec t;
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return t.tv_sec + 1e-9 * t.tv_nsec;
}

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "usage: %s CPU list|run [NAME...]|freq SECONDS|check\n", argv[0]);
    return 1;
  }
  cpu_set_t s;
  CPU_ZERO(&s);
  CPU_SET(atoi(argv[1]), &s);
  if (sched_setaffinity(0, sizeof s, &s)) {
    perror("affinity");
    return 1;
  }
  if (!strcmp(argv[2], "list")) {
    for (int i = 0; i < NPROBES; i++) printf("%s\n", PROBES[i].name);
    return 0;
  }
  unsigned csr;
  __asm__ volatile("stmxcsr %0" : "=m"(csr));
  csr |= 0x8040;  // FTZ + DAZ
  __asm__ volatile("ldmxcsr %0" : : "m"(csr));
  for (size_t i = 0; i < sizeof A; i++) ((volatile unsigned char *)A)[i] = 0;  // real pages, not the shared zero page
  for (size_t i = 0; i < sizeof O; i++) ((volatile unsigned char *)O)[i] = 0;
  if (open_counters(0)) return 1;
  if (!strcmp(argv[2], "check")) {
    uint64_t a[MAXEV], b[MAXEV];
    volatile uint64_t x = 0;
    rd(a);
    for (long i = 0; i < 1000000; i++) x += i;
    rd(b);
    printf("{\"ok\":1,\"cycles\":%llu,\"instructions\":%llu}\n", (unsigned long long)(b[0] - a[0]), (unsigned long long)(b[1] - a[1]));
    return 0;
  }
  if (!strcmp(argv[2], "freq")) {
    double secs = argc > 3 ? atof(argv[3]) : 0.2;
    uint64_t a[MAXEV], b[MAXEV];
    double t0 = now(), c0 = cputime(), t1, c1;
    rd(a);
    do {
      uint64_t x = 1;
      for (int i = 0; i < 100000; i++) __asm__ volatile("add %0, %0\n\tadd %0, %0\n\tadd %0, %0\n\tadd %0, %0" : "+r"(x));
      t1 = now();
    } while (t1 - t0 < secs);
    rd(b);
    c1 = cputime();
    if (c1 - c0 > t1 - t0) c1 = c0 + (t1 - t0);  // the two clocks' granularity
    printf("{\"cycles\":%llu,\"seconds\":%.6f,\"cpu_seconds\":%.6f,\"ghz\":%.4f}\n", (unsigned long long)(b[0] - a[0]), t1 - t0, c1 - c0,
           c1 > c0 ? (b[0] - a[0]) / (c1 - c0) / 1e9 : 0.0);
    return 0;
  }
  if (!strcmp(argv[2], "run")) {
    for (int i = 0; i < NPROBES; i++) {
      if (argc > 3) {
        int found = 0;
        for (int k = 3; k < argc; k++) found |= !strcmp(argv[k], PROBES[i].name);
        if (!found) continue;
      }
      measure(&PROBES[i]);
    }
    return 0;
  }
  return 1;
}
