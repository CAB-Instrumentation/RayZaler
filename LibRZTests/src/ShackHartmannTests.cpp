//
//  Copyright (c) 2026 Javier Piqueras López
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License as
//  published by the Free Software Foundation, either version 3 of the
//  License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful, but
//  WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU Lesser General Public License for more details.
//
//  You should have received a copy of the GNU Lesser General Public
//  License along with this program.  If not, see
//  <http://www.gnu.org/licenses/>
//

#define CATCH_CONFIG_MAIN
#define THIS_TEST_TAG "[ShackHartmann]"

#include <catch2/catch_test_macros.hpp>
#include <TopLevelModel.h>
#include <OpticalElement.h>
#include <Zernike.h>
#include <Elements/PhaseScreen.h>
#include <cmath>
#include <vector>

using namespace RZ;

// Geometry of the test sensor. Light travels along -Z, as in every lens of
// RayZaler: the phase screen comes first, then the lenslets, then the detector.
#define SH_PITCH   1e-3  // Lenslet pitch [m]
#define SH_COLS    10    // Lenslets per side
#define SH_FOCAL   20e-3 // Focal length of the lenslets [m]
#define SH_RADIUS  5e-3  // Radius of the phase screen [m]
#define SH_DN      0.5   // Refractive index step of the phase screen

static const char *g_shackHartmann =
  "dof a2 = 0;"
  "dof a4 = 0;"

  "PhaseScreen ps(radius = 5e-3, ni = 1, no = 1.5, Z2 = a2, Z4 = a4);"

  "translate(dz = -5e-3)"
  "  LensletArray mla("
  "    width       = 10e-3,"
  "    height      = 10e-3,"
  "    cols        = 10,"
  "    rows        = 10,"
  "    thickness   = 1e-3,"
  "    focalLength = 20e-3,"
  "    n           = 1.5);"

  "on outputFocalPlane of mla Detector det("
  "  pixelWidth  = 10e-6,"
  "  pixelHeight = 10e-6,"
  "  cols        = 1024,"
  "  rows        = 1024,"
  "  flip        = true);"

  "path ps to mla to det;";

static const char *g_screenAndLens =
  "dof a2 = 0;"

  "PhaseScreen ps(radius = 5e-3, ni = 1, no = 1.5, Z2 = a2);"

  "translate(dz = -5e-3)"
  "  ConicLens L1("
  "    edgeThickness = 1e-3,"
  "    conic         = 0,"
  "    focalLength   = 0.1,"
  "    radius        = 10e-3);"

  "on backFocalPlane of L1 Detector det(flip = true);"

  "path ps to L1 to det;";

// A flat phase screen between two different "indices", with a detector
// right behind it: it must not bend oblique rays
static const char *g_obliqueScreen =
  "PhaseScreen ps(radius = 5e-3, ni = 1, no = 1.5);"
  "translate(dz = -1e-3) Detector det;"
  "path ps to det;";

// A single lenslet with the detector at its output focal plane
static const char *g_singleLenslet =
  "LensletArray mla("
  "  width       = 1e-3,"
  "  height      = 1e-3,"
  "  cols        = 1,"
  "  rows        = 1,"
  "  thickness   = 1e-3,"
  "  focalLength = 20e-3,"
  "  n           = 1.5);"
  "on outputFocalPlane of mla Detector det;"
  "path mla to det;";

struct Spot {
  Real x      = 0;
  Real y      = 0;
  Real maxRad = 0; // Largest distance from a hit to the lenslet axis
  unsigned n  = 0;
};

// Trace a regular collimated beam and return the hits in the detector
static std::vector<Real>
traceCollimated(
  TopLevelModel *model,
  Real radius,
  Real elevation = 90,
  unsigned int number = 50000)
{
  auto det = model->lookupOpticalElement("det");
  REQUIRE(det != nullptr);

  det->setRecordHits(true);
  det->clearHits(); // Hits accumulate between traces

  RayList rays;
  OMModel::addSkyBeam(rays, number, radius, 0, elevation, .1, 0, false);
  REQUIRE(model->traceDefault(rays));

  return det->hits();
}

static std::vector<Spot>
centroids(std::vector<Real> const &hits)
{
  std::vector<Spot> spots(SH_COLS * SH_COLS);

  for (size_t i = 0; i < hits.size(); i += 3) {
    Real x = hits[i], y = hits[i + 1];
    int col = floor(x / SH_PITCH) + SH_COLS / 2;
    int row = floor(y / SH_PITCH) + SH_COLS / 2;

    if (col < 0 || col >= SH_COLS || row < 0 || row >= SH_COLS)
      continue;

    Real cx = (col - SH_COLS / 2 + .5) * SH_PITCH;
    Real cy = (row - SH_COLS / 2 + .5) * SH_PITCH;
    auto &spot = spots[col + row * SH_COLS];

    spot.x      += x - cx;
    spot.y      += y - cy;
    spot.maxRad  = fmax(spot.maxRad, hypot(x - cx, y - cy));
    ++spot.n;
  }

  for (auto &spot : spots) {
    if (spot.n > 0) {
      spot.x /= spot.n;
      spot.y /= spot.n;
    }
  }

  return spots;
}

