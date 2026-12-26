# game —— 表现层

cocos2d-x 3.17.2 的场景与界面。表现层只做两件事：**把输入翻成 `core::Command`**、**把状态与事件画出来**；不另写伤害、护盾、能量或奖励规则。

> 当前修复分支基于 v0.2-beta（`main` `65bb88c`），已包含 C 的 U1–U3 战斗界面、L1–L2 七节点联机、G1/G2 正式美术（PR #34）、战斗提示自身收益修复（PR #35）与 B 的 K2/K3 正式内容及 13 节点单机地图；本分支加入营火过场、牌堆详情查看、治疗门槛反馈和更清楚的联机大厅文案。`game/Resources/art` 仍为 40 张 PNG。

## 目录与职责

```text
game/
├─ Classes/      C++ 源码（启动、场景、输入、控制器、战斗呈现）
└─ Resources/    art/ 40 张 PNG；fonts/ 两套中文字体及 OFL 许可、修改说明
```

| 文件 | 职责 |
|---|---|
| `MainWin32.cpp`、`AppDelegate.cpp` | Win32 入口、cocos2d 启动、1920×1080 可缩放窗口、加载 `Resources` |
| `Scenes.cpp/.h` | 主菜单、页面路由、`--scene-smoke` 自动走场景 |
| `CharacterSelectScene.cpp` | 单机选角与种子编辑 |
| `MapScene.cpp`、`ResultScene.cpp`、`RelicBar.cpp` | 单机冒险地图、冒险结算、战斗遗物条；`MapScene` 按 13 个节点的 `layer` 排成九列并显示两次分叉 |
| `ChapterFlow.cpp/.h` | 单机章节控制器：唯一持有 `core::Adventure`，串起地图/战斗/奖励/营火过场/结算 |
| `BattleView.cpp/.h`、`BattleLog.cpp` | 单机与联机共用战斗呈现：多敌席位、目标选择、伤害预览与自身护盾/治疗提示、Q/E 牌堆构成与 W/S 选牌看详情、开场护盾/余盾日志、退出确认、事件动画 |
| `CardText.h` | 奖励卡面、手牌摘要和牌堆详情共用的卡牌效果文案；“低于半血”门槛只有这一处措辞 |
| `RewardPopup.cpp` | 单机战后选牌 / 宝箱选遗物 / 跳过奖励的模态弹窗；共用 `DrawRewardDetails` 与 `CardText.h` |
| `LanScenes.cpp` | 联机大厅、单场/七站建房与加入、后台握手等待；大厅直接标注“七站 = 7 节点（5 战斗 + 宝箱 + 营火）” |
| `LanStageHud.cpp/.h` | 七节点阶段过场：选奖/跳过/准备、双方生命、下一站提示、退出确认及到战斗场景的会话交接 |
| `DemoArt.h` | 从 `Resources/art/` 取资源、统一卡牌选图、绘面板与配色 |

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
.\bin\Debug\game.exe --scene-smoke
$LASTEXITCODE    # 0 = 通过
```

当前 Debug 日志包含 `battle-ui smoke: OK`、`scene-smoke initial relics, treasure popup and LAN HUD OK`、`scene-smoke victory reward and map OK`、`scene-smoke restored chapter checksum=...`、`scene-smoke restart hero=0 seed=1 -> 2`、`scene-smoke defeat result and menu OK`；Release 仅输出引擎 Ready 信息但同样退出 0。PR #34 起场景冒烟还检查 36 张卡、6 件遗物、4 个职业和 8 张敌人图的加载。PR #35 起还会读取实际 `Hint()` 文本，核对破阵斩、寒星、晨曦、反攻、盾击的自身护盾/治疗提示，以及普通攻击、恰好半血、击杀最后一个敌人和能量不足等边界；本分支再加治疗未低半血时的“治疗不生效”提示断言和营火过场资源/回调检查。它实际走到战斗操作控件、初始大厅配置、宝箱弹窗、退出战前恢复、换种子重开和战败结算等路径，耗时约十余秒；不是两台真机人工验收的替代。中文字体是 [Noto Sans SC Regular](https://github.com/notofonts/noto-cjk/blob/main/Sans/SubsetOTF/SC/NotoSansSC-Regular.otf) 与 `zw-ZCOOLXiaoWei-Regular.ttf`（ZCOOL XiaoWei 的修订版）；许可与修改说明见 `Resources/fonts/OFL.txt`、`zw-OFL.txt`、`zw-Changes.txt`。

## 单机冒险：当前怎么玩

1. **主菜单**：`W / A / S / D` 移动高亮（W/A 上一个，S/D 下一个），`F / Enter` 确认；或直接点击「单机冒险」/「局域网」/「退出」。
2. **选角**：默认战士、种子 `1`。`W/A` 上一个、`S/D` 下一个，或点击四张角色卡；`F / Enter` 开始冒险，`G / Esc` 回主菜单。`Tab` 编辑种子：只接受主键盘数字，`Backspace` 删除，`Enter` 保存，`Esc` 取消编辑；合法范围 `0–4294967295`，最多 10 位。页面只传参，不创建冒险、不自行生成随机数。
3. **地图**：`MapScene` 读取 D1 的 13 节点 `RunState`，按 `layer` 排成九列、两次分叉；顶部按已完成节点数显示「进度 n/9」。每个节点框显示 S00–S12 编号、节点类型（战斗 / 群敌×N / 宝箱 / 营火 / 首领）与敌人名或说明，并标出当前位置 / 已完成 / 可进入 / 不可达；已走路线与当前可走进边分别着色。`W/A` 上一处、`S/D` 下一处（只在可达节点间切换），也可点击节点，`F / Enter` 进入，`G / Esc` 回主菜单；待领奖励、战斗未完成、章节结束或非法章节状态都不能进下一节点。
4. **进入节点**：`ChapterFlow` 先保存此刻的冒险快照，再 `EnterNode`。战斗节点用地图当前的 `RunState` 生成 `BattleConfig`（1～3 个敌人）并用其 `rngState` 建 `World`；宝箱节点由 `Adventure` 生成遗物候选并弹出奖励窗；营火节点在 `EnterNode` 内回复 `max(1, floor(maxHp/7))` 并标记完成，随后以 280ms 淡入进入「营火休整」过场：火焰缩放呼吸、余烬上升，显示本次回复和当前生命，`F/Enter/Space` 或点击后再回地图。过场只做展示，不再次回血。
5. **战前退出**：战斗中未分胜负时，点「返回地图」或清空已选牌后按 `G / Esc`。控制器 `Load` 进入节点前的快照并重建地图，不会留下“当前节点未完成又回不去”的状态。已经分出胜负的章节战斗不能这样退出，必须走到结算回调。
6. **战斗**：点击手牌出牌；需要单一目标时再点敌人/友方。键盘用 `W/A` 或 `S/D` 在手牌和「结束回合」之间移动，`F/Enter` 选牌/确认；选牌后 `W/A/S/D` 在合法目标间切换。`G/Esc` 先取消选牌，无选中时走返回；`Q`/`E` 开关自己的抽牌堆/弃牌堆，`W/S` 或点击选牌查看右侧的完整效果，`A/D` 翻页，抽牌堆只显示同名合并后的构成、不展示顶序。`L` 开关战斗日志，日志打开时 `↑/↓` 滚动、`G/Esc` 或再次 `L` 关闭；日志写明开场护盾来源与合计，每条伤害都有“破盾 / 掉血 / 余盾”。界面显示 `6(+2)` 这类卡面值、总伤/破盾/掉血预览、攻击牌给自身的护盾/治疗提示、敌人意图、血条、盾、状态和遗物条；多敌战斗会给同种敌人加序号。治疗只对生命严格低于 50% 的目标生效：手牌摘要常显“半血以下回复 N”，选中前/选中后的提示会明确显示当前能否生效、不能生效时仍会消耗能量；牌堆详情也会再提示当前生命是否达到门槛。
7. **战后奖励**：普通战斗胜利且牌组未满（未到 40 张）时显示三张牌，三选一；宝箱节点显示三件未拥有遗物，三选一。奖励窗是模态的：`A/D`（也接受 `W/S`、左右箭头）移动，`F/Enter` 或点击确认；`X` 或点击底部「跳过奖励」是正式跳过，不加牌/遗物且不改变随机数。不能用 `Esc` 退出奖励窗；选择或跳过后才回地图。满牌组时 core 自动跳过、不弹三选一。
8. **结算**：普通战斗胜后回地图继续；任一战斗战败或击败首领后进入「冒险结算」，显示胜利/失败、累计回合、剩余生命。默认高亮「再来一局」（同角色、种子 `+1`，`4294967295` 回到 `1`）；`W/A/S/D` 或鼠标切换，`F/Enter` 确认，`R` 直接回主菜单。单机没有倒下返场。

完整数据流是：

```text
选角填 seed
  → Adventure::Create(characterId, seed)       // K1：ChapterDef 13 节点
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
2. 主机填端口 `37777`（或 `1–65535`）。大厅写明“七站冒险 = 7 个节点：5 场战斗 + 宝箱 + 营火”。要打单场点「创建单场房间」，要打七站冒险点「创建七站冒险房间」。客机填主机的局域网 IPv4 与同一端口，点「加入房间并准备」；同机双开时用 `127.0.0.1`。
3. 大厅固定显示「主机 · 战士　客机 · 法师」。双方使用 `net::MakeLanBattle()` 的同一套大厅初始牌组与初始遗物（当前为 1 件常驻加伤遗物），没有自选初始遗物；七节点中的额外遗物来自 C2 宝箱。
4. **单场模式**：握手后 `BattleSession` 直接进入一场战斗；结算后仅有「联机结算」结果页，没有地图、奖励和继承。这是保留的旧入口。
5. **七节点模式**：握手首包为 `ChapterSync revision=0`，同一条连接按 C0→C6 推进。主机的 `LanChapter` 负责阶段与奖励；客机的 `Chapter()` 是只含公共进度和自身待选候选的快照视图。
6. **图形战斗（单场与七节点共用 `BattleView`）**：两方各占一个友方席位，敌人 1～3 个；支持鼠标点击与键盘选目标，显示意图与目标、玩家倒下状态、多敌名称序号，并且只看自己的抽牌堆/弃牌堆构成（`Q/E`）。`L` 日志、`G/Esc` 退出确认等规则与单机同表；区别是联机退出会二次确认并断开整轮，且界面显示「退出房间」。两方操作都来自主机快照/事件，界面不算伤害。
7. **七节点阶段（`LanStageHud`/`StageScene`）**：
   - 战斗胜利后，C0/C1/C3/C4 发职业牌三选一，C2 发宝箱遗物三选一；C5 营火只回血、不抽奖，C6 最终首领无奖励直接结算。每名玩家独立「1/2/3 选择」「S 跳过」，两端各自看到自己的候选；等待另一方时只显示“等待队友/等待主机确认”。牌组满 40 张自动跳过且不耗随机数。
   - 双方都完成选择后进入准备页：显示双方生命、下一站和当前准备状态；`Enter` 或按钮“进入下一关”由各自确认，两边都向主机发 Ready 才推进。营火结算是进入 C5 时由主机回复 1/7 并随后进入准备页。
   - 团队胜利后，上一位倒下的玩家在准备时回复到 `max(1, floor(maxHp/7))`；当前 70 血角色先返场 10，若紧接着进入 C5 营火再回到 20。普通战后存活者不回血。
   - 退出：`G/Esc` 或「退出房间」打开二次确认，`Enter/F` 确认退出、`Esc/G` 取消；确认后本机回主菜单并断开，队友读到断线提示后也回主菜单。终局页直接「返回菜单」。HUD 数据异常会回主菜单并显示原因，不继续本地推进。
