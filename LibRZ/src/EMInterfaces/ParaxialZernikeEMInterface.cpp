//
//  Copyright (c) 2024 Gonzalo José Carracedo Carballal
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

#include <EMInterfaces/ParaxialZernikeEMInterface.h>
#include <RayTracingEngine.h>

using namespace RZ;

std::string
ParaxialZernikeEMInterface::name() const
{
  return "ParaxialZernikeEMInterface";
}

void
ParaxialZernikeEMInterface::setRadius(Real R)
{
  m_radius = R;
}

void
ParaxialZernikeEMInterface::setRefractiveIndex(Real in, Real out)
{
  m_muIn    = in;
  m_muOut   = out;
  m_IOratio = in / out;
}

void
ParaxialZernikeEMInterface::setCoef(unsigned int ansi, Real value)
{
  if (ansi >= m_poly.size()) {
    size_t oldSize = m_poly.size();
    m_poly.resize(ansi + 1);
    m_coef.resize(ansi + 1);
    m_nonz.resize(ansi + 1);

    while (oldSize <= ansi) {
      m_poly[oldSize] = Zernike(oldSize);
      m_coef[oldSize] = 0.;
      m_nonz[oldSize] = false;
      ++oldSize;
    }
  }

  m_coef[ansi] = value;
  m_nonz[ansi] = !isZero(value, 1e-15);

  m_firstNz = -1;
  m_lastNz  = -1;

  for (auto i = 0; i < m_poly.size(); ++i) {
    if (m_nonz[i]) {
      if (m_firstNz == -1)
        m_firstNz = i;
      m_lastNz = i + 1;
    }
  }
}


Real
ParaxialZernikeEMInterface::Z(Real x, Real y) const
{
  Real val = 0;

  for (int i = m_firstNz; i < m_lastNz; ++i)
    if (m_nonz[i])
      val += m_coef[i] * m_poly[i](x, y);

  return val;
}

Real
ParaxialZernikeEMInterface::dZdx(Real x, Real y) const
{
  Real val = 0;

  for (int i = m_firstNz; i < m_lastNz; ++i)
    if (m_nonz[i])
      val += m_coef[i] * m_poly[i].gradX(x, y);

  return val;
}

Real
ParaxialZernikeEMInterface::dZdy(Real x, Real y) const
{
  Real val = 0;

  for (int i = m_firstNz; i < m_lastNz; ++i)
    if (m_nonz[i])
      val += m_coef[i] * m_poly[i].gradY(x, y);

  return val;
}

void
ParaxialZernikeEMInterface::transmit(
  RayBeamSlice const &slice,
  RayBeam *splinterRays)
{
  Real Rinv    = 1. / m_radius;
  Real Rsq     = m_radius * m_radius;

  // Optical path difference of the screen per metre of equivalent height.
  // With light travelling along -z (the convention of RayZaler) this keeps
  // the deflection of the original refractive model at normal incidence.
  Real dOPD    = m_muIn - m_muOut;

  blockLight(slice); // Prune rays according to transmission

  auto beam = slice.beam;
  for (auto i = slice.start; i < slice.end; ++i) {
    if (mustTransmitRay(slice.beam, i)) {
      Vec3 coord(beam->destinations + 3 * i);

      //  In the capture surface
      if (coord.x * coord.x + coord.y * coord.y < Rsq) {
        //
        // A phase screen is a thin element that adds an optical path
        // difference W(x, y) = dOPD * Z(x, y) to the wavefront, where Z is
        // the height of the "equivalent" surface described by the Zernike
        // expansion (in meters, over coordinates normalized to the radius).
        //
        // It does not refract the incoming beam: the transverse component
        // of the wavevector (in units of k0) is conserved and the screen
        // only adds the gradient of W to it,
        //
        //   n' u'_t = n u_t + grad W
        //
        // with u the ray direction and n the index of the medium. A flat
        // screen therefore leaves any ray untouched, oblique or not. The
        // earlier model applied Snell's law between "ni" and "no" on the
        // equivalent surface, which also bent oblique rays by no / ni.
        //

        Real x  = coord.x * Rinv;
        Real y  = coord.y * Rinv;

        const Vec3 direct(beam->directions + 3 * i);

        // Medium on the side the ray goes to (as in the earlier model)
        const EMMedium *out = direct.z < 0 ? pMedium() : nMedium();
        const EMMedium *in  = beam->media[i];

        Real nIn  = in  == nullptr ? 1. : in->n;
        Real nOut = out == nullptr ? 1. : out->n;

        Real ux = (nIn * direct.x + dOPD * dZdx(x, y) * Rinv) / nOut;
        Real uy = (nIn * direct.y + dOPD * dZdy(x, y) * Rinv) / nOut;
        Real t2 = ux * ux + uy * uy;

        if (t2 >= 1) {
          // Evanescent: no propagating ray leaves the screen
          beam->prune(i);
          continue;
        }

        Real uz = sqrt(1 - t2);
        if (direct.z < 0)
          uz = -uz;

        Vec3(ux, uy, uz).copyToArray(beam->directions + 3 * i);
        beam->media[i] = out;

        // Keep the wavevector consistent with the new direction: dielectric
        // interfaces down the path refract k, not the direction.
        (nOut * Vec3(beam->directions + 3 * i)).copyToArray(beam->k + 3 * i);
      }
    }
  }
}

ParaxialZernikeEMInterface::~ParaxialZernikeEMInterface()
{

}
