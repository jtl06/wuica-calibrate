/* SPDX-License-Identifier: MIT */ // Bullet (zlib): the sequential-impulse (projected Gauss-Seidel) row solvers of btSequentialImpulseConstraintSolver.cpp, which
// is included here (and left out of the build line) so that its static row functions can be called directly instead of through
// the solver's function pointers. Each kernel is the solver's own sweep over a constraint pool, as in solveSingleIteration /
// solveGroupCacheFriendlySplitImpulseIterations: pool[order[j]] against the two solver bodies it names, tracking the largest
// squared residual. Bullet's SSE path (its default on Windows and macOS, off on Linux) is enabled by -DBT_USE_SSE
// -DBT_USE_SIMD_VECTOR3 in the build line, so the btVector3 math of the scalar-reference rows is SSE too.
// Data: 32 solver bodies (IN), n constraints (OUT), identity order table (AUX); constraint j acts on bodies 2j and
// 2j+1+2*floor(j/16) mod 32.
// Contact rows (lower limit 0) and friction rows (limits +-10); the clamp branches of the scalar rows are predictable (a few
// rows settle on a limit; no mispredictions measured). FTZ/DAZ are set in prep: repeated sweeps converge and the impulse deltas
// would go denormal.
#include "BulletDynamics/ConstraintSolver/btSequentialImpulseConstraintSolver.cpp"
#include "harness.h"
#include <new>
#include <xmmintrin.h>

#define POOL 32
// the row function is inlined into the sweep (gcc -O2 and clang would call it otherwise); clang still calls the non-inline
// btSolverBody::internalApplyImpulse/internalApplyPushImpulse from the *_ref rows (Bullet's SIMD_FORCE_INLINE is plain inline on Linux)
#define FLAT __attribute__((flatten))
#ifdef __clang__
#define INLINE_CALL [[clang::always_inline]]
#else
#define INLINE_CALL
#endif
static btSolverBody *bodies() { return (btSolverBody *)IN; }
static btSolverConstraint *rows() { return (btSolverConstraint *)OUT; }
static int *order() { return (int *)AUX; }
static char dummy_body[64]; // m_originalBody must be non-null for the impulses to be applied; it is never dereferenced

static void prep_rows(long n, bool contact) {
  _mm_setcsr(_mm_getcsr() | 0x8040); // FTZ | DAZ
  for (int i = 0; i < POOL; i++) {
    btSolverBody *b = new (bodies() + i) btSolverBody;
    memset((void *)b, 0, sizeof *b);
    b->m_worldTransform.setIdentity();
    btScalar im = 1.0f / (1.0f + (float)(i % 3));
    b->m_invMass = btVector3(im, im, im);
    b->m_linearFactor = btVector3(1, 1, 1);
    b->m_angularFactor = btVector3(1, 1, 1);
    b->m_deltaLinearVelocity = btVector3(0.01f * (float)(i % 5), -0.02f, 0.0f);
    b->m_pushVelocity = btVector3(0.0f, 0.001f * (float)(i % 4), 0.0f);
    b->m_originalBody = (btRigidBody *)dummy_body;
  }
  for (long j = 0; j < n; j++) {
    btSolverConstraint *c = new (rows() + j) btSolverConstraint;
    memset((void *)c, 0, sizeof *c);
    float t = 0.01f * (float)(j % 7);
    btVector3 nrm = contact ? btVector3(0, 1, 0) : btVector3(1, 0, 0);
    c->m_contactNormal1 = nrm;
    c->m_contactNormal2 = -nrm;
    c->m_relpos1CrossNormal = btVector3(0.5f, 0.0f, -0.5f + t);
    c->m_relpos2CrossNormal = btVector3(-0.5f, 0.0f, 0.5f);
    c->m_angularComponentA = btVector3(0.2f, 0.0f, -0.2f);
    c->m_angularComponentB = btVector3(-0.2f, 0.0f, 0.2f);
    c->m_appliedImpulse = btSimdScalar(0.1f);
    c->m_appliedPushImpulse = btSimdScalar(0.05f);
    c->m_friction = 0.5f;
    c->m_jacDiagABInv = 0.4f + t;
    c->m_rhs = contact ? 0.5f + t : 0.1f - t;
    c->m_cfm = 0.01f;
    c->m_lowerLimit = contact ? 0.0f : -10.0f;
    c->m_upperLimit = contact ? 1e30f : 10.0f;
    c->m_rhsPenetration = 0.2f + t;
    c->m_frictionIndex = (int)j;
    c->m_solverBodyIdA = (int)((2 * j) % POOL);
    c->m_solverBodyIdB = (int)((2 * j + 1 + 2 * (j / (POOL / 2))) % POOL); // no two rows on the same body pair
    order()[j] = (int)j;
  }
}
static void prep_contact(long n) { prep_rows(n, true); }
static void prep_friction(long n) { prep_rows(n, false); }

