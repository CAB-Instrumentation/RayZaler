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

#define THIS_TEST_TAG "[Lens]"

#include <catch2/catch_test_macros.hpp>
#include <TopLevelModel.h>
#include <OpticalElement.h>
#include <ReferenceFrame.h>
#include <cmath>
#include <string>
#include <vector>

using namespace RZ;

//
// Lenses against references that do not come from RayZaler: paraxial (ABCD)
// foci, and exact ray tracing (Snell's law on conic surfaces), both computed
// with a separate script in Python.
//
// All of them have a radius of 12.5 mm, and are placed at the origin.
//
struct LensReference {
  const char *name;
  const char *model;
  Real backFocus;  // Focus of a beam that enters through the front (z, m)
  Real frontFocus; // Focus of a beam that enters through the back (z, m)

  // Landing points at z = -30 mm of two rays (m)
  Real marginalX;  // Parallel to the axis, at (9, 0) mm
  Real skewX;      // Slope of 0.03 along X, through (4, 2) mm at z = 0
  Real skewY;
};

static const LensReference g_lenses[] = {
    {
      "thin biconvex",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.1, backCurvature=0.1, frontConic=0, backConic=0, n=1.5, thickness=0.003);",
      -1.009974874372e-01, 1.009974874372e-01,
      6.314284535967e-03, 3.698053585997e-03, 1.410960337233e-03
    },
    {
      "thick biconvex",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.04, backCurvature=0.04, frontConic=0, backConic=0, n=1.5, thickness=0.012);",
      -4.389473684211e-02, 4.389473684211e-02,
      2.514729124133e-03, 2.114378962025e-03, 6.406516565975e-04
    },
    {
      "biconvex, n = 1.8",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.06, backCurvature=0.06, frontConic=0, backConic=0, n=1.8, thickness=0.006);",
      -3.964772727273e-02, 3.964772727273e-02,
      1.807335347318e-03, 1.826762535014e-03, 4.848766929890e-04
    },
    {
      "asymmetric biconvex",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.05, backCurvature=0.2, frontConic=0, backConic=0, n=1.5, thickness=0.006);",
      -7.982100436081e-02, 8.343706015532e-02,
      5.538849127842e-03, 3.341816427105e-03, 1.234139559648e-03
    },
    {
      "plano-convex",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.05, backCurvature=10000, frontConic=0, backConic=0, n=1.5, thickness=0.005);",
      -9.837234926675e-02, 1.032933501824e-01,
      6.160609747309e-03, 3.615316445372e-03, 1.367077221451e-03
    },
    {
      "convex-plano",
      "ConicLens L("
      "radius=0.0125, frontCurvature=10000, backCurvature=0.05, frontConic=0, backConic=0, n=1.5, thickness=0.005);",
      -1.032933501824e-01, 9.837234926675e-02,
      6.449432930290e-03, 3.758766976143e-03, 1.459494379195e-03
    },
    {
      "meniscus",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.04, backCurvature=-0.08, frontConic=0, backConic=0, n=1.5, thickness=0.006);",
      -1.462689615271e-01, 1.606834194253e-01,
      6.877630536188e-03, 3.942271002923e-03, 1.525087479624e-03
    },
    {
      "biconcave",
      "ConicLens L("
      "radius=0.0125, frontCurvature=-0.08, backCurvature=-0.08, frontConic=0, backConic=0, n=1.5, thickness=0.003);",
      7.899689440994e-02, -7.899689440994e-02,
      1.238214112259e-02, 6.356148645023e-03, 2.746257832127e-03
    },
    {
      "conic, K = -1",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.05, backCurvature=0.05, frontConic=-1, backConic=-1, n=1.5, thickness=0.008);",
      -5.263013698630e-02, 5.263013698630e-02,
      3.778479604196e-03, 2.596244243841e-03, 8.735968413098e-04
    },
    {
      "conic, K = -2.5 and 0.5",
      "ConicLens L("
      "radius=0.0125, frontCurvature=0.05, backCurvature=0.06, frontConic=-2.5, backConic=0.5, n=1.5, thickness=0.008);",
      -5.681750179580e-02, 5.751790193090e-02,
      4.230466300901e-03, 2.764758409188e-03, 9.565528105211e-04
    },
    {
      "doublet",
      "ConicDoublet L("
      "radius=0.0125, n1=1.517, n2=1.62, frontCurvature=.06, middleCurvature=-.05, backCurvature=-.15, frontConic=0, middleConic=0, backConic=0, thickness1=8e-3, thickness2=3e-3);",
      -9.445818280975e-02, 9.895946350333e-02,
      6.122832069551e-03, 3.546016849590e-03, 1.359230978149e-03
    },
    {
      "triplet",
      "ConicTriplet L("
      "radius=0.0125, n1=1.517, n2=1.62, n3=1.517, frontCurvature=.06, middleCurvature1=-.05, middleCurvature2=.05, backCurvature=-.06, thickness1=7e-3, thickness2=3e-3, thickness3=7e-3);",
      -8.162527556586e-02, 8.162527556586e-02,
      5.814027942169e-03, 3.377221174228e-03, 1.304336052888e-03
    },
    {
      "parabolic",
      "ParabolicLens L("
      "radius=0.0125, frontCurvature=0.05, backCurvature=0.05, n=1.5, thickness=0.008);",
      -5.263013698630e-02, 5.263013698630e-02,
      3.778479604196e-03, 2.596244243841e-03, 8.735968413098e-04
    },
};

