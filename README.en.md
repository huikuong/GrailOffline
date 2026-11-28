# Grail Offline

[简体中文](README.md)

Play *Asteriated Grail* on Windows in a 2v2 or 3v3 match. You control one hero. Your teammates and opponents are local AI players. Both battles and the card gallery work offline. The game interface and printed card text are in Chinese.

## Play

1. Use 64-bit Windows with Node.js and Microsoft Edge or Google Chrome. The game has been tested with Node.js 24.14.1.
2. Download the repository with **Code → Download ZIP** and extract the entire folder, or clone it. Put Node.js on your PATH or place `node.exe` at `runtime\node.exe` inside the game folder. The local server uses the Node.js standard library and requires no npm packages.
3. Double-click **GrailOffline.exe** in the root folder. The launcher opens the game in a browser window and connects to the rules engine over the local loopback interface. Steam, Tabletop Simulator and a database server are unnecessary during play.
4. Select **2v2** or **3v3**, choose your hero pool, then select **进入选将** (enter the draft). Inspect any of the three candidates and select **确认出战** (confirm). A custom pool needs at least four heroes for 2v2 or six for 3v3. All seats draw from the same pool.

## At the table

- Choose from all 72 heroes, the original 38, the 34 anniversary additions, or a custom selection. Original, SP and EX entries can appear independently.
- Click a card or skill, click the highlighted targets and confirm. Right-click a hand card to inspect it. The **技能说明** button beside a portrait shows that hero’s skill timing, cost and effect.
- The center of the board tracks morale, gems, crystals and Grails. Turns progress through start, action and end phases. The results screen includes player ratings, the MVP and the match log.
- Open **图鉴** (gallery) to browse game cards, hero and exclusive cards, resource symbols and full-size printed skill sheets.

## Files and development

Keep both EXEs, `cardDB.txt`, `card-index.tsv` and the complete `simulator\` folder together. The browser may create a local profile in `userdata\` on first launch.

The rules engine uses C++14. The interface uses HTML, CSS and JavaScript. The repository includes engine sources, CMake configuration and skill scenarios in `source\`, and the Windows launcher source in `simulator\launcher.cs`. Rebuilding the engine requires CMake 3.20 or newer, a Windows C++ toolchain and a static Protobuf 3.0.0 library built with that toolchain. Set `PROTOBUF_SOURCE_DIR` and `PROTOBUF_LIBRARY` when configuring CMake. The CMake target produces an engine binary named `GrailOffline.exe`; deploy it as **GrailEngine.exe** alongside the separate graphical launcher **GrailOffline.exe**.

Run these commands in PowerShell from the game folder to check the card art or simulate a seeded match:

```powershell
.\GrailEngine.exe --verify-assets
.\GrailEngine.exe --simulate 2 12345
.\GrailEngine.exe --simulate 3 12345
```

## Credits and licenses

The engine retains the Codify project’s [MIT license](LICENSE). The Protobuf and LLVM-MinGW notices are included in [licenses](licenses/). The game name, card illustrations, printed rules and mod assets belong to their respective rights holders. The engine’s MIT license does not license these third-party materials. The card art comes from the *Asteriated Grail* Tabletop Simulator mods. The repository records individual image sources in `source/table-art.json`. [Workshop mod 2166943225](https://steamcommunity.com/sharedfiles/filedetails/?id=2166943225) · [Workshop mod 2178078304](https://steamcommunity.com/sharedfiles/filedetails/?id=2178078304)
