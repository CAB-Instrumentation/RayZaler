//
//  Copyright (c) 2025 Gonzalo José Carracedo Carballal
//  Copyright (c) 2025 Pablo Álvarez Martín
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

#ifndef _LENS_HELPERS_H
#define _LENS_HELPERS_H

#include <Vector.h>
#include <Surfaces/Conic.h>

namespace RZ {
  struct LensSurfaceProperties 
  {
    Real radius;
    Real Rc, Rc2;
    Real sigma;
    Real Kc;
    bool convex;
    bool parabola;
    Real displacement;
    Real x0, y0;
    Real rho0, rho02;

    inline void
    setProperties(Real rCurv, Real K, Real R, Real cx0, Real cy0)
    {
      Real R2 = R * R;

      radius = R;

      Rc     = fabs(rCurv);
      Rc2    = Rc * Rc;
      convex = rCurv > 0;
      sigma  = convex ? 1 : -1;

      Kc     = K;
      x0     = cx0;
      y0     = cy0;

      rho02  = x0 * x0 + y0 * y0;
      rho0   = sqrt(rho02);

      parabola = isZero(K + 1);

      if (parabola)
        displacement = .5 * R2 / Rc;
      else
        displacement = (Rc - sqrt(Rc2 - (K + 1) * R2)) / (K + 1);
    }

    inline Real
    zVal(Real rho) const
    {
      Real r = rho - rho0;
      Real r2 = r * r;
      Real K1 = Kc + 1;

      if (parabola)
        return -sigma * (.5 / Rc * r2 - displacement);
      else
        return -sigma * ((Rc - sqrt(Rc2 - K1 * r2)) / K1 - displacement);
    }

    static inline Real
    Rmax(
      LensSurfaceProperties const &surf1,
      LensSurfaceProperties const &surf2,
      Real edgeThickness)
    {
      return RZ::ConicSurface::Rmax(
        surf1.sigma, surf1.Rc, surf1.Kc, surf1.displacement,
        surf2.sigma, surf2.Rc, surf2.Kc, surf2.displacement,
        edgeThickness);
    }

    static inline bool
    zLimits(
      Real &zSupVal,
      Real &zInfVal,
      LensSurfaceProperties const &surf1,
      LensSurfaceProperties const &surf2,
      Real Rmax)
    {
      Real zSup[4];
      Real zInf[4];

      const Real radius = surf1.radius;
      const Real rho    = surf1.rho0;
      
      if (rho > Rmax - radius)
        return false;

      zSup[0] = surf2.zVal(rho);     // z(0,0) -> vertex
      zSup[1] = surf2.zVal(0);       // z(x0, y0)
      zSup[2] = surf2.zVal(+radius); // z(x0-r, y0-r)
      zSup[3] = surf2.zVal(-radius); // z(x0+r, y0+r)
      
      zInf[0] = surf1.zVal(rho);     // z(0,0) -> vertex
      zInf[1] = surf1.zVal(0);       // z(x0, y0)
      zInf[2] = surf1.zVal(+radius); // z(x0-r, y0-r)
      zInf[3] = surf1.zVal(-radius); // z(x0+r, y0+r)

      if (rho < radius) {
        zSupVal += fmin(zSup[0], fmin(zSup[1], fmin(zSup[2], zSup[3])));
        zInfVal += fmax(zInf[0], fmax(zInf[1], fmax(zInf[2], zInf[3])));
      } else {
        zSupVal += fmin(zSup[1], fmin(zSup[2], zSup[3]));
        zInfVal += fmax(zInf[1], fmax(zInf[2], zInf[3]));
      }

      return true;
    }
  };
  
  //
  // Paraxial (first order) properties of a centered system of N surfaces in
  // vacuum. Surfaces are sorted from front to back, light travels towards -z,
  // and thicknesses are taken into account exactly.
  //
  template <int N>
  class ParaxialSystem
  {
    Real m_z[N];     // Vertices
    Real m_c[N];     // Curvatures (positive: convex towards +z)
    Real m_n[N + 1]; // Refractive indices (before, between and after surfaces)

