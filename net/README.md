# net —— 联机层

局域网 2 人共斗（课程硬要求）。架构一句话：**主机权威，客机只播**。

**它是一个独立的静态库工程**，不是 `game` 里的几个文件（第二轮审查后拍板）。原因很实际：协议必须能脱离引擎单测。如果只把 `net/*.cpp` 编进 `game`，想测一次握手就要拖上整个 cocos 链接；编进 `game` 和 `tests` 两处又会编两遍，头文件一改就漂移。

## 只做搬运

| 方向 | 内容 |
|---|---|
| 客机 → 主机 | `Request`（请求号 + `Command`，`Command` 里带回合号） |
| 主机 → 客机 | `Response`（请求号 + 成功标志 + `StepCode` + 状态版本 + 快照 + 事件） |

战斗状态按公开字段编解码；伤害、胜负与快照恢复仍由 `core` 负责。

## 会话流程

```text
主机：CreateRoom(端口) → 等连接 → HelloAck(分配 actor) → 收 Ready → BattleStart 或 ChapterSync(初始快照)
客机：Join(ip, 端口) → Hello → 收 HelloAck → 发 Ready → 收 BattleStart 或 ChapterSync

战斗中：客机 Request → 主机 Step → Response
单场结束：最后一条 Response 带 outcome → 双方回主菜单 → 会话结束
```

大厅支持单场共斗和七节点章节。章节模式在战斗之间同步各自选奖、跳过、宝箱、营火和准备状态，保留队伍进度。

## 协议要点（详见 [01](../docs/01_接口约定.md) §13–14）

- **消息头 12 字节**：`魔数 PDFN(4) + 协议版本(1) + 类型(1) + 序号(4) + 负载长度(2)`，多字节字段一律**小端**。
- **八种消息**：`Hello / HelloAck / Ready / BattleStart / Request / Response / ChapterRequest / ChapterSync`。单场开局、章节开战和成功的战斗响应携带快照。
- **TCP 是字节流**：按长度切包，自己处理半包 / 粘包；不能假设一次 `recv` 就是一个包。
- **请求号 vs 状态版本**：请求号是客机出站计数，状态版本是主机入账计数，两者不共用。重复请求重发上次结果、不重复结算；过期请求回 `StaleRequest`，客机静默丢弃。
- **跨轮连点**：客机发送命令时填写 `Command.round`。联机字段编解码拒绝 0，主机调用 `World::Step` 时由规则层拒绝旧回合的命令。
- **拒绝有反馈**：失败也回一条 `Response`，带 `StepCode` 和当前状态版本，客机不会卡在"点了没反应"。
- **身份绑定**：加入时由主机分配 `actor`，之后一律以服务端记录为准，客户端自报的 `actor` 被覆盖。
- **编码不靠 memcpy**：逐字段读写，`bool` 编成 1 字节 0/1，不依赖 `#pragma pack`。同平台直传"正好能用"是运气，不是协议。
- **版本不同不兼容**：握手比对 `kSnapshotVersion`，不同直接拒绝并提示"两边版本不同"。
- **断线**：提示并退回主菜单；重连（补发快照）放第二版。

## 消息帧接口

`EncodeFrame` 生成 12 字节消息头和负载。每个 TCP 连接各持有一个 `FrameDecoder`，每次收到数据调用 `Feed`，按顺序取出完整消息帧。非法魔数、版本、类型或超长负载返回错误，连接层据此断开。收到 EOF 后用 `EndOfInput` 检查是否残留半包。

`EncodeMessage` 把八种结构化消息变成 `Frame`，再用 `EncodeFrame` 生成字节。接收端先切帧，再用 `DecodeMessage` 读字段。负载不允许多余字节，布尔值只接受 0 或 1。

- `Request` 的字段顺序为请求号（4 字节）、动作、角色、手牌下标、目标（各 1 字节）、回合号（2 字节）。输入方不能通过回合号 0 跳过检查。
- `Snapshot` 先写版本和校验和，再写状态字段。玩家和敌人分别按有效槽位遍历，牌堆、手牌和遗物先写计数，只传实际使用的条目。接收端用 `core::SnapshotChecksum` 检查，然后由调用端用 `World::Load` 恢复。
- 成功的 `Response` 在状态版本后携带快照、事件条数和事件。失败的 `Response` 到状态版本为止。

## C3 会话验证

`LanPeer` 封装 IPv4 TCP。主机先调用 `Listen`，再由 `StartHost` 接入一名客机并发送建局快照。客机用 `JoinHost` 完成握手并恢复快照。握手阶段的收发有 5 秒时限。大厅接入时应在后台执行这些调用。

`HostRequests` 绑定客机角色，按请求号决定结算、重发或拒绝。`GuestRequests` 从当前快照填回合号并生成请求号，应用收到的新快照。只有 `Apply` 返回 `Applied` 时才能播放该响应里的事件。

从仓库根目录运行以下命令。双进程脚本自动选用空闲的回环端口，检查开局和处理请求后的快照是否一致，并验证重复与过期请求不会重复结算。

