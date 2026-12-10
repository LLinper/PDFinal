# PDFinal 内容表实现审核记录

- 审核日期：2026-12-11
- 审核对象：[`e34d811`](https://github.com/LLinper/PDFinal/commit/e34d811)（`core/src/Content.cpp`，+463/−14）
- 对照版本：`main` 的 `25f5b0f`
- 结论：**退回**。五张表的数值全部对得上，问题不在数据，在基线、契约与自检形式——这笔提交在 `main` 上编译不过。

本轮只审 `core/src/Content.cpp`。表的数值可以原样保留，需要改的是它与当前头文件、`docs/01 §10` 契约和自检要求的接法。

## 1. 核对通过的部分

- **卡表 32 张**：费用、目标、效果层数、倍率、每张初始份数，转储后与 `docs/04_卡表.csv` 逐行一致；伤害和护盾的整数取值按 `docs/03_数值表.csv` 的角色加成复算，0 处不一致。
- **遗物 4 件**：时机、获得方式、数值与 `docs/05_遗物表.csv` 一致。
- **角色 4 个**：`8/6/+2`、`6/10/+2`、`5/8`（治疗 +2）、`6/5`（回合起护盾 3），`maxHp` 与 `docs/03` 的 R01～R04 一致；每个角色卡池 8 张、初始牌组 10 张，且初始牌全部在本角色卡池内。
- **敌人 3 个 / 意图 12 条**：血量 75 / 80 / 180，首领 50% 阈值、`3+3` 招，一阶段 `[0,3)`、二阶段从第 3 招起，与 `docs/07_敌人表.csv` 一致；敌招目标均按"相对施放者"填写。
- **校验项覆盖**：ID 连续、`effectCount` 与声明一致、卡池与初始牌组不越界、目标种类不混用、吸血牌必须带伤害、意图 ID 不越界。

## 2. 问题清单

| 编号 | 级别 | 位置 | 现象与建议 |
|---|---|---|---|
| R1 | 阻断 | [Content.cpp `kEnemies`](https://github.com/LLinper/PDFinal/blob/e34d811/core/src/Content.cpp#L102-L107) | 在 `main` 上编译失败：3 个错误、1 个警告（原文见 §4）。敌表初始值仍按 7 字段写，而 `Content.h` 里 `EnemyDef` 已是 8 个字段，`"普通敌0"` 被塞进数字字段 `phaseIntentCount`，接着 `kEnemyCount` 的静态断言跟着失败。按 §3 的补丁补上 `phaseIntentCount` 即可，数值一个都不用动。 |
| R2 | 阻断 | 分支基线 | merge-base 是 `34def90`，比 `main` 少 `1ca87c8` 与 `25f5b0f` 这两笔。整条分支对 `main` 是 **15 个文件、+499/−199**，其中 `core/include/core/Battle.h` 少 18 行、`core/src/Rng.h` 少 14 行、`docs/01` 有 57 行差异——这些正是 `main` 上已合入的 A01/A02 与文档修订。按现状开 PR，会把 `PreviewSupport`、`EnemyDef.phaseIntentCount`、`PlayerSetup.hp` 这些契约改回旧版。建议**不要 rebase**，从 `main` 新开分支重提一笔（§5）。 |
| R3 | 阻断 | [Content.cpp:467](https://github.com/LLinper/PDFinal/blob/e34d811/core/src/Content.cpp#L466-L467) | `warning C4018: '<' 有符号/无符号不匹配`。`j` 是 `size_t`，右边 `phaseIntentFrom + intentCount` 是两个 `uint8_t` 相加、提升成 `int`。交付要求是 0 警告；改成 `size_t` 比较即可。 |
| R4 | P1 | [Content.cpp:452-471](https://github.com/LLinper/PDFinal/blob/e34d811/core/src/Content.cpp#L452-L471) | 两阶段校验还是旧契约：把 `intentCount` 当二阶段长度、只检查起点不小于一阶段长度。按 [`docs/01 §10`](https://github.com/LLinper/PDFinal/blob/25f5b0f/docs/01_%E6%8E%A5%E5%8F%A3%E7%BA%A6%E5%AE%9A.md#L640)：有阶段时 `phaseIntentFrom == intentCount`、`phaseIntentCount > 0`、`intentCount + phaseIntentCount <= kMaxIntentsPerEnemy`；单阶段时两个字段都必须为 0。 |
| R5 | P2 | [计数常量](https://github.com/LLinper/PDFinal/blob/e34d811/core/src/Content.cpp#L108-L118)、[ValidateContent 头部](https://github.com/LLinper/PDFinal/blob/e34d811/core/src/Content.cpp#L210-L223) | 计数写成字面量 `32 / 4 / 4 / 12 / 3`，`ValidateContent` 里又写一遍 `kCardCount!=32`。契约（[§10](https://github.com/LLinper/PDFinal/blob/25f5b0f/docs/01_%E6%8E%A5%E5%8F%A3%E7%BA%A6%E5%AE%9A.md#L666-L676)）要求 `static_cast<uint16_t>(std::size(kCards))`，`static_assert` 只写 `<=`。照现在这样，加一张牌要同时改表、常量、校验三处，漏一处就报 "Invalid card count"。 |
| R6 | P2 | 提交 `e34d811` / 分支名 | 提交信息是英文，分支名带任务编号。仓库约定：提交信息中文并带类型前缀，提交与分支不带任务编号。建议分支名 `feat/content-tables`，提交信息 `feat: 内容表定义与校验`。 |
| R7 | P2 | 缺 `tests/test_content.cpp` | 新增校验规则要配用例。至少三条：`ValidateContent()` 返回 `nullptr`；四个角色各 8 张卡池 / 10 张初始牌且都在池内；首领一阶段 `[0,3)`、二阶段 `[3,6)` 且二阶段无空槽。用例要能扛住 §4 的变异点。 |

## 3. 改法（可直接采用）

四处，全部在 `core/src/Content.cpp`，不动任何数值。

**① 敌表初始值补第 8 个字段**

```cpp
constexpr EnemyDef kEnemies[] = {
    {0,75,{0,1,2},3,0,0,0,"普通敌0"},
    {1,80,{3,4,5},3,0,0,0,"普通敌1"},
    {2,180,{6,7,8,9,10,11},3,50,3,3,"首领"}
};
```

**② 单阶段敌人：两个字段都必须为 0**

```cpp
if(enemy.phaseIntentFrom!=0 || enemy.phaseIntentCount!=0)
    return "Invalid single-phase enemy.";
```

**③ 二阶段区间：起点必须紧跟一阶段，长度必须大于 0**

```cpp
if(enemy.phaseIntentCount==0 ||
   enemy.phaseIntentFrom!=enemy.intentCount ||
   std::size_t(enemy.phaseIntentFrom)+enemy.phaseIntentCount>
   kMaxIntentsPerEnemy)
    return "Invalid second-phase intent range.";
```

**④ 二阶段招式循环改用 `phaseIntentCount`（同时消掉 C4018）**

```cpp
for(std::size_t j=enemy.phaseIntentFrom;
    j<std::size_t(enemy.phaseIntentFrom)+enemy.phaseIntentCount;j++){
```

R5 顺手改：`constexpr std::uint16_t kCardCount = static_cast<std::uint16_t>(std::size(kCards));`（其余四张表同理，`kCharacterCount` 用 `std::uint8_t`），`static_assert` 里去掉 `&& kCardCount <= std::size(kCards)` 那半句，`ValidateContent` 开头只按 `k*Count == 0` 判空。

## 4. 验证记录

在 `main` 的 `25f5b0f` 上编译这笔提交的 `Content.cpp`（`/W4 /std:c++17 /utf-8`）：

```text
core\src\Content.cpp(103): error C2440: “初始化”: 无法从“const char [11]”转换为“uint8_t”
core\src\Content.cpp(102): error C2131: 表达式的计算结果不是常数
core\src\Content.cpp(118): error C2607: 静态断言失败
core\src\Content.cpp(467): warning C4018: “<”: 有符号/无符号不匹配
```

- **在它自己的基线上编译**：通过，只有 1 个 C4018 警告。可见失败来自基线落后，不是数据写错。
- **表数据对账**：把五张表转储后与 `main` 的 `docs/03/04/05/07` 逐字段比对（费用、目标、层数、倍率、初始份数、角色数值、敌人血量与阶段区间、意图效果），0 处不一致。
- **变异测试**：对 10 个关键点逐一改坏——卡 ID、非攻击牌带吸血、一张牌混用两种单体目标、卡池重复、初始牌不在池、二阶段起点错位、单阶段带二阶段、伤害既无倍率也无定值、中毒写成再生、初始张数错——`ValidateContent()` 10/10 返回预期那条错误。
- **按 §3 打好补丁后**（`main` 的头上，同一组编译选项）：0 错误、0 警告，`ValidateContent()` 返回 `nullptr`，五张表计数 32 / 4 / 4 / 12 / 3。
- **PR 影响**：按现状合并，对 `main` 的 15 个文件里含 `Battle.h`、`Rng.h`、`docs/01`、`docs/02` 的回退；rebase 到 `main` 时要处理 `docs/01`、`docs/04`、`docs/07` 三处冲突，取 `main` 侧后三笔文档提交变空，等于重写成一笔。

## 5. 重提一笔的操作顺序

```bash
git fetch origin
git switch -c feat/content-tables origin/main
# 把按 §3 改好的 Content.cpp 复制进来
git add core/src/Content.cpp tests/test_content.cpp
git commit -F msg.txt        # feat: 内容表定义与校验（中文，BOM-free）
git push -u origin feat/content-tables
```

旧分支不用删，留着备查；新的 PR 只需要这一笔。

## 6. 修复后复核

- [ ] `main` + 新分支全量重建（`Debug|Win32`）：0 错误、0 警告
- [ ] `ValidateContent()` 返回 `nullptr`，五张表计数 32 / 4 / 4 / 12 / 3
- [ ] 首领一阶段循环 `[0,3)`、二阶段 `[3,6)`，二阶段长度改为 0 或起点错位都能报错
- [ ] 单阶段敌人两个阶段字段都为 0
- [ ] 加一张牌只改表一处，计数与断言自动跟上
- [ ] `tests/test_content.cpp` 进构建，`tests.exe` 通过
- [ ] `git diff --stat origin/main` 只有 `core/src/Content.cpp` 与新增用例
- [ ] 提交信息中文，分支名不含任务编号

## 7. 不在本笔范围

全树目前仍是红的：`DeckOps::Draw` 与 `DamageResolver::Compute` 还是旧签名，编到 `DeckOps.cpp` / `DamageResolver.cpp` 会失败。这两处属于下一笔（战斗结算），不要单独补，跟着那一笔一起同步即可。

本记录由 AI 辅助核对版本、表格、接口并跑变异测试整理。被审分支的源码未修改。
