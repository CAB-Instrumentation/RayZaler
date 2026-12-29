# RayZaler: a getting-started guide

This guide takes you from a fresh machine to your first simulations with
RayZaler: how to install it, how to write a model, how to drive it from Python,
and, as a worked tutorial, how to build a Shack-Hartmann wavefront sensor.

Every model and script in it lives in [`examples/guide/`](../examples/guide/)
and checks its own results: if a script prints `All checks passed`, what you
read here still holds for your copy of RayZaler.

**Contents**

1. [Installing RayZaler](#1-installing-rayzaler)
2. [Your first model](#2-your-first-model)
3. [The graphical interface](#3-the-graphical-interface)
4. [Using RayZaler from Python](#4-using-rayzaler-from-python)
5. [Tutorial: a Shack-Hartmann sensor](#5-tutorial-a-shack-hartmann-sensor)
6. [Conventions at a glance](#6-conventions-at-a-glance)

---

## 1. Installing RayZaler

RayZaler is built from source. It runs on Linux and macOS; native Windows
support is in progress.

### Linux (Ubuntu 24.04 or Debian)

Install the dependencies and make a Python environment for RayZaler (recent
distributions do not let `pip` install into the system Python):

```bash
sudo apt update
sudo apt install cmake bison swig libpng++-dev libfreetype-dev \
  libglu1-mesa-dev qt6-base-dev qt6-base-dev-tools libqt6opengl6-dev \
  python3-dev python3-numpy python3-setuptools python3-wheel python3-venv
python3 -m venv --system-site-packages ~/venvs/rayzaler
source ~/venvs/rayzaler/bin/activate
```

### macOS (Apple Silicon)

With [Homebrew](https://brew.sh), install the dependencies and make a Python
environment for RayZaler:

```bash
brew install cmake bison swig qt png++ freetype python@3.12
$(brew --prefix python@3.12)/bin/python3.12 -m venv ~/venvs/rayzaler
source ~/venvs/rayzaler/bin/activate
pip install --upgrade pip numpy setuptools wheel
```

If you use conda, run `conda deactivate` first: RayZaler must be built and run
with the same Python.

### Download and build

```bash
git clone --recurse-submodules -b develop https://github.com/CAB-Instrumentation/rayzaler
cd rayzaler
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="$(which python3)"
cmake --build build -j 4
```

On macOS, add `-DCMAKE_PREFIX_PATH="$(brew --prefix qt)"` to the first `cmake`
command. CMake may warn that OSMesa was not found: that only disables exporting
the 3D view to an image.

### Check that it works

In the same terminal, with the environment active:

```bash
./build/LibRZTests/RZTests | tail -1         # All tests passed
pip install build/python/dist/*.whl          # the Python package
python3 examples/guide/first_model.py        # All checks passed
```

The graphical interface is `./build/RZGUI/RZGUI` on Linux and
`./build/RZGUI/RZGUI.app/Contents/MacOS/RZGUI` on macOS.

---

## 2. Your first model

Models are text files with the extension `.rzm`. This one,
[`examples/guide/first_model.rzm`](../examples/guide/first_model.rzm), focuses
a collimated beam on a detector with a perfect lens:

```
dof focus (-5e-3, 5e-3) = 0;

parameter f = 100e-3;   # focal length
parameter R = 10e-3;    # radius of the lens

IdealLens lens(focalLength = f, radius = R);

on backFocalPlane of lens
  translate(dz = -focus)
    Detector det(pixelWidth = 5e-6, pixelHeight = 5e-6, cols = 400, rows = 400);

path lens to det;
```

Line by line:

- **`dof focus (-5e-3, 5e-3) = 0;`** declares a *degree of freedom*: a number
  you can change after loading the model, here between −5 and 5 mm. Every
  length in RayZaler is in meters.
- **`parameter f = 100e-3;`** is a fixed number that other lines can use in
  expressions.
- **`IdealLens lens(...)`** creates an element of class `IdealLens` named
  `lens`, with its properties between parentheses. Without a transformation
  around it, an element sits at the origin.
- **`on backFocalPlane of lens`** places what follows on a reference frame that
  another element exposes, a *port*. Lenses expose their focal planes;
  detectors, mirrors and other elements expose their own.
- **`translate(dz = -focus)`** moves what follows along z. Light travels along
  −z in RayZaler, so a negative `dz` moves the detector away from the lens.
  `rotate(angle, x, y, z)` turns it about an axis, with the angle in degrees.
  Both can be nested and can take a block `{ ... }`.
- **`path lens to det;`** is the default *optical path*: the order in which rays
  meet the elements.

The library has 27 element classes, from lenses and mirrors to lenslet arrays,
phase screens, apertures and mechanical blocks. Models can also define their
own composite elements and import other files; see the examples in
[`examples/`](../examples/), such as the LOWFS model in `examples/LOWFS/`.

---

## 3. The graphical interface

RZGUI shows a model in 3D, lets you move its degrees of freedom and traces
beams through it. Start it as shown at the end of section 1 and open
`examples/guide/first_model.rzm` with **File → Open…**.

![The first model in RZGUI](img/guide_rzgui_model.png)

The **Degrees of freedom** tab, on the left, has a slider for each degree of
freedom, with its range and a **Reset** button: here `focus`, set to 1 mm
(10⁻³ m), and the time `t`. The 3D view shows the lens (the grey disk) and the
detector (the small square below it); moving the `focus` slider moves the
detector along the axis. The **View** menu changes the point of view and shows
or hides names, surfaces and the grid; **View → Model source…** shows the
`.rzm` file, and **File → Reload model** reads it again after you edit it.

To trace rays, define a beam in **Simulation → Properties**, on its **Beams**
tab: for instance a collimated beam of 16 mm diameter (the lens is 20 mm wide)
with 1000 rays. Then run it with **Simulation → Run** (F5). The rays appear in
yellow, and the **Log messages** panel reports the run.

![A collimated beam traced through the first model](img/guide_rzgui_trace.png)

**Simulation → Detector window** shows the counts per pixel on the detector.
The status bar gives the pixel size (P), the size of the detector (D), its
number of pixels (G), the range of counts (R), and the position (M) and
counts (C) under the pointer. With the detector 1 mm out of focus, the spot is
a disk of 160 µm diameter: the beam radius times defocus over f, 8 mm × 1 mm / 100 mm = 80 µm of radius, as in section 4.

![The detector window](img/guide_rzgui_detector.png)

---

## 4. Using RayZaler from Python

[`examples/guide/first_model.py`](../examples/guide/first_model.py) loads the
model above, traces it and checks the results against paraxial optics. Its main
pieces:

### Load the model

```python
import numpy as np
import RayZaler as RZ

model = RZ.TopLevelModel.fromFile("first_model.rzm")
det   = model.lookupDetector("det")
det.setRecordHits(True)      # keep the exact position of every ray
```

`fromFile` looks for the files that a model imports next to the model itself;
a second argument adds more folders to search.

### Degrees of freedom and properties

```python
print(model.dofs())          # ('focus', 't')
model["focus"] = 1e-3        # move the detector 1 mm out of focus

lens = model.lookupOpticalElement("lens")
print(lens["focalLength"])   # 0.1
lens["focalLength"] = 0.2    # elements attached to its ports follow it
```

`t` is a time variable that every model has.
Numbers given through expressions in the model come back as floats, even for
integer properties such as `cols`.

### Trace a beam

```python
det.clearHits()              # hits accumulate between traces otherwise

rays = RZ.RayList()
rays.addSkyBeam(20000, 8e-3, 0, 90, 1.0, 0, False)
model.traceDefault(rays)     # along the default optical path

hits = np.array(det.hitArray(), copy=True)   # x, y, z on the detector [m]
```

`addSkyBeam` makes a collimated beam: number of rays, beam radius, azimuth and
elevation of its direction in degrees (elevation 90 is along the optical axis),
the distance from which the rays start, an identifier, and whether the rays
are random (`True`) or on a regular grid (`False`).

Three things to keep in mind:

- **Copy what the detector returns.** `hitArray()`, `dirArray()`,
  `powerArray()` and `image()` are views on RayZaler's own memory. Copy them
  (`np.array(..., copy=True)`) before tracing again or clearing the hits.
- **Clear the hits before each trace.** Otherwise they add up.
- **Rays that miss a lens or a mirror are lost**, as in a real mount, while those
  that pass through a stop or by an obstruction go on. To let the former skip the
  element and continue along the path, set the last argument of `traceDefault`
  (`keepStrayRays`), or *Keep stray light rays* in the interface.
  To see where rays get lost, call `setRecordHits(True)` on the element: its
  `hitArray()` has the rays that go on, and `lostArray()` those that do not. The
  footprint windows of the interface show the latter in a lighter color.

`det.image()` gives the counts per pixel, if you prefer an image to the list of
hits. Other beams are available: `addFocalPlaneFocusedBeam` makes a cone
focused on a port, as in the [Python example of the LOWFS](gettingstarted.md).

### What the script checks

Run it with `python3 examples/guide/first_model.py`. At focus every ray lands
on the same point. Out of focus the spot is a disk, whose rms radius grows as
(beam radius / f) × |defocus| / √2: 56.80 µm at 1 mm, against 56.57 µm in
theory. The 0.4 % difference comes from the regular grid of rays, which does
not fill the disk exactly; with ten times more rays it drops to 0.13 %. A beam
tilted by 0.5° lands at 0.8727 mm from the axis, which is f tan(0.5°).

![Through-focus test of the first model](img/guide_first_model.png)

*(a) Spot on the detector 1 mm out of focus (a random sample of 3000 of the
20000 rays). (b) rms spot radius for nine detector positions (points) and for a
uniformly filled disk (line).*

---

## 5. Tutorial: a Shack-Hartmann sensor

A Shack-Hartmann sensor measures a wavefront with an array of small lenses:
each lenslet focuses its patch of the wavefront to a spot, and the spot moves
by f times the local slope of the wavefront. This tutorial builds one and
checks that relation. Turning the spot displacements back into a wavefront is
left to you.

### The model

[`examples/guide/shack_hartmann.rzm`](../examples/guide/shack_hartmann.rzm)
puts a phase screen (the aberration) in front of 10 × 10 lenslets with a pitch
of 1 mm and a focal length of 20 mm, and the detector at their focal plane:

```
PhaseScreen screen(radius = .5 * N * pitch, ni = 1, no = 1.5);

translate(dz = -5e-3)
  LensletArray mla(width = N * pitch, height = N * pitch, cols = N, rows = N,
                   thickness = 1e-3, focalLength = fl, n = 1.5);

on outputFocalPlane of mla
  Detector det(pixelWidth = 10e-6, pixelHeight = 10e-6, cols = 1024, rows = 1024);

path screen to mla to det;
```

### How a `PhaseScreen` describes the wavefront

The screen is the part where it is easy to get a sign or a factor wrong:

- Its shape is given by Zernike coefficients, properties `Z0` to `Z230`
  (every radial order up to 20), in the **ANSI** order: `Z1` and `Z2` are the
  tilts in y and x, `Z4` the defocus.
- The polynomials are **not normalized**: `Z2` is ρ cos θ = x / R and `Z4` is
  2ρ² − 1, with ρ the radius divided by the radius of the screen.
- The coefficients are the **height** of an equivalent surface, in meters. The
  wavefront it adds is W = (`ni` − `no`) × height: with the values above,
  −0.5 times the height.
- It is a thin screen: it bends each ray by the slope of W, and adds no optical
  path. There is no diffraction in RayZaler yet, so the spots are geometric.

From Python, set a coefficient with `screen["Z4"] = 1e-6`.

### What the script does

[`examples/guide/shack_hartmann.py`](../examples/guide/shack_hartmann.py)
traces a beam that fills the screen and takes the centroid of the hits behind
each lenslet. Only the 52 lenslets that the circular pupil fully covers are
used; the 36 that it cuts give spots too, but their centroids are biased. Then:

1. **Flat wavefront.** Each spot falls on the axis of its lenslet, within
   0.01 µm.
2. **Tilt.** With `Z2 = 2e-6` the wavefront slope is −0.5 × 2 µm / 5 mm =
   −2 × 10⁻⁴ rad, and every spot moves by −4.004 µm. The ratio, the *lever
   arm* of the sensor, is 20.022 mm, against a focal length of 20 mm. This is
   the calibration of the sensor: in a laboratory you measure it the same way,
   with a known tilt. The few tenths of a percent are noise from the finite
   number of rays.
3. **Defocus.** With `Z4 = 1e-6`, dW/dx = 4 (`ni` − `no`) Z4 x / R², so each
   spot moves in proportion to its distance to the centre: −1.6030 µm per mm,
   against −1.6000 µm in theory.

![Shack-Hartmann spots and their displacements for a defocus](img/guide_shack_hartmann.png)

*(a) Spot centroids for a flat wavefront; open circles are lenslets that the
pupil (dashed) cuts. (b) Displacement of each spot of a fully lit lenslet for
`Z4 = 1e-6` m, magnified for display; they point to the centre because
`ni` − `no` is negative.*

### Going further

- **Reconstruct the wavefront.** The spot displacements divided by the lever
  arm are the average slopes of W over each lenslet. Fitting them with the
  derivatives of Zernike polynomials, by least squares, gives the coefficients
  back.
- **Turbulence.** Random screens with a Kolmogorov spectrum can be generated
  as Zernike coefficients, up to `Z230`. Generate more modes than you
  reconstruct, or the high orders that alias into the low ones will be missing.
- **Pixels and diffraction.** `det.image()` counts rays per pixel. Real spots
  are blurred by diffraction (about λ f / pitch wide); since RayZaler does not
  compute it yet, add it to the hits before pixelating if you want realistic
  centroiding errors.

---

## 6. Conventions at a glance

| | |
|---|---|
| Units | Meters for lengths; degrees for angles in `rotate` and in beams |
| Light | Travels along −z |
| Element placement | At the origin of the current frame; `translate`, `rotate` and `on <port> of <element>` change the frame |
| Detector data | Views on internal memory: copy them; clear the hits before each trace |
| Zernike coefficients (`PhaseScreen`) | ANSI order, not normalized, heights in meters over coordinates normalized to the screen radius; W = (`ni` − `no`) × height |
| `LensletArray` | `thickness` is the thickness at the corners of each cell; `focalLength` is the effective (thick-lens) focal length |

For more, see [the Python API example of the LOWFS](gettingstarted.md) and
the element reference generated by `doc/gen_elem_doc.py`.
