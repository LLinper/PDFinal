# 20261211 · 内容表实现与复审修订

- 任务：内容表定义、合法性校验及复审修订
- 日期：2026-12-11
- 涉及文件：`core/src/Content.cpp`、`tests/test_content.cpp`、`tests/main.cpp`、`proj.win32/tests.vcxproj`
- AI 辅助范围：接口理解、代码实现思路、审查意见分析、测试设计及 Git 操作指导。

## 1. 小组成员发出提问

1. 如何依据接口头文件、枚举、结构体和数值表定义卡牌、遗物、角色、敌人及招式？
2. 如何实现 `ValidateContent()`，检查数量、ID、效果及引用的合法性？
3. 如何处理复审发现的接口版本不一致、阶段校验缺陷、类型警告及硬编码计数问题？
4. 如何编写独立测试，验证正确数据及异常数据，并按照团队规范提交？

## 2. 结论

- 内容表采用静态数组与聚合初始化，字段顺序应与最新头文件一致；不另写一套战斗计算逻辑。
- 五张表当前交付规模为 32 张卡、4 件遗物、4 个角色、12 个招式、3 个敌人。
- `ValidateContent()` 成功返回 `nullptr`，失败返回首处错误的静态字符串；检查数量边界、连续 ID、引用范围及效果合法性。
- 敌人的第一阶段长度为 `intentCount`，第二阶段起点和长度分别由 `phaseIntentFrom`、`phaseIntentCount` 表示；单阶段敌人的后两个字段均为 0。
- 计数常量应由 `std::size` 获取，固定交付规模放入测试断言，而非重复写入运行时校验。
- 采用类型一致的循环边界，消除有符号与无符号比较警告。
- 开发分支应同步最新 main，公共接口遵循主分支契约，不覆盖其他成员的修改。

## 3. 落地

| 审核项 | 对应处理 |
| --- | --- |
| R1 | 敌人初始化补充 `phaseIntentCount`，普通敌人为 0，首领为 3。 |
| R2 | 更新开发分支基线，并核对与 main 的差异，避免引入旧接口。 |
| R3 | 第二阶段循环上界使用 `std::size_t`，消除 C4018 类型比较问题。 |
| R4 | 校验二阶段起点等于一阶段长度、二阶段长度大于 0、总长度不超过容量，按真实阶段长度遍历。 |
| R5 | 使用 `std::size` 自动生成计数，保留容量静态检查，移除重复的固定数量运行时判断。 |
| R6 | 使用不带任务编号的功能分支名及中文类型前缀提交信息。 |
| R7 | 编写内容表用例 `tests/test_content.cpp`，覆盖整体合法性、表数量、角色卡池及首领阶段。 |

用例命名与登记方式对齐既有用例：函数 `Test_Content_Validate` / `Test_Content_Count` / `Test_Content_Pool` / `Test_Content_Phase`，登记名 `content` / `content.count` / `content.pool` / `content.phase`。

提交：`628f7bd`（内容表实现与二阶段校验修复）、`bfec089`（用例命名对齐与校验块排版）。

## 4. 验证

以下全部为实测记录，命令在仓库根目录执行。

**构建**（VS 2026，`Debug|Win32`，全量重建）

```powershell
msbuild proj.win32\PDFinal.sln /t:Rebuild /p:Configuration=Debug /p:Platform=Win32
```

退出码 0；输出中 `: warning` 与 `: error` 各 0 处。

**用例**

```powershell
.\bin\Debug\tests.exe
```

```
PLACEHOLDER damage
PLACEHOLDER poison
PLACEHOLDER deck
PLACEHOLDER turn
PLACEHOLDER snapshot
PLACEHOLDER adventure
PLACEHOLDER protocol
Tests: 11 run, 7 placeholders, 76 checks, 0 failed checks
```

退出码 0。7 个 `PLACEHOLDER` 是其它模块的空用例，属各自模块的实现阶段，不在本周期范围内；4 个内容表用例共 76 条断言全部通过。

**反例探针**（临时改坏 `core/src/Content.cpp` 的敌人表，逐个编译运行后恢复，不进提交；`/W4 /std:c++17 /utf-8`，cl 无警告）

| 变体 | 改动 | 实测输出 | 退出码 |
| --- | --- | --- | --- |
| 1 | 原始数据 | `ValidateContent() -> nullptr`；`counts: cards=32 relics=4 characters=4 intents=12 enemies=3` | 0 |
| 2 | 首领 `phaseIntentCount` 3 → 0 | `ValidateContent() -> Invalid second-phase intent range.` | 1 |
| 3 | 首领 `phaseIntentFrom` 3 → 2（≠ `intentCount`） | `ValidateContent() -> Invalid second-phase intent range.` | 1 |
| 4 | `intentCount=5`、`phaseIntentFrom=5`、`phaseIntentCount=4`（总长 9 > `kMaxIntentsPerEnemy`） | `ValidateContent() -> Invalid second-phase intent range.` | 1 |
