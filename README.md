# PDFinal

> 程序设计范式 · 期末项目 ｜ 卡牌构筑 ｜ 单机冒险 + 双人局域网共斗
>
> **当前状态**：规则层、联机层、单机冒险界面和局域网对战已实现并合入 `main`。Debug / Release 自动测试、场景冒烟和本机双进程 LAN 冒烟均可复现；两台真机验收与发布包另见验收记录。

**一句话**：每个玩家带一套卡组，共享一个玩家阶段，一边出牌一边看敌人下一招，在一章地图里一路打到首领。单机时 1 人走完整章；联机时两台机器各控 1 人，合作打一场。

---

## 一、玩什么，怎么走

### 单机冒险

`主菜单 → 选角 → 地图 → 战斗 → 选牌奖励 → 地图 → … → 结算`

- 主菜单选「单机冒险」。选角页有战士、法师、修女、守卫四个角色，默认战士、种子 `1`；种子可以留默认或用数字键输入。
- 地图是一章 3 层、8 个节点，完整路线经过 6 个节点。打完战斗、领完奖励后回到地图，血量（不自动回血）、牌组和遗物跨战斗继承。
- 普通战斗胜利且牌组未满时，从三张牌里选一张或正式跳过；进入宝箱节点时，从三件遗物里选一件或正式跳过。未处理奖励不能离开地图继续推进。
- 战斗中点「返回地图」或按 `G / Esc` 可退出未分胜负的战斗；章节控制器会恢复到进入该节点前的存档。任一战斗战败或击败首领后进入结算。
- 结算页显示胜利或失败、累计回合和剩余生命；可以回主菜单，也可以「再来一局」保留角色重开。

### 局域网共斗

`主菜单 → 局域网 → 建房 / 加入并准备 → 一场战斗 → 联机结算`

- 主机点「建房并准备」（默认端口 `37777`）；客机填主机 IPv4 和同一端口，点「加入并准备」。同一台机器测试时地址用 `127.0.0.1`。
- 当前大厅固定 **主机 · 战士，客机 · 法师**；双方各带初始牌组和四件遗物，合作打一场，没有任何战后奖励或跨战斗继承。
- 主机裁决每一步并下发完整快照与事件；客机加载快照后再播事件。对方退出或断线时，另一方收到提示并回主菜单。

**不做同屏分屏**：每台机器一套键鼠、一个窗口。

## 二、分层、依赖与目录

```text
game/ 表现层 ──命令、只读状态──►  core/ 规则层（纯 C++17）
     ▲                                    ▲
     │ 快照 / 事件                        │ 只用类型，不算规则
     └──────────── net/ 联机层 ───────────┘
```

| 层 | 目录 | 职责 | 依赖 |
|---|---|---|---|
| 规则层 | `core/` | 算：血量、护盾、状态、伤害、回合、抽牌、胜负、冒险 | 无，纯 C++17 |
| 表现层 | `game/` | 画：场景、输入、动画；只发命令、读状态、播事件 | core + net + cocos2d-x |
| 联机层 | `net/` | 传：消息帧、消息字段、主机权威会话 | core + Winsock |
| 测试 | `tests/` | 验：不开窗口，直接跑规则、冒险、协议和本机 LAN | core + net |

依赖只能单向：`game → core`、`game → net`、`net → core`、`tests → core/net`。`core/` 不依赖引擎或画面；`tests.exe` 不加载 `game.exe` 或 cocos2d。

| 目录 | 内容 | 当前状态 |
|---|---|---|
| `core/` | 规则层静态库：`include/core/` 公共头 + `src/` 实现 | 已实现：战斗、牌堆、内容表、冒险、快照 |
| `game/` | cocos2d-x 表现层：`Classes/` + `Resources/` | 已实现：单机章节、练习战斗、联机界面；含 11 张美术与中文字体 |
| `net/` | 局域网联机：协议帧 / 字段、LAN 会话、双人战斗会话 | 已实现，2 人主机权威 |
| `tests/` | 控制台测试程序 + `run_lan_smoke.ps1` | 14 个 `test_*.cpp`；两配置 122 条用例全通过（K1 + 联机奖励接口 + S1） |
| `proj.win32/` | VS 解决方案和 4 个工程 | `core`、`net`、`tests`、`game` 都在 `PDFinal.sln` 中 |
| `docs/` | 接口契约、规则定稿、内容表、核对过的架构图 | 已定稿，入口见 [docs/README.md](docs/README.md) |
| `ai-logs/` | 人机对话 → 落地改动的可追溯记录 | 38 篇日志 + 索引 |
| `third_party/` | 引擎获取、许可证说明 | 引擎本体不入 git |

架构与调用关系见 [docs/README.md](docs/README.md) 所链接的两张图；改代码前先读 [docs/01_接口约定.md](docs/01_接口约定.md) 和 [docs/02_设计定稿_规则与实现方案.md](docs/02_设计定稿_规则与实现方案.md)。

