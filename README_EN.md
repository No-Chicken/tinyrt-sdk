<a id="top"></a>

<p align="right"><a href="README.md">中文</a> | <b>English</b></p>

<h1 align="center">TinyRT SDK</h1>

<p align="center">Write round-screen games and mini apps in C, install them on Magie with one command.</p>

<p align="center">
  <img src="https://img.shields.io/badge/version-0.4.11-blue" alt="SDK 0.4.11">
  <img src="https://img.shields.io/badge/License-GPL3.0%20%2B%20App%20Exception-green" alt="GPL-3.0 + Application Exception">
  <img src="https://img.shields.io/badge/ABI-1-orange" alt="ABI 1">
  <img src="https://img.shields.io/badge/API%20Level-13-purple" alt="API Level 13">
  <a href="https://github.com/No-Chicken/tinyrt-sdk/stargazers"><img src="https://img.shields.io/github/stars/No-Chicken/tinyrt-sdk.svg" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="#showcase">Showcase</a> ·
  <a href="#quickstart">Quick start</a> ·
  <a href="#features">Features</a> ·
  <a href="#docs">Docs</a> ·
  <a href="#contributing">Contributing</a> ·
  <a href="#license">License</a>
</p>

The TinyRT SDK is the app toolkit for [TinyRT](https://github.com/No-Chicken/tinyrt). You write an app in plain C. The SDK compiles it to WebAssembly and device AOT, packs it as a `.trpkg`, previews the round screen on your PC, and installs it on the [Magie pendant](https://github.com/No-Chicken/Magie) over USB or Bluetooth. Apps run in a sandbox with only the permissions they declare, and installing one never requires reflashing the firmware.

You do not need ESP-IDF or a firmware build.

<a id="showcase"></a>

## Showcase

<table>
  <tr>
    <td width="50%"><a href="examples/puff/README.md"><img src="examples/puff/poster.png" alt="Puff"></a><br><b>Puff</b>: blow on the badge to fly, 4 worlds and 16 stages</td>
    <td width="50%"><a href="examples/pixel_quest/README.md"><img src="examples/pixel_quest/poster.png" alt="Pixel Quest"></a><br><b>Pixel Quest</b>: original platformer, tilt or hold a side to move</td>
  </tr>
  <tr>
    <td><a href="examples/flappy/README.md"><img src="examples/flappy/poster.png" alt="Flappy"></a><br><b>Flappy</b>: full-screen pixel scene, tap to jump</td>
    <td><a href="examples/wave_sim/README.md"><img src="examples/wave_sim/poster.png" alt="Wave"></a><br><b>Wave</b>: 400-particle water surface that follows gravity</td>
  </tr>
  <tr>
    <td><a href="examples/voice_assistant/README.md"><img src="examples/voice_assistant/poster.png" alt="Voice assistant"></a><br><b>Voice assistant</b>: hold to talk, backed by the Xiaozhi voice service</td>
    <td>More apps in the <a href="https://magie-play.com/">Magie Play community</a>. Submissions welcome.</td>
  </tr>
</table>

<a id="quickstart"></a>

## Quick start

You need Python 3.10+ and [Zig 0.13.0](https://ziglang.org/download/) (or a Clang that targets wasm32). Windows also needs the [VC++ runtime](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).

**1. Create a project**

```powershell
python -m pip install -r requirements.txt
python tools/tinyrt.py new my-game --title "My game" --template game
```

**2. Build and preview on your PC**

```powershell
python tools/tinyrt.py build my-game --cc path/to/zig.exe
python tools/tinyrt.py run my-game --frames 0,330
```

466×466 round-screen captures appear in `build/preview/`.

**3. Install on Magie**

On the pendant open "App hall → + Add", then connect it over USB:

```powershell
python tools/tinyrt.py pack my-game
python tools/tinyrt.py install my-game/build/my-game.trpkg
```

Confirm on the device and launch the app from the hall. Development firmware also supports `python tools/tinyrt.py dev my-game --watch`, which packs, installs, launches and streams app logs, and reinstalls when you change the code.

> [!TIP]
> Give [AGENTS.md](AGENTS.md) and the [API reference](docs/api.md) to an AI assistant and let it help write your app.

<a id="features"></a>

## Features

| Capability | Use it for | Docs |
|---|---|---|
| Drawing, touch, keys | Round-screen UI, pixel games, watch faces | [API reference](docs/api.md) · [Graphics](specs/graphics-v1.md) |
| Sprites, textures, framebuffers | 30 FPS full-screen animation | [Graphics](specs/graphics-v1.md) |
| Sound, haptics, microphone | Effects, vibration, blow-to-control | [Haptics and voice](docs/guides/media.md) · [Microphone](specs/audio-detectors.md) |
| IMU | Tilt control, gravity effects | [API reference](docs/api.md) |
| Save data | Levels, high scores, settings | [API reference](docs/api.md) |
| Gamepad, edge gestures, text input | Magnetic gamepad games, custom menus, typing from a phone | [Input](docs/guides/input.md) |
| Wi-Fi, HTTP, WebSocket, sockets | Weather, AI chat, MQTT | [Network](docs/guides/network.md) |
| Nearby badge link | Two-player games and social play without a router | [Nearby link](docs/guides/network.md#附近徽章直连level-13) |
| App-bundled fonts, localization | CJK text at any size, multilingual UI | [app.json and fonts](docs/app-json.md) |

Capabilities arrive by API Level. The features an app uses set its minimum firmware, see the [compatibility matrix](specs/compat-matrix.md).

## Publish to the community

After testing on a device, prepare a poster, screenshots and descriptions, then build the upload ZIP with one command:

```powershell
python tools/tinyrt.py release my-game --cc path/to/zig.exe
```

Requirements and fields are in [Publishing](docs/release.md).

<a id="docs"></a>

## Docs

The detailed docs are currently in Chinese.

| Task | Where |
|---|---|
| Install tools, preview, pack, Linux/macOS | [Development setup and commands](docs/getting-started.md) |
| Write `app.json`, add images, audio and fonts | [app.json, assets and fonts](docs/app-json.md) |
| Parameters and return values of every import | [API reference](docs/api.md) |
| Gamepad, edge gestures, text input | [Input](docs/guides/input.md) |
| Networking and the nearby badge link | [Network and nearby link](docs/guides/network.md) |
| Haptics and Opus voice | [Haptics and voice](docs/guides/media.md) |
| Release ZIP, poster, listing | [Publishing](docs/release.md) |
| Bluetooth install, storage and app queries | [Install, query and diagnostics](docs/install.md) |
| Frame rate and performance | [Performance](docs/performance.md) |
| Versions and compatibility | [Compatibility matrix](specs/compat-matrix.md) · [Version management](specs/version-management.md) |
| Maintaining the SDK: tests, contract sync | [Maintainers](docs/maintainers.md) |

<a id="contributing"></a>

## Contributing

To keep the open-source community unified and the ecosystem healthy, please follow the license. Please also avoid ad-hoc changes to the ABI, package format or protocols: forks that change them break the shared `.trpkg` packages everyone else uses. If you need a new capability, propose it and we will add it to the official release together.

For feature requests and bug reports, write a detailed description (symptoms, steps to reproduce, SDK and firmware versions, logs) before opening an issue or PR.

<a id="license"></a>

## License

The TinyRT SDK is licensed under [GPL-3.0](LICENSE) with [additional terms and the TinyRT Application Exception](ADDITIONAL-TERMS.md).

- **Apps built with the SDK (`.trpkg`) are not bound by the GPL.** Authors choose their own license, including closed-source and commercial. Code copied from the templates is covered too.
- If you modify and distribute the SDK tools or TinyRT itself, you must release the source under GPL-3.0, keep the original attributions and mark your changes.
- Modified versions must not claim to be official or independently developed, and must not use the TinyRT or Magie names to suggest endorsement.
- By submitting a PR you agree to license your contribution under the same terms.

<p align="right"><a href="#top">Back to top ↑</a></p>
