# PDFinal

> 程序设计范式 · 期末项目 ｜ 卡牌构筑 ｜ 单机冒险 + 双人局域网共斗
>
> **当前状态（2026-12-26，v0.2-beta 后手动测试反馈修复分支，基于 `main` `65bb88c`）**：v0.2 的规则层 K1、正式内容与 13 节点单机地图 K2/K3（PR #32）、单机奖励跳过 S1、战斗/牌堆界面 U1–U3 与七节点联机 L1–L2（PR #31）、C 的 G1/G2 正式美术（PR #34）、战斗提示自身收益修复（PR #35）与 v0.2-beta 发布收口（PR #36）都已合入。本修复分支两配置自动测试为 `133 run / 20204 checks / 0 failed`，场景冒烟与七场景×两配置 LAN 14/14 通过；两台实体电脑、单机两条路线 GUI 人工验收尚未完成。
>
> **正式美术已合入，交付仍未收口**：PR #34 带来 G1/G2 的敌人与职业立绘、地图节点及战斗/奖励界面资源；`game/Resources/art` 现有 40 张 PNG（旧 11 张 + 新增 29 张），并新增 ZCOOL 小薇修订字体及 OFL 许可、修改说明。B 的 V5 评审建议通过，其指出的攻击牌自身护盾/治疗提示遗漏已由 PR #35 修复并补场景冒烟；但两台实体电脑 Q2、单机两条路线 GUI 通关 Q3 与最终发布仍未完成，因此这里不宣告 v0.2 发布完成。

**一句话**：每个玩家带一套卡组，共享玩家阶段，一边出牌一边看敌人下一招。单机由 1 人走完 D1 的一章 13 节点、两次分叉；联机由两台机器各控 1 人，可选单场共斗或同房间七节点冒险。

---

## 一、玩什么，怎么走

### 单机冒险

`主菜单 → 选角 → 地图 → 战斗 / 宝箱 / 营火 → 选牌或跳过 → 地图 → … → 结算`

- 主菜单选「单机冒险」。选角页有战士、法师、修女、守卫四个角色，默认战士、种子 `1`；种子可以留默认或输入。
- **已合入的 core 规则**：`Adventure` 从 `ChapterDef` 读取 D1 的唯一一张 13 节点蓝图，两次分叉、任何路线经过 9 个节点；节点含战斗、群敌、小 BOSS、宝箱和营火。血量、牌组、遗物与随机状态跨节点继承，战斗结束不自动回血。
- **奖励**：普通战斗/群敌/小 BOSS 胜利后，从自己的职业卡池三选一或跳过；牌组满 40 张自动跳过且不消耗随机数。宝箱从尚未拥有的宝箱来源遗物三选一或跳过；遗物不进其他来源。营火只回复 `max(1, floor(maxHp/7))`（当前 70→10），不选牌、不删牌；单机有带火焰动画与回血数值的营火过场，单机没有倒下返场。单机由 0 血直接失败。
- **战前退出**：战斗中未分胜负时，点「返回地图」或清空选牌后按 `G / Esc`，`ChapterFlow` 会恢复进入节点前的冒险快照。已经分出胜负的战斗不能这样退出。
- 战斗界面由单机与联机共用 `BattleView`：支持 1～3 个敌人、鼠标或键盘选目标、`Q` 查看自己的抽牌堆、`E` 查看弃牌堆、`L` 查看日志；牌堆窗口中 `W/S` 或点击选牌可看费用、目标、完整效果与当前生命/能量提示，`A/D` 翻页。日志会写明开场护盾来源、每次伤害的破盾/掉血与余盾。治疗牌只在目标生命严格低于 50% 时生效；手牌摘要、提示栏和牌堆详情都会显示“半血以下”门槛以及当前是否生效。联机退出有二次确认。
- 结算页显示胜负、累计回合与剩余生命；可回主菜单，或同角色换下一个种子重开。

> **当前单机地图**：`MapScene` 按节点 `layer` 排成九列、两次分叉，顶部按已完成节点显示 `/9`。每个节点显示类型、敌人名或群敌数量，以及当前位置 / 已完成 / 可进入 / 不可达状态；营火节点有专用标题。`W/A`、`S/D` 在可达节点间移动，点击或 `F/Enter` 进入，`G/Esc` 回主菜单；待领奖励或章节结束时不能推进。

### 局域网共斗

`主菜单 → 局域网 → 创建单场房间 / 创建七站冒险房间 / 加入房间并准备 → 战斗（单场或七站）→ 结算`