## 三、从干净机器开始

环境：Windows 10/11、Visual Studio 2026（MSVC v145）、Windows SDK `10.0.26100.0`、Git、PowerShell。以下命令都在仓库根、Visual Studio 开发人员 PowerShell 中执行。目标平台固定 **Win32**（不是 x64）。

### 1. 准备引擎（不入 git）

下载 cocos2d-x **3.17.2 完整包**（必须带 `external/`，不能只有源码），把整个引擎目录放到 `third_party/cocos2d-x-3.17.2`，然后按 [third_party/README.md](third_party/README.md) 的顺序单独编 Debug / Release 的 `libcocos2d`。路径不要含中文或空格。缺引擎时只有 `tests.vcxproj` 能单独编，整个解决方案和 `game` 编不过。

### 2. 设置引擎路径

```powershell
$env:COCOS2DX_ROOT = "$PWD\third_party\cocos2d-x-3.17.2"
```

也可以不设：`game.vcxproj` 默认就找这个相对路径；引擎放在别处时才必须设。

### 3. 构建两个配置

```powershell
msbuild .\proj.win32\PDFinal.sln /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
msbuild .\proj.win32\PDFinal.sln /t:Rebuild /p:Configuration=Release /p:Platform=Win32
```

两配置都应 0 error、0 warning。`PDFinal.sln` 默认会构建 `game`，所以整解决方案需要引擎；只想在没装引擎的机器上验证规则时，单独编测试工程即可：

```powershell
msbuild .\proj.win32\tests.vcxproj /p:Configuration=Debug /p:Platform=Win32
```

产物在 `bin\Debug\` 或 `bin\Release\`：`core.lib`、`net.lib`、`tests.exe`、`game.exe` 及运行所需的 DLL、`Resources/`。

### 4. 跑自动测试

```powershell
.\bin\Debug\tests.exe
$LASTEXITCODE
.\bin\Release\tests.exe
$LASTEXITCODE
```

两配置的期望输出都是 `122 run, 0 placeholders, 8386 checks, 0 failed`，退出码 0。`tests.exe --protocol` 只跑协议组，无参数跑全量；测试不依赖引擎。

### 5. 启动游戏、场景冒烟和 LAN 冒烟

```powershell
# 正常启动；用鼠标或 W/A/S/D + F/Enter 操作
.\bin\Debug\game.exe

