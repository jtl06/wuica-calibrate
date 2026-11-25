/* SPDX-License-Identifier: MIT */ // Box2D v3 (MIT): the solver's per-body integration loops (static tasks of solver.c, which is included here and left out of the
// build line's sources) and the wide (graph-colored, SIMD) contact solver stages, called directly in their SSE2 4-lane
// (contact_solver_w4.c) and AVX2 8-lane (contact_solver_w8.c, compiled by the library under a target("avx2") pragma) builds,
// bypassing the runtime width switch. One prepared color of wide constraints (OUT) over a pool of 128 dynamic bodies (IN);
// every lane is a dynamic body, so the scatter's per-lane store branches always go the same way. Rolling resistance and
// restitution are nonzero in every lane (the solve stage's rolling-resistance block runs and the restitution stage never skips
// a constraint). b2IntegratePositionsTask is not used: its lock and speed-clamp branches are taken jumps in every build.
// FTZ/DAZ are set in prep so that repeated solving cannot reach denormals.
#include "solver.c"
#include "harness.h"
#include <stdlib.h>
#include <xmmintrin.h>

#define POOL 128
static b2World world;
static b2ConstraintGraph graph;
static b2StepContext ctx;

static void setup_ctx(void) {
  _mm_setcsr(_mm_getcsr() | 0x8040); // FTZ | DAZ
  world.gravity = (b2Vec2){0.0f, -10.0f};
  world.contactSpeed = 3.0f;
  world.restitutionThreshold = 1.0f;
  world.enableRestitutionPropagation = false;
  ctx.world = &world;
  ctx.graph = &graph;
  ctx.dt = 1.0f / 60.0f, ctx.inv_dt = 60.0f;
  ctx.h = 1.0f / 240.0f, ctx.inv_h = 240.0f;
  ctx.contactSoftness = (b2Softness){30.0f, 0.9f, 0.1f};
  ctx.staticSoftness = (b2Softness){60.0f, 0.95f, 0.05f};
  ctx.maxLinearVelocity = 400.0f;
}

static void fill_states(b2BodyState *s, long n) {
  for (long i = 0; i < n; i++) {
    float t = (float)(i % 37) * 0.01f;
    s[i].linearVelocity = (b2Vec2){0.1f + t, -0.2f + t};
    s[i].angularVelocity = 0.05f - 0.5f * t;
    s[i].flags = b2_dynamicFlag;
    s[i].deltaPosition = (b2Vec2){0.001f * t, 0.0f};
    s[i].deltaRotation = (b2Rot){1.0f, 0.0f};
  }
}

// ---- body integration: states in OUT, sims in IN
static void prep_body(long n) {
  setup_ctx();
  b2BodySim *sim = (b2BodySim *)IN;
  for (long i = 0; i < n; i++) {
    sim[i] = (b2BodySim){0};
    sim[i].force = (b2Vec2){1.0f + 0.01f * (float)(i % 13), 2.0f};
    sim[i].torque = 0.5f;
    sim[i].invMass = 1.0f / (1.0f + (float)(i % 5));
    sim[i].invInertia = 2.0f;
    sim[i].linearDamping = 0.1f;
    sim[i].angularDamping = 0.2f;
    sim[i].gravityScale = 1.0f;
  }
  fill_states((b2BodyState *)OUT, n);
  ctx.sims = sim;
  ctx.states = (b2BodyState *)OUT;
}
NOINLINE void k_integrate_velocities(int n) { b2IntegrateVelocitiesTask((b2SolverBlock){0, (uint16_t)n, 0, 0}, &ctx); }
static void ivel(long n) { k_integrate_velocities((int)n), SINK += ((uint32_t *)OUT)[8 * n - 8]; }

// ---- wide contact constraints (layout of b2ContactConstraintWide in contact_solver_wide.inl: two index arrays, then 35 wide
// floats in declaration order)
enum { INV_MASS_A, INV_MASS_B, INV_IA, INV_IB, NORMAL_X, NORMAL_Y, ANCHOR_A1_X, ANCHOR_A1_Y, ANCHOR_B1_X, ANCHOR_B1_Y,
       ANCHOR_A2_X, ANCHOR_A2_Y, ANCHOR_B2_X, ANCHOR_B2_Y, NORMAL_MASS1, NORMAL_MASS2, BASE_SEP1, BASE_SEP2, NORMAL_IMP1,
       NORMAL_IMP2, TOTAL_NORMAL_IMP1, TOTAL_NORMAL_IMP2, TANGENT_IMP1, TANGENT_IMP2, ROLLING_IMP, FRICTION, TANGENT_SPEED,
       ROLLING_RESISTANCE, TANGENT_MASS1, TANGENT_MASS2, RESTITUTION, REL_VEL1, REL_VEL2, REST_IMP1, REST_IMP2, NFIELDS };