- 大厅固定 **主机 · 战士，客机 · 法师**。双方共用大厅初始牌组与初始遗物（当前 `main` 的初始遗物为常驻加伤那件）；角色选择和更多初始内容仍归 B/C 后续范围。
- **单场共斗**：主机点「创建单场房间」，客机点「加入房间并准备」，完成握手后直接进入一场战斗；没有奖励、地图和继承（保留的 v0.1 入口）。
- **七站冒险（代码里仍称七节点）**：主机点「创建七站冒险房间」，客机点「加入房间并准备」。大厅直接写明“七站冒险 = 7 个节点：5 场战斗 + 宝箱 + 营火”。同一条 TCP 连接走同一房间的 C0–C6：C0→C1→C3→C4→C6 为五场战斗，C2 宝箱，C5 营火，终战后进入团队结算。
  - 每名玩家独立选择或跳过自己的奖励；宝箱允许两人拿同一种遗物，但每人不能重复拥有。双方都完成后才进入准备；两端各自确认准备，主机收齐才推进下一节点。
  - 团队胜利后，上一场倒下的玩家在准备时以 `max(1, floor(maxHp/7))` 返场；进入营火再回复一次（先返场 10 再到 20），其他存活者战后不自动回血。复活只复制联机规则，单机不适用。
  - 任意战斗、选奖、准备阶段均有退出确认；主动退出或被动断线直接结束整轮，不重连、不单独续玩。最终首领胜利后正常收场，不提示“对方断开”。
- 主机权威：主机跑 `World::Step`、维护奖励与准备状态并下发快照/事件；客机只发请求、加载快照并播放动画。开战、阶段切换和请求防重见 [docs/01](docs/01_接口约定.md) §13 与 [net/README.md](net/README.md)。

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
| 联机层 | `net/` | 传：消息帧、消息字段、单场/章节主机权威会话 | core + Winsock |
| 测试 | `tests/` | 验：规则、冒险、协议、LAN 本机双进程 | core + net |

依赖只能单向：`game → core`、`game → net`、`net → core`、`tests → core/net`。`core/` 不依赖引擎或画面；`tests.exe` 不加载 `game.exe` 或 cocos2d。

| 目录 | 内容 | 当前状态（`main` `dbddfdc`） |
|---|---|---|
| `core/` | 规则层静态库：`include/core/` 公共头 + `src/` 实现 | 已实现：战斗、牌堆、K2 正式内容（36 卡 / 6 遗物 / 7 敌）、K1 通用章节/群敌/营火/跳过、v5 快照 |
| `game/` | cocos2d-x 表现层：`Classes/` + `Resources/` | 已实现：单机章控、13 节点地图 UI、练习、Shared `BattleView`（多敌/牌堆/退出确认）、LAN 大厅与阶段 HUD；G1/G2 正式美术已随 PR #34 合入，`Resources/art` 共 40 张 PNG，PR #35 已补全攻击牌自身护盾/治疗提示 |
| `net/` | 协议帧 / 字段、LAN 会话、单场与七节点会话 | 已实现：2 人主机权威、单场与七节点、选奖/跳过/准备、终局/断线 |
| `tests/` | 控制台测试程序 + `run_lan_smoke.ps1` | 15 个 `test_*.cpp`；本分支两配置 `133 run / 20204 checks / 0 failed` |
| `proj.win32/` | VS 解决方案和 4 个工程 | `core`、`net`、`tests`、`game` 都在 `PDFinal.sln` 中 |
| `docs/` | 接口契约、规则定稿、内容表、架构图、D1 冻结 | 已按 K2/K3 内容与 G1/G2 美术合入后的自动计数收口；Q2/Q3 人工验收另记 |
| `ai-logs/` | 人机协作与落地改动的可追溯记录 | 56 篇日志 + 索引 |
| `third_party/` | 引擎获取、许可证说明 | 引擎本体不入 git |

架构与调用关系见 [docs/README.md](docs/README.md)；改代码前先读 [docs/01_接口约定.md](docs/01_接口约定.md) 和 [docs/02_设计定稿_规则与实现方案.md](docs/02_设计定稿_规则与实现方案.md)。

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
msbuild .\proj.win32\tests.vcxproj /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
```

产物在 `bin\Debug\` 或 `bin\Release\`：`core.lib`、`net.lib`、`tests.exe`、`game.exe` 及运行所需的 DLL、`Resources/`。

### 4. 跑自动测试

```powershell
.\bin\Debug\tests.exe
$LASTEXITCODE
.\bin\Release\tests.exe
$LASTEXITCODE
```

当前两配置的期望输出都是 `133 run, 0 placeholders, 20204 checks, 0 failed checks`，退出码 0。`tests.exe --protocol` 只跑协议组，无参数跑全量；测试不依赖引擎。最终数字以 [tests/README.md](tests/README.md) 与最后回归记录为准。

### 5. 启动游戏、场景冒烟和 LAN 冒烟

```powershell
# 正常启动；用鼠标或 W/A/S/D + F/Enter 操作
.\bin\Debug\game.exe

