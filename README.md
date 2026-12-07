<p align="center">
  <img src="docs/media/logo.png" alt="Erling Football Club" width="620">
</p>

<p align="center"><b>Your player. Your pitch. Your rules.</b><br>
A stylized football playground and modular character creator in Unreal Engine.</p>

<p align="center">
  <img src="https://img.shields.io/badge/Unreal_Engine-5.9-CB4B91?style=for-the-badge&labelColor=2D3F4E" alt="Unreal Engine 5.9">
  <img src="https://img.shields.io/badge/Windows-C%2B%2B-F4EEDF?style=for-the-badge&labelColor=2D3F4E" alt="Windows / C++">
  <img src="https://img.shields.io/badge/status-portfolio_prototype-CB4B91?style=for-the-badge&labelColor=2D3F4E" alt="Portfolio prototype">
  <img src="https://img.shields.io/badge/version-0.1.2-F4EEDF?style=for-the-badge&labelColor=2D3F4E" alt="Version 0.1.2">
</p>

<p align="center">
  <a href="README.pl.md">Polski</a> · <b>English</b> ·
  <a href="#quick-start">Quick start</a> · <a href="#screenshots">Screenshots</a> ·
  <a href="#highlights">Features</a> · <a href="#controls">Controls</a> ·
  <a href="#authorship-and-licence">Credits & licence</a>
</p>

**Erling** is a personal gameplay, animation and UI portfolio project by **Daniel Maciej Pytel**.
Run, sprint, dribble, charge shots, jump, slide and celebrate goals in a small football sandbox.

## Screenshots

Actual runtime captures from the development project.

![Football playground](docs/media/gameplay.png)

| Character creator | Main menu |
|:---:|:---:|
| ![Modular character creator](docs/media/character_creator.png) | ![Main menu](docs/media/main_menu.png) |

## Highlights

- **Foot-aware dribbling** — the ball reacts to the character's left and right foot positions instead of simply following a fixed point. Sprinting uses a contact, release and chase cycle so the player visibly pushes the ball forward and catches up to it.
- **Physics-based ball interaction** — charged shots, ground passes, goal detection, net collision, missed-shot handling and ball reset are built around the simulated ball. Posts, crossbar and net each have their own impact sound.
- **Custom animation runtime** — 17 animation clips cover locomotion, kicks, jumps, turns, slides, celebrations and emotes. Gait transitions preserve animation phase and blend between clips while CharacterMovement owns world motion. Goal celebrations include a flip, Disco, Robot and Shrug.
- **Three gameplay cameras** — **Free** allows manual camera rotation, **Player** follows the player's back, and **Pitch** provides a football-style pitch view, with camera-relative movement where appropriate.
- **Keyboard, mouse and gamepad support** — gameplay and character-editor controls are mapped for both desktop input and Xbox-style controllers.
- **Modular character creator** — hairstyle, face, shirt, shorts and footwear are assembled from skeletal-mesh pieces driven by `wardrobe.json`, with saved appearance presets.
- **Animated layered faces** — six expressions (smile, joy, anger, surprise, sleepy, tired) are built from separate brow, eye, pupil, lid, teeth, tongue and mouth layers. A single material composites them and moves individual layers, so each face blinks, glances, raises its brows or sways its tongue in its own way, and switching faces cross-fades smoothly. On the pitch the face reacts to goals, misses, shots charging, hits on the frame, long sprints and standing still.
- **UMG UI and HUD** — main menu, character editor, settings, pause screen, credits, goal counter, contextual shot feedback and an in-game control strip share one visual language in a single widget blueprint, with English and Polish text.
- **Persistent settings** — appearance, camera mode, sensitivity, audio levels and graphics quality are stored through Unreal's save system.

## Controls

| Action | Keyboard / Mouse | Xbox-style gamepad |
| --- | --- | --- |
| Move | `WASD` | Left stick |
| Camera | Mouse | Right stick |
| Ball control | `Left Ctrl` | `LT` |
| Sprint | `Left Shift` | `RT` |
| Jump / goal celebration | `Space` | `A` |
| Charge and release shot | Hold / release `LMB` | Hold / release `X` |
| Slide | `RMB` | `B` |
| Reset ball | `R` | `Y` |
| Pause | `Esc` | Menu button |

The character editor also supports drag-to-rotate, `Q` / `E` rotation and mouse-wheel zoom. The right stick provides rotation and zoom on a gamepad.

## Technical overview

- Unreal Engine 5.9
- C++ gameplay, movement, animation and UI logic
- UMG menus and HUD: a `UErlingInterface` (`UUserWidget`) C++ base class drives `WBP_ErlingInterface`, which the `ErlingUIEditor` commandlet builds from an asset manifest
- Unreal physics simulation for the ball and goal net
- Custom `UAnimInstance` proxy for clip sampling and blending
- Custom `UCharacterMovementComponent` behavior for momentum and action movement
- Layered face material: full-canvas expression layers packed into one `Texture2DArray`, composited and animated per layer through material parameters set from C++
- JSON-driven modular wardrobe data
- `USaveGame` persistence for player appearance and settings

The pitch, gameplay state and core interaction systems are created and controlled from the runtime code, while the character, animations, materials, audio and map assets live under `Content/Erling`.

## Quick start

