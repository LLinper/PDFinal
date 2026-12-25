# core —— 规则层

纯 C++17，**不依赖 cocos2d-x**，不读文件、不联网、不开线程、不打印。整个游戏的规则都在这一模块里。

## 目录

```text
core/
├─ include/core/   对外头文件（game / net / tests 只 include 这里）
│  ├─ Core.h       唯一入口，其它头文件都从这里转出去
│  ├─ Types.h      句柄、容量、枚举、错误码、快照版本
│  ├─ Content.h    效果 / 卡牌 / 遗物 / 角色 / 招式 / 敌人的表结构
│  ├─ Battle.h     战斗状态、命令、事件、快照、World
│  ├─ Run.h        地图、三选一、RunState、Adventure
│  └─ FixedArray.h 定长容器模板
└─ src/            实现（外部不可见）
```

`World` 负责单场战斗，`Adventure` 负责单机章节的地图推进、奖励/跳过选择、跨战斗继承和冒险快照。K1 之后单机蓝图由 `Adventure.cpp` 顶部的 `kChapters`（D1 一图 13 节点、两次分叉、群敌、营火）驱动；S1 后 `SkipReward` 是单机卡牌/遗物的正式跳过；联机七节点主机的 `LanChapter` 属于 `net/`，只调用 core 的 `World::Step`、`DrawTeamRewards` 和值结构，不把状态写回 `Adventure`。五个战斗内部模块的入口见 `src/BattleModules.h`。

## 只做三件事

- **算**：伤害、护盾、状态、治疗、抽牌、能量、回合推进、死亡与胜负、冒险节点与继承。
- **存**：两份可整块拷贝的状态——战斗（`BattleState`）和冒险（`RunState`）。
- **报**：把"刚刚发生了什么"编成事件（`Event`）交给表现层。

## 内部结构：一个入口，五个类

`World::Step` 是唯一战斗入口，但**不是**一个几百行的巨型函数。它只负责编排，具体工作交给：

| 类 | 管什么 |
|---|---|
| `DeckOps` | 抽牌、弃牌、洗回、手牌上限 |
| `DamageResolver` | 伤害八步、护盾吸收、吸血、上限截断 |
| `TurnEngine` | 五阶段推进、单人结束回合、**每个原子效果后的死亡与终局检查** |
| `EnemyAI` | 意图计算、目标选择（只在存活玩家里挑）、序列循环、阶段切换 |
| `EffectResolver` | 按 `EffectDef` 解释卡牌与遗物效果 |

另外有两个**不属于** `Step` 的东西，别塞进去：

- `Adventure`：单机地图与跨战斗继承，只回写血量 / 牌组 / 遗物 / 统计。
- `Preview`：`CardFaceDamage`、`PreviewDamage`、`PreviewSupport`，`const` 只读，和 `Step` 共用同一段伤害 / 支援计算。`PreviewSupport` 的 `target`（玩家选的目标）与 `beneficiary`（受益者）是两个参数，盾击这类牌两者不同。

这样既保住"只有一个地方能改状态"，也满足课程的"面向对象设计"——不是把所有逻辑塞进一个类。

## 边界（红线）

| 不许 | 为什么 |
|---|---|
| `#include "cocos2d.h"` | 规则层必须能在没有窗口、没有 GPU 的机器上跑测试 |
| `std::string` / `std::vector` / 指针 / `float` 进状态 | 状态要是 POD：进程内整块拷贝，上线逐字段序列化 |
| 读写文件、socket、`time()` | 不可复现，联机两边的随机会对不上 |
| 在 core 里画图 / 读键盘 | 那是 `game/` 的事 |
| 把派生值（攻击力 + 加成）缓存进状态 | 会出现两个真相 |

## 待填清单

- [x] `include/core/` 头文件：类型、`World`、`Adventure`、`CardFace` / `DamagePreview`、`Event`、内容表声明（`3b75458`）
- [x] **骨架**：`src/` 五个内部类的空实现和 `World` / `Adventure` 的方法定义
- [x] **骨架**：`src/Content.cpp` 五张表的占位数据、计数和 `ValidateContent()`
  - C++ 不允许零长数组，所以每张表放 1 条占位，计数为 0。校验入口返回占位提示。
  - `static_assert(kCardCount <= kMaxCardDefs)` 这类断言从第一天就留着，填内容时它会先炸
- [x] **骨架验收**：干净目录 Debug 编过、`tests` 能跑（两份审核记录在 `ai-logs/`）
- [x] 内容表：五张表 76 条校验全绿（PR #12）
- [x] 内部接口冻结：五个入口签名定稿（PR #13）
- [x] `World` 编排：`Create`（含第一个 `PlayerStart`）、`Step`（七级错误码 + 事务性）、`Save` / `Load`（版本 + checksum + 内容引用）
- [x] `TurnEngine`：五阶段、单人结束结算、敌人回合、轮次切换
- [x] `EffectResolver`：护盾 / 治疗 / 能量 / 抽牌 / 状态，外加 `PreviewSupport`；伤害只留入口，转给 `DamageResolver`
- [x] `EnemyAI`：固定序列、循环、`phaseHpPct` 切二阶段、目标从存活玩家里随机挑
- [x] 预览：`CardFaceDamage` / `PreviewDamage` / `PreviewSupport`（与结算共用同一段计算）
- [x] 死亡与终局检查点：每个原子效果后判一次，失败优先（`docs/01` §3.4）
- [x] 首轮顺序：先全队清盾，再发「战斗开始」护盾，再逐个玩家回合开始
- [x] 单人结束回合：只结算点的那个人，其余人继续
- [x] `DeckOps`：抽牌、弃牌、洗回、手牌上限（组员实现，12-12；`Draw` 从堆尾取，空堆时把弃牌堆洗回）
- [x] `DamageResolver`：伤害八步（含护盾吸收、吸血、上限截断）；「回合结束」遗物直伤**不进**八步，走 `DealRawDamage`
- [x] `Rng::Next / Range`：xorshift32 + 拒绝采样（`DeckOps.cpp`）；随机用点按 `docs/01` §9 接上（洗牌 / 抽牌 / 敌人选目标）
- [x] `Adventure`：跨战斗继承、战后选牌与跳过、宝箱选遗物与跳过、章节胜负与快照恢复
- [x] K1（2026-12-22）：`ChapterDef/NodeDef/EncounterDef` 通用蓝图、D1 13 节点/两次分叉、1～3 敌、营火 1/7、v5 快照
- [x] K2/K3（2026-12-25，PR #32）：正式内容表 36 卡 / 6 遗物 / 7 敌（含小Boss和首领两阶段）、13 节点遭遇与群敌，和单机地图/流程配套合入
- [x] S1（2026-12-22）：`Adventure::SkipReward` 正式跳过，不追加牌/遗物、不改 RNG；快照遗物校验允许已清宝箱跳过
- [x] 联机奖励接口（2026-12-22）：`DrawCardReward / DrawRelicReward / DrawTeamRewards` 供单机与主机共用，双人按 0→1 接续同一 RNG，满 40 张自动跳过且不耗 RNG

## 自检

```powershell
Select-String -Path core\src\*.cpp,core\include\core\*.h -Pattern 'cocos2d|std::string|std::vector'
```

无输出才算干净。

接口细节见 [../docs/01_接口约定.md](../docs/01_接口约定.md)，基础规则见 [../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)，v0.2 目标/已合入边界见 [../docs/08_D1_范围与美术口径冻结.md](../docs/08_D1_范围与美术口径冻结.md)。