# 自动路由冒烟：会开窗口并按预定路线走一遍，不需要人点
.\bin\Debug\game.exe --scene-smoke
$LASTEXITCODE
```

正常启动会打开 **1920×1080** 的可缩放窗口。界面仍按 960×600 设计空间布局，`SHOW_ALL` 等比放大并保留 16:10 比例，因此角色卡、地图和战斗 HUD 的相对位置不变；窗口变小时也保持同一逻辑布局，不会裁掉角色。

`--scene-smoke` 成功时退出码 0。Debug 日志应含 `battle-ui smoke: OK`、`scene-smoke initial relics, treasure popup and LAN HUD OK`、`scene-smoke victory reward and map OK`、`scene-smoke restored chapter checksum=...`、`scene-smoke restart hero=0 seed=1 -> 2`、`scene-smoke defeat result and menu OK`；Release 仅打印引擎 Ready 信息但退出码 0。PR #34 起场景冒烟还检查 36 张卡、6 件遗物、4 个职业和 8 张敌人图的加载；PR #35 起还核对破阵斩、寒星、晨曦、反攻、盾击的自身护盾/治疗提示及半血、击杀最后敌人、能量不足等边界；本反馈修复起加入“治疗未低于半血时明确提示不生效”的提示断言和营火过场的资源/回调检查；它不是真机或整章人工验收的替代品。

LAN 自动冒烟在已构建的 `tests.exe` 上跑，不需要打开游戏窗口：

```powershell
foreach ($cfg in 'Debug','Release') {
    foreach ($case in 'Handshake','Battle','Disconnect','Chapter','ChapterLoss','RewardDrop','ReadyDrop') {
        .\tests\run_lan_smoke.ps1 -Configuration $cfg -Scenario $case
    }
}
```

脚本在本机回环起主客两个 `tests.exe` 进程；`Chapter` 对同房间 17 个阶段的节点、快照、生命和累计回合逐行比较。两配置共 14 组都应退出 0；真实双机仍要在同一局域网的同一版本 `game.exe` 上走一遍。这些是自动回归，**两台实体机尚未验收**。

逐场景按键、联机大厅填法和战斗操作见 [game/README.md](game/README.md)；测试组织、断言和冒烟脚本见 [tests/README.md](tests/README.md)；工程配置见 [proj.win32/README.md](proj.win32/README.md)。

## 四、读代码先看哪里

| 位置 | 入口 | 作用 |
|---|---|---|
| `core/src/World.cpp` | `World::Create` / `Step` / `PreviewDamage` / `PreviewSupport` / `CardFaceDamage` / `Save` / `Load` | 战斗唯一写入口；预览与结算共用同一套规则 |
| `core/src/Adventure.cpp` | `Adventure::Create` / `EnterNode` / `MakeBattleConfig` / `ApplyBattleResult` / `ChooseReward` / `SkipReward` / `Save` / `Load` | 单机一章：D1 章节图、群敌、营火/1/7、奖励与跳过、跨战斗继承；K1 蓝图见文件顶部 `kChapters` |
| `core/src/Content.cpp` | `kCards`、`kCharacters`、`kRelics`、`kEnemies` 等 | 内容表是数据来源；K2 已合入 36 张卡牌、6 件遗物、7 个敌人，改数值要同步 `docs/03–07` 与实现/校验 |
| `game/Classes/ChapterFlow.cpp` | `CreateChapter(characterId, seed)` | 持有 `core::Adventure`，串地图、战斗、奖励、结算 |
| `game/Classes/BattleView.cpp` | `CreateChapterBattle` / `CreateBattleView` | 单机与联机的共用战斗界面：多敌席位、选目标、牌堆查看、退出确认、事件动画和日志；不自算规则 |
| `game/Classes/LanStageHud.cpp` | `CreateLanStageScene` / `CreateLanStageHud` | 七节点阶段过场、奖励/跳过/准备、双方生命和下一站提示 |
| `game/Classes/LanScenes.cpp` | `CreateLanLobby` | 联机大厅、单场/七节点建房与加入、握手等待 |
| `net/LanChapter.cpp`、`net/BattleSession.cpp` | `LanChapter`、`DealChapterRewards`、`BattleSession` | 章节状态机、双人 0→1 抽奖、阶段同步、`ChapterRequest` 序号防重和断线收口 |
| `tests/main.cpp` | `cases[]` | 133 条用例清单；按名字即可找对应测试文件 |

规格的权威来源是 `docs/01`（接口）和 `docs/02`（规则）；v0.2 的目标规则和分工以 [docs/08](docs/08_D1_范围与美术口径冻结.md) 的冻结口径为准。`docs/02` 保留的 v0.1 段落已标明为历史；`docs/03–07` 已按 K2/K3 同步，当前内容以这些表和 `08` 的冻结范围为准。

## 五、代码红线

1. `core/` 不出现 `#include "cocos2d.h"`；规则必须能脱离引擎、无窗口运行。
2. 战斗状态只用定长整数 / POD 槽位，不用 `std::string`、`std::vector`、指针或浮点；跨进程不 `memcpy` 整结构体。
3. 派生值（含遗物加成）现算，不存成第二份真相。
4. 战斗状态只能经 `World::Create` / `Step` / `Load` 修改；表现层只读状态、发命令。
5. 伤害用整数；战斗随机只走 `RunState.rngState` / `World` 的单一随机流，不用 `rand()` 或时钟种子。相同种子和命令序列必须复现。
6. 卡面显示、预览和实际结算调用同一套计算函数，不在界面里另算一份伤害。
7. 新规则必须有用例；失败断言要能打印文件、行号、表达式。
8. 卡牌和遗物数值、名字进内容表，不散落成按 ID 写死的分支。
9. 改接口先同步 `docs/01`；改规则先同步 `docs/02`，再写用例和实现；目标范围以 `docs/08` 的冻结口径为准。
10. 不直接修改 `third_party/` 的引擎文件；需要包装就放在 `game/Classes/`。

