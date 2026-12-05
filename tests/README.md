# tests —— 单元测试

不开窗口、不连网，直接喂命令、断言事件。**一条规则一条用例。**

## 为什么自己写 runner

引第三方测试框架就多一份许可证要说明（课程要求第三方源码单独目录 + license），而这里只需要三十行：

```cpp
static int g_fail = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            ++g_fail;                                                      \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                  \
    } while (0)
```

`main` 返回失败条数，0 才算过。

## 组织

- 一个 `.cpp` 一个主题：`test_damage.cpp`、`test_poison.cpp`、`test_deck.cpp`、`test_turn.cpp`、`test_snapshot.cpp`
- 用例命名 `Test_<主题>_<断言>`，例：`Test_Damage_ShieldAbsorbsOverflow`
- 每个用例自带 `BattleConfig`，不依赖别的用例的中间结果

## 必须覆盖（对应 02 §3.7）

| 用例 | 断言什么 |
|---|---|
| 伤害八步 | 基础 / 加伤 / 脆弱 / 保底 / 护盾 / 掉血 / 吸血，逐步对得上 |
| 卡面 = 实际 | `CardFaceDamage` / `PreviewDamage` 与 `Step` 的 `hpLost`、`shieldAbsorbed` 相等 |
| 中毒 | 叠层累加、每回合 −1、被盾挡住但层数照减、不被脆弱放大、不产生吸血 |
| 脆弱 | 只放大攻击伤害、取最大值不累加、回合结束 −1 |
| 护盾 | 该角色回合开始清零、上限 999、超过截断 |
| 抽牌 | 抽牌堆空 → 弃牌堆洗回；手牌满则不抽 |
| 能量 | 不够时 `Step` 返回 `NotEnoughEnergy`，且状态逐字节不变 |
| 回合 | 所有存活玩家结束才进敌人回合；同一剧本 1 人 / 2 人规则一致 |
| 倒下 | 玩家 HP ≤ 0 后手牌弃掉、不能出牌、不被敌人选中；**全部倒下才判失败** |
| 遗物时机 | 战斗开始（首回合清零之后）、出牌时、回合结束各触发一次 |
| 快照 | `Save → Load` 后 `BattleState` 逐字节相等（含已结束回合、敌人序列进度、胜负）；版本不匹配要拒绝 |

## 硬规矩

- 只在开局摆初始状态；中途不许改状态，只能通过 `Step`。
- 不许 `Sleep` / 读时钟 / 依赖随机以外的环境。
- 失败信息必须能定位：打印文件、行号、表达式。

接口见 [../docs/01_接口约定.md](../docs/01_接口约定.md)，规则见 [../docs/02_设计定稿_规则与实现方案.md](../docs/02_设计定稿_规则与实现方案.md)。