# 自动路由冒烟：会开窗口并按预定路线走一遍，不需要人点
.\bin\Debug\game.exe --scene-smoke
$LASTEXITCODE
```

正常启动会打开 **1920×1080** 的可缩放窗口。界面仍按 960×600 设计空间布局，`SHOW_ALL` 等比放大并保留 16:10 比例，因此四张角色卡、地图和战斗 HUD 的相对位置不变；窗口变小时也保持同一逻辑布局，不会裁掉角色。

`--scene-smoke` 成功时退出码 0，日志含获胜后领牌与回地图、退出恢复战前校验值、同角色重开换种子、战败结算四条。它覆盖场景接线与主要出口，不是真机或整章人工验收的替代品。

LAN 自动冒烟在已经构建的 `tests.exe` 上跑，不需要打开游戏窗口：

```powershell
.\tests\run_lan_smoke.ps1 -Configuration Debug  -Scenario Handshake
.\tests\run_lan_smoke.ps1 -Configuration Debug  -Scenario Battle
.\tests\run_lan_smoke.ps1 -Configuration Debug  -Scenario Disconnect
.\tests\run_lan_smoke.ps1 -Configuration Release -Scenario Handshake
.\tests\run_lan_smoke.ps1 -Configuration Release -Scenario Battle
.\tests\run_lan_smoke.ps1 -Configuration Release -Scenario Disconnect
```

脚本在本机起主客两个进程走回环地址，三场景 × 两配置都应退出 0。真实双机仍要在同一局域网的同一版本 `game.exe` 上走一遍。

逐场景按键、联机大厅填法和战斗操作见 [game/README.md](game/README.md)；测试组织、断言和冒烟脚本见 [tests/README.md](tests/README.md)；工程配置见 [proj.win32/README.md](proj.win32/README.md)。

## 四、读代码先看哪里

| 位置 | 入口 | 作用 |
|---|---|---|
| `core/src/World.cpp` | `World::Create` / `Step` / `PreviewDamage` / `PreviewSupport` / `CardFaceDamage` / `Save` / `Load` | 战斗唯一写入口；预览与结算共用同一套规则 |
| `core/src/Adventure.cpp` | `Adventure::Create` / `EnterNode` / `MakeBattleConfig` / `ApplyBattleResult` / `ChooseReward` / `Save` / `Load` | 单机一章：地图、随机流、三选一、跨战斗继承 |
| `core/src/Content.cpp` | `kCards`、`kCharacters`、`kRelics`、`kEnemies` 等 | 内容表是数据来源，改数值先改 `docs/03–07` |
| `game/Classes/ChapterFlow.cpp` | `CreateChapter(characterId, seed)` | 唯一持有 `core::Adventure` 的控制器，串地图、战斗、奖励、结算 |
| `game/Classes/BattleView.cpp` | `CreateChapterBattle` / `CreateBattleView` | 战斗呈现、输入、事件动画和日志；不自算规则 |
| `game/Classes/Scenes.cpp` | `CreateMainMenu`、`VerifySceneRoutes` | 主菜单路由与 `--scene-smoke` 驱动 |
| `net/LanSession.cpp`、`net/BattleSession.cpp` | `LanSession`、`BattleSession` | 握手/准备、主机权威结算、快照下发、拒绝与断线 |
| `tests/main.cpp` | `cases[]` | 120 条用例清单；按名字即可找对应测试文件 |

规格的权威来源是 `docs/01`（接口）和 `docs/02`（规则）；`core/include/core/` 是公共头，`Adventure` 与 `World` 都已实现，不再是空桩。修改签名、字段或错误码必须先改契约再改实现和用例。

## 五、代码红线

1. `core/` 不出现 `#include "cocos2d.h"`；规则必须能脱离引擎、无窗口运行。
2. 战斗状态只用定长整数 / POD 槽位，不用 `std::string`、`std::vector`、指针或浮点；跨进程不 `memcpy` 整结构体。
3. 派生值（含遗物加成）现算，不存成第二份真相。
4. 战斗状态只能经 `World::Create` / `Step` / `Load` 修改；表现层只读状态、发命令。
5. 伤害用整数；战斗随机只走 `RunState.rngState` / `World` 的单一随机流，不用 `rand()` 或时钟种子。相同种子和命令序列必须复现。
6. 卡面显示、预览和实际结算调用同一套计算函数，不在界面里另算一份伤害。
7. 新规则必须有用例；失败断言要能打印文件、行号、表达式。
8. 卡牌和遗物数值、名字进内容表，不散落成按 ID 写死的分支。
9. 改接口先同步 `docs/01`；改规则先同步 `docs/02`，再写用例和实现。
10. 不直接修改 `third_party/` 的引擎文件；需要包装就放在 `game/Classes/`。

## 六、文档与协作

- `main` 只经 PR 进入；功能分支由 B、C 互审，文档与测试收尾由 A 维护并开 PR。审阅人只写问题，不直接改对方分支。
- 提交前缀：`feat` / `fix` / `docs` / `test` / `chore`。AI 参与内容要能追到 `ai-logs/`，索引见 [ai-logs/README.md](ai-logs/README.md)。
- 文档入口：
  - [docs/01_接口约定.md](docs/01_接口约定.md)：类型、字段、签名、错误码、容量、随机、协议和 DoD。
  - [docs/02_设计定稿_规则与实现方案.md](docs/02_设计定稿_规则与实现方案.md)：回合五阶段、伤害八步、状态、角色、遗物、敌人、地图和操作规格。
  - [docs/README.md](docs/README.md)：五张内容表的读法、口径及两张已核对的架构/调用关系图。
  - [third_party/README.md](third_party/README.md)：引擎获取、校验、Debug/Release 编译及许可证。

## 七、对照课程要求

| 要求（选题三） | 落点 |
|---|---|
| ≥2 角色，各自牌组与专属机制 | 4 个角色（战士 / 法师 / 修女 / 守卫），每人 8 张牌 + 自身加成；单机选 1 个，局域网当前为战士 + 法师 |
| 抽牌 / 手牌 / 弃牌 / 洗牌 + 能量 | `World::Step` 内的牌堆操作 + `Event::CardMoved` 等事件 |
| 效果结算：优先级、清除时机、中毒叠层衰减、是否穿盾 | `docs/02` 定稿，`Step` 实现，`tests/` 逐条断言 |
| ≥3 遗物，覆盖战斗开始 / 出牌 / 回合结束 | 4 件遗物（1 件初始 + 3 件宝箱），时机见 `docs/02` §2.7 |
| ≥2 普通敌人 + 1 首领，意图可见，≥1 随状态改变 | 内容表 + `Event::IntentChanged` + 战斗界面意图显示 |
| 单机 ≥1 章：分支、战后选牌、首领 | 1 人一章 8 节点、3 个宝箱、战后三选一、首领和结算页（`Adventure` + `ChapterFlow`） |
| 局域网 2 人：创建 / 加入 / 准备 / 打完一场 | `net/` + `LanScenes`：主机权威，每步下发完整快照，协议和回环冒烟有自动验证 |
