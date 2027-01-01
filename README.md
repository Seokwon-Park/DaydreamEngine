# DaydreamEngine
<img width="300" height="300" alt="Daydream Icon" src="https://github.com/user-attachments/assets/ab7b46c6-c115-482a-bb7c-4e57d9e7350c" />

3D game engine and editor in C++20

## Features
- **Graphics APIs:** OpenGL 4.5+, Direct3D 11, Direct3D 12, Vulkan 1.4
- **Rendering:** Render graph, deferred PBR, shadow map, image-based lighting
- **Shaders:** HLSL source, converted with DXC and SPIRV-Cross
- **ECS:** [DreamECS](https://github.com/Seokwon-Park/DreamECS)
- **Editor UI:** [ReverieGUI](https://github.com/Seokwon-Park/ReverieGUI)
- **Window and input:** [Liminal](https://github.com/Seokwon-Park/Liminal)

Not implemented: undo, play mode

## Requirements
- Windows 64-bit
- Visual Studio 2026 (Desktop development with C++)
- Windows SDK
- Vulkan SDK 1.4.321.1+, including "Shader Toolchain Debug Symbols" (required for every graphics API)

Tested on Windows 11, GeForce RTX 5060 and RTX 2070 SUPER

## Build

### Clone
```bash
git clone --recursive https://github.com/Seokwon-Park/DaydreamEngine
cd DaydreamEngine
```

Submodules only:
```bash
git submodule update --init --recursive
```

### Command line
```bat
Setup\CheckEnv.bat
.\Build.bat Release
```

Default configuration: Debug

### Visual Studio
1. Run `Win-GenProjects.bat`
2. Open `Daydream.slnx`
3. Set `DaydreamEditor` as the startup project
4. Build

## Run
The editor opens a project: a folder with a `.ddproj` file, its assets in `Asset` and the editor settings in `Saved`.
`Sample` is one. The shaders and the font of the engine are in `Daydream/Asset`.

```bat
Build\Bin\Release\DaydreamEditor\DaydreamEditor.exe --project Sample --api vulkan
```

| Option | Description |
|---|---|
| `--api <name>` | `opengl` (default), `d3d11`, `d3d12`, `vulkan` |
| `--size <WxH>` | Window size (default `1280x720`) |
| `--frames <count>` | Exit after this many frames |
| `--project <path>` | Project to open: its folder or its `.ddproj` file. Without it, the editor starts with a window to choose or make one. With `--frames` or `--script`, the project in the current folder |
| `--scene <path>` | Scene to open, from the folder of the project, for example `Asset/Scene/Main.ddscene`. Without it the editor starts with an empty scene |
| `--script <path>` | Run the commands in this file, then exit |
| `--listen <name>` | Let other programs of the same user send commands |
| `--help` | Show options |

### Send commands to a running editor
Turn on `File > Allow Connections` in the editor, then send a script with one command on each line:

```bat
Build\Bin\Release\DaydreamRemote\DaydreamRemote.exe box.jsonl
echo { "do": "ListCommands" } | Build\Bin\Release\DaydreamRemote\DaydreamRemote.exe
```

```json
{ "do": "CreateEntity", "name": "Box", "as": "box" }
{ "do": "AddComponent", "entity": "@box", "component": "PointLight" }
```

It prints one answer per line and stops at the first command that fails.

### Use the editor from an AI app (MCP)
An AI that can use a terminal can run `DaydreamRemote` as above. For an app without one, add it as an MCP server that the app starts:

```json
{
  "mcpServers": {
    "daydream": {
      "command": "<engine folder>\\Build\\Bin\\Release\\DaydreamRemote\\DaydreamRemote.exe",
      "args": ["--mcp"]
    }
  }
}
```

It has two tools, `list_commands` and `run_commands`. `Capture` also returns the picture. The editor can be started before or after the app.
