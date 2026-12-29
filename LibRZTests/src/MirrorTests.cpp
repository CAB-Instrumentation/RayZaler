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

#define THIS_TEST_TAG "[Mirror]"

#include <catch2/catch_test_macros.hpp>
#include <TopLevelModel.h>
#include <OpticalElement.h>
#include <ReferenceFrame.h>
#include <cmath>
#include <string>

using namespace RZ;

//
// Mirrors against references that do not come from RayZaler: exact reflection on
// conic surfaces, computed with a separate script in Python. All of them have a
// thickness of 5 mm, i.e. their vertices are at z = 5 mm.
//
struct MirrorReference {
  const char *name;
  const char *model;

  // Landing points at z = 60 mm, after the reflection, of two rays (m)
  Real marginalX;  // Parallel to the axis, at (9, 0) mm
  Real skewX;      // Slope of 0.03 along X, through (4, 2) mm at z = 0
  Real skewY;
};

static const MirrorReference g_mirrors[] = {
  {
    "flat",
    "FlatMirror L(radius=.02, thickness=0.005);",
    9.000000000000e-03, 5.500000000000e-03, 2.000000000000e-03
  },
  {
    "concave spherical",
    "SphericalMirror L(radius=.02, thickness=0.005, curvature=0.2);",
    4.053195621341e-03, 3.381640416794e-03, 9.007996122851e-04
  },
  {
    "convex spherical",
    "SphericalMirror L(radius=.02, thickness=0.005, curvature=-0.2);",
    1.398338405483e-02, 7.629113093739e-03, 3.102357988577e-03
  },
  {
    "concave parabolic",
    "ParabolicMirror L(radius=.02, thickness=0.005, curvature=0.2);",
    4.058217891230e-03, 3.382137778294e-03, 9.010580980126e-04
  },
  {
    "convex parabolic",
    "ParabolicMirror L(radius=.02, thickness=0.005, curvature=-0.2);",
    1.397830606979e-02, 7.628610701472e-03, 3.102097937654e-03
  },
  {
    "ellipsoid, K = -0.5",
    "ConicMirror L(radius=.02, thickness=0.005, curvature=0.2, conic=-0.5);",
    4.055708671687e-03, 3.381889141387e-03, 9.009288779524e-04
  },
  {
    "hyperboloid, K = -3",
    "ConicMirror L(radius=.02, thickness=0.005, curvature=0.2, conic=-3);",
    4.068216655360e-03, 3.383131450087e-03, 9.015745227185e-04
  },
  {
    "convex hyperboloid, K = -3",
    "ConicMirror L(radius=.02, thickness=0.005, curvature=-0.2, conic=-3);",
    1.396819643920e-02, 7.627606982708e-03, 3.101578387299e-03
  },
  {
    "oblate, K = 1",
    "ConicMirror L(radius=.02, thickness=0.005, curvature=0.15, conic=1);",
    2.384699142499e-03, 2.675174014859e-03, 5.336814808317e-04
  },
};

TEST_CASE("Mirrors: exact ray tracing", THIS_TEST_TAG)
{
  for (auto &ref : g_mirrors) {
    INFO(ref.name);

    auto model = TopLevelModel::fromString(
      std::string(ref.model) +
      "translate(dz = 0.06) Detector det("
      "  cols = 64, rows = 64, pixelWidth = 0.01, pixelHeight = 0.01,"
      "  flip = true);"
      "path L to det;");
    REQUIRE(model);

    auto det = model->lookupDetector("det");
    REQUIRE(det);
    det->setRecordHits(true);

    Ray marginal, skew;
    marginal.origin    = Vec3(9e-3, 0, .9);
    marginal.direction = Vec3(0, 0, -1);
    skew.origin        = Vec3(4e-3 - .9 * .03, 2e-3, .9);
    skew.direction     = Vec3(.03, 0, -1).normalized();

    for (int nonSeq = 0; nonSeq < 2; ++nonSeq) {
      INFO((nonSeq ? "non sequential" : "sequential"));

      Real xy[4];
      int n = 0;
      for (auto &ray : {marginal, skew}) {
        RayList rays;
        rays.push_back(ray);

        det->clearHits();
        if (nonSeq)
          REQUIRE(model->traceNonSequential(rays));
        else
          REQUIRE(model->traceDefault(rays));

        // In non sequential mode the ray crosses the detector twice: on its way
        // to the mirror, and after the reflection
        auto &hits = det->hits();
        REQUIRE(hits.size() == (nonSeq ? 6 : 3));
        xy[n++] = hits[hits.size() - 3];
        xy[n++] = hits[hits.size() - 2];
      }

      REQUIRE(fabs(xy[0] - ref.marginalX) < 1e-11);
      REQUIRE(fabs(xy[1])                 < 1e-11);
      REQUIRE(fabs(xy[2] - ref.skewX)     < 1e-11);
      REQUIRE(fabs(xy[3] - ref.skewY)     < 1e-11);
    }

    delete model;
  }
}

// Count the rays of a square grid that hit the mirror
static size_t
countReflected(TopLevelModel *model, RayList const &rays)
{
  auto mirror = model->lookupOpticalElement("L");
  REQUIRE(mirror);

  mirror->setRecordHits(true);
  mirror->clearHits();
  REQUIRE(model->traceDefault(rays));
  return mirror->hits().size() / 3;
}