// Only subapertures that are fully illuminated
static bool
validSubaperture(int col, int row)
{
  Real x = (fabs(col - SH_COLS / 2 + .5) + .5) * SH_PITCH;
  Real y = (fabs(row - SH_COLS / 2 + .5) + .5) * SH_PITCH;

  return hypot(x, y) < SH_RADIUS;
}

TEST_CASE("Zernike gradients match finite differences", THIS_TEST_TAG)
{
  const Real h = 1e-6;
  // The origin is included: polar derivatives are singular there
  const Real points[][2] = {{0, 0}, {.3, 0}, {0, -.4}, {.5, .5}, {-.2, .7}};

  for (unsigned j = 0; j < 28; ++j) {
    Zernike Z(j);

    for (auto &p : points) {
      Real dx = (Z(p[0] + h, p[1]) - Z(p[0] - h, p[1])) / (2 * h);
      Real dy = (Z(p[0], p[1] + h) - Z(p[0], p[1] - h)) / (2 * h);

      REQUIRE(isZero(Z.gradX(p[0], p[1]) - dx, 1e-5));
      REQUIRE(isZero(Z.gradY(p[0], p[1]) - dy, 1e-5));
    }
  }
}

TEST_CASE("Zernike polynomials are right up to the last order of PhaseScreen", THIS_TEST_TAG)
{
  // At the edge of the pupil every radial polynomial is 1: Z(1, 0) = 1 for
  // the cosine terms (and m = 0) and Z at the angle pi / (2m) is 1 for the
  // sine terms. Before the factorials were computed in floating point, int
  // overflow broke this from radial order 13 on.
  for (unsigned j = 0; j < RZ_PHASE_SCREEN_ZERNIKE_COUNT; ++j) {
    Zernike Z(j);
    REQUIRE(Z.n() <= RZ_PHASE_SCREEN_MAX_ORDER);

    Real theta = Z.l() < 0 ? M_PI / (2 * Z.m()) : 0;
    REQUIRE(isZero(Z(cos(theta), sin(theta)) - 1, 1e-9));
  }

  // Gradients of the highest order against finite differences
  const Real h = 1e-6;
  const Real points[][2] = {{.3, 0}, {0, -.4}, {.5, .5}, {-.2, .7}};

  for (unsigned j = RZ_PHASE_SCREEN_ZERNIKE_COUNT - RZ_PHASE_SCREEN_MAX_ORDER - 1;
       j < RZ_PHASE_SCREEN_ZERNIKE_COUNT; ++j) {
    Zernike Z(j);

    for (auto &p : points) {
      Real dx = (Z(p[0] + h, p[1]) - Z(p[0] - h, p[1])) / (2 * h);
      Real dy = (Z(p[0], p[1] + h) - Z(p[0], p[1] - h)) / (2 * h);

      REQUIRE(isZero(Z.gradX(p[0], p[1]) - dx, 1e-4));
      REQUIRE(isZero(Z.gradY(p[0], p[1]) - dy, 1e-4));
    }
  }
}

TEST_CASE("Phase screen deflection survives a refractive lens", THIS_TEST_TAG)
{
  auto model = TopLevelModel::fromString(g_screenAndLens);
  REQUIRE(model != nullptr);

  // Z2 is a tilt in X: the slope of the equivalent surface is a2 / R
  const Real a2       = 1e-5;
  const Real expected = -SH_DN * a2 / SH_RADIUS * .1;
  Real       x[2]     = {0, 0};

  for (auto i = 0; i < 2; ++i) {
    REQUIRE(model->setDof("a2", i * a2));
    auto hits = traceCollimated(model, .5 * SH_RADIUS);
    REQUIRE(hits.size() > 0);

    for (size_t k = 0; k < hits.size(); k += 3)
      x[i] += hits[k];
    x[i] /= hits.size() / 3;
  }

  printf("Tilt: expected %g um, got %g um\n", 1e6 * expected, 1e6 * (x[1] - x[0]));
  REQUIRE(isZero(x[1] - x[0] - expected, .05 * fabs(expected)));

  delete model;
}