## 六、文档与协作

- `main` 只经 PR 进入；功能分支由 B、C 互审，文档与测试收尾由 A 维护并开 PR。审阅人只写问题，不直接改对方分支。
- 提交前缀：`feat` / `fix` / `docs` / `test` / `chore`。AI 参与内容要能追到 `ai-logs/`，索引见 [ai-logs/README.md](ai-logs/README.md)。
- 文档入口：
  - [docs/01_接口约定.md](docs/01_接口约定.md)：类型、字段、签名、错误码、容量、随机、协议和 DoD。
  - [docs/02_设计定稿_规则与实现方案.md](docs/02_设计定稿_规则与实现方案.md)：回合五阶段、伤害八步、状态、角色、遗物、敌人、地图和操作规格（含已标明为历史的 v0.1 段落）。
  - [docs/08_D1_范围与美术口径冻结.md](docs/08_D1_范围与美术口径冻结.md)：v0.2 目标范围、7/13 节点地图、群敌/营火/联机奖励/准备和美术冻结口径。
  - [docs/README.md](docs/README.md)：内容表口径、当前合并状态及架构/调用关系图。
  - [third_party/README.md](third_party/README.md)：引擎获取、校验、Debug/Release 编译及许可证。

## 七、对照课程要求

| 要求（选题三） | 落点 |
|---|---|
| ≥2 角色，各自牌组与专属机制 | 4 个角色（战士 / 法师 / 修女 / 守卫），每人 9 张职业牌池（8 张基础 + 1 张仅奖励牌）、初始牌组 10 张；单机选 1 个，局域网当前固定为战士 + 法师 |
| 抽牌 / 手牌 / 弃牌 / 洗牌 + 能量 | `World::Step` 内的牌堆操作 + `Event::CardMoved` 等事件 |
| 效果结算：优先级、清除时机、中毒叠层衰减、是否穿盾 | `docs/02` 定稿，`Step` 实现，`tests/` 逐条断言 |
| ≥3 遗物，覆盖战斗开始 / 出牌 / 回合结束 | 6 件遗物（1 件初始 + 5 件宝箱）；战斗开始有铁誓、出牌时有连击、回合结束有余烬 / 旧炉芯 / 荆棘环；G1/G2 正式美术已随 PR #34 合入 |
| ≥2 普通敌人 + 1 首领，意图可见，≥1 随状态改变 | 7 个敌人（山贼、重甲兵、术士、虚弱术士、甲虫、小 BOSS、首领）；小 BOSS 与首领有按血量切换的两阶段意图，内容表 + `Event::IntentChanged` + 战斗界面意图显示 |
| 单机 ≥1 章：分支、战后选牌、首领 | 13 节点、两次分叉、群敌、营火、宝箱和 13 节点地图 UI 已合入；四职业 × 四路线规则层通关与两配置自动回归通过；单机两条路线 GUI 人工通关仍待 Q3 |
| 局域网 2 人：创建 / 加入 / 准备 / 打完一场 | `net/` + `LanScenes` + `BattleView`：单场入口保留；另已实现同房间七节点、独立选奖/跳过、营火、准备、终局与断线，并有两配置 14 组回环 LAN 自动化（两台实体机仍待验收） |