typedef btScalar (*rowfn)(btSolverBody &, btSolverBody &, const btSolverConstraint &);
// the solver's sweep (solveSingleIteration), with the row function inlined
template <rowfn F> static inline btScalar sweep(int n) {
  btScalar leastSquaresResidual = 0.f;
  btSolverBody *pool = bodies();
  const btSolverConstraint *cs = rows();
  const int *ord = order();
  for (int j = 0; j < n; j++) {
    const btSolverConstraint &solveManifold = cs[ord[j]];
    btScalar residual;
    INLINE_CALL residual = F(pool[solveManifold.m_solverBodyIdA], pool[solveManifold.m_solverBodyIdB], solveManifold);
    leastSquaresResidual = btMax(leastSquaresResidual, residual * residual);
  }
  return leastSquaresResidual;
}
extern "C" {
NOINLINE FLAT btScalar k_generic_sse2(int n) { return sweep<gResolveSingleConstraintRowGeneric_sse2>(n); }
NOINLINE FLAT btScalar k_lowerlimit_sse2(int n) { return sweep<gResolveSingleConstraintRowLowerLimit_sse2>(n); }
NOINLINE FLAT btScalar k_split_sse2(int n) { return sweep<gResolveSplitPenetrationImpulse_sse2>(n); }
NOINLINE FLAT btScalar k_generic_ref(int n) { return sweep<gResolveSingleConstraintRowGeneric_scalar_reference>(n); }
NOINLINE FLAT btScalar k_lowerlimit_ref(int n) { return sweep<gResolveSingleConstraintRowLowerLimit_scalar_reference>(n); }
NOINLINE FLAT btScalar k_split_ref(int n) { return sweep<gResolveSplitPenetrationImpulse_scalar_reference>(n); }
}
#define R(f) \
  static void r_##f(long n) { SINK += (uint64_t)(k_##f((int)n) * 1000.0f); }
R(generic_sse2) R(lowerlimit_sse2) R(split_sse2) R(generic_ref) R(lowerlimit_ref) R(split_ref)

#define SB ((int)sizeof(btSolverConstraint))
const kernel KERNELS[] = {
  K("generic_sse2", "k_generic_sse2", SB, SB, 32, 64, prep_friction, r_generic_sse2),
  K("lowerlimit_sse2", "k_lowerlimit_sse2", SB, SB, 32, 64, prep_contact, r_lowerlimit_sse2),
  K("split_sse2", "k_split_sse2", SB, SB, 32, 64, prep_contact, r_split_sse2),
  K("generic_ref", "k_generic_ref", SB, SB, 32, 64, prep_friction, r_generic_ref),
  K("lowerlimit_ref", "k_lowerlimit_ref", SB, SB, 32, 64, prep_contact, r_lowerlimit_ref),
  K("split_ref", "k_split_ref", SB, SB, 32, 64, prep_contact, r_split_ref),
};
NK(KERNELS);