TEST_CASE("Lenslet array makes one spot per lenslet", THIS_TEST_TAG)
{
  auto model = TopLevelModel::fromString(g_shackHartmann);
  REQUIRE(model != nullptr);

  auto spots = centroids(traceCollimated(model, .999 * SH_RADIUS));

  for (auto row = 0; row < SH_COLS; ++row) {
    for (auto col = 0; col < SH_COLS; ++col) {
      if (validSubaperture(col, row)) {
        auto &spot = spots[col + row * SH_COLS];

        REQUIRE(spot.n > 100);
        REQUIRE(isZero(spot.x, 1e-6));
        REQUIRE(isZero(spot.y, 1e-6));
        // Without lenslets this would be .7 times the pitch
        REQUIRE(spot.maxRad < .05 * SH_PITCH);
      }
    }
  }

  delete model;
}

TEST_CASE("Shack-Hartmann measures tilt and defocus", THIS_TEST_TAG)
{
  auto model = TopLevelModel::fromString(g_shackHartmann);
  REQUIRE(model != nullptr);

  const Real a   = 5e-6;
  // Displacement per unit of slope of the screen, at the focal plane
  const Real arm = -SH_DN * SH_FOCAL;

  auto ref     = centroids(traceCollimated(model, .999 * SH_RADIUS));

  REQUIRE(model->setDof("a2", a));
  auto tilt    = centroids(traceCollimated(model, .999 * SH_RADIUS));

  REQUIRE(model->setDof("a2", 0));
  REQUIRE(model->setDof("a4", a));
  auto defocus = centroids(traceCollimated(model, .999 * SH_RADIUS));

  for (auto row = 0; row < SH_COLS; ++row) {
    for (auto col = 0; col < SH_COLS; ++col) {
      if (validSubaperture(col, row)) {
        auto n  = col + row * SH_COLS;
        Real cx = (col - SH_COLS / 2 + .5) * SH_PITCH;
        Real cy = (row - SH_COLS / 2 + .5) * SH_PITCH;

        // Z2 = x / R
        Real tx = arm * a / SH_RADIUS;
        // The lenslets are thick lenses: their effective focal length is
        // the one given in focalLength, so the lever arm must match it
        REQUIRE(isZero(tilt[n].x - ref[n].x - tx, .005 * fabs(tx)));
        REQUIRE(isZero(tilt[n].y - ref[n].y,      .005 * fabs(tx)));

        // Z4 = 2 (r / R)^2 - 1. Tolerance relative to the largest slope
        Real k  = 4 * arm * a / (SH_RADIUS * SH_RADIUS);
        REQUIRE(isZero(defocus[n].x - ref[n].x - k * cx, .005 * fabs(k) * SH_RADIUS));
        REQUIRE(isZero(defocus[n].y - ref[n].y - k * cy, .005 * fabs(k) * SH_RADIUS));
      }
    }
  }

  delete model;
}

TEST_CASE("A flat phase screen does not bend oblique rays", THIS_TEST_TAG)
{
  auto model = TopLevelModel::fromString(g_obliqueScreen);
  REQUIRE(model != nullptr);

  auto det = model->lookupOpticalElement("det");
  REQUIRE(det != nullptr);

  // 1 mrad and 10 mrad off axis. Before the fix the slope came out
  // multiplied by no / ni = 1.5
  for (Real theta : {1e-3, 1e-2}) {
    auto hits = traceCollimated(model, 2e-3, 90 - theta * 180 / M_PI, 1000);
    REQUIRE(hits.size() > 0);

    auto const &dirs = det->directions();
    REQUIRE(dirs.size() == hits.size());

    for (size_t k = 0; k < dirs.size(); k += 3) {
      Real slope = hypot(dirs[k], dirs[k + 1]) / fabs(dirs[k + 2]);
      REQUIRE(isZero(slope - tan(theta), 1e-9));
    }
  }

  delete model;
}

TEST_CASE("Lenslet output focal plane is at the paraxial focus", THIS_TEST_TAG)
{
  auto model = TopLevelModel::fromString(g_singleLenslet);
  REQUIRE(model != nullptr);

  auto det = model->lookupOpticalElement("det");
  REQUIRE(det != nullptr);

  // Thin beam on the lenslet axis: paraxial rays only
  auto hits = traceCollimated(model, 2e-5, 90, 2000);
  REQUIRE(hits.size() > 0);
  auto const &dirs = det->directions();

  // Least-squares distance from the detector to the point where the rays
  // cross the axis. Before the fix it was 0.16 mm (thin-lens formula)
  Real num = 0, den = 0;
  for (size_t k = 0; k < hits.size(); k += 3) {
    Real tx = dirs[k] / fabs(dirs[k + 2]);
    Real ty = dirs[k + 1] / fabs(dirs[k + 2]);
    num += hits[k] * tx + hits[k + 1] * ty;
    den += tx * tx + ty * ty;
  }

  Real shift = -num / den;
  printf("Lenslet focus: %g um from the focal plane\n", 1e6 * shift);
  REQUIRE(fabs(shift) < 1e-6);

  delete model;
}
