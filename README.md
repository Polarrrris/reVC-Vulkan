# reVC-Vulkan

Build reVC for Linux with SDL2, [librw-vulkan](https://github.com/Polarrrris/librw-vulkan) and optional **30 Hz gameplay with independent rendering**. The simulation stays at 30 ticks per second while the camera, characters, vehicles and moving parts are interpolated for higher refresh rates.

This is a **patch repository**, not a game download or a mirror of the upstream source. It contains a patch, a build script and this guide. No game assets, executables, saves or controller profiles are included. You need your own legally obtained copy of the original PC version of GTA: Vice City, not the Definitive Edition.

**Looking for the R36S / PortMaster package?** Use [reVC-PortMaster releases](https://github.com/Polarrrris/reVC-PortMaster/releases) instead.

## Build on Linux

Tested on x86-64 Linux. You need Bash, Git, CMake, Ninja, a C/C++ toolchain, pkg-config and development files for SDL2, OpenAL, mpg123, Vulkan, glslang and SPIRV-Tools. Running the game also requires a Vulkan driver. The script does not install packages, run the game or deploy anything.

```bash
git clone https://github.com/Polarrrris/reVC-Vulkan.git
cd reVC-Vulkan
./build.sh ../revc-build ON
```

Choose a **new directory** for each build. The script fetches the pinned upstream sources from GitHub, applies `revc-vulkan.patch` in a fresh checkout and checks the complete patched Git tree before fetching the pinned `vendor/librw` submodule. It then builds the executable and, in `ON` mode, runs the headless regression at 20, 30, 60, 90, 120, 144, 165 and 240 FPS. These tests do not require game data or a display. The default is `ON` with four parallel jobs; set `JOBS` to change the job count.

- Executable: `../revc-build/build/src/reVC`
- Patched checkout: `../revc-build/source` (changes staged, no commit created)
- Implementation notes: `../revc-build/source/docs/fixed30.md`

For the original timing path with the same Vulkan backend, build separately:

```bash
JOBS=4 ./build.sh ../revc-build-legacy OFF
```

## Run

1. Make a separate working copy of your original game directory. Keep your existing installation, settings and saves backed up.
2. Follow the upstream reVC setup instructions: merge the **contents** of `../revc-build/source/gamefiles/` into that working copy, then put the built `reVC` executable in its root. Run `./reVC` from that directory.
3. In the `ON` build, turn **Frame Limiter OFF** in the display settings to activate fixed-step gameplay. VSync is independent. Menus, pause, cutscenes and replay use the legacy update path.

Interpolation adds up to one simulation tick of visual latency. The headless tests check timing and interpolation, not GPU presentation or complete gameplay equivalence. At low frame rates, skipped particle emissions and screen-space history cannot be reconstructed exactly.

## Source and verification

| Input | Pinned revision |
| --- | --- |
| [nosro1/re3, `miami-sdl2`](https://github.com/nosro1/re3/tree/b9f0b23466ab4db76615cc2c761df9013a838184) | `b9f0b23466ab4db76615cc2c761df9013a838184` |
| [Polarrrris/librw-vulkan, `vulkan`](https://github.com/Polarrrris/librw-vulkan/tree/e9e7fa7ee06da13fbf17f7149ca045677a7e213a) | `e9e7fa7ee06da13fbf17f7149ca045677a7e213a` |
| Expected patched Git tree, including the librw gitlink | `a15da4fd21a6a77607e0650b52b6af6e3edaa42c` |

The patch contains no unchanged source context. To inspect it manually, use a fresh checkout at the exact base commit, then run `git apply --index --unidiff-zero --whitespace=error-all /absolute/path/to/revc-vulkan.patch`. Verify `git write-tree` against the value above. Do not apply this patch on top of the PortMaster patch or a different upstream revision.

Credit to the re3/reVC contributors, the SDL2 port maintainers and the librw contributors. See the [upstream reVC notice](https://github.com/nosro1/re3/blob/b9f0b23466ab4db76615cc2c761df9013a838184/README.md#license) and [librw license](https://github.com/Polarrrris/librw-vulkan/blob/e9e7fa7ee06da13fbf17f7149ca045677a7e213a/LICENSE). This project is unofficial and does not grant rights to the original game or third-party material.

## 繁體中文快速說明

這裡只提供 Linux Vulkan 版補丁、建置腳本及說明，不包含遊戲本體。請自備合法取得的原版 PC 遊戲資料。R36S 等掌機請使用 [PortMaster 專案](https://github.com/Polarrrris/reVC-PortMaster/releases)。

備妥上述開發依賴後，依照 **Build on Linux** 的指令建置。腳本會下載指定版本的原始碼，核對套用補丁後的 Git 樹，編譯並執行無頭測試。請使用全新的建置目錄，不要指向遊戲安裝目錄。

另建遊戲目錄副本，依上游說明合併 `source/gamefiles/` 內的檔案，再將編譯好的 `reVC` 放到副本根目錄執行。`ON` 版需在遊戲設定中**關閉幀率限制器**才會啟用固定 30 Hz 邏輯與獨立渲染；垂直同步可另行設定。`OFF` 版保留原有計時方式。
