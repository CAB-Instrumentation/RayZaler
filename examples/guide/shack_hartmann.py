#
# shack_hartmann.py: what a Shack-Hartmann sensor measures, in RayZaler
#
# Used in doc/guide.md, section "Tutorial: a Shack-Hartmann sensor". It
# loads shack_hartmann.rzm and shows that the spot behind each lenslet moves
# by f times the local slope of the wavefront:
#
#   1. a flat wavefront gives one spot on the axis of each lenslet;
#   2. a tilt (Zernike Z2) moves every spot by the same amount, f * slope:
#      measuring it calibrates the sensor (the "lever arm");
#   3. a defocus (Z4) moves each spot in proportion to its distance to the
#      centre of the pupil.
#
# Reconstructing the wavefront from the spot displacements is the next step,
# and is left to the reader.
#
# Run it from anywhere: python3 shack_hartmann.py
# It exits with an error if any check fails, so it can run as a test.
#

from pathlib import Path
import sys

import numpy as np
import RayZaler as RZ

HERE = Path(__file__).resolve().parent


def load():
    """Load the model and read its geometry from the elements themselves."""
    model = RZ.TopLevelModel.fromFile(str(HERE / "shack_hartmann.rzm"))
    det = model.lookupDetector("det")
    det.setRecordHits(True)

    screen = model.lookupOpticalElement("screen")
    mla = model.lookupOpticalElement("mla")

    geometry = {
        "N":      int(mla["cols"]),  # numbers from expressions come as floats
        "pitch":  mla["width"] / mla["cols"],
        "f":      mla["focalLength"],
        "R":      screen["radius"],
        "dn":     screen["ni"] - screen["no"],  # wavefront per unit height
    }
    return model, det, screen, geometry


def trace(model, det, geometry, n=200000):
    """Trace a collimated beam that fills the phase screen; return the hits."""
    det.clearHits()  # hits accumulate between traces otherwise
    rays = RZ.RayList()
    rays.addSkyBeam(n, .999 * geometry["R"], 0, 90, .1, 0, False)
    if not model.traceDefault(rays):
        raise RuntimeError("tracing failed")
    return np.array(det.hitArray(), copy=True)  # copy: it is a view


def lenslet_centres(geometry):
    """(x, y) of the axis of every lenslet, and whether the beam fills it."""
    N, p = geometry["N"], geometry["pitch"]
    c = (np.arange(N) - N / 2 + .5) * p
    x, y = np.meshgrid(c, c)
    # A lenslet is fully illuminated if its farthest corner is in the pupil
    corner = np.hypot(np.abs(x) + p / 2, np.abs(y) + p / 2)
    return x, y, corner < geometry["R"]


def centroids(hits, geometry):
    """Centroid of the spot behind each lenslet, as an (N, N, 2) array [m].

    Each hit is assigned to the lenslet whose cell it falls in. Lenslets with
    no hits get NaN.
    """
    N, p = geometry["N"], geometry["pitch"]
    col = np.floor(hits[:, 0] / p + N / 2).astype(int)
    row = np.floor(hits[:, 1] / p + N / 2).astype(int)
    inside = (col >= 0) & (col < N) & (row >= 0) & (row < N)

    out = np.full((N, N, 2), np.nan)
    for r in range(N):
        for c in range(N):
            sel = inside & (row == r) & (col == c)
            if sel.any():
                out[r, c] = hits[sel, :2].mean(axis=0)
    return out


def displacements(model, det, screen, geometry, **zernike):
    """Spot displacements [m] for the given Zernike coefficients (e.g. Z2=1e-6),
    relative to a flat wavefront. The screen is left flat afterwards."""
    reference = centroids(trace(model, det, geometry), geometry)
    for name, value in zernike.items():
        screen[name] = value
    moved = centroids(trace(model, det, geometry), geometry)
    for name in zernike:
        screen[name] = 0.
    return moved - reference


def main():
    model, det, screen, g = load()
    x, y, valid = lenslet_centres(g)
    f, R, dn = g["f"], g["R"], g["dn"]
    failures = []

    print("%d x %d lenslets, pitch %.2f mm, f = %.1f mm; %d fully illuminated"
          % (g["N"], g["N"], 1e3 * g["pitch"], 1e3 * f, valid.sum()))

    # 1. Flat wavefront: each spot on the axis of its lenslet
    spots = centroids(trace(model, det, g), g)
    offset = np.hypot(spots[..., 0] - x, spots[..., 1] - y)[valid]
    print("Flat wavefront: largest spot offset from its lenslet axis %.2g um"
          % (1e6 * offset.max()))
    if offset.max() > 0.1e-6:
        failures.append("spots off the lenslet axes for a flat wavefront")

    # 2. Tilt: Z2 = a means a height a * x / R, so a wavefront slope dn * a / R
    a = 2e-6
    slope = dn * a / R
    d = displacements(model, det, screen, g, Z2=a)
    dx = d[..., 0][valid]
    lever = dx.mean() / slope
    print("Tilt Z2 = %g m: wavefront slope %.3g rad, spots move %.3f um"
          % (a, slope, 1e6 * dx.mean()))
    print("  Lever arm (spot shift / slope): %.3f mm, focal length %.3f mm"
          % (1e3 * lever, 1e3 * f))
    # A finite grid of rays leaves a few tenths of a percent of noise
    if abs(lever / f - 1) > 0.005 or np.ptp(dx) > 0.01 * abs(dx.mean()):
        failures.append("tilt: lever arm differs from f or spots move unevenly")

    # 3. Defocus: Z4 = a (2 r^2 / R^2 - 1), so dW/dx = 4 dn a x / R^2
    a = 1e-6
    d = displacements(model, det, screen, g, Z4=a)
    k_meas = np.sum(d[..., 0][valid] * x[valid]) / np.sum(x[valid] ** 2)
    k_theory = f * 4 * dn * a / R ** 2
    print("Defocus Z4 = %g m: spot shift per mm from the centre %.4f um "
          "(theory %.4f um)" % (a, 1e3 * k_meas, 1e3 * k_theory))
    if abs(k_meas / k_theory - 1) > 0.005:
        failures.append("defocus: spot displacements differ from theory")

    if failures:
        sys.exit("FAILED: " + "; ".join(failures))
    print("All checks passed")


if __name__ == "__main__":
    main()