TEST_CASE("Mirrors: apertures", THIS_TEST_TAG)
{
  struct {
    const char *model;
    Real a, b;  // Semiaxes
    Real x0;    // Center
    Real hole;  // Radius of the hole
  } mirrors[] = {
    {"FlatMirror L(radius = 0.02);", .02, .02, 0, 0},
    {"FlatMirror L(width = 0.05, height = 0.03);", .025, .015, 0, 0},
    {"FlatMirror L(width = 0.03, height = 0.05);", .015, .025, 0, 0},
    // The hole does not depend on the thickness, nor on the order
    {"SphericalMirror L(radius = 0.02, curvature = 0.2, hole = 5e-3);", .02, .02, 0, 5e-3},
    {"SphericalMirror L(radius = 0.02, curvature = 0.2, hole = 17e-3);", .02, .02, 0, 17e-3},
    {"SphericalMirror L(hole = 17e-3, thickness = 5e-3, curvature = 0.2, radius = 0.02);", .02, .02, 0, 17e-3},
    {"SphericalMirror L(radius = 0.02, curvature = 0.2, x0 = 8e-3, hole = 5e-3);", .02, .02, 8e-3, 5e-3}
  };

  RayList rays;
  for (int i = -20; i <= 20; ++i) {
    for (int j = -20; j <= 20; ++j) {
      Ray ray;
      // Small offsets, to avoid rays in the edges
      ray.origin    = Vec3(1.5e-3 * i + 1e-5, 1.5e-3 * j + 2e-5, .9);
      ray.direction = Vec3(0, 0, -1);
      rays.push_back(ray);
    }
  }

  for (auto &mirror : mirrors) {
    INFO(mirror.model);

    size_t expected = 0;
    for (auto &ray : rays) {
      Real x = ray.origin.x - mirror.x0;
      Real y = ray.origin.y;
      Real u = x / mirror.a, v = y / mirror.b;
      if (u * u + v * v < 1 && x * x + y * y >= mirror.hole * mirror.hole)
        ++expected;
    }

    auto model = TopLevelModel::fromString(std::string(mirror.model) + "path L;");
    REQUIRE(model);
    REQUIRE(countReflected(model, rays) == expected);
    delete model;
  }
}

TEST_CASE("Mirrors: vertex of off-axis sections", THIS_TEST_TAG)
{
  // Sag of a paraboloid: rho^2 / 2R
  auto model = TopLevelModel::fromString(
    "ParabolicMirror L("
    "  radius = 0.02, vertexRelative = true, x0 = 0.03, y0 = 0.04,"
    "  curvature = 0.5);"
    "path L;");
  REQUIRE(model);

  Vec3 vertex = model->lookupOpticalElement("L")->getVertex();
  REQUIRE(fabs(vertex.x - .03)   < 1e-12);
  REQUIRE(fabs(vertex.y - .04)   < 1e-12);
  REQUIRE(fabs(vertex.z - .0025) < 1e-12);

  delete model;
}

//
// Classical Cassegrain: a parabola and a convex hyperbola that share a focus form
// a perfect image on axis. Primary with f = 0.5 m, secondary 0.35 m before it, and
// image 0.05 m behind the vertex of the primary. Therefore, for the secondary:
//
//   p = 0.15 m, q = 0.4 m, m = q / p = 8 / 3
//   R = 2pq / (q - p) = 0.48 m, K = -((m + 1) / (m - 1))^2 = -4.84
//
TEST_CASE("Mirrors: Cassegrain telescope", THIS_TEST_TAG)
{
  auto model = TopLevelModel::fromString(
    "ParabolicMirror M1("
    "  radius = 0.1, curvature = 1, hole = 0.01, vertexRelative = true);"
    "translate(dz = 0.35) rotate(180, 1, 0, 0)"
    "  ConicMirror M2("
    "    radius = 0.03, curvature = -0.48, conic = -4.84,"
    "    thickness = 5e-3, vertexRelative = true);"
    "translate(dz = -0.05) Detector det;"
    "path M1 to M2 to det;");
  REQUIRE(model);

  auto det = model->lookupDetector("det");
  REQUIRE(det);
  det->setRecordHits(true);

  // Annular pupil, out of the shadow of the secondary
  RayList rays;
  for (int i = 0; i < 6; ++i) {
    for (int j = 0; j < 24; ++j) {
      Real r = .04 + .01 * i;
      Real a = 2 * M_PI * j / 24;
      Ray ray;
      ray.origin    = Vec3(r * cos(a), r * sin(a), 2);
      ray.direction = Vec3(0, 0, -1);
      rays.push_back(ray);
    }
  }

  for (int nonSeq = 0; nonSeq < 2; ++nonSeq) {
    INFO((nonSeq ? "non sequential" : "sequential"));

    det->clearHits();
    if (nonSeq)
      REQUIRE(model->traceNonSequential(rays));
    else
      REQUIRE(model->traceDefault(rays));

    auto &hits = det->hits();
    REQUIRE(hits.size() == 3 * rays.size());
    for (size_t k = 0; k < hits.size(); k += 3) {
      REQUIRE(fabs(hits[k])     < 1e-10);
      REQUIRE(fabs(hits[k + 1]) < 1e-10);
    }
  }

  delete model;
}