static void prep_wide(long n, int W) {
  setup_ctx();
  fill_states((b2BodyState *)IN, POOL);
  ctx.states = (b2BodyState *)IN;
  long size = W == 4 ? b2GetWideContactConstraintByteCountW4() : b2GetWideContactConstraintByteCountW8();
  if (size != (long)(2 * W * sizeof(int) + NFIELDS * W * sizeof(float))) abort();
  for (long c = 0; c < n; c++) {
    int *idx = (int *)(OUT + c * size);
    float *f = (float *)(idx + 2 * W);
    for (int j = 0; j < W; j++) {
      long l = c * W + j;
      idx[j] = 1 + (int)((2 * l) % POOL); // index + 1 (0 = static); A and B distinct within each constraint
      idx[W + j] = 1 + (int)((2 * l + 1) % POOL);
      float t = (float)(l % 11) * 0.01f;
      float v[NFIELDS] = {0};
      v[INV_MASS_A] = 1.0f, v[INV_MASS_B] = 0.5f, v[INV_IA] = 2.0f, v[INV_IB] = 1.0f;
      v[NORMAL_X] = 0.0f, v[NORMAL_Y] = 1.0f;
      v[ANCHOR_A1_X] = -0.5f, v[ANCHOR_A1_Y] = -0.5f, v[ANCHOR_B1_X] = -0.5f, v[ANCHOR_B1_Y] = 0.5f;
      v[ANCHOR_A2_X] = 0.5f, v[ANCHOR_A2_Y] = -0.5f, v[ANCHOR_B2_X] = 0.5f, v[ANCHOR_B2_Y] = 0.5f;
      v[NORMAL_MASS1] = 0.4f, v[NORMAL_MASS2] = 0.4f;
      v[BASE_SEP1] = -0.005f - t, v[BASE_SEP2] = 0.002f - t;
      v[NORMAL_IMP1] = 0.1f, v[NORMAL_IMP2] = 0.1f;
      v[FRICTION] = 0.6f;
      v[ROLLING_RESISTANCE] = 0.02f;
      v[TANGENT_MASS1] = 0.3f, v[TANGENT_MASS2] = 0.3f;
      v[RESTITUTION] = 0.3f;
      v[REL_VEL1] = -2.0f - t, v[REL_VEL2] = -1.5f;
      for (int k = 0; k < NFIELDS; k++) f[k * W + j] = v[k];
    }
  }
  graph.colors[0].wideConstraints = OUT;
  graph.colors[0].wideConstraintCount = (int)n;
}
static void prep4(long n) { prep_wide(n, 4); }
static void prep8(long n) { prep_wide(n, 8); }
#define BLK(n) ((b2SolverBlock){0, (uint16_t)(n), 0, 0})
static void ws4(long n) { b2WarmStartContacts_WideW4(BLK(n), &ctx), SINK += IN[0]; }
static void ws8(long n) { b2WarmStartContacts_WideW8(BLK(n), &ctx), SINK += IN[0]; }
static void push4(long n) { b2PushContacts_WideW4(BLK(n), &ctx), SINK += IN[0]; }
static void push8(long n) { b2PushContacts_WideW8(BLK(n), &ctx), SINK += IN[0]; }
static void solve4(long n) { b2SolveContacts_WideW4(BLK(n), &ctx), SINK += IN[0]; }
static void solve8(long n) { b2SolveContacts_WideW8(BLK(n), &ctx), SINK += IN[0]; }
static void rest4(long n) { b2ApplyRestitution_WideW4(BLK(n), &ctx), SINK += IN[0]; }
static void rest8(long n) { b2ApplyRestitution_WideW8(BLK(n), &ctx), SINK += IN[0]; }

const kernel KERNELS[] = {
  K("integrate_velocities", "k_integrate_velocities", 96, 32, 64, 128, prep_body, ivel),
  K("warm_start_w4", "b2WarmStartContacts_WideW4", 592, 592, 16, 32, prep4, ws4),
  K("warm_start_w8", "b2WarmStartContacts_WideW8", 1184, 1184, 8, 16, prep8, ws8),
  K("push_w4", "b2PushContacts_WideW4", 592, 592, 16, 32, prep4, push4),
  K("push_w8", "b2PushContacts_WideW8", 1184, 1184, 8, 16, prep8, push8),
  K("solve_w4", "b2SolveContacts_WideW4", 592, 592, 16, 32, prep4, solve4),
  K("solve_w8", "b2SolveContacts_WideW8", 1184, 1184, 8, 16, prep8, solve8),
  K("restitution_w4", "b2ApplyRestitution_WideW4", 592, 592, 16, 32, prep4, rest4),
  K("restitution_w8", "b2ApplyRestitution_WideW8", 1184, 1184, 8, 16, prep8, rest8),
};
NK(KERNELS);
