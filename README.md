# 星杯传说 · 单机对战

[English](README.en.md)

在 Windows 上与电脑进行《星杯传说》2v2 或 3v3 对战。你控制一名英雄，队友和对手由本机 AI 操作。对战和图鉴都能离线使用。

## 开始游戏

1. 准备 64 位 Windows、Node.js 和 Microsoft Edge 或 Google Chrome。本项目在 Node.js 24.14.1 上验证过。
2. 从 GitHub 的 **Code → Download ZIP** 下载并完整解压项目，或克隆仓库。让 `node.exe` 位于系统 PATH 中，也可以把它放在游戏目录下的 `runtime\node.exe`。使用已有 Node.js 安装即可，无需运行 `npm install`。
3. 双击根目录的 **GrailOffline.exe**。启动器会在本机打开对战窗口；它通过回环地址连接同目录的规则引擎，游戏期间无需启动 Steam、Tabletop Simulator 或数据库。
4. 选择对战人数和英雄卡池，点击**进入选将**。从三位候选中选择一位，可先查看技能，再确认出战。2v2 的自定义卡池至少选 4 位，3v3 至少选 6 位。双方 AI 共用所选卡池。

## 对战与图鉴

- 可从全部 72 位、原有 38 位、十周年新增 34 位或自定义名单开局。原版、SP 和 EX 各占独立名额。
- 先点手牌或技能，再点战场上亮起的目标，按提示确认。右键点击手牌可查看卡面，头像旁的**技能说明**列出发动时机、代价和效果。
- 战场中央显示士气、宝石、水晶和圣杯。回合依次经过开始、行动和结束阶段。对局结束后可以查看全员评分、MVP 和对局记录。
- **图鉴**收录基础牌、英雄、专属牌和资源图标，可放大技能卡原图。游戏界面和印刷卡文使用中文。

## 文件与维护

运行时请将两个 EXE、`cardDB.txt`、`card-index.tsv` 和 `simulator\` 放在同一根目录下，并保留其内部结构。首次启动时，浏览器可能在 `userdata\` 中创建本机配置，这个目录由游戏生成。

引擎为 C++14，界面为 HTML、CSS 和 JavaScript，本地服务使用 Node.js 标准库。引擎源码、CMake 配置和技能测试在仓库的 `source\` 中，Windows 启动器源码为 `simulator\launcher.cs`。重建引擎需要 CMake 3.20 或更高版本、Windows C++ 工具链，以及用同一工具链构建的 Protobuf 3.0.0 静态库。配置 `PROTOBUF_SOURCE_DIR` 和 `PROTOBUF_LIBRARY` 时传入相应路径。CMake 目标生成的 `GrailOffline.exe` 是规则引擎，部署时应命名为 **GrailEngine.exe**；根目录的 **GrailOffline.exe** 是图形启动器。

可在游戏目录用 PowerShell 检查卡图并运行固定种子的 AI 对局：

```powershell
.\GrailEngine.exe --verify-assets
.\GrailEngine.exe --simulate 2 12345
.\GrailEngine.exe --simulate 3 12345
```

## 来源与许可

引擎沿用 Codify 项目的 MIT 许可，见 [LICENSE](LICENSE)。Protobuf 和 LLVM-MinGW 的声明见 [licenses](licenses/)。游戏名称、卡面、印刷规则和模组素材归各自权利人；MIT 许可不授予这些第三方素材的使用权。卡面取自《星杯传说》Tabletop Simulator 模组，图源对应见仓库的 `source/table-art.json`。[模组 2166943225](https://steamcommunity.com/sharedfiles/filedetails/?id=2166943225) · [模组 2178078304](https://steamcommunity.com/sharedfiles/filedetails/?id=2178078304)
