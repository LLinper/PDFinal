# tests —— 自动化测试与本机联机冒烟

不开游戏窗口，直接发命令、断言状态和事件。**一条规则至少一条用例；空断言算 placeholder，不算通过。**

## 怎么构建、怎么跑

`tests.exe` 只链 `core.lib`、`net.lib`、`Ws2_32.lib`，不需要引擎，也不需要先构建 `game`。在仓库根、Visual Studio 开发人员 PowerShell 中：

```powershell
msbuild .\proj.win32\tests.vcxproj /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
.\bin\Debug\tests.exe
$LASTEXITCODE

msbuild .\proj.win32\tests.vcxproj /t:Rebuild /p:Configuration=Release /p:Platform=Win32
.\bin\Release\tests.exe
$LASTEXITCODE
```

当前完整口径（Debug、Release 相同）：

```text
Tests: 133 run, 0 placeholders, 20204 checks, 0 failed checks
```

正常退出码为 0；失败时 runner 逐条打印 `FAIL 文件:行号 表达式`，退出码等于失败断言数。`0 placeholders` 是硬要求：某个用例没有执行任何 `CHECK` 时也会单独打印 `PLACEHOLDER 名字`。

常用的两种单元测试运行方式：无参数跑全量，或 `--protocol` 只跑名字以 `protocol.` 开头的协议用例。没有按单个用例名过滤的参数。完整构建和全部冒烟见 [根 README](../README.md)。

## runner 与组织

runner 只依赖标准库：`CHECK(condition)` 记录表达式、文件、行号并累加失败数；`RunTests` 逐条调用，最后输出 `run / placeholders / checks / failed` 并返回失败数。失败能定位到源码行，且没有额外的第三方测试框架许可证。

`tests/main.cpp` 的 `cases[]` 是总清单，测试函数按主题放在 15 个 `test_*.cpp` 中：

| 文件组 | 覆盖 |
|---|---|
| `test_turn.cpp`、`test_effects.cpp`、`test_poison.cpp`、`test_damage.cpp`、`test_deck.cpp` | 回合与阶段、出牌结算、伤害八步、预览与卡面、护盾/状态、抽牌与洗牌、遗物时机、新卡与两阶段敌人 |
| `test_snapshot.cpp`、`test_content.cpp` | 战斗快照往返/拒绝、内容表约束（36 卡 / 6 遗物 / 7 敌） |
| `test_adventure.cpp`、`test_chapter.cpp` | 冒险节点、战斗回写、选牌/跳过/宝箱、整章真打与胜利可达 |
| `test_reward.cpp` | 公开的卡牌/遗物候选生成、双人 0→1 RNG 顺序、满牌组跳过与失败原子性 |
| `test_protocol.cpp`、`test_protocol_messages.cpp`、`test_lan_session.cpp`、`test_lan_battle.cpp`、`test_lan_chapter.cpp` | 章节请求序号、跨阶段防重、帧编解码、握手/请求字段、本机会话与主客确定性 |

每个用例自行构造 `BattleConfig` 或 `Adventure::Create`，不依赖前一个用例的残留状态；只在开局摆状态，中途通过 `World::Step`、`Adventure` 的公开接口推进。

当前套件包含 DoD 第 6 / 7 / 9 条的补充用例：`Test_Turn_SoloVsDuoRules`（同剧本 1 人 / 2 人规则字段对照）、`Test_Turn_RoundStartClearsShield`（首轮保留开场盾、第 2 轮清盾且战斗开始遗物不重发）、`Test_Effect_DrawCard`（「磨刀」Step 级抽 2 张并核事件，与 `PreviewSupport.draw` 对上）以及 `Test_Enemy_ThreeBeetlesVsShield`（三只甲虫各 4 点：9 盾应破盾 1 后掉血 3，14 盾才完全吸收）。后者是对 v0.2-beta 手动测试反馈的回归，不改 `core/`、`net/` 数值或工程接口。

## 本机 LAN 冒烟

`run_lan_smoke.ps1` 不是单游戏窗口的手动操作：它在本机起主、客两个 `tests.exe` 进程走 `127.0.0.1` 临时端口，运行七种联机场景之一，并比较主客输出，**不需要开游戏窗口，也不是两台真机的替代**。

```powershell
foreach ($cfg in 'Debug','Release') {
    foreach ($case in 'Handshake','Battle','Disconnect','Chapter','ChapterLoss','RewardDrop','ReadyDrop') {
        .\tests\run_lan_smoke.ps1 -Configuration $cfg -Scenario $case
    }
}
```

- `Handshake`：建房/加入、准备后的两个快照不同，且都有合法回合与校验值。
- `Battle`：主客一起打完一场；主客每一步的序列化快照/事件轨迹逐行一致，最终都是胜利汇总。
- `Disconnect`：中途关闭客机会让主机确认为 `disconnected`。
- Chapter 对比七节点章节的 17 个阶段，ChapterLoss 检查团灭结算。
- RewardDrop 和 ReadyDrop 分别检查奖励与准备阶段断线。
- 任一场景不满足断言时脚本抛错并返回非 0；两个配置共 14 组都要通过，再用两窗口或两台真机走完整的界面操作。

## 写用例的硬规矩

- 一个主题一个文件；测试函数名 `Test_<主题>_<断言>`，在 `main.cpp` 声明并登记到 `cases[]`。
- 每个用例自带构造、可单独运行、不依赖其他用例；不需要环境变量、时钟、休眠或外网。
- 规则用例不包含 `net/` 头、不碰 `World` 私有状态；协议用例也不靠改 `World` 内部凑结果。
- 失败信息必须可定位：断言用 `CHECK`，开局摆状态用 `TestHelpers.h` 里现有的 `MakeConfig` / `CraftWorld` / `GiveHandCard` 等辅助，不用会吞错的路径。
- `tests/` 不出现 `cocos2d.h`，不能因缺引擎而构建失败。

接口见 [../docs/01_接口约定.md](../docs/01_接口约定.md)，规则见 [../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)。
