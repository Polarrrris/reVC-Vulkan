# reVC-Vulkan

reVC (GTA: Vice City, reverse engineered) for Linux with a Vulkan renderer, smooth high refresh rates and an optional PlayStation 2 look. This repository has the **complete source**, including the history of the project it is based on.

- **Vulkan** through [librw-vulkan](https://github.com/Polarrrris/librw-vulkan)
- **30 Hz gameplay with independent rendering**: the game logic keeps its original rate, while the camera, characters, vehicles and moving parts are interpolated up to the refresh rate of the screen
- **PS2 graphics** as an option, with a menu page for every part of it
- **ps2import**: plays from your disc of the **PS2 version**, no PC version needed

The models, maps and sounds of the game aren't included, nor its executable. `gamefiles/` holds the additions of the reVC project, among them its versions of the texts and a few textures, which are based on those of the game. You need your own copy of the original GTA: Vice City for PC or PlayStation 2, not the Definitive Edition.

**Looking for the R36S / PortMaster package?** Use the [reVC-PortMaster releases](https://github.com/Polarrrris/reVC-PortMaster/releases).

[繁體中文說明](#繁體中文說明)

## Build on Linux

Tested on x86-64. You need Bash, Git, CMake, Ninja, a C/C++ toolchain, pkg-config and development files for SDL2, OpenAL, mpg123, Vulkan, glslang and SPIRV-Tools. Running the game needs a Vulkan driver. The script doesn't install or run anything.

```bash
git clone https://github.com/Polarrrris/reVC-Vulkan.git
cd reVC-Vulkan
./build.sh
```

This gets librw, builds `build/src/reVC` and `build/ps2import`, and runs the timing tests, which need no game files or display. `./build.sh OTHER_DIRECTORY OFF` builds with the original frame timing instead. Set `JOBS` to change the number of parallel jobs (default 4).

## Game files

### From the PS2 version

Make an image (`.iso`) of your disc, then:

```bash
./build/ps2import "Vice City.iso" ~/Games/vice-city-ps2
cp build/src/reVC ~/Games/vice-city-ps2/
cd ~/Games/vice-city-ps2 && ./reVC
```

The folder must be new and needs about 2.5 GB. The disc image is only read. The PS2 look is switched on in the new folder; you can change that in the menu.

- Only the American version (SLUS-20552, v4.00) was tested. Discs with a different arrangement of sounds are refused.
- Models, textures, maps, missions, radio, speech and cutscenes are those of the PS2 version. Sounds are converted to the form the game needs.
- What only the PC version has is made by the tool: the mouse cursor and a few menu symbols, and running sideways and backwards, which is derived from the forward movement and looks simpler.
- Text is English only, like on the disc. The movies at the start aren't played.
- Don't use saves of the PC version with it, the mission scripts are different.

### From the PC version

1. Make a copy of your game directory and keep the original.
2. Copy the **contents** of `gamefiles/` over it.
3. Put `build/src/reVC` into it and run `./reVC` there.

## Settings

- **Frame Limiter OFF** in the display settings switches the independent rendering on. VSync is separate, and *Frame Rate* in the graphics menu can limit it to 30, 40, 60, 90 or 120 FPS. Interpolation adds up to one tick (33 ms) of visual latency. Menus, cutscenes and replays use the original path. See [docs/fixed30.md](docs/fixed30.md).
- **Options → Graphics Setup → PS2 Alpha Test** is on: it keeps the soft edges of plants from hiding what is behind them (blue outlines). It draws such models twice.
- **Options → Graphics Setup → PS2 Graphics** draws the game the way the PlayStation 2 did: 640x448 scaled to the screen, its softening of neighbouring lines, colour filter and trails, alpha test, sprite sizes and HUD layout. Off by default with PC files. *Like the Original PS2* sets everything at once, including 30 FPS and a 4:3 picture.

## Origin and credits

The source is based on [nosro1/re3, `miami-sdl2`](https://github.com/nosro1/re3/tree/b9f0b23466ab4db76615cc2c761df9013a838184) at `b9f0b23`, the SDL2 version of re3/reVC by aap, erorcun, Fire_Head, Nick007J, Serge, shfil and other contributors. Their commits are part of the history here, and [their README](docs/README-re3.md) has more about the game's options. librw is by aap and contributors, see [its license](https://github.com/Polarrrris/librw-vulkan/blob/vulkan/LICENSE).

Up to `503a362` this repository only had a patch for that source. The commits after the base contain the same changes.

The notice of the re3/reVC authors applies here too:

> We don't feel like we're in a position to give this code a license.\
> The code should only be used for educational, documentation and modding purposes.\
> We do not encourage piracy or commercial use.\
> Please keep derivate work open source and give proper credit.

This project is unofficial, isn't connected to Rockstar Games or Take-Two, and gives no rights to the original game.

## 繁體中文說明

這是 reVC（GTA：Vice City 逆向工程版）的完整原始碼，使用 Vulkan 繪圖，支援高更新率，並可選用 PS2 版的畫面風格。這裡不含遊戲的模型、地圖、聲音與執行檔；`gamefiles/` 是 reVC 專案原有的附加檔案，其中的文字與少數貼圖是以原版遊戲為基礎修改的。請自備原版遊戲（PC 版或 PS2 版皆可，不是最終版三部曲）。R36S 等掌機請用 [PortMaster 專案](https://github.com/Polarrrris/reVC-PortMaster/releases)。

**建置**：備妥上面列出的開發套件後執行 `./build.sh`，完成後會有 `build/src/reVC`（遊戲）與 `build/ps2import`（匯入工具）。

**只有 PS2 版也能玩**：把自己的光碟做成 `.iso`，執行

```bash
./build/ps2import "Vice City.iso" ~/Games/vice-city-ps2
cp build/src/reVC ~/Games/vice-city-ps2/
cd ~/Games/vice-city-ps2 && ./reVC
```

- 目標必須是新資料夾，約需 2.5 GB；光碟映像只會被讀取。
- 只測試過美版（SLUS-20552，v4.00）。
- 模型、貼圖、地圖、任務、電台、語音和過場都來自 PS2 版。滑鼠游標、少數選單符號，以及側跑和倒跑的動作是 PC 版才有的，由工具自行產生，側跑和倒跑的動作較簡單。
- 只有英文文字，不播放開頭影片。
- 請勿搭配 PC 版的存檔，兩版的任務腳本不同。

**使用 PC 版**：複製一份遊戲資料夾，把 `gamefiles/` 的內容合併進去，再放入 `build/src/reVC` 執行。

**設定**：在顯示設定**關閉幀率限制器**，才會啟用固定 30 Hz 邏輯與獨立渲染。PS2 畫面在圖形設定的 **PS2 Graphics** 裡，每一項都能單獨調整，*Like the Original PS2* 可一鍵套用原版設定（含 30 幀與 4:3）。
