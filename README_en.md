<p align="center">
  <img src="data/exclient/gui_logo.png" width="480" alt="EXclient" />
</p>

<p align="center">
  <a href="README.md">Русский</a> · English · <a href="https://github.com/XJle6uIIIeK/EX-client-DDNET/releases">Download</a> · <a href="https://github.com/XJle6uIIIeK/EX-client-DDNET/issues">Report a bug</a>
</p>

# EXclient

EXclient is a DDNet and Gores client based on QmClient. Compare your pace against a previous run, arrange your HUD and build maps with friends over Steam.

## Getting started on Windows

1. Look for a Windows x64 archive under [Releases](https://github.com/XJle6uIIIeK/EX-client-DDNET/releases). If there is no packaged build, [build from source](#build).
2. Extract the whole archive. Keep the `data` folder and DLLs next to `DDNet.exe`.
3. Run `exclient/DDNet.exe`. Open **EXclient** in Settings or use **Search** to find an option.

Settings live in `exclient/settings.cfg` under the save directory defined by the first active `add_path` entry in `storage.cfg`. Close the client and back up the file before moving a profile.

## Features

| Task | Tools |
| --- | --- |
| Track a run | Dynamic Island shows map progress, time differences against your ghost, votes and finish results. |
| Arrange the HUD | Drag elements in the HUD editor and customize the status bar and player nameplates. |
| Tune prediction | Fast Input Extended lets you adjust interpolation, extrapolation and the number of predicted ticks. |
| Pick a map | The server browser shows finish flags and map difficulty when data is available. |
| Build an asset pack | Combine parts from different packs, adjust color and opacity, then export a PNG. |
| Draw a route | Choose a pencil, line, arrow, shape or eraser from the radial menu. Drawing lobby hosts can grant drawing access to viewers. |

## Collaborative map editing

Both players need Steam and EXclient running. Create a room in the map editor and share its code with a friend. Your friend enters the code in the editor’s collaboration panel and waits for the map to load. Named cursors show where everyone is working.

Room codes currently connect map editors only. Joining a game server by code is not implemented.

<a id="build"></a>

## Building for Windows x64

Install Git, CMake, Ninja, Rust with Cargo, Python 3 and Visual Studio with **Desktop development with C++**. Run these commands in the **x64 Native Tools Command Prompt**.

```cmd
git clone --recurse-submodules https://github.com/XJle6uIIIeK/EX-client-DDNET.git
cd EX-client-DDNET
python -m pip install fonttools Pillow
cmake -S . -B build-ex -G Ninja -DCMAKE_BUILD_TYPE=Release -DIPO=OFF -DDOWNLOAD_GTEST=OFF
cmake --build build-ex --target game-client --parallel
```

Run `build-ex/DDNet.exe`. To package the client, run the following command from the repository root with a new archive name. The script refuses to overwrite an existing file.

```cmd
python scripts/pack_exclient.py build-ex/EXclient-win64.zip
```

<a id="other-builds"></a>

## Other platforms and tests

<details>
<summary><strong>Linux · Ubuntu</strong></summary>

Install a C/C++ compiler, the packages in the [Ubuntu dependency list](.github/actions/linux-deps/action.yml) and `libdbus-1-dev`.

```sh
cmake -G Ninja -S . -B cmake-build-fast -DCMAKE_BUILD_TYPE=Release -DIPO=OFF -DDOWNLOAD_GTEST=ON
cmake --build cmake-build-fast --target game-client -j 8
```

</details>

<details>
<summary><strong>macOS · Metal</strong></summary>

Install Xcode and the Homebrew packages listed under `Install macOS dependencies` in the [build workflow](.github/workflows/build.yml).

```sh
cmake -G Ninja -S . -B cmake-build-fast -DCMAKE_BUILD_TYPE=Release -DIPO=OFF -DDOWNLOAD_GTEST=ON \
  -DPREFER_BUNDLED_LIBS=OFF -DVULKAN=OFF -DMETAL=ON -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)"
cmake --build cmake-build-fast --target game-client -j 8
```

</details>

### Tests

Configure a separate build with `-DDOWNLOAD_GTEST=ON`. Use the same compiler environment as for the client.

```sh
cmake -S . -B build-tests -G Ninja -DCMAKE_BUILD_TYPE=Release -DIPO=OFF -DDOWNLOAD_GTEST=ON
cmake --build build-tests --target run_tests --parallel
```

## Feedback

Include your client version, OS and steps to reproduce in a [bug report](https://github.com/XJle6uIIIeK/EX-client-DDNET/issues). For prediction issues, include your ping, map and Fast Input settings.

<a id="upstream"></a>

## Upstream notices

EXclient is a fork of [QmClient](https://github.com/wxj881027/QmClient). The following notices and contributor list are from QmClient. References to “we” and “our” in these notices refer to the upstream authors.

## Copyright and forks

You're welcome to fork QmClient, study the source and discuss how it works. You can build, modify and test the client locally for personal use and submit changes to us through pull requests. **These activities require no prior approval and have no team size limit.**

### Our stance against cheating

**We strongly oppose and publicly condemn the practice of forking QmClient to add cheats.** That applies even if the fork has a different name, is shared for free or is used only within a small group.

A team can spend hours on a single DDNet finish. Cheating to get a time is unfair to players who practise and work together. Promoting a cheat client under the QmClient name can also mislead players into thinking the project's developers and artists support it.

Do not publish or promote cheat clients, plugins or scripts under the QmClient name. We provide no support for such builds. Our official communities prohibit sharing, promoting or trading cheats.

### Code and artwork

- **Original code** belongs to its respective authors. You're welcome to implement similar features independently in other projects. Obtain written permission from the relevant rights holders before copying or porting original QmClient code into another project, distributing a derivative client containing that code or using the code commercially.
- **Original artwork** belongs to its respective artists. Without their permission, do not extract, modify or separately distribute original artwork from `data/qmclient`, use it in other projects or use it for commercial purposes or AI training.
- **Upstream code and third-party resources** retain their own licences. These terms do not change existing permissions. See [license.txt](license.txt).

### Before releasing a derivative client

We don't require you to rename the project or remove assets from a fork used solely for learning, personal use or contributions to QmClient. Before distributing a client as a separate project, obtain the necessary permissions and follow these steps.

1. **Credit the source and identify your changes.** Keep the copyright and licence notices required by the applicable licences. State that the client is a modified version of QmClient and identify its maintainer.
2. **Use your own project identity.** Replace the name, icons and version identifiers. Remove or replace original artwork you lack permission to use. Clearly identify the build as unofficial in the client, on the release page and in promotional material. Do not imply official endorsement.
3. **Run independent services.** Remove code and configuration that connect to official QmClient services, including update checks, announcements, data reporting and persistent connections. Host your own services if you need those features. Do not reuse official credentials or connect to official services through a proxy.

Publishers are responsible for maintaining their own builds. Please report impersonation, misuse of artwork or distribution of cheats under the QmClient name through [GitHub Issues](https://github.com/wxj881027/QmClient/issues).

<a id="contributors"></a>

## Contributors

We would like to thank everyone who has contributed code, reported issues, tested builds, and shared suggestions for QmClient.

<p>
  <a href="https://github.com/wxj881027"><img src="https://github.com/wxj881027.png?size=80" width="80" alt="wxj881027" /></a>
  <a href="https://github.com/wuqie-xuanzhao"><img src="https://github.com/wuqie-xuanzhao.png?size=80" width="80" alt="wuqie-xuanzhao" /></a>
  <a href="https://github.com/ZerolAcqua"><img src="https://github.com/ZerolAcqua.png?size=80" width="80" alt="ZerolAcqua" /></a>
  <a href="https://github.com/NemuNeko"><img src="https://github.com/NemuNeko.png?size=80" width="80" alt="NemuNeko" /></a>
</p>

wxj881027 · wuqie-xuanzhao · ZerolAcqua · NemuNeko

This list is derived from commits touching QmClient-specific paths (`src/game/client/components/qmclient/`, `src/game/client/QmUi/`, `src/qm/`, `data/qmclient/`, etc.), with multiple names/emails of the same contributor merged; upstream contributors from DDNet, TaterClient, etc. are credited in the Credits section below.
<a id="thanks"></a>

Special thanks to Magnus Auvinen (Teeworlds), Shereef Marzouk (DDRace), Dennis Felsing (DDNet) and all contributors to Teeworlds, DDRace, DDNet, TaterClient, RClient, Best Client and Cactus Client.

## Special Thanks

- All contributors to DDNet, Teeworlds, DDRace, TaterClient, RClient, Best Client, and CactusClient
- Friends who participated in hands-on testing, provided feedback, and sparked new ideas
- Everyone who continues to contribute to the open-source community
- All donors and supporters – thank you

## Credits

### Game & Client Upstream
- Teeworlds — Magnus Auvinen
- DDRace — Shereef Marzouk
- DDNet — Dennis Felsing and contributors
- TaterClient — Community modifications
- Best Client — Community modifications
- Axiom — Community fork (moving tiles/water prediction, etc.)
- XyrionClient — Community fork (quad collision implementation reference)

### Music & Lyrics Ecosystem
- [BetterLyrics](https://github.com/jayfunc/BetterLyrics) — [jayfunc](https://github.com/jayfunc)
- [Lyricify Lyrics Helper](https://github.com/WXRIW/Lyricify-Lyrics-Helper) — [XY Wang (WXRIW)](https://github.com/WXRIW)
- [163MusicLyrics](https://github.com/jitwxs/163MusicLyrics)
- [NeteaseCloudMusicApi](https://github.com/Binaryify/NeteaseCloudMusicApi)
- [qq-music-api](https://github.com/Rain120/qq-music-api)
- [QQMusicApi](https://github.com/jsososo/QQMusicApi)
- [LyricCapture](https://github.com/ElliottSilence/LyricCapture)
- [QRCD](https://github.com/xmcp/QRCD)
- [ntextcat](https://github.com/ivanakcheurov/ntextcat)
- [LyricParser](https://github.com/HyPlayer/LyricParser)
- [AMLL (Apple Music-like Lyrics)](https://github.com/amll-dev/applemusic-like-lyrics) — [amll-ttml-db](https://github.com/amll-dev/amll-ttml-db) community word-by-word lyrics database (CC0) and YRC parsing reference
- [LRCLIB](https://lrclib.net) — Open lyrics API (Spotify lyrics fallback)
- [LX Music](https://github.com/lyswhut/lx-music-desktop) — [lyswhut](https://github.com/lyswhut) (open API integration)
- [DangoMusic](https://github.com/Sorihiko/DangoMusic) — [Sorihiko](https://github.com/Sorihiko) (world-lyrics visual reference)

### Third-Party Libraries & Reference Implementations

- [ChaiScript](https://github.com/ChaiScript/ChaiScript) — Jonathan Turner / Jason Turner (BSD licence, scripting engine via TaterClient)
- [Ketch](https://github.com/linroid/Ketch) — [linroid](https://github.com/linroid) (segmented-download mechanism reference for the updater; no code copied)
- [Citizen Lab: Chat Censorship](https://github.com/citizenlab/chat-censorship) — Topic reference for streamer-mode word filtering

<a id="license"></a>

## License

Upstream code and third-party resources retain their own licences. See [license.txt](license.txt) and the Copyright and forks section above for the terms covering QmClient's original code and artwork.