static Real
portZ(TopLevelModel *model, std::string const &port)
{
  auto lens = model->lookupElement("L");
  REQUIRE(lens);
  auto frame = lens->getPortFrame(port);
  REQUIRE(frame);
  return frame->getCenter().z;
}

TEST_CASE("Lenses: exact ray tracing", THIS_TEST_TAG)
{
  for (auto &ref : g_lenses) {
    INFO(ref.name);

    auto model = TopLevelModel::fromString(
      std::string(ref.model) +
      "translate(dz = -0.03) Detector det("
      "  cols = 64, rows = 64, pixelWidth = 0.01, pixelHeight = 0.01,"
      "  flip = true);"
      "path L to det;");
    REQUIRE(model);

    auto det = model->lookupDetector("det");
    REQUIRE(det);
    det->setRecordHits(true);

    Ray marginal, skew;
    marginal.origin    = Vec3(9e-3, 0, .5);
    marginal.direction = Vec3(0, 0, -1);
    skew.origin        = Vec3(4e-3 - .5 * .03, 2e-3, .5);
    skew.direction     = Vec3(.03, 0, -1).normalized();

    // The source is beyond 2R for most of the surfaces
    for (int nonSeq = 0; nonSeq < 2; ++nonSeq) {
      INFO((nonSeq ? "non sequential" : "sequential"));

      std::vector<Real> xy;
      for (auto &ray : {marginal, skew}) {
        RayList rays;
        rays.push_back(ray);

        det->clearHits();
        if (nonSeq)
          REQUIRE(model->traceNonSequential(rays));
        else
          REQUIRE(model->traceDefault(rays));

        auto &hits = det->hits();
        REQUIRE(hits.size() == 3);
        xy.push_back(hits[0]);
        xy.push_back(hits[1]);
      }

      REQUIRE(fabs(xy[0] - ref.marginalX) < 1e-11);
      REQUIRE(fabs(xy[1])                 < 1e-11);
      REQUIRE(fabs(xy[2] - ref.skewX)     < 1e-11);
      REQUIRE(fabs(xy[3] - ref.skewY)     < 1e-11);
    }

    delete model;
  }
}

TEST_CASE("Lenses: focal planes at the paraxial foci", THIS_TEST_TAG)
{
  for (auto &ref : g_lenses) {
    INFO(ref.name);

    auto model = TopLevelModel::fromString(ref.model);
    REQUIRE(model);

    REQUIRE(fabs(portZ(model, "backFocalPlane")  - ref.backFocus)  < 1e-9);
    REQUIRE(fabs(portZ(model, "frontFocalPlane") - ref.frontFocus) < 1e-9);

    delete model;
  }
}

// Paraxial rays from the center of the object plane must cross the axis at the
// image plane
TEST_CASE("Lenses: object and image planes are conjugates", THIS_TEST_TAG)
{
  for (auto &ref : g_lenses) {
    std::string name(ref.name);

    // Neither object nor image are at a finite distance or in front of the
    // detector in these; the triplet does not have these planes
    if (name == "plano-convex" || name == "convex-plano" || name == "triplet"
      || name == "meniscus" || name == "biconcave")
      continue;

    INFO(name);

    auto model = TopLevelModel::fromString(
      std::string(ref.model) +
      "on imagePlane of L Detector det(flip = true);"
      "path L to det;");
    REQUIRE(model);

    auto det = model->lookupDetector("det");
    REQUIRE(det);
    det->setRecordHits(true);

    Real slope = 1e-4;
    Ray ray;
    ray.origin    = Vec3(0, 0, portZ(model, "objectPlane"));
    ray.direction = Vec3(slope, 0, -1).normalized();

    RayList rays;
    rays.push_back(ray);
    REQUIRE(model->traceDefault(rays));

    auto &hits = det->hits();
    REQUIRE(hits.size() == 3);
    REQUIRE(fabs(hits[0]) < 1e-9);

    delete model;
  }
}
