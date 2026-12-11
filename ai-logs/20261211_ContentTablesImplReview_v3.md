# PDFinal 内容表实现审核记录（第三轮）

- 审核日期：2026-12-11
- 审核对象：[`abcf00d`](https://github.com/LLinper/PDFinal/commit/abcf00d2ece0b48ac37671534a617ce6dac5a045)（`feat/content-tables` 上的第二笔，在 `c7c8990` 之上）
- 对照版本：`main` 的 `25f5b0f`
- 前两轮：第一轮 `ai-logs/20261211_ContentTablesImplReview.md`（本分支）；第二轮 `ai-logs/20261211_ContentTablesImplReview_v2.md`（误开在 `review/feat/content-tables-1211`，保留不动）
- 结论：**退回，只差一条。** 测试这条已经补好，`Content.cpp` 一行没动，第二轮指出的二阶段空长度漏检还在。

## 1. 本轮通过

| 条目 | 情况 |
|---|---|
| N2 测试没进构建 | ✅ `tests/test_content.cpp` 进到 [`tests.vcxproj:46`](https://github.com/LLinper/PDFinal/blob/abcf00d2ece0b48ac37671534a617ce6dac5a045/proj.win32/tests.vcxproj#L46)，四个用例在 [`tests/main.cpp:34-37`](https://github.com/LLinper/PDFinal/blob/abcf00d2ece0b48ac37671534a617ce6dac5a045/tests/main.cpp#L34-L37) 注册，`tests.exe` 从 7 个占位变成 **11 run / 76 checks / 0 failed** |
| 全量重建 | ✅ 退出码 0，0 个编译警告（3 条 `MSB8029` 是我把工作区放 `%TEMP%` 引起的） |
| 单笔范围 | ✅ 对 `main` 仍是 `Content.cpp` + 两个测试/工程文件 + 一份日志 |

用例内容也说得过去：`ValidateContent()==nullptr`、五张表计数、四个角色卡池 8 张且初始 10 张都在池内、首领 `3+3` 且两个小怪阶段字段为 0。

## 2. 阻断项（唯一一条）

### N1 二阶段长度为 0 仍被放过，`Content.cpp` 这一轮没有改动

`git diff --name-status c7c8990 abcf00d` 只有 `proj.win32/tests.vcxproj`、`tests/main.cpp`、`tests/test_content.cpp`——`core/src/Content.cpp` 一个字节没变。

[`Content.cpp:452-478`](https://github.com/LLinper/PDFinal/blob/abcf00d2ece0b48ac37671534a617ce6dac5a045/core/src/Content.cpp#L452-L478) 的写法还是：区间判断第二句用 `enemy.phaseIntentFrom + enemy.intentCount`（一阶段长度），而「起点等于一阶段长度」「长度大于 0」「总长不超容量」三条写在第二阶段循环体内部。`phaseIntentCount=0` 时循环一次不跑，三条全跳过。

实测（首领改成 `{2,180,{6,7,8,9,10,11},3,50,3,0,"首领"}`，其余不动）：

```text
VALIDATE	OK
```

补丁同上轮（就这三处，删循环体里那三条、把区间判断收拢）：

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

说明一点：新加的四条用例里，`Content.EnemyPhase` 断言了表里 `phaseIntentCount==3`，所以**表被改坏**现在能被 `tests.exe` 拦到；但 `ValidateContent()` 本身仍然 fail-open，`World::Create` 那层运行时闸门是空的。`docs/01 §10` 要求有阶段时 `phaseIntentCount > 0`，这一条得补上。

## 3. P2

- **N3 未改**：`ai-logs/20261211_FixContent.md` 与上一轮逐字节一致（`git diff c7c8990 abcf00d -- ai-logs/` 为空）。第 3 行仍是「任务：B1 内容表定义…」，仓库里不带任务编号；§4 验证段仍是 `g++ … -Werror` 那条命令，不是工程的 MSBuild，而且那个文件当时没有 `main()`，命令跑不出日志里的输出。
- **提交信息与内容不符**：`abcf00d` 写的是「修正验证日志」，但这一笔没动 `ai-logs/`。测试接入的部分是实的，日志那半句没落地。

## 4. P3 小项

- [`tests/test_content.cpp`](https://github.com/LLinper/PDFinal/blob/abcf00d2ece0b48ac37671534a617ce6dac5a045/tests/test_content.cpp) 末尾没有换行；
- 用例命名是 `Content.ValidateContent` 风格，仓库既有的是 `turn:invalid-world`、函数 `Test_Turn_...`，新用例建议跟成 `content:valid` / `Test_Content_Valid` 一路，读起来一致；
- `tests/main.cpp` 新增的几行里有带尾随空格的空行。

## 5. 验证记录

- **全量重建**（`proj.win32\PDFinal.sln`，`Debug|Win32`，`/t:Rebuild`）：退出码 0，0 个编译警告。
- **`tests.exe`**：`Tests: 11 run, 7 placeholders, 76 checks, 0 failed checks`，退出码 0。
- **`ValidateContent()`**：现有数据返回 `nullptr`，计数 32 / 4 / 4 / 12 / 3（与 `main` 的 `docs/03/04/05/07` 对账 0 处不一致，这一轮 `Content.cpp` 未改，沿用第二轮结论）。
- **变异复核**：只复跑上轮漏掉的那一点——首领 `phaseIntentCount=0` → `VALIDATE	OK`（仍漏）。

## 6. 合并口径

只剩 N1 这一处 3 行的改动（外加 N3 顺手改日志）。补完之后**不必再走一轮完整评审**：按下面三项复核，2 分钟就能给通过。

- [ ] 首领 `phaseIntentCount=0`、`phaseIntentFrom≠intentCount`、总长超 8 —— 三种都返回 `Invalid second-phase intent range.`
- [ ] 现有数据 `ValidateContent()` 仍是 `nullptr`；`tests.exe` 仍是 `11 run / 0 failed`
- [ ] 全量重建 0 警告；`git diff --stat origin/main` 仍只有那五个文件

如果这一笔没人接，队长可以直接落这 3 行再合——分支本来就只有一份 `Content.cpp` 的净改动，合并后 `main` 仍是绿的。

本记录由 AI 辅助核对版本、构建、用例与变异测试整理。被审分支的源码未修改。
