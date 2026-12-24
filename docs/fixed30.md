# Fixed 30 Hz gameplay experiment

Keep the game worktree and the development librw worktree separate. The
`REVC_LIBRW_SOURCE_DIR` CMake path overrides the vendored submodule without
changing the recorded gitlink. Leave it empty for the existing build behavior.
Use a librw checkout exposing `rw::FixedStepClock` and `rw::interpolateRigid`.

For a Linux SDL2/Vulkan host, from the reVC root:

```sh
cmake -S . -B ../build-revc-fixed30-on -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_FLAGS='-fno-strict-aliasing -fwrapv' \
  -DCMAKE_CXX_FLAGS='-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks' \
  -DREVC_LIBRW_SOURCE_DIR="$HOME/Projects/librw-vulkan" \
  -DLIBRW_PLATFORM=GL3 -DLIBRW_GL3_GFXLIB=SDL2 -DLIBRW_GL3_VULKAN=ON \
  -DLIBRW_TOOLS=OFF -DLIBRW_INSTALL=OFF -DREVC_INSTALL=OFF -DREVC_FIXED30=ON
cmake --build ../build-revc-fixed30-on --target reVC revc_fixed30_test
../build-revc-fixed30-on/revc_fixed30_test
```

`REVC_FIXED30` defaults to OFF. In the experimental build, turn the in-game
frame limiter **off** for fixed simulation and independent presentation.
VSync still controls presentation. The ordinary limiter, menus, pause,
cutscenes and replay use the original update path. For an unambiguous
baseline, build in a separate directory with `-DREVC_FIXED30=OFF`.

The first active frame seeds the camera with one game tick. Thereafter the
scheduler consumes monotonic elapsed time, with at most four steps per draw.
Long stalls discard backlog. A jump over 20 world
units collapses the snapshot pair, and so does a camera switch with a visible
jump or turn. Seamless mode changes, such as entering a car, keep interpolating. Interpolation introduces up to one simulation
step of additional camera latency. The temporary RW camera transform and
render delta are restored at scope exit. Pedestrians (including occupants),
vehicle roots, moving non-pickup objects and FOV use the same factor. Pool
handles, models, frames, skin hierarchies and passenger vehicle handles must
match. Animated entry and exit can bridge the on-foot/seat boundary when the
preceding tick identifies the same vehicle and the root moved at most one
world unit. Live application and restoration still require exact handles.
Cuts, jumps over five units and non-rigid transforms break the pair.
Attached peds are excluded. `REVC_NO_PLAYER_INTERPOLATION=1` disables only the
player's interpolation. Reconfigure CMake to include `src/core/FixedWorld.cpp`.

Garage doors, the lift bridge, cranes and script-moved objects are static
entities (often dummies or buildings) that game code repositions directly.
`TRACK_MOVED_ENTITY` registers them before each move, and `FixedWorld`
interpolates them until one tick after the last move.

Litter blown about in the street keeps its place and angle of the tick before,
for the same purpose.

In fixed mode, wheel contact, rotor updates, door swing (including the
bonnet and boot where applicable), and moving boat parts advance at tick
cadence. Missing or replaced hinges start fresh. Real helicopter rotors do
not use the bonnet/boot hinge path. Wheel heights, accumulated rotation,
steering, fork, lean, turret, aircraft rotors, searchlight target and local
boat frames are temporarily sampled for drawing. Bike and aircraft lamps,
vehicle glare and ground projections use the presented body transform.

Render-only submissions use a separate tick count (including zero), fractional
milliseconds and interpolated time. This covers shadow replay, particle
motion/trails, waves, HUD counters, marker retention and corona history.
Draws restore the game RNG state; selected light and pickup emitters also
use stable per-tick samples. Pickup transforms and light-controlled object
visibility are temporary. This does not guarantee identical gameplay across
refresh rates. At low frame rates display-only emissions, projected trails
and framebuffer history cannot reconstruct skipped images.

A tick stops converting streamed files after 4 ms and leaves the rest for the
next one, so that a full buffer doesn't hold up a frame. Loading screens
convert everything at once.

For the CPU-only librw regression, from the librw root:

```sh
c++ -std=c++11 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
  tests/fixedstep.cpp src/base.cpp -o ../librw_fixedstep_test
../librw_fixedstep_test
```

The headless regression uses the real timer, IK and pose code with stubbed
wall time and frame notifications. It is not a substitute for a gameplay run.
Compare walking, turns, aiming and driving from the same save, check mouse and
controller input, pause/resume, cutscenes, camera cuts, loading and frame pacing.
Watch for camera-to-player judder and HUD, light or trail changes at high FPS.
