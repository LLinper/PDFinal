# game —— 表现层

cocos2d-x 3.17.2 的场景与界面。表现层只做两件事：**把输入翻成 `core::Command`**、**把状态与事件画出来**；不另写伤害、护盾、能量或奖励规则。

## 目录与职责

```text
game/
├─ Classes/      C++ 源码（启动、场景、输入、控制器、战斗呈现）
└─ Resources/    11 张美术 PNG、Noto Sans SC 字体及 OFL 许可证
```

| 文件 | 职责 |
|---|---|
| `MainWin32.cpp`、`AppDelegate.cpp` | Win32 入口、cocos2d 启动、1920×1080 可缩放窗口、加载 `Resources` |
| `Scenes.cpp/.h` | 主菜单、页面路由、`--scene-smoke` 自动走场景 |
| `CharacterSelectScene.cpp` | 单机选角与种子编辑 |
| `MapScene.cpp`、`ResultScene.cpp`、`RelicBar.cpp` | 冒险地图（含进度 x/6）、冒险结算、战斗遗物条 |
| `ChapterFlow.cpp/.h` | 单机章节控制器：唯一持有 `core::Adventure`，串起地图/战斗/奖励/结算 |
| `BattleView.cpp/.h`、`BattleLog.cpp` | 章节（及内部练习）战斗呈现：手牌、目标、预览、事件动画、日志 |
| `RewardPopup.cpp` | 战后选牌 / 宝箱选遗物的模态弹窗 |
| `LanScenes.cpp` | 联机大厅和联机战斗界面（使用 `net::BattleSession`） |
| `DemoArt.h` | 从 `Resources/art/` 取资源、绘面板与配色 |

`CreatePractice` 和它胜利后的练习结算仍保留在 `BattleView.cpp` 里，但主菜单没有直接入口；正常单机入口是「单机冒险」。

## 构建与启动

先准备引擎：把 cocos2d-x 3.17.2 完整包放到 `third_party/cocos2d-x-3.17.2`，按 [third_party/README.md](../third_party/README.md) 编出 Debug / Release 的 `libcocos2d`。**整个解决方案包含 `game`，必须在有引擎的机器上构建**；只有单独构建 `tests.vcxproj` 才不需要引擎。

从仓库根的 Visual Studio 开发人员 PowerShell：

```powershell
$env:COCOS2DX_ROOT = "$PWD\third_party\cocos2d-x-3.17.2"
msbuild .\proj.win32\PDFinal.sln /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
.\bin\Debug\game.exe
```

Release 把两处 `Debug` 改成 `Release`。`game.vcxproj` 会引用 `core`、`net`，构建后把当前配置的引擎 DLL 与整个 `game\Resources` 复制到 `bin\<Configuration>\`；因此可运行 `.\bin\Debug\game.exe`，也可在 VS 里把 `game` 设为启动项目。完整五步、测试和其他冒烟见 [根 README](../README.md)。

窗口初始客户区是 **1920×1080**，允许缩放。所有场景仍用同一套 960×600 设计坐标，由 `SHOW_ALL` 整体等比缩放：首屏四张角色卡完整显示，窗口尺寸变化时不会重新排列或裁切 HUD。

自动路由冒烟会打开窗口并按脚本切换页面，不需要人操作：

```powershell
$run = Start-Process .\bin\Debug\game.exe -ArgumentList '--scene-smoke' -Wait -PassThru
$run.ExitCode    # 0 = 通过
```

它实际走到获胜后领牌、宝箱、退出战前恢复、换种子重开、战败结算等路径；耗时约十余秒，正常游玩速度不会被改慢。中文字体是 [Noto Sans SC Regular](https://github.com/notofonts/noto-cjk/blob/main/Sans/SubsetOTF/SC/NotoSansSC-Regular.otf)，许可见 `Resources/fonts/OFL.txt`。

## 单机冒险：实际怎么玩

1. **主菜单**：`W / A / S / D` 移动高亮（W/A 上一个，S/D 下一个），`F / Enter` 确认；或直接点击「单机冒险」/「局域网」/「退出」。
2. **选角**：默认战士、种子 `1`。`W/A` 上一个、`S/D` 下一个，或点击四张角色卡；`F / Enter` 开始冒险，`G / Esc` 回主菜单。`Tab` 编辑种子：只接受主键盘数字，`Backspace` 删除，`Enter` 保存，`Esc` 取消编辑；合法范围 `0–4294967295`，最多 10 位。页面只传参，不创建冒险、不自行生成随机数。
3. **地图**：读取 `RunState` 画 3 层 8 节点，顶部显示「进度 n/6」、生命、牌组数和遗物数。青绿色表示完成、金框表示焦点；「当前」「可进入」「不可达」决定能否进入。`W/A` 上一处、`S/D` 下一处，也可点击节点；`F / Enter` 确认进入，`G / Esc` 退出回主菜单。待领奖励时不能进下一节点。
4. **进入节点**：`ChapterFlow` 先保存此刻的冒险快照，再 `EnterNode`；战斗节点用地图当前的 `RunState` 建 `BattleConfig` 并用其 `rngState` 建 `World`。宝箱节点不战斗，直接由 `Adventure` 生成遗物候选并弹出奖励窗。
5. **战前退出**：战斗中未分胜负时，点「返回地图」或清空已选牌后按 `G / Esc`。控制器 `Load` 进入节点前的快照并重建地图，所以不会留下“当前节点没有完成又回不去”的状态。已经分出胜负的章节战斗不能这样退出，必须走到结算回调。
6. **战斗**：点击手牌出牌；需要单一目标时再点敌人/友方。键盘用 `W/A` 或 `S/D` 在手牌和「结束回合」之间移动，`F/Enter` 选牌/确认，选牌后 `W/A/S/D` 切换合法目标。`G/Esc` 先取消选牌，无选中时走返回；`L` 开关战斗日志，日志打开时 `↑/↓` 滚动、`G/Esc` 或再次 `L` 关闭。画面上显示 `6(+2)` 这类卡面值、总伤/破盾/掉血预览、敌人意图、血条、盾、状态和遗物条。
7. **战后奖励**：普通战斗胜利且牌组未满（未到容量上限）时显示三张牌，三选一；进入宝箱节点显示三件遗物，三选一。奖励窗是模态的：`A/D`（也接受 `W/S`、左右箭头）移动，`F/Enter` 或点击确认；`X` 或点击底部「跳过奖励」是正式跳过，不加牌/遗物且不改变随机数。不能用 `Esc` 退出奖励窗；选择或跳过后才回到地图。已拥有遗物不会出现在宝箱候选里，新牌/遗物从下一场生效。
8. **结算**：普通战斗胜后回地图继续；任一战斗战败或击败首领后进入「冒险结算」，显示胜利/失败、累计回合、剩余生命。默认高亮「再来一局」（同角色、种子 `+1`，`4294967295` 回到 `1`）；`W/A/S/D` 或鼠标切换，`F/Enter` 确认，`R` 直接回主菜单。

完整数据流是：

```text
选角填 seed
  → Adventure::Create(characterId, seed)
  → MapScene 只读 RunState
  → ChapterFlow::Enter：Save(before) → EnterNode → MakeBattleConfig → World::Create
  → BattleView 提交 Command 并消费 Step 事件
  → ApplyBattleResult(最终 BattleState)
  → 普通胜利且牌组未满：ChooseReward 或 SkipReward → Map
  → 战败 / 首领胜利：CreateResultScene
  → 再来一局：同角色 NextSeed(seed)；回主菜单：清空本章
