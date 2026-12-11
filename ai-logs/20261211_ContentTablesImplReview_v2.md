# PDFinal 内容表实现审核记录（第二轮）

- 审核日期：2026-12-11
- 审核对象：[`c7c8990`](https://github.com/LLinper/PDFinal/commit/c7c89909dd66945c3cbec00d99a36343665b242c)（`feat/content-tables`，单笔提交，对 `main` 只动 `core/src/Content.cpp` 与两个新文件）
- 对照版本：`main` 的 `25f5b0f`
- 上一轮：`ai-logs/20261211_ContentTablesImplReview.md`（R1～R7）
- 结论：**退回，暂不合并。** 上一轮 7 条里 5 条已经到位，剩两条没落实：二阶段的空长度校验漏了，测试没进构建。

## 1. 本轮通过

| 上轮条目 | 这轮情况 |
|---|---|
| R1 敌表补第 8 个字段 | ✅ `kEnemies` 三行都是 8 字段，`main` 头上不再报 C2440 / C2131 / C2607 |
| R2 换基线 | ✅ merge-base 就是 `25f5b0f`；对 `main` 只有 `core/src/Content.cpp`（新表）、`ai-logs/`、`tests/` 各一个文件，不再回退 `Battle.h` / `Rng.h` / `docs` |
| R3 C4018 | ✅ 第二阶段循环改用 `phaseEnd`（`size_t`），全量重建 0 个编译警告 |
| R5 计数改 `std::size` | ✅ 五个计数都是 `static_cast<...>(std::size(...))`，`ValidateContent` 里重复的 `!=32` 之类判断已删 |
| R6 分支名 / 提交信息 | ✅ 分支 `feat/content-tables`，提交 `feat: 内容表定义修改与校验及本地测试`，中文、带类型前缀 |
| 数据 | ✅ 转储与 `main` 的 `docs/03/04/05/07` 逐字段对账 0 处不一致（32 卡 / 4 遗物 / 4 角色 / 3 敌 12 招） |

## 2. 退回项

### N1（阻断）二阶段长度为 0 被放过，校验写在循环里等于没写

[`Content.cpp:452-478`](https://github.com/LLinper/PDFinal/blob/c7c89909dd66945c3cbec00d99a36343665b242c/core/src/Content.cpp#L452-L478) 现在这样：

- 区间检查的第二句仍用 `enemy.phaseIntentFrom + enemy.intentCount`，用的是**一阶段长度**，不是 `phaseIntentCount`；
- `phaseIntentFrom != intentCount`、`phaseIntentCount == 0`、总长超容量这三条，写在了**第二阶段循环体里面**。

结果是：首领 `phaseIntentCount` 改成 0 时，`phaseEnd = from + 0` 让循环一次都不执行，循环体里的三条检查一条都不会跑，`ValidateContent()` 直接返回 `nullptr`。

实测（把首领那行改成 `{2,180,{6,7,8,9,10,11},3,50,3,0,"首领"}`）：

```text
VALIDATE	OK
```

按 [`docs/01 §10`](https://github.com/LLinper/PDFinal/blob/25f5b0f/docs/01_%E6%8E%A5%E5%8F%A3%E7%BA%A6%E5%AE%9A.md#L640)，有阶段时 `phaseIntentFrom == intentCount` 且 `phaseIntentCount > 0`，这属于必须拒收的配置。校验必须放在循环**之前**，循环只负责查招式 ID。

### N2（阻断）"本地测试"没进构建，也跑不起来

- `tests/test_content_local.cpp` 没写进 [`proj.win32/tests.vcxproj`](https://github.com/LLinper/PDFinal/blob/c7c89909dd66945c3cbec00d99a36343665b242c/proj.win32/tests.vcxproj#L37-L45)，工程里没有 `ClCompile` 条目 → 编译器根本看不到它；
- 文件里只有四个 `bool Test...()`，**没有 `main()`**，也没按 `tests/TestRunner.h` 的定义注册成 `TestCase` → 即使加进工程，`tests.exe` 也不会调用它；
- 实测 `tests.exe`：`Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks`，内容表一条都没跑；
- 单独用 `cl /c /W4` 编这个文件能过（0 警告），但编不出可执行文件；日志 §4 里那段 `1 [PASS] Content validation passed. / 2 [FAIL] Card ID mismatch.` 的编号输出，这个文件产生不了——应是本机另一个临时 `main`，没有一起提交。

### N3（P2）日志里的两处

- `ai-logs/20261211_FixContent.md` 第 3 行「任务：B1 内容表定义……」，仓库里不带任务编号；
- 同文件 §4 的验证命令是 `g++ -std=c++17 -Wall -Wextra -Werror ...`，与工程实际编译器（MSVC，`/W4`）不一致，且如上不可复现。建议改成实测的 MSBuild 结果，并把 `tests.exe` 的输出贴进来。

> 另有两处小建议，不影响判定：`kCharacterCount` 的 `static_cast<uint16_t>` 应写 `std::uint8_t`；遗物「1 件初始 + 3 件宝箱」是内容口径，写在 `ValidateContent` 里当不变量可以，但最好补一句注释指到 `docs/05`。

## 3. 改法

### N1：把三条检查提到循环前，区间检查改用 `phaseIntentCount`

```cpp
        else{
            // 二阶段起点必须紧跟一阶段、长度必须大于 0、总长不能超容量（docs/01 §10）
            if(enemy.phaseIntentCount==0 ||
               enemy.phaseIntentFrom!=enemy.intentCount ||
               std::size_t(enemy.phaseIntentFrom)+enemy.phaseIntentCount>
               kMaxIntentsPerEnemy)
                return "Invalid second-phase intent range.";

            // 检查第二阶段招式
            for(std::size_t j=enemy.phaseIntentFrom;
                j<std::size_t(enemy.phaseIntentFrom)+enemy.phaseIntentCount;j++){

                if(enemy.intents[j]>=kIntentCount)
                    return "Invalid second-phase intent ID.";
            }
        }
```

即：删掉循环体内的 `phaseIntentFrom != intentCount`、`phaseIntentCount == 0`、`intentCount + phaseIntentCount > kMaxIntentsPerEnemy` 三条，把区间判断并进循环前那一个 `if`，第二句的 `enemy.intentCount` 换成 `enemy.phaseIntentCount`。

### N2：把测试做成 `tests.exe` 里的一格

1. `tests/test_content_local.cpp` 改名 `tests/test_content.cpp`，改成注册式：

```cpp
// test_content.cpp —— 内容表的自检（表规模、卡池、阶段区间）
#include "core/Core.h"

#include "TestRunner.h"

void Test_Content_Valid() { CHECK(::core::ValidateContent() == nullptr); }

void Test_Content_Counts() {
    CHECK(::core::kCardCount == 32);
    CHECK(::core::kRelicCount == 4);
    CHECK(::core::kCharacterCount == 4);
    CHECK(::core::kIntentCount == 12);
    CHECK(::core::kEnemyCount == 3);
}

void Test_Content_CharacterPool() { /* 8 张池 / 10 张初始 / 初始都在池内 */ }

void Test_Content_BossPhase() { /* 首领 3+3、二阶段从 3 起、两个小怪阶段字段为 0 */ }
```

2. [`proj.win32/tests.vcxproj`](https://github.com/LLinper/PDFinal/blob/c7c89909dd66945c3cbec00d99a36343665b242c/proj.win32/tests.vcxproj#L45) 的 `..\tests\test_protocol.cpp` 那行后面加一条：

```xml
    <ClCompile Include="..\tests\test_content.cpp" />
```

3. [`tests/main.cpp`](https://github.com/LLinper/PDFinal/blob/c7c89909dd66945c3cbec00d99a36343665b242c/tests/main.cpp#L1-L48) 里加声明与用例：

```cpp
void Test_Content_Valid();
void Test_Content_Counts();
// case 表里：
    {"content:valid", Test_Content_Valid},
    {"content:counts", Test_Content_Counts},
```

负例（把表改坏一处看能否报错）不适合放进 `tests.exe`——`ValidateContent()` 读的是全局常量表，运行时改不动。负例按复核清单里的办法：改表、重建、看返回值、再改回来，记在提交信息或日志里。

## 4. 验证记录

- **全量重建**（`proj.win32\PDFinal.sln`，`Debug|Win32`，`/t:Rebuild`）：退出码 0，0 个编译警告（只有 3 条 `MSB8029`，是我把工作区放在 `%TEMP%` 引起的，与代码无关）。
- **`tests.exe`**：`Tests: 7 run, 7 placeholders, 0 checks, 0 failed checks` —— 内容表没有用例在跑。
- **`ValidateContent()`**：现有数据返回 `nullptr`；计数 32 / 4 / 4 / 12 / 3。
- **对账**：五张表转储与 `main` 的 `docs/03/04/05/07` 逐字段比对，0 处不一致。
- **变异测试**（改表一处 → 重建 → 看返回）：14 个点里 13 个被拦住，漏的就是 N1：

```text
[PASS] 卡 ID 错 / 非攻击牌带吸血 / 一张牌两种单体目标 / 卡池重复 / 初始牌不在卡池
[PASS] 初始张数错 / 伤害既无倍率也无定值 / 中毒写成再生 / 卡牌费用越界
[PASS] 二阶段起点错位 / 单阶段却带二阶段 / 二阶段起点≠一阶段末 / 二阶段超出容量
[MISS] 二阶段长度为 0 → ValidateContent() 仍返回 nullptr
```

- **单笔提交范围**：`git diff --name-status 25f5b0f origin/feat/content-tables` 只有 `M core/src/Content.cpp`、`A ai-logs/20261211_FixContent.md`、`A tests/test_content_local.cpp`。

## 5. 修复后复核

- [ ] `main` + 本分支全量重建：0 错误、0 警告
- [ ] `ValidateContent()` 对现有数据返回 `nullptr`，计数 32 / 4 / 4 / 12 / 3
- [ ] 首领 `phaseIntentCount=0`、`phaseIntentFrom≠intentCount`、总长超 8 —— 三种都返回 `Invalid second-phase intent range.`
- [ ] 两个单阶段敌人阶段字段为 0 时才通过
- [ ] `tests.exe` 里能看到内容表用例，且 `0 failed`
- [ ] `git diff --stat origin/main` 仍只有三个文件
- [ ] `ai-logs/20261211_FixContent.md` 不带任务编号，验证段贴的是 MSBuild + `tests.exe` 的实测输出

## 6. 合并口径

改完 N1、N2 两条即可合并：单笔、基于 `main`、数据无争议，合并后 `main` 仍是绿的，A 侧可以直接用真表写 `World::Create`。N3 可以随同一次提交一起改。

本记录由 AI 辅助核对版本、表格、接口并跑变异测试整理。被审分支的源码未修改。
