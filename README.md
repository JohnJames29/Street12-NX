# ⚽ FIFA Street (2012) · Street12-NX

> **⚠️ Disclaimer:** Street12-NX is an unofficial fan-made Nintendo Switch port and is not affiliated with, authorized by, or endorsed by Electronic Arts or Nintendo. Users must provide their own lawfully obtained original game files.
>
> **STREET12-NX IS FREE AND NOT FOR SALE.**

**Unofficial Nintendo Switch homebrew port of FIFA Street (2012)**, based on static recompilation of the Xbox 360 version, featuring local multiplayer, achievements, and native Nintendo Switch controls!

Street12-NX aims to bring the original FIFA Street experience to Nintendo Switch, allowing players to enjoy street football both solo and with friends.

**📦 [Releases](https://github.com/JohnJames29/Street12-NX/releases)**

**🌐 [Web Installer](https://johnjames29.github.io/Street12-NX/)**

## 🎮 Features

- Native FIFA Street (2012) gameplay on Nintendo Switch.
- Local multiplayer for up to four players.
- Automatic controller pairing.
- Nintendo Switch-style button prompts.
- Original game modes, players, arenas, music, and sound effects.
- In-game settings and controller configuration.
- Achievement system.
- 60 FPS at stock clocks, 720p handheld and 1080p docked.
- Optimized ARM64 recompilation and deko3d rendering.
- Browser-based game installer.

## 🚀 Performance

Street12-NX targets **60 FPS at stock clocks**: **720p handheld** and **1080p docked**. No CPU, GPU, or RAM overclock is needed.

Performance has been tested on a Nintendo Switch OLED.

## 📥 Installation

**You must provide your own compatible Xbox 360 game files. Original game assets are not included in this release.**

### Required Game Version

| | |
|---|---|
| Game | FIFA Street (2012) |
| Platform | Xbox 360 |
| Version | `3` |
| Base Version | `3` |
| Title Update | None (TU0) |

### Supported Versions

| Region | Title ID | Media ID | `default.xex` SHA-256 |
|---|---|---|---|
| Europe (En,Fr,De,Es,It) | `4541097B` | `78AA9072` | `f4902ab0a2515ca64675544852a0263ba429863dad13dc19b7c2d989c97aa2b1` |
| USA, Europe (En,Fr,De,Es,It) | `4541097B` | `78AA9072` | `f4902ab0a2515ca64675544852a0263ba429863dad13dc19b7c2d989c97aa2b1` |

Both versions use the same `default.xex`, so the hash is the same. The installer checks your game files and accepts only this executable. To check yours in PowerShell, run `Get-FileHash default.xex` in the extracted game folder.

### Web Installer

1. Open the **[Street12-NX Web Installer](https://johnjames29.github.io/Street12-NX/)** using Chrome or Edge on your PC.
2. Choose **New installation** and select your original Xbox 360 ISO/XISO or extracted game folder.
3. Follow the instructions to generate the installation ZIP.
4. Extract the generated ZIP to the root of your Nintendo Switch microSD card.
5. Create a forwarder with **4 CPU cores** and a **39-bit address space** (see below), and start the game from it.

All game extraction and shader compilation are performed locally in your browser. Your game files are not uploaded to a server.

### Forwarder: 4 Cores and 39-bit

The game needs a forwarder with **4 CPU cores** and a **39-bit address space**. In [Sphaira](https://github.com/ITotalJustice/sphaira), select Street12-NX, choose **Install Forwarder**, and change these two options before installing:

| Option | Set to | Sphaira's default |
|---|---|---|
| CPU Cores | **4 (Advanced)** | 3 |
| Address Space | **39-bit** | 36-bit |

Any other forwarder that supports both options works too. If you already have a forwarder, check both options or create it again.

## 🔄 Updating

1. Back up your existing save files.
2. Open the **[Web Installer](https://johnjames29.github.io/Street12-NX/)** and choose **Update**. Select the `switch/street12-nx/GameData` folder on your SD card, or your original game. The ZIP is about 170 MB and leaves the game data out.
3. Extract it to the root of your SD card and replace every file, including the shader files and textures. Do not delete the old folder first: your game data and saves are inside it.
4. Check that your forwarder uses 4 CPU cores and a 39-bit address space.

Updating replaces `street12-nx.toml`. If you changed settings in it, keep a copy.

## 🔧 Troubleshooting

By default, only warnings and errors are logged, to `/switch/street12-nx/logs/`. If you report a problem, attach that folder.

For more detail, edit `/switch/street12-nx/street12-nx.toml`:

| Setting | Default | What it does |
|---|---|---|
| `log_level` | `"warn"` | `"info"` gives a full log with a performance report every 10 seconds; `"off"` turns logging off |
| `log_file_writer` | `true` | Writes the log from its own thread, so the game does not wait for the SD card |
| `switch_profile_stacks` | `false` | `true` adds heavy CPU sampling. Only for performance reports |

The two heavier settings can lower performance. Use them for one session, then set them back.

## 💻 Source Code

This branch holds the complete source code of Street12-NX v1.0.0. No original game files, and no code generated from them, are included, so building it needs your own copy of the game.

| Folder | Contents |
|---|---|
| [`app/`](app) | Game-specific code, the renderer, and the CMake project |
| [`sdk/`](sdk) | ReXGlue SDK with the Nintendo Switch layer |
| [`natives/`](natives) | Reference collection of hand-written native functions |
| [`tools/`](tools) | Code generation, build, shader, and test tools |
| [`dist/`](dist) | Settings and replacement textures |
| [`docs/`](docs) | Documentation, including [how to build](docs/building.md) and the [v1.0.0 notes](docs/street12-v100-notes.md) |

The project is built on the reNut Ultimate Base, whose original README is in [README-BASE.md](README-BASE.md). The web installer's source code is in the [`gh-pages`](https://github.com/JohnJames29/Street12-NX/tree/gh-pages) branch.

## 🛠️ Development Status

**Current Version: v1.0.0**

Street12-NX is a full release. If you find a problem, please open an [issue](https://github.com/JohnJames29/Street12-NX/issues).

## ❤️ Credits

This project uses [ChanseyIsTheBest's reNut Ultimate Base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base) and [web installer foundation](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_installer).

Full credit goes to the original authors and contributors of the recompilation tools, rendering libraries, and development frameworks used by this project.

Special thanks to the Nintendo Switch homebrew community and everyone who contributed to the tools and resources that made this project possible.

## 📄 License

The GPL-covered port and installer source code are licensed under the GNU General Public License v3.0 (GPL-3.0). Third-party components retain their respective licenses, as documented in the included license files and notices.

This license does not extend to the original game's proprietary code, assets, trademarks, or other intellectual property, which remain the property of their respective rights holders.

---

**Enjoy FIFA Street on Nintendo Switch! ⚽**