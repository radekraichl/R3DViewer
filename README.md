# R3DViewer

R3DViewer is a Windows desktop viewer for inspecting 3D printing and CAD models. It opens STL, 3MF, STEP (`.step` and `.stp`), and OBJ files.

## Features

- Open models with the file picker, drag and drop, or a command-line argument.
- Switch between supported models in the same folder and reopen files from **Recent**.
- View triangle and vertex counts in the **Model** menu.
- Adjust model color, floor visibility and opacity, and lighting.
- Speed up repeat loads of STEP and 3MF models with a disk cache. Use **Clear cache** in the leftmost toolbar menu to remove cached geometry.

## Build and run

### Requirements

- Windows and Visual Studio 2026 with the **Desktop development with C++** workload, the MSVC v145 toolset, and a Windows SDK.
- vcpkg with MSBuild integration. The [vcpkg manifest](vcpkg.json) lists raylib, raygui, lib3mf, and Open CASCADE.

If MSBuild integration is not already enabled, run `vcpkg integrate install` once. [Microsoft's vcpkg setup guide](https://learn.microsoft.com/en-us/vcpkg/users/buildsystems/msbuild-integration)

Open [R3DViewer.slnx](R3DViewer.slnx) in Visual Studio, select **Debug | x64**, and press **F5**. To build and run from Developer PowerShell in the repository root, use these commands.

```powershell
msbuild R3DViewer.slnx /m /p:Configuration=Debug /p:Platform=x64
.\x64\Debug\R3DViewer.exe
```

To open a model at startup, pass its path as the first argument.

```powershell
.\x64\Debug\R3DViewer.exe ".\path\to\model.stl"
```

## Controls

| Action | Control |
| --- | --- |
| Orbit the model | Left mouse drag |
| Pan | Middle or right mouse drag, or **W**, **A**, **S**, **D** |
| Zoom | Mouse wheel |
| Reset the camera | **R** or **Reset view** |
| Browse models in the current folder | **Prev**, **Next**, or the viewport arrows |
| Remove an entry from **Recent** | Click the **×** beside the filename |
| Cancel a model load | **Esc** |

## Settings and cache

R3DViewer stores its settings in `%APPDATA%\R3DViewer\settings.ini` and the STEP and 3MF geometry cache in the same directory. Build-time defaults are defined in [Config.h](src/app/Config.h).

## Author and support

**Radek Raichl**, 2026. Developed with assistance from Codex CLI, Copilot CLI, ChatGPT, and Claude.

For questions or bug reports, contact [Radek by email](mailto:radekraichl@gmail.com) or visit his [GitHub profile](https://github.com/radekraichl).

## License

The application’s **About** dialog identifies the [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0), which permits noncommercial use, modification, and distribution under its terms.

The bundled JetBrains Mono font has its own [SIL Open Font License](assets/font/OFL.txt).