```powershell
.\bin\Debug\tests.exe --protocol
.\tests\run_lan_smoke.ps1 -Configuration Debug
.\tests\run_lan_smoke.ps1 -Configuration Release
```

## C5 战斗会话

`BattleSession` 将握手、命令收发和战斗世界交给同一个会话对象。主机的操作通过 `HostRequests::HandleLocal` 结算。主机本机操作成功时，用 `requestId = 0` 的成功 `Response` 推送快照和事件。非零请求号仍用于客机请求与响应配对。双方使用同一版本的游戏包。

客机收到较新的成功响应时先载入快照，再把事件交给界面。战斗期间使用短时轮询，未收到消息时可以继续等待。

```powershell
.\tests\run_lan_smoke.ps1 -Configuration Debug -Scenario Battle
.\tests\run_lan_smoke.ps1 -Configuration Debug -Scenario Disconnect
```

完整战斗测试比较两个本机进程在开局及每次成功命令后的序列化快照。断线测试在开局后关闭客机连接，再检查主机收到断线通知。

## 硬规矩

- 客机**不跑** `World::Step`，不自己算伤害、不自己判胜负；它只 `Load(snapshot)` 再按事件播动画。
- **不 include 任何 cocos 头**：`net` 只依赖 `core` 的类型和 Winsock。
- 不转 JSON、不引序列化库：传的就是 [01](../docs/01_接口约定.md) §3–5 的定长结构，按 §14 的字段规则写出去。
- 最终 exe 链 `Ws2_32.lib`；`net` 由调用方管理线程。阻塞等待放在渲染线程之外。

## 未验证（动手前先做实验）

- [ ] 两台机器在同一局域网能否互通（Windows 防火墙最容易挡）
- [ ] 拆包 / 粘包：一次 `recv` 收到半条、两条，都要能正确处理
- [ ] 连续两次 `EndTurn` 不会跨轮执行（应回 `NotYourTurn`）
- [ ] 断了以后 `Snapshot` 能否恢复（含玩家已结束回合、敌人出招进度、阶段切换）

## 待填清单

- [x] 消息头的读写、切包缓冲
- [x] 八种消息的编解码（小端、逐字段）
- [x] 主机侧：分配 actor、记录请求号、重发上次响应
- [x] 客机侧：请求号自增、按状态版本过滤响应
- [x] 同机两进程完成握手与开局快照同步
- [x] 单场共斗与七节点章节流程
- [ ] 双机实测记录（时间、系统、防火墙设置、现象）

流程见 [02](../docs/02_设计定稿_规则与实现方案.md) §3.6。

## 七节点双人冒险

主机在大厅选“创建七站冒险房间”（语义仍是内部七节点/`LanChapter` 的 0..6），客机用“加入房间并准备”。大厅写明七站 = 7 个节点：5 场战斗 + 宝箱 + 营火。双方需使用支持章节消息的版本。普通建房选“创建单场房间”仍是原来的单场模式。主机和客机按同一章节蓝图校验每个敌方席位的编号，准备页显示双方生命及下一站，由 DealChapterRewards 调用 core::DrawTeamRewards，按玩家 0、1 的顺序接续章节随机状态。C0、C1、C3、C4 战后抽职业牌，C2 抽未拥有的宝箱遗物。满牌组自动跳过卡牌且不消耗随机数。整批成功后才一次提交两份候选和 nextRng。相同种子和操作可复现。

- Ready 之后，七节点主机发 ChapterSync（类型 17，revision 从 0 开始），单场主机照旧发 BattleStart。章节战斗内仍使用 Request / Response。
- ChapterRequest（16）依次传节点号、动作、下标（各 1 字节）和 serial（小端 4 字节）。双方须同步升级，旧 3 字节负载解码失败。客机选奖、跳过和准备共用从 1 开始的整章序号，独立于主机发布的 revision。主机按连接确定身份，只有序号符合预期且节点、阶段与操作合法才推进序号。重复、过期和跳号请求直接忽略，不断开连接。
- ChapterSync 传 revision、节点、累计回合、阶段、结果、双方角色/生命/选择/准备标志。奖励阶段只追加客机自己尚未选择的候选。开战附带校验后的完整战斗快照，重建战斗请求计数器，保留章节请求序号。章节持久牌组、主机候选和章节 RNG 不单独发送。
- 终局前断线双方退出本轮，最终结算停止轮询。按 1、2、3 选奖励，S 跳过，Enter 准备，G 或 Esc 打开退出确认。

从仓库根目录运行 `./tests/run_lan_smoke.ps1 -Configuration Debug -Scenario Chapter`。还可选 ChapterLoss、RewardDrop、ReadyDrop、Handshake、Battle 或 Disconnect。Chapter 使用与大厅相同的初始牌组、初始遗物、种子和本机 TCP，比较 17 个阶段的节点、战斗快照校验值、双方生命与累计回合。难度与两台真机需另验。
