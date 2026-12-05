# core —— 规则层

纯 C++17，**不依赖 cocos2d-x**，不读文件、不联网、不开线程、不打印。整个游戏的规则都在这一模块里。

## 目录

```text
core/
├─ include/core/   对外头文件（game / net / tests 只 include 这里）
└─ src/            实现（外部不可见）
```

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
- `Preview`：`CardFaceDamage` 与 `PreviewDamage`，`const` 只读，和 `Step` 共用同一段伤害计算。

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

- [ ] `include/core/` 头文件：类型、`World`、`Adventure`、`CardFace` / `DamagePreview`、`Event`、内容表声明
- [ ] `src/` 实现：上面的五个类 + `World` 编排 + `Adventure`
- [ ] 状态字段：`characterId` / `enemyId` / `enemyScriptIndex` / `enemyPhaseTwo` / `hasEndedTurn` / `outcome`（缺一个，`Save/Load` 就恢复不全）
- [ ] 数值上限常量：`kMaxShield` / `kMaxStatusLayers` = 999，写入前 clamp
- [ ] 死亡与终局检查点：每个原子效果后判一次，失败优先（`docs/01` §3.4）
- [ ] 首轮顺序：先全队清盾，再发「战斗开始」护盾，再逐个玩家回合开始
- [ ] 单人结束回合：只结算点的那个人，其余人继续
- [ ] 内容表：4 角色 × 8 张牌、3 个遗物、敌人招式（数值填完冻结）
- [ ] 内容表校验 `ValidateContent()`：ID 连续、ID 在有效范围内、`effectCount` 不越界
- [ ] 冒险：地图节点、三选一、只回写四个字段
- [ ] 让 `tests` 能链接并跑到第一条用例

## 自检

```powershell
Select-String -Path core\src\*.cpp,core\include\core\*.h -Pattern 'cocos2d|std::string|std::vector'
```

无输出才算干净。

接口细节见 [../docs/01_接口约定.md](../docs/01_接口约定.md)，规则细节见 [../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)。
