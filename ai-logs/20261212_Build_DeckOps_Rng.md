# 阶段开发记录：DeckOps + Rng

## 一、开发目标

完成牌堆操作模块 DeckOps 和随机数生成器 Rng，实现抽牌、弃牌、洗牌、手牌上限控制及随机确定性。

## 二、完成内容

### 1. Rng
- 实现 xorshift32 随机数生成算法。
- 实现 Next() 和 Range()。
- 处理零种子和 Range(0) 边界情况。
- 验证相同种子和调用顺序下随机结果一致。

### 2. DeckOps
- ShuffleDraw：使用 Fisher-Yates 算法打乱抽牌堆。
- Draw：从抽牌堆末尾抽牌，支持弃牌堆洗回。
- DiscardCard：将指定手牌移动到弃牌堆。
- DiscardHand：将全部手牌移动到弃牌堆。
- 实现手牌上限控制。

### 3. 测试
在 test_deck.cpp 中补充：
- Rng 标准序列与确定性测试。
- 随机数范围及边界测试。
- DiscardCard 不同位置及非法下标测试。
- DiscardHand 正常及空手牌测试。
- Draw 正常抽牌、手牌上限、弃牌堆洗回及空牌堆测试。
- ShuffleDraw 牌数守恒、随机确定性及边界测试。

## 三、编译与测试结果

编译环境：MSVC Debug / Win32。

编译命令：

msbuild .\proj.win32\PDFinal.sln /p:Configuration=Debug /p:Platform=Win32

编译结果：
- 0 个警告
- 0 个错误

完整测试结果：
- 83 个测试运行
- 1 个 Placeholder
- 1850 次检查
- 19 条失败断言

原定 B2b 五条验收断言全部通过：
- 4 条 handCount == 5
- 1 条 turn:create-shuffles

Deck/Rng 专项测试没有新增失败。

其他失败涉及 Damage、Poison、TestHelpers 和相关 Turn 测试，不作为 B2b 已通过的验收项。

## 四、当前状态

DeckOps.cpp核心功能实现完成，已准备提交人工审核。

最终合并以审核人和队长的确认结果为准。