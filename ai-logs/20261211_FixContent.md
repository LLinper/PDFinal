# Fix-Review-Content.cpp

- 任务：B1 内容表定义、合法性校验及复审修订
- 日期：2026-12-11
- 涉及文件：`core/src/Content.cpp`、`tests/test_content_local.cpp`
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

以下为复审修订清单，提交前按实际代码核对：

| 审核项 | 对应处理 |
| --- | --- |
| R1 | 敌人初始化补充 `phaseIntentCount`，普通敌人为 0，首领为 3。 |
| R2 | 更新开发分支基线，并核对与 main 的差异，避免引入旧接口。 |
| R3 | 第二阶段循环上界使用 `std::size_t`，消除 C4018 类型比较问题。 |
| R4 | 校验二阶段起点等于一阶段长度、二阶段长度大于 0、总长度不超过容量，按真实阶段长度遍历。 |
| R5 | 使用 `std::size` 自动生成计数，保留容量静态检查，移除重复的固定数量运行时判断。 |
| R6 | 使用不带任务编号的功能分支名及中文类型前缀提交信息。 |
| R7 | 编写独立本地内容测试 `test_content_local.cpp`，覆盖整体合法性、表数量、角色卡池及首领阶段。 |

## 4. 验证

以下为自测记录，实际执行后填写，不将预期结果视为实测结果。

| 轮次 | 测试内容 | 预期 | 实测 |
| --- | --- | --- | --- |
| 1 | 正常数据编译及四项测试 | 0 错误、0 警告，全部 PASS |  0 错误、0 警告，全部 PASS |
| 2 | 临时破坏卡牌 ID、初始牌引用或首领阶段长度（逐项测试并恢复） | 对应测试能够检测异常 | 能够显示对应FAIL及其输出错误码 |
| 3 | 恢复合法数据，重新编译运行 | 全部 PASS，退出码 0 |  0 错误、0 警告，全部 PASS |

在VSCode终端执行命令如下：

```powershell
g++ -std=c++17 -Wall -Wextra -Werror -Icore/include core/src/Content.cpp tests/test_content_local.cpp -o test_content_local.exe
.\test_content_local.exe
$LASTEXITCODE
```

实际构建环境、输出及警告数量：

```
1 [PASS] Content validation passed.
Cards: 32
Relics: 4
Characters: 4
Intents: 12
Enemies: 3

2 [FAIL] Card ID mismatch.

3 [PASS] Content validation passed.
Cards: 32
Relics: 4
Characters: 4
Intents: 12
Enemies: 3
```

