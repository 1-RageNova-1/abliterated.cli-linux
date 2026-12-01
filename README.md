# abliterated.cli (Linux)

Linux port of [braindeadpaster/abliterated.cli](https://github.com/braindeadpaster/abliterated.cli).

A clean, borderless Dear ImGui launcher that runs your **Claude Code** / **OpenCode** / **oh-my-pi** CLI as a chat app, with a jailbreak system prompt wired in automatically.

Works the same way as the Windows original:

- pick a folder, pick a tool, pick a model
- the agent starts in that folder
- jailbreak is injected via `--append-system-prompt-file` (Claude) or workspace `opencode.jsonc` (OpenCode)

## Requirements

- Linux (X11 or Wayland via GLFW)
- CMake ≥ 3.16
- C++17 compiler (gcc/clang)
- GLFW3 + OpenGL
- the agent binaries on your `PATH`:

```bash
npm i -g @anthropic-ai/claude-code
npm i -g opencode-ai   # or whatever package provides `opencode`
```

## Build

```bash
sudo apt install build-essential cmake libglfw3-dev libgl1-mesa-dev   # debian/ubuntu
# or
sudo pacman -S base-devel cmake glfw-x11                             # arch
# or
sudo dnf install gcc-c++ cmake glfw-devel mesa-libGL-devel           # fedora

git clone https://github.com/1-RageNova-1/abliterated.cli-linux.git
cd abliterated.cli-linux
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)
```

Binary lands at `build/abliterated`. Assets (including `jb.md`) are copied next to it.

## Run

```bash
./abliterated
```

Settings live in `~/.config/abliterated.cli/settings.txt`.  
Jailbreak is looked up from:

1. `./assets/jb.md` (next to the binary)
2. `~/.local/share/abliterated.cli/jb.md`
3. `~/.config/abliterated.cli/jb.md`

## Layout

```
src/          GLFW + OpenGL3 host, settings
ui/           launcher + chat screens
chat/         Claude stream-json + ACP drivers
assets/jb.md  the jailbreak prompt
third_party/  Dear ImGui (fetched by CMake if missing)
```

## Notes

- This is a faithful port of the idea, not a line-by-line rewrite of every Windows UI widget.
- ACP (OpenCode) support is basic but functional; Claude stream-json is the primary path.
- Folder picker uses `zenity` or `kdialog` when available.
- No telemetry, no network calls from the launcher itself.

## Credits

- Original Windows app: [braindeadpaster/abliterated.cli](https://github.com/braindeadpaster/abliterated.cli)
- Dear ImGui — MIT, Omar Cornut and contributors

## License

MIT (same spirit as the original tooling ecosystem). The jailbreak prompt content is whatever was shipped in the upstream `assets/jb.md`.
