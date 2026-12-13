# game —— 表现层

cocos2d-x 3.17.2 的场景与界面。只做两件事：**把按键翻成命令**、**把事件播成动画**。

## 目录

```text
game/
├─ Classes/      C++ 源码（AppDelegate、场景、UI 组件）
└─ Resources/    art/ 场景、立绘、卡牌素材，fonts/ 中文字体
```

## 构建与启动

先按 [引擎说明](../third_party/README.md) 编好 Cocos2d-x 3.17.2 Win32。默认在 `third_party/cocos2d-x-3.17.2` 查找引擎。引擎装在其他位置时，在 Visual Studio 开发人员 PowerShell 中设置 `COCOS2DX_ROOT`。

```powershell
$env:COCOS2DX_ROOT = 'D:\PDFinal-engine\cocos2d-x-3.17.2'
msbuild .\proj.win32\game.vcxproj /p:Configuration=Debug /p:Platform=Win32
Start-Process .\bin\Debug\game.exe
```

Release 使用相同的步骤，把两处 `Debug` 换成 `Release`。工程会复制当前配置的引擎 DLL 和 `Resources`。在 Visual Studio 中也可以右键解决方案里的 `game` 项目单独生成。默认的解决方案生成只编译 `core`、`net` 和 `tests`，以便在未安装引擎的机器上继续开发规则和协议。

主菜单可以用鼠标或键盘进入单机流程或联机大厅。需要自动验证时，运行下方命令。测试会打开窗口，走完单机场景并核对大厅入口和返回操作。

```powershell
$run = Start-Process .\bin\Debug\game.exe -ArgumentList '--scene-smoke' -Wait -PassThru
$run.ExitCode
```

退出码 `0` 表示通过。中文字体使用 [Noto Sans SC Regular](https://github.com/notofonts/noto-cjk/blob/main/Sans/SubsetOTF/SC/NotoSansSC-Regular.otf)，许可证随字体放在 `Resources/fonts/OFL.txt`。

## C5 联机对战

1. 双方运行同一版本的 `game.exe`，打开「局域网」。主机输入房间端口，点击「建房并准备」。
2. 客机填写主机的局域网 IPv4 和相同端口，点击「加入并准备」。同机运行两个窗口可保留 `127.0.0.1`。
3. 握手完成后，主机为战士，客机为法师。双方各带初始牌组和四件遗物。选中手牌后按需要选择目标，结束这一轮时点「结束回合」。
4. 主机结算，客机载入快照并依次显示事件。分出胜负后跳到联机结算。一方退出会话时，另一方会收到提示并返回主菜单。

## Demo 美术

素材参照《26_生图提示词》的编号，位于 `Resources/art/`。Windows 工程生成时会一并复制。

| 素材 | 使用位置 |
| --- | --- |
| `SC-01`、`SC-03`、`SC-04`、`SC-06` | 主菜单与大厅、战斗、地图、结算背景 |
| `CH-01`、`CH-02`、`EN-01` | 战士、法师和当前联机敌人的透明立绘 |
| `CD-01`、`CA-01`、`CA-02`、`CA-09` | 联机手牌卡框，及打击、铁壁、火花插图 |

手牌名称、费用和操作区域由代码生成。其余牌沿用同一卡框显示名称和费用。

## 场景（与主线一一对应）

| 场景 | 职责 | 主要接口 |
|---|---|---|
| `MainMenu` | 单机冒险 / 局域网（创建或加入）/ 退出 | — |
| `Lobby` | 联机才有：等对手、显示双方角色与准备状态 | `net` 的握手与 Ready |
| `CharacterSelect` | 单机选 1 个角色，联机各选 1 个（不重复） | `Adventure::Create` 或 `BattleConfig` |
| `Map` | 一章 8 节点、分支选择；**联机不进这个场景** | `Adventure::State` / `EnterNode` |
| `Battle` | 手牌、敌人意图、飘字、护盾/血条 | `Step` / `CardFaceDamage` / `PreviewDamage` / `Event` |
| `Result` | 胜利 / 失败，结算数据，回主菜单 | `RunState.stats` / `BattleState` |

两条流程的差别就在场景串法：

- 单机：`MainMenu → CharacterSelect → Map → Battle → (三选一) → Map → … → Result`
- 联机：`MainMenu → Lobby → Battle → Result`，本轮使用大厅中显示的固定角色。

## 硬规矩

- **不算伤害、不改状态**：屏幕上的所有变化都必须来自 `Step` 返回的事件，或主机下发快照里的 `State()`。
- **预览只调 `const` 接口**：卡面 `6(+2)` 用 `CardFaceDamage`，选中牌的总伤/破盾/掉血用 `PreviewDamage`；不许在界面里自己乘倍率。
- **不缓存规则数据**：血量、护盾、手牌一律现读 `State()`。
- **动画与逻辑分离**：事件先入队，播完一条再取下一条；动画未播完不发下一条命令，避免"事件乱序"。
- **联机只走 `net` 的会话对象**：客机拿到 `Response` 就 `Load(snapshot)` 再播事件，不自己调 `Step`。
- **不做同屏分屏**：每台机器一套键盘鼠标，屏幕全给自己。单机与联机用同一套操作。
- **中文字体**：至少带一份，缺了会显示方块。

## 操作（与 02 §3.5 一致）

| 动作 | 键 |
|---|---|
| 移动光标 | W S A D |
| 确认（选牌 / 选目标 / 按钮） | F 或 Enter |
| 取消 / 返回 | G 或 Esc |
| 结束回合 | 光标移到"结束回合"按钮上确认 |

## 待填清单

- [x] 六个场景骨架 + 场景切换（单机 / 联机两套串法）
- [ ] 战斗界面（色块占位即可）：自己的手牌、敌人意图、血条/盾条
- [ ] 事件 → 动画队列
- [ ] 卡面与预览显示（两个结构体 → 屏幕上的 `6(+2)`、总伤、破盾、掉血）
- [ ] 地图界面：读 `Adventure::State()` 画节点与分支，选节点、三选一弹窗
- [x] 联机大厅：建房、加入、Ready、等待对手
- [x] 联机模式下用快照刷新界面并显示事件
- [x] `Resources/` 中文字体与许可证

接口见 [../docs/01_接口约定.md](../docs/01_接口约定.md) §4–6，操作方式见 [../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md) §3.5。
