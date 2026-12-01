# P2-B 鼠卡个体接入团队共享库存

实施日期为 2026-11-30。**鼠卡和经济归团队共享。** 玩家当前持有哪个场景道具属于交互状态。鼠卡入库后归团队，允许玩家继续丢弃和交接同一张实体卡。本次接入的是 GameState 生命周期内的团队鼠卡库存。

## 文件与职责

- `MouseRatCharacter.cpp` 在权威捕获入口校验鼠种键，在 Deferred Spawn 与 `FinishSpawning` 之间调用鼠卡初始化。
- `MouseRatCardActor.h/.cpp` 保存单卡快照，通过 `GetCardInstance()` 读取。在首次有效持有时提交团队库存，沿用 P1 的登记与通知入口。
- `MouseMouseGameState.h/.cpp` 管理按 GUID 去重的复制数组，提供 Blueprint 只读查询和本地变化委托。
- `MouseRoundObjectiveTests.cpp` 为 P1 测试定义补齐 `RatId`，并新增 P2-B 的真实资产键、空键、同种不同个体、重复 GUID、交接和终局入库覆盖。

自动化直接加载 `/Game/MouseGame/Data/Rats/DA_Rat_Normal` 并检查资产键。仓库内该目录的唯一鼠种资产使用 `Rat.Normal`，`BP_MouseRat` 引用该资产。

## 调用链与网络分工

1. 服务器 `AMouseRatCharacter::TryCapture()` 校验鼠种定义、非空 `RatId` 和进行中阶段。Deferred Spawn 后，`InitializeWildCapture()` 一次写入服务器局号、`FGuid::NewGuid()`、定义的 `RatId` 与野生来源。个体种子取自 GUID 哈希的低 31 位。客户端通过鼠卡 Actor 的 `COND_InitialOnly` 复制取得该快照。
2. 现有拾取调用先设置角色的持有记录，再设置鼠卡的 Holder。服务端 `OnHolderChanged()` 调用 `TryAddCollectedRatCard()`。GameState 校验同一服务器世界、当前局号、双向持有关系、有效身份、种类键与定义匹配以及野生来源，并按 `InstanceId` 拒绝重复项。数据按值写入，生命周期独立于实体卡。
3. 正式卡入库后，提交 P1 图鉴、设置该卡首次登记标志，并经原有 GameMode 判断是否推进目标和结算。已有进度与阶段委托执行时，库存、图鉴、持有登记和该次对局结算数据均已提交。随后 Host 触发本地库存委托，最后发送原有图鉴表现事件。
4. 客户端只接收复制快照。`GetTeamRatCardInventory()` 返回只读库存，`OnTeamRatCardInventoryChanged` 在本机快照变化时通知。消费者可先绑定，再读一次现值。晚加入客户端通过 GameState 属性获得已有库存。库存和其他复制属性各自更新，消费者从各自的快照读取所需状态。

丢弃和交接沿用原有物理和持有流程。预放测试卡可登记原有图鉴，其无正式身份的记录不会计入库存或目标。胜利前捕获的正式卡可在胜利后首次入库，P1 目标与结果保持终局值。

## 编译与验证

- **UE5.6.1 编译通过。** 移除临时 PIE 验证驱动后，`MouseMouseEditor Win64 Development` 构建成功，退出码 0。
- **P1、P2-A、P2-B 共 9 项自动化测试通过。** 使用最终构建执行 `Automation RunTests MouseMouse.P2B+MouseMouse.P2A+MouseMouse.P1`，退出码 0。非法鼠种定义和空种类键的负例各产生一条预期警告。结构化结果位于 `Saved/Automation/P2B_TeamRatCardInventory/index.json`。
- **双人 Listen Server + Client PIE 通过。** 捕获四张卡后，双方先收到相同的卡片实例快照，库存为零。首次拾取、交接及后续拾取使双方库存依次为 `0 → 1 → 1 → 2 → 3 → 4`。第三条入库时结算胜利，第四条入库时目标仍为 `3 / 3`。Host 的进度、阶段和库存回调均能读取该次已提交的数据，两端各收到四次库存变化通知。
- **晚加入 PIE 通过。** 第四条入库后添加一个客户端。Host、原 Client 和晚加入 Client 的库存四条记录逐字段一致，目标均为 `3 / 3`，阶段均为 `Succeeded`。

PIE 使用现有服务端捕获与拾取入口，由临时驱动分别控制 Host 和 Client 在服务器上的 Pawn。同进程的独立 PIE 世界通过真实网络连接同步，驱动已从交付源码移除。第一次测试将资产名片段误作种类键，停在准备阶段。改用资产的实际字段 `Rat.Normal` 后完整通过。证据见 `Saved/Logs/P2B_TeamInventory_PIE.log` 中的 `P2B-PIE` 记录。