8. **主机权威**：主机用 `World::Step` 结算并以 `Response` 推送“请求号 + 完整快照 + 事件”；客机先 `Load` 成功快照再播事件，不自己结算。章节阶段用 `ChapterSync` 下发，选奖/跳过/准备用带整章递增 `serial` 的 `ChapterRequest` 发送；重复、过期、跳号或当前阶段不允许的章节请求被主机忽略，不消耗下一节点的机会。战斗请求号与章节 `serial` 各自计数，`ChapterSync.revision` 每次发布 +1。

单机与联机共享 `BattleView` 的战斗呈现，但状态来源不同：单机章节由 `ChapterFlow` 持有 `core::Adventure`；联机由主机 `BattleSession::room_`（`net::LanChapter`）持有权威状态，客机只读 `view_`。联机有地图式七节点进度，单机有冒险地图与宝箱/营火但不走联机的 `LanChapter`。

## 硬规矩

- **不算伤害、不改状态**：屏幕上的数值来自 `State()` 的只读字段、`PreviewDamage` / `PreviewSupport` / `CardFaceDamage`，或 `Step` 返回的事件；界面不复制规则。
- **预览只调 `const` 接口**：卡面 `6(+2)`、总伤、破盾、掉血和支援预览都调用 core 的同一套计算，不在 UI 里乘倍率。
- **不缓存规则数据**：血量、护盾、手牌、能量每次渲染现读 `State()`。
- **动画与逻辑分离**：先入队事件，一条播完再播下一条；动画未结束不提交下一条命令。
- **单机章节状态只有一份**：只有 `ChapterFlow` 持有 `core::Adventure`；地图/奖励窗只是只读渲染 + 回调。**联机权威状态只在主机**：客机不另存可写章节或战斗状态。
- **联机客机不自行 `Step`**：只 `Load` 主机快照并播放随附事件；`ChapterRequest` 只表达玩家动作。
- **中文字体必须带**：缺字体会显示方块；两套中文字体的许可证分别随 `Resources/fonts/OFL.txt` 与 `zw-OFL.txt` 提交，修订版小薇体的修改说明见 `zw-Changes.txt`。当前 40 张 PNG 与两套字体是 PR #34 合入后的资源清单，新增或替换资源时同步许可与清单。

规则和操作契约见 [../docs/01_接口约定.md](../docs/01_接口约定.md)、[../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)；v0.2 目标口径见 [../docs/08_D1_范围与美术口径冻结.md](../docs/08_D1_范围与美术口径冻结.md)；各模块的改动依据可查 [../ai-logs/README.md](../ai-logs/README.md)。