    // Systems without power focus at infinity: use a very long distance
    static inline Real
    nonZero(Real slope)
    {
      const Real minSlope = 1e-9;
      return fabs(slope) < minSlope ? copysign(minSlope, slope) : slope;
    }

    // Propagate a ray of height y and slope u, given at the first vertex, up to
    // the last vertex.
    inline void
    trace(Real &y, Real &u) const
    {
      for (int i = 0; i < N; ++i) {
        if (i > 0)
          y += u * (m_z[i - 1] - m_z[i]);
        u = (m_n[i] * u - y * (m_n[i + 1] - m_n[i]) * m_c[i]) / m_n[i + 1];
      }
    }

    inline ParaxialSystem
    reversed() const
    {
      ParaxialSystem rev;

      for (int i = 0; i < N; ++i) {
        rev.m_z[i] = -m_z[N - 1 - i];
        rev.m_c[i] = -m_c[N - 1 - i];
      }

      for (int i = 0; i <= N; ++i)
        rev.m_n[i] = m_n[N - i];

      return rev;
    }

    ParaxialSystem() = default;

  public:
    // planeZ: position of the edge plane of each surface
    // n:      refractive index of the N - 1 media between surfaces
    ParaxialSystem(
      const LensSurfaceProperties (&surf)[N],
      const Real (&planeZ)[N],
      const Real (&n)[N - 1])
    {
      m_n[0] = m_n[N] = 1;

      for (int i = 0; i < N; ++i) {
        m_z[i] = planeZ[i] + surf[i].sigma * surf[i].displacement;
        m_c[i] = surf[i].sigma / surf[i].Rc;
        if (i > 0)
          m_n[i] = n[i - 1];
      }
    }

    // Effective focal length
    inline Real
    focalLength() const
    {
      Real y = 1, u = 0;
      trace(y, u);
      return -1 / nonZero(u);
    }

    // Focus of a collimated beam that enters through the front
    inline Real
    backFocus() const
    {
      Real y = 1, u = 0;
      trace(y, u);
      return m_z[N - 1] + y / nonZero(u);
    }

    // Focus of a collimated beam that enters through the back
    inline Real
    frontFocus() const
    {
      return -reversed().backFocus();
    }

    // Image of an object in the axis
    inline Real
    image(Real object) const
    {
      Real y = object - m_z[0], u = 1;
      trace(y, u);
      return m_z[N - 1] + y / nonZero(u);
    }
  };

  static inline Real
  edgeToThickness(
    Real edgeThickness,
    const Real &sigma1,
    const Real &displacement1,
    const Real &sigma2,
    const Real &displacement2)
  {
    return edgeThickness + sigma1 * displacement1 - sigma2 * displacement2;
  }
  
  static inline Real
  thicknessToEdge(
    Real thickness,
    const Real &sigma1,
    const Real &displacement1,
    const Real &sigma2,
    const Real &displacement2)
  {
    return thickness - sigma1 * displacement1 + sigma2 * displacement2;
  }
  
  static inline bool
  adjustThickness(
    Real &edge,
    Real &thickness,
    bool fromEdge,
    Real sigma1,
    Real disp1,
    Real sigma2,
    Real disp2)
  {
    if (fromEdge) {
      thickness = edgeToThickness(edge, sigma1, disp1, sigma2, disp2);
      if (thickness < 0.0) {
        thickness = 0.0;
        edge = thicknessToEdge(thickness, sigma1, disp1, sigma2, disp2);
        return false;
      }
    } else {
      edge = thicknessToEdge(thickness, sigma1, disp1, sigma2, disp2);
      if (edge < 0.0) {
        edge = 0.0;
        thickness = edgeToThickness(edge, sigma1, disp1, sigma2, disp2);
        return false;
      }
    }

    return true;
  }
}

#endif // _LENS_HELPERS_H

