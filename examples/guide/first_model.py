#
# first_model.py: first steps with the RayZaler Python API
#
# Used in doc/guide.md, section "Using RayZaler from Python". It loads
# first_model.rzm (a lens and a detector), traces a collimated beam, and
# checks three things against paraxial optics:
#
#   1. at the focal plane the spot is a point;
#   2. out of focus, the spot is a disk whose rms radius grows as
#      (beam radius / f) * defocus / sqrt(2);
#   3. a beam tilted by an angle theta lands at f * tan(theta).
#
# Run it from anywhere: python3 first_model.py
# It exits with an error if any check fails, so it can run as a test.
#

from pathlib import Path
import sys

import numpy as np
import RayZaler as RZ

HERE = Path(__file__).resolve().parent
BEAM_RADIUS = 8e-3   # [m], smaller than the lens (10 mm)


def load():
    """Load the model and get the detector ready to record every hit."""
    model = RZ.TopLevelModel.fromFile(str(HERE / "first_model.rzm"))
    det = model.lookupDetector("det")
    det.setRecordHits(True)
    return model, det


def trace(model, det, elevation=90.0, n=20000):
    """Trace a collimated beam and return the hits on the detector.

    elevation is in degrees: 90 means along the optical axis.
    """
    det.clearHits()  # hits accumulate between traces otherwise

    rays = RZ.RayList()
    # number of rays, beam radius [m], azimuth and elevation [deg],
    # distance from the origin to the start of the rays [m], beam id,
    # random (False: a regular grid)
    rays.addSkyBeam(n, BEAM_RADIUS, 0, elevation, 1.0, 0, False)

    if not model.traceDefault(rays):
        raise RuntimeError("tracing failed")

    # hitArray() is a view on RayZaler's own memory: copy it before tracing
    # again. Columns: x, y, z in the frame of the detector [m]
    return np.array(det.hitArray(), copy=True)


def rms_radius(hits):
    """Root-mean-square distance of the hits to their centroid [m]."""
    d = hits[:, :2] - hits[:, :2].mean(axis=0)
    return np.sqrt(np.mean(np.sum(d ** 2, axis=1)))


def through_focus(model, det, focus_values):
    """rms spot radius for each detector position (degree of freedom)."""
    out = []
    for focus in focus_values:
        model["focus"] = focus
        out.append(rms_radius(trace(model, det)))
    model["focus"] = 0
    return np.array(out)


def main():
    model, det = load()
    lens = model.lookupOpticalElement("lens")
    f = lens["focalLength"]

    print("Degrees of freedom:", model.dofs())
    print("Focal length: %.1f mm" % (1e3 * f))

    failures = []

    # 1. In focus
    r0 = rms_radius(trace(model, det))
    print("In focus: rms spot radius %.2g m" % r0)
    if r0 > 1e-9:
        failures.append("spot is not a point at focus")

    # 2. Through focus, against geometrical optics
    focus = np.array([-2e-3, -1e-3, 1e-3, 2e-3])
    rms = through_focus(model, det, focus)
    expected = BEAM_RADIUS / f * np.abs(focus) / np.sqrt(2)
    for dz, r, e in zip(focus, rms, expected):
        print("Defocus %+.1f mm: rms %.2f um (expected %.2f um)"
              % (1e3 * dz, 1e6 * r, 1e6 * e))
    if np.max(np.abs(rms / expected - 1)) > 0.01:
        failures.append("through-focus spot size differs from theory by > 1 %")

    # 3. A tilted beam
    theta = 0.5  # degrees
    hits = trace(model, det, elevation=90 - theta)
    if len(hits) == 0:
        sys.exit("FAILED: the tilted beam missed the detector")
    x = hits[:, 0].mean()
    print("Beam tilted %.1f deg: spot at x = %.4f mm (f tan(theta) = %.4f mm)"
          % (theta, 1e3 * x, 1e3 * f * np.tan(np.radians(theta))))
    if abs(abs(x) / (f * np.tan(np.radians(theta))) - 1) > 1e-3:
        failures.append("tilted beam lands off f tan(theta)")

    if failures:
        sys.exit("FAILED: " + "; ".join(failures))
    print("All checks passed")


if __name__ == "__main__":
    main()
