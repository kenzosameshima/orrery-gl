# Orrery-GL

A real-time viewer of the Solar System, in the spirit of NASA's
[Eyes on the Solar System](https://eyes.nasa.gov/apps/solar-system/), written in
C++20 and OpenGL 3.3.

It shows where every body really is at any date: the Sun, the 8 planets, 6 dwarf
planets (Ceres, Pluto, Haumea, Makemake, Eris and Gonggong) and 25 moons, all at
true scale, with real orbits, axial tilts, rotation and sky.

![Saturn and its rings, with the orbits of its moons](docs/images/saturn.jpg)

| The planets out to Jupiter | Earth, with city lights on the night side | Pluto, with a generated surface |
|---|---|---|
| ![Orbits of the planets around the Sun, seen from above](docs/images/system.jpg) | ![Earth half in shadow](docs/images/earth.jpg) | ![Pluto covered in craters](docs/images/pluto.jpg) |

Packages for Windows and Linux (x64) are in the
[latest release](https://github.com/kenzosameshima/orrery-gl/releases/latest):
unpack one and run `bin/orrery-gl`.

## Building

Requires CMake 3.25+, a C++20 compiler and a GPU with OpenGL 3.3. GLFW, GLEW and
GLM are used from the system when installed and downloaded otherwise; Dear ImGui
is always downloaded.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The program is `build/bin/orrery-gl` (`build/bin/Release/orrery-gl.exe` with
Visual Studio generators). A `Makefile` wraps the same steps: `make`, `make
test`, `make run`.

On Linux, building GLFW from source also needs the X11 and Wayland development
packages; installing `libglfw3-dev libglew-dev libglm-dev` avoids that.

## Controls

| Input | Action |
|-------|--------|
| Click a body, or pick it in the list | Fly to it |
| Drag | Orbit around it |
| Scroll | Zoom |
| Space | Pause or resume |
| `,` / `.` | Slower (then backwards) / faster |
| N | Back to the current instant, in real time |
| O / L | Toggle orbits / labels |
| H | Hide or show the panels |
| Esc | Quit |

Type a date as `YYYY-MM-DD` in the time bar to jump to it, or part of a name in
the search box and press Enter to fly there.

Run `orrery-gl --help` for the startup options: initial body, camera, instant,
saving a screenshot and measuring performance. For example, `orrery-gl --bench
300 --focus Pluto` flies to Pluto without VSync and prints the median, 95th
percentile and maximum CPU and GPU time per frame, for the flight and for the
view after it. Add `--unix` with a fixed instant to compare two builds.

## Accuracy

Positions are computed directly from the date, so jumping centuries is as cheap
as advancing one frame. Planets use JPL's approximate elements; dwarf planets and
moons use mean elements fitted to JPL Horizons, precessing in their own reference
planes.

Checked against Horizons vectors at 8 dates from 1950 to 2050:

| | Worst direction error, 2000-2050 | Before 2000 |
|---|---|---|
| Planets | 0.12° | 0.12° |
| Dwarf planets | 0.27° | 0.38° |
| Moons | 0.68° (Hyperion) | up to 6.8° (Phobos in 1950) |

The tests hold every body to these limits at two or more dates, though none
before 2000 for the moons.

The interface says so when the date is outside 2000-2050. Rotation follows the
IAU models. Where nothing has been measured, such as the poles of Makemake and
Gonggong, the values are placeholders, marked in `src/simulation/catalog.cc`.
Moons and dwarf planets other than the Moon have procedural surfaces, not maps.

## Structure

- `src/simulation`: clock, catalog and ephemeris. Pure functions of time.
- `src/view`: camera, picking, label placement and formatting. No OpenGL.
- `src/render`: planets, rings, orbits and stars.
- `src/app`: window, interface and main loop.
- `src/physics`: the original N-body engine. The viewer does not use it; it is
  kept, with its tests, for a future "what if" mode.

Distances are in meters in double precision and become camera-relative floats
only when drawn. Depth is logarithmic, so a 10 km moon and a 97 AU orbit fit in
the same frame.

## Credits

- Orbital data: [JPL Solar System Dynamics](https://ssd.jpl.nasa.gov/)
- Textures: [Solar System Scope](https://www.solarsystemscope.com/textures/),
  CC BY 4.0 (see `assets/textures/README.md`)
- Inspiration: [kavan](https://www.youtube.com/@kevkev-70)

## License

MIT, see [LICENSE](LICENSE). Bundled fonts, textures and libraries keep their own
licenses.
