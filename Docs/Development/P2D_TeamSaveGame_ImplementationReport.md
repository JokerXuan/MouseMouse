# P2-D 团队资产跨局存档

实施日期为 2026-12-01。开始时工作区干净，远程 `main` 与本地 HEAD 均为 `c4f9e5db9c9422028aaab037d9b457037bbadc74`。项目与适用的祖先目录中未找到 `AGENTS.md`，开发以项目长期指令、项目记忆和 P2-C 报告为基线。[GitHub 基线提交](https://github.com/JokerXuan/MouseMouse/commit/c4f9e5db9c9422028aaab037d9b457037bbadc74)

## 存档内容

本地单人和 Listen Server 房主使用一个默认槽 `MouseMouse_Team`，用户索引为 0。Windows 编辑器中的默认文件为 `D:/Code_UE/MouseMouse/Saved/SaveGames/MouseMouse_Team.sav`。调试命令会打印当前环境下的绝对路径。每次开启新关卡，从盘上恢复团队资产，收卡目标照常从 `0 / 3` 开始。

- `UMouseTeamSaveGame` 的 `SaveVersion` 当前为 1。`RatCards` 直接保存完整 `FRatCardInstance`，包括体征种子、来源、亲本和代数。恢复时逐值复制。
- `FormalCodexCounts` 按稳定 `RatId` 写入正式累计次数。运行时 `TeamRatCodex` 每项同时保留 `CapturedCount` 和 `FormalCapturedCount`。前者包括本局预放卡发现，后者只计正式入库。读档只恢复正式次数，因此未来即使移除亲本卡，也可保留鼠种发现历史。
- `TeamRatChips` 保存全队已结算余额。对局阶段、目标、加工来源去重集合、场景 Actor、未入库卡、本体、加工队列和工具位置均由新关卡重新建立。

## 调用链

1. **开房读档。** `AMouseMouseGameMode::InitGameState()` 在父类初始化后，为当前 GameState 确定本地槽并检查一次文件。没有文件时从空团队开始。已有文件经 `UMouseTeamSaveGame::ReadFromSlot()` 校验签名、CRC32 和对象类型，再由 `AMouseMouseGameState::RestoreTeamAssets()` 校验版本、余额、卡片身份和图鉴。在 `/Game/MouseGame/Data/Rats` 中按 `RatId` 解析定义，全部成功后统一写入 `TeamRatCardInventory`、`TeamRatCodex` 和 `TeamRatChips`，随后通知本机读取资产快照。之后 `StartPlay()` 沿用 `StartRound()` 开局。
2. **拾卡存档。** `AMouseRatCardActor::OnHolderChanged()` 先走 `TryAddCollectedRatCard()` 完成正式库存写入，再经 `RegisterCapturedRat()` 同步增加正式图鉴次数。卡片置首次登记标志后调用 GameMode 的 `SaveTeamAssets()`。这一同步保存发生在目标回调前，因此最后一张触发胜利的卡也已写入。预放卡仍走本局图鉴和发现表现。
3. **压片存档。** `AMouseRatPressActor::FinishProcessing()` 先通过 `TryCommitRatChips()` 消耗本体并计入余额，再调用 `SaveTeamAssets()`。随后清理本体并发布既有本地通知与出料表现。鼠片直接进入团队数据，不要求同源鼠卡已入库。

两次业务提交都调用 `AMouseMouseGameState::ExportTeamAssets()` 生成完整快照，通过 `UMouseTeamSaveGame::WriteToSlot()` 在游戏线程同步写入。连续结算按提交顺序存盘。Windows 先完成同目录临时文件的写入，再替换有效槽文件，替换失败时保留上一份。坏档、未知版本、无效或重复卡片 GUID、无法解析的 `RatId` 会记录原因并在此世界关闭自动保存，原始文件保留。写入失败会记录槽位。[Windows 文件替换 API](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-movefileexw)

客户端通过 GameState 原有属性复制接收资产。库存和余额的 RepNotify 继续用于本机刷新，图鉴快照也包含可读的正式计数。恢复快照直接写值，业务上的首次拾取、发现广播、压片奖励和获胜判定仍由现场操作触发。

## 文件职责

- `Persistence/MouseTeamSaveGame.h/.cpp` 包含版本化值模型、校验和保存槽读写。
- `MouseMouseGameMode.h/.cpp` 控制房主读写、坏档保护状态、开发用备选槽和只读调试命令。
- `Core/MouseMouseGameState.h/.cpp` 拆分图鉴统计，导出并恢复快照，继续复制资产。
- `Items/RatCard/MouseRatCardActor.cpp` 与 `Processing/MouseRatPressActor.cpp` 接入正式拾卡和压片的成功路径。
- `MouseMouse.Build.cs` 添加 AssetRegistry，`Config/DefaultGame.ini` 将鼠种目录纳入 Cook。`Tests/MouseRoundObjectiveTests.cpp` 增加四项 P2-D 测试，沿用旧用例的临时游戏世界。

## Windows 编辑器复测

1. 用开发版编辑器启动项目时添加 `-MouseTeamSaveSlot=P2D_Manual`，给此次复测单独使用 `P2D_Manual.sav`。打开 `Lvl_FirstPerson`，选择 `Play As Listen Server` 与两名玩家。
2. 抓三只同种鼠，只拾第一张卡，并加工后两具本体。房主游戏控制台执行 `MouseMouse.DumpTeamSave`。在 Output Log 中核对 `slot`、`progress`、`live` 和 `disk`，记下第一张卡的 GUID、`RatId`、种子，以及图鉴正式次数 1 和鼠片余额 2。
3. 完全退出房主所在的编辑器进程，再用同一个参数启动并开房。在 Host 和新 Client 执行同一命令，对比原卡和资产。客户端输出服务端副本，房主还会显示磁盘快照和绝对文件路径。此时进度应是 `0 / 3`。
4. 再抓一只同种鼠，拾卡并压片。重开前应有不同 GUID 的两张卡、正式次数 2、鼠片 3，进度 `1 / 3`。完全退出后再次开房，资产数值相同，进度从 `0 / 3` 开始。

开发参数与转储命令在非 Shipping 构建中可用。旧自动化默认跳过存档，新测试为每个用例显式选择唯一临时槽，测试结束清理该槽。

## 编译与自动化

- **UE5.6.1（CL 44394996）编译通过。** 移除临时跨进程验证驱动后，`MouseMouseEditor Win64 Development` 最终构建退出码为 0。
- **17 项自动化全部通过。** P1、P2-A、P2-B、P2-C 共 13 项回归，P2-D 新增 4 项。使用最终构建执行 `Automation RunTests MouseMouse.P2D+MouseMouse.P2C+MouseMouse.P2B+MouseMouse.P2A+MouseMouse.P1`，退出码 0。自动化前后检查了默认槽，未产生默认存档。结构化结果见 `Saved/Automation/P2D_TeamSaveGame/index.json`。
- `CardFieldsAndIndependentCodexRoundTrip` 检查七个实例字段、真实鼠种解析、独立图鉴历史和新局状态。 `FormalPickupAndConsecutivePressSaves` 检查预放卡本局贡献、胜利拾卡和两次连续压片结算。 `RejectedFilesArePreserved` 逐字节验证校验和损坏、高版本、空 GUID、未知鼠种键四种原档文件在实际拾卡后保持原样。 `FailedReplaceKeepsLastSnapshot` 验证 Windows 只读目标导致替换失败时仍可读回上一份余额。
- 共 14 项无警告成功、3 项带预期警告成功。警告来自两项既有捕获负例和 P2-D 的四种拒绝读档负例。

## 实际 Listen Server 和退出进程验证

验收槽是 `P2D_Accept_3da784d7d4c2`。在 Windows 从命令行以 `-game -nullrhi` 启动 UE5.6.1 Listen Server 和独立客户端，客户端通过回环地址连接。临时驱动走实际捕获、权威拾卡和投料计时入口，检查每个进程的 GameState 和落盘快照。最终测试槽和日志保存在 `Saved`，默认槽在验证前后均为空缺。

1. **房主 PID 41236 与客户端 B PID 22592。** 三只同种鼠只拾第一张卡，只加工后两具本体。两端均看到库存 1、`Rat.Normal` 正式次数 1、余额 2、本局 `1/3`。房主记录了三次同步写入，余额依次为 0、1、2。两个进程均正常退出。
2. **第一次重开 PID 39120。** 读档恢复库存 1、正式次数 1、余额 2，本局回到 `0/3`。客户端 C 是独立 PID 40992，使用本地空测试槽参数，连接后从服务端看到同一份资产。
3. **第二局继续捕获。** 拾卡并压片后，房主和 C 都看到库存 2、正式次数 2、余额 3、本局 `1/3`。两个进程再次正常退出。
4. **第二次重开 PID 3980。** 两张卡和正式次数 2、余额 3 均恢复，本局为 `0/3`。

首张 `Rat.Normal` 卡在首次写入、两次重开和客户端副本中保持 GUID `4AE9BCAF-4B13-1C38-560A-A9AD6C0A14B0`、种子 `1160473452`。第二张卡的 GUID 为 `D64E0915-4A79-CBDB-54A3-71981B1A95A6`，种子为 `1592042278`。完整对比见 `Saved/Logs/P2D_CrossProcess_Summary.log`，验收快照为 `Saved/SaveGames/P2D_Accept_3da784d7d4c2.sav`。