```

## 局域网共斗

1. 两台机器运行**同一版本**的 `game.exe`，都从主菜单点「局域网」进大厅。
2. 主机保留默认端口 `37777`（或填 `1–65535`）点「建房并准备」；客机填主机的局域网 IPv4 与相同端口，点「加入并准备」。同机双开时用 `127.0.0.1`。
3. 大厅固定显示「主机 · 战士　客机 · 法师」。双方各带自己的初始牌组和四件遗物，握手完成后自动进入同一场战斗。
4. 联机战斗是可点击按钮的独立界面（`LanBattleScene`）：点击自己的手牌选牌，需要目标时点击敌人/友方或「取消选牌」，再按「结束回合」。也支持 `W/A/S/D` 移动高亮、`F/Enter` 激活、`G/Esc` 取消/退出。界面上的伤害等数值都来自 `Step` 事件或主机快照。
5. 主机以权威 `World::Step` 推进并下发“序号 + 完整快照 + 事件”；客机先 `Load` 快照再播事件，不自己结算。分出胜负进入带「联机结算」标题的结束页；`socket` 断开时对方显示「对方已断开连接」，按任意确认键或按钮回主菜单。

联机与单机是两条不同的界面路径：单机章节用 `ChapterFlow` + `BattleView`，提供章节状态、遗物条和战斗日志；联机用 `LanScenes` + `net::BattleSession`，没有地图、奖励和跨战斗继承。

## 硬规矩

- **不算伤害、不改状态**：屏幕上的数值来自 `State()` 的只读字段、`PreviewDamage` / `PreviewSupport` / `CardFaceDamage`，或 `Step` 返回的事件；界面不复制规则。
- **预览只调 `const` 接口**：卡面 `6(+2)`、总伤、破盾、掉血和支援预览都调用 core 的同一套计算，不在 UI 里乘倍率。
- **不缓存规则数据**：血量、护盾、手牌、能量每次渲染现读 `State()`。
- **动画与逻辑分离**：先入队事件，一条播完再播下一条；动画未结束不提交下一条命令。
- **章节状态只有一份**：只有 `ChapterFlow` 持有 `core::Adventure`；B 线场景是只读渲染 + 回调；奖励窗只把下标回给控制器。
- **联机客机不自行 `Step`**：只 `Load` 主机快照并播放随附事件。
- **中文字体必须带**：缺字体会显示方块；许可证随 `Resources/fonts/OFL.txt` 提交。

规则和操作契约见 [../docs/01_接口约定.md](../docs/01_接口约定.md)、[../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)；各模块的改动依据可查 [../ai-logs/README.md](../ai-logs/README.md)。