1. Download **[Erling 0.1.2 for Windows x64](https://github.com/danielmaciejpytel/erling/releases/download/v0.1.2/erling_0.1.2_windows_x64.zip)** from [Releases](https://github.com/danielmaciejpytel/erling/releases/tag/v0.1.2).
2. Extract the **entire ZIP** to a folder on your computer.
3. Open that folder and run **`Erling.exe`**. Keep the `Engine` and `Erling` folders beside it.
4. Choose **Play** to enter the pitch, or open the character creator to customize your player.

The download is a standalone **Windows 64-bit Shipping build**. Unreal Engine, Visual Studio and Git are not required to play. If Windows reports missing Microsoft Visual C++ runtime components, run `Engine/Extras/Redist/en-us/vc_redist.x64.exe` included in the extracted folder, then launch the game again.

## Build from source

- Windows 64-bit, Git and Git LFS.
- Unreal Engine **5.9**; the local engine installation used for this maintenance work is **5.9.0**. Other engine versions have not been verified.
- Visual Studio 2022 with the **Game development with C++** workload, MSVC and the Windows SDK required by that Unreal Engine installation. Both project targets select Visual Studio 2022.

Install Git LFS before cloning, then run the following from the repository directory:

```text
git lfs install
git lfs pull
```

Generate Visual Studio project files from `Erling.uproject`, open the generated solution, select **Development Editor / Win64** and build **Erling**. Alternatively, with `ERLING_ENGINE_ROOT` set to your engine installation, run this in Command Prompt:

```bat
"%ERLING_ENGINE_ROOT%\Engine\Build\BatchFiles\Build.bat" ErlingEditor Win64 Development -Project="%CD%\Erling.uproject" -WaitMutex -NoHotReloadFromIDE
```

Run `Start.cmd` to play using the editor runtime, or `Start.cmd -Editor` to open the project in the editor. This launcher does not build missing C++ modules and is not a packaged Shipping build.

The launcher discovers the engine through Windows registration, Epic Games Launcher installation records or the standard Epic Games installation directory. You can override discovery with an engine root (the folder containing `Engine`):

```bat
Start.cmd -EngineRoot "D:\Engines\UE_5.9"
Start.cmd -CheckOnly
```

The `ERLING_ENGINE_ROOT` environment variable supplies the same override. `-CheckOnly` validates engine discovery without launching a window. The launcher does not depend on the current working directory. If scripts are unavailable, open `Erling.uproject` directly after building.

The project enables Epic's experimental ModelContextProtocol and AllToolsets plugins for editor targets only. They must be available in the chosen engine installation; do not copy their binaries into the repository or a game release. PythonScriptPlugin and EditorScriptingUtilities are also editor-only dependencies.

## Source assets and maintenance

The repository includes the imported Unreal assets, C++ source, configuration and selected UI source art. The complete Blender/FBX authoring package and local import tools are maintained separately; cloning this repository does not reproduce the entire art-authoring environment. Existing imported assets can be used without reimporting those external source files.

`WBP_ErlingInterface` contains the editable UI layout. Do not regenerate the entire interface to make a small change: full regeneration can replace later Designer edits. After building the editor target, the dedicated command below updates only the Epic notice and its space in the credits panel:

```bat
"%ERLING_ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%CD%\Erling.uproject" -run=ErlingBuildUI -UpdateCredits -unattended -nullrhi
```

Back up the widget asset before an authoring update. Normal game startup does not rebuild the UI.

For the existing UI checks, run the built editor runtime with `-game -RenderOffscreen -unattended -ErlingUITest -ResX=1920 -ResY=1080`. Inspect `Saved/UIChecks/checks.txt` and the `ERLING_UI_CHECKS_COMPLETE` log marker; the checks use a separate test save. The basic project smoke checks use `-game -unattended -ErlingTest`. These checks are not a substitute for testing a packaged release and a physical controller.

## Authorship and licence

This is a proprietary portfolio project, not an open-source release. See [LICENSE](LICENSE) for the limited private evaluation permission and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for external materials and provenance.

Daniel Maciej Pytel created the character model in Blender. The control graphics and UI combine his Photoshop work with AI assistance based on that work. The animations are original project work created with AI assistance. Stadium elements were made in Unreal Engine using MCP tools, based on his concept artwork and visual references.

Background music: **“Haaland (Ha Ha Ha)” — CTID**. Sound effects: **Pixabay**, including **“Good!” by syseQ**, originally from Freesound. The post and crossbar impacts were synthesised for this project. File names, creators, source links and licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Project status

**Work in progress.** Erling is an actively developed portfolio prototype focused on responsive character control, readable football interactions and a cohesive presentation rather than a full competitive football game.

## Verification and known limitations

A clean local clone of the 0.1.2 source with all 356 LFS assets built and ran with
UE 5.9.0 on the same Windows development machine. This does not verify GitHub
downloads. In the editor runtime the basic checks passed **46/46** with initial
60 FPS and 20 FPS caps, and the UI checks passed **88/88**. With fixed 60 and
20 FPS steps the face reaction checks passed **15/15** and the post, crossbar and
net checks **7/7**. The low-FPS sprint
dribbling issue reported for 0.1.0 no longer fails these checks. The
**0.1.2 Windows x64 Shipping package** built and cooked with 0 errors and
0 warnings, and its main menu rendered correctly in a launch check.

Release 0.1.0 was built with UE 5.8.4; its basic checks passed **46/46** at 60 FPS
and **45/46** at 20 FPS, and its UI checks passed **86/86**.
