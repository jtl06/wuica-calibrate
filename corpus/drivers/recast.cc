/* SPDX-License-Identifier: MIT */ // Recast/Detour (zlib): the navmesh builder's single-loop geometry functions over n vertices / triangles / polygon edges.
// RecastContour.cpp and DetourCommon.cpp are included here (and left out of the build line) so that their static helpers
// calcAreaOfPolygon2D and projectPoly can be called directly. Data: a 16x16 grid of vertices with gentle slopes, so that every
// triangle is walkable (for rcClearUnwalkableTriangles, slope 2: every one too steep) and the slope test goes the same way every
// time; a regular polygon for the polygon functions, its first n vertices used at size n; the query point lies beyond the
// polygon's z range so that the crossing test of dtPointInPolygon is never true. Not used (taken branches inside the loop,
// measured): rcOffsetPoly (safe-normalize, modulo and bevel branches: 6-9 taken per vertex) and dtDistancePtPolyEdgesSqr
// (clamp branches of dtDistancePtSegSqr2D: 2-5 taken per edge).
#include "RecastContour.cpp"
#include "DetourCommon.cpp"
#include "harness.h"
#include <math.h>

static float *verts() { return (float *)IN; }

static float SLOPE = 0.0f;
static void prep_grid(long n) { // 256 grid vertices in AUX, n triangles (int[3]) in IN, area ids in OUT
  float *v = (float *)AUX;
  for (int z = 0; z < 16; z++)
    for (int x = 0; x < 16; x++) {
      float *p = v + 3 * (z * 16 + x);
      p[0] = (float)x, p[2] = (float)z, p[1] = SLOPE * (float)x + 0.05f * (float)((x * 7 + z * 3) % 5);
    }
  int *t = (int *)IN;
  for (long i = 0; i < n; i++) {
    int c = (int)(i % 225), x = c % 15, z = c / 15;
    t[3 * i] = z * 16 + x, t[3 * i + 1] = (z + 1) * 16 + x, t[3 * i + 2] = z * 16 + x + 1; // +y normal
  }
  for (long i = 0; i < n; i++) OUT[i] = 0;
}
static void prep_steep(long n) { // slope 2 in x: every triangle is too steep, so rcClearUnwalkableTriangles clears every one
  SLOPE = 2.0f, prep_grid(n), SLOPE = 0.0f;
}
static void prep_poly(long n) { // regular n-gon (CCW in x/z), float[3] vertices in IN; int[4] vertices in AUX
  int *iv = (int *)AUX;
  for (long i = 0; i < n; i++) {
    double a = 2.0 * M_PI * (double)i / (double)n;
    float *p = verts() + 3 * i;
    p[0] = (float)(100.0 * cos(a)), p[1] = 1.0f, p[2] = (float)(100.0 * sin(a));
    iv[4 * i] = (int)(1000.0 * cos(a)), iv[4 * i + 1] = 0, iv[4 * i + 2] = (int)(1000.0 * sin(a)), iv[4 * i + 3] = 0;
  }
}
static void prep_center(long n) { // n vertex indices (unsigned short) into 256 grid vertices
  prep_grid(1);
  unsigned short *idx = (unsigned short *)IN;
  for (long i = 0; i < n; i++) idx[i] = (unsigned short)((i * 37) % 256);
}

extern "C" {
NOINLINE int k_poly_area(const int *v, int n) { return calcAreaOfPolygon2D(v, n); }
NOINLINE void k_project_poly(const float *axis, const float *poly, int n, float *mn, float *mx) {
  projectPoly(axis, poly, n, *mn, *mx);
}
}
static float bmin[3], bmax[3];
static void bounds(long n) { rcCalcBounds(verts(), (int)n, bmin, bmax), SINK += (uint64_t)bmax[0]; }
static void mark(long n) {
  rcMarkWalkableTriangles(0, 45.0f, (const float *)AUX, 256, (const int *)IN, (int)n, OUT), SINK += OUT[n - 1];
}
static void clear(long n) {
  rcClearUnwalkableTriangles(0, 45.0f, (const float *)AUX, 256, (const int *)IN, (int)n, OUT), SINK += OUT[n - 1];
}
static void area(long n) { SINK += (uint64_t)k_poly_area((const int *)AUX, (int)n); }
static const float PT[3] = {3.0f, 1.0f, 150.0f};
static void pip(long n) { SINK += dtPointInPolygon(PT, verts(), (int)n); }
static const float AXIS[3] = {0.6f, 0.0f, 0.8f};
static void proj(long n) {
  float mn, mx;
  k_project_poly(AXIS, verts(), (int)n, &mn, &mx), SINK += (uint64_t)(mx - mn);
}
static void center(long n) {
  float tc[3];
  dtCalcPolyCenter(tc, (const unsigned short *)IN, (int)n, (const float *)AUX), SINK += (uint64_t)tc[0];
}

const kernel KERNELS[] = {
  K("calc_bounds", "_Z12rcCalcBoundsPKfiPfS1_", 12, 0, 512, 1024, prep_poly, bounds),
  K("mark_walkable", "_Z23rcMarkWalkableTrianglesP9rcContextfPKfiPKiiPh", 12, 1, 512, 1024, prep_grid, mark),
  K("clear_unwalkable", "_Z26rcClearUnwalkableTrianglesP9rcContextfPKfiPKiiPh", 12, 1, 512, 1024, prep_steep, clear),
  K("poly_area", "k_poly_area", 16, 0, 512, 1024, prep_poly, area),
  K("point_in_poly", "_Z16dtPointInPolygonPKfS0_i", 12, 0, 512, 1024, prep_poly, pip),
  K("project_poly", "k_project_poly", 12, 0, 512, 1024, prep_poly, proj),
  K("calc_poly_center", "_Z16dtCalcPolyCenterPfPKtiPKf", 2, 0, 2048, 4096, prep_center, center),
};
NK(KERNELS);
