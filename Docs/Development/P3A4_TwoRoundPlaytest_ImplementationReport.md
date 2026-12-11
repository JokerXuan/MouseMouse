# P3-A4 两局连玩与鼓风机物理互动

当前版本的活捉需要先把鼠打到 10 HP 或以下。出生区的泡泡枪与主路北侧低台操作见 [P3-A5.1 活捉复测](P3A51_LowHealthLiveCapture_ImplementationReport.md)。

## 开发基线与入口

本地 `main` 与通过 `git ls-remote` 核对的 GitHub `main` 均为 `4fd72c7a97a25be838386a3a897b17c21e28b80a`。开始时工作区干净。UE 版本为 5.6.1，Editor 构建目标为 Win64 Development。

P3-A4 开发入口为 `/Game/MouseGame/Maps/Lvl_P3A4_TwoRoundPlaytest`。原围捕关 `/Game/MouseGame/Maps/Lvl_P3A3_ThiefRat` 用于回归。

## 实施顺序

1. 复制围捕关，新关放置局末交互台。走原有 3/3、胜利 HUD 和压片流程，验证 Host 发起、两端换局和资产恢复。
2. 扩展鼓风机的服务端脉冲和受力类型，保留鼠鼠外力状态，在新关用动笼和杂物测试站位变化。
3. 接入团队升级购买，先写同一份快照，再复制余额与解锁结果。验证相邻购买和切局。
4. 将普通吹风、吸风和反喷接入同一风场规则，使用实际 Host 和 Client 输入复测。

## 基线调用链

- 鼠卡。`AMouseRatCardActor::OnHolderChanged` 将正式卡提交给 GameState，再由 GameMode 的 `TryRegisterCollectedRatCard` 核验本局来源并计数。在 3/3 时调用 `FinishRound`，`UMouseRoundHUD` 订阅 `OnCollectionProgressChanged` 和 `OnRoundStateChanged`。
- 压片。`AMouseRatPressActor::ScanIntake` 检查本体来源与可拾取状态，受理后锁住本体。`FinishProcessing` 通过 `AMouseMouseGameState::TryCommitRatChips` 按来源 GUID 去重并入账，随后由 `SaveTeamAssets` 同步保存。下一张地图通过 `InitGameState` 恢复团队资产。
- 吹风。`AMouseMouseCharacter` 把主要操作输入交给所持的 `AMouseRatBlowerActor`。`ServerSetBlowing` 校验持有关系并启动定时器，`ApplyWind` 从服务端视点查找锥内且视线畅通的目标。`AMouseRatCharacter::ApplyExternalHorizontalVelocityChange` 打断拆夹并让偷夹鼠释放夹子。
- 拾取、部署与捕获。E 走 `TryExecuteInteraction` 的距离与视线检查，拾取物通过 `AMousePickupActor::TryClaim` 同步 Holder、Owner 及附着。夹笼通过 `AMouseDeployableCaptureTool` 处理部署与激活，`URatCaptureAreaComponent` 服务端重叠进入 `TryCapture`，产生关联同一 GUID 的鼠卡与本体。

## 可移动对象盘点

- 野生鼠使用专用角色移动和外力恢复处理。玩家使用 CharacterMovement，基线无鼓风机推移。
- 掉落的捕获本体、食物、鼠卡、鼓风机、夹和笼可使用拾取物的根网格物理。被持有时停止模拟并附着。压片中的本体关闭交互和碰撞。现有关卡无单独放置的食物。
- 部署后的夹与笼关闭根网格模拟物理，捕获盒附在根网格上。必须移动工具自身才能让捕获范围一起移动。
- 灰盒墙、地板、压片机、鼠窝、标牌和地标固定。P3-A3 场景没有可动门、推车或滑轨组件。

## 阶段 1 开下一局

新关用原生 `AMouseRoundExit` 实例作为交互台，位于压片机旁。其网格阻挡交互射线，`UTextRenderComponent` 显示操作和旧本体清理说明。交互走现有角色 E 键。GameMode 仅在胜利时接受本机 Host 的请求，并防止重复发起。

`AMouseMouseGameMode::ContinueNextRound` 等待所有已受理的压片批次。等待时停止受理新批次。确定存档成功后走 `UWorld::ServerTravel` 非无缝重载当前地图。新世界重新生成鼠鼠与工具，读取同一团队槽。开局台的 `UPROPERTY(ReplicatedUsing = OnRep_Status)` 让各端看到正在清算、切局或失败反馈。现有 HUD 继续显示新旧世界的对局快照。

首轮回归在笼边拾卡时发现，准星能命中鼠卡露出的碰撞体，原服务器光线却只瞄准卡片枢轴并报告遮挡。`AMouseMouseCharacter::TryExecuteInteraction` 现在先用服务器世界的准星光线确认命中，仍用到目标枢轴的光线兼容远端视角还在更新的情况。两条路径都需要服务端视线可达，交互距离检查共用。

### 局末切局复测

1. 打开 P3-A4，用 `-MouseTeamSaveSlot=独立槽名` 启动编辑器。双人用 **Play As Listen Server** 和两个玩家视口。
2. 捕获三只鼠，用 Client 拾最后一张鼠卡。两端应显示 3/3 和胜利。把还有待加工的一具本体投进压片机。
3. 在压片机旁对着橙色 **NEXT ROUND** 台按 **E**。用 Client 试按时应留在旧局。Host 在批次处理中确认，台面应先显示正在加工，随后两端一起重载。
4. 检查两端为 0/3，确认鼠鼠与工具恢复到新局布置。用 `MouseMouse.DumpTeamSave` 对照上局鼠卡 GUID、图鉴和鼠片。单人由本地玩家操作同一个台。

### 阶段 1 双人实测

`Saved/Logs/P3A4_Stage1_Duo07.log` 使用独立槽 `P3A4_Stage1_Duo07`。有渲染的两个 PIE 视口通过 W、E、Q 和鼠标左键正常移动、拾取、部署和投料。客户端拾第 3 张卡，双方看到 3/3 和胜利。客户端对开局台按 E 后留在旧局，随后搬运并投进最后一具本体。房主在加工中确认，此时余额为 2。服务器写入第 3 枚鼠片后切图，客户端自动加载，双端 0/3，原 GUID 的 3 张卡和 3 枚鼠片保留。鼠和夹笼恢复到下一局初始布置。约 95.8 秒到达检查点，日志第 1592 行记录 PASS。同一次编辑器启动地图检查为 0 错误、0 警告。

单人槽 `P3A4_Stage1_Solo01` 独立复测了误布、回收、正常重布、真实偷夹和吹落、3/3、胜利后投料、加工中确认开局及 0/3 后资产保留。实际输入约 125.9 秒到达检查点。`Saved/Logs/P3A4_Stage1_Solo01.log` 第 1483 行记录 PASS。

最终地图的单人独立槽 `P3A4_Final_SoloPurchase01` 再次通过，走的是购买分支。正常出生后捕鼠拾卡，检查在屏 HUD 的 **3 / 3**，胜利后加工第三具本体，用 E 花 2 鼠片购买，再到开局台按 E。新局 HUD 显示 **0 / 3**，保留原 3 张卡和 1 鼠片，升级可用。`Saved/Logs/P3A4_Final_SoloPurchase01.log` 第 1451 行记录 PASS。

## 阶段 2 普通风场

`AMouseRatBlowerActor::ApplyWindPulse` 复用服务端定时脉冲，在同一个范围查询中检查距离、锥角、可见性和附着关系。鼠保留现有的外力和掉夹处理。玩家经 CharacterMovement 的水平冲量轻推，普通物理道具和无主持有物根据质量改变水平速度。部署夹笼通过 `AMouseDeployableCaptureTool::ApplyWindSlide` 沿有支撑的表面短距离滑移，保持原部署状态，捕获盒随根网格移动，由服务器执行正常的捕获重叠。滑移结束后停用该工具的 Tick。

新关蓝线旁摆了两种重量的可移动箱子，鼠窝前增加笼子靠放挡板，箱子根网格采用 `PhysicsActor` 并启用移动复制。导航已单独重建并保存到 P3-A4 地图。布置参考测试日志 `Saved/Logs/P3A4_WindMap.log` 和 `Saved/Logs/P3A4_WindNav.log`。

`Saved/Logs/P3A4_Stage2_Duo02.log` 的双人 PIE 由 Host 长按左键推移 Client 33.4 cm，Owning Client 与服务器最终位置差 0 cm。交换工具后，Host 正常布笼，Client 吹移空笼 432.9 cm，工具仍为 Armed，Host 可以 E 拾回。轻重箱子的服务器和 Client 最大位置差 1.4 cm。关卡中用原生静态网格实例的 `Static Mesh Replicate Movement` 配置两个箱子。自动化用同一阵风里的轻重箱对照核验质量差异，双人日志的箱子距离来自不同起点和前后两次风。

`MouseMouse.P3A4.WindMovesWorldObjects` 通过。测试由正常部署将笼变成 Armed，验证有遮挡的箱子不受风、轻箱比重箱移得远、停止吹风后笼停下。随后将已布好的笼滑向起初在捕获盒外的鼠，实际重叠只生成一张卡和一具本体。见 `Saved/Logs/P3A4_Stage3_Automation.log`。

最终布置的普通风复测中，Host 第一次同时把鼠吹动 169 cm、把未靠墙的笼吹动 48 cm，笼没有捕获。Client 用 E 取回笼靠墙重布，Host 调整瞄准后用左键完成围捕。该段输入和捕获结果见 `Saved/Logs/P3A4_Final_OrdinaryCombo02.log` 第 1372 与 1397 行。

`Saved/Logs/P3A4_Final_OrdinaryCombo04.log` 第 1400 行记录 Host 用普通风继续推动自然捕获产生的鼠本体和 Client 用 Q 放下的致死夹，位移分别为 469.9 cm 和 83.9 cm，两端状态与位置一致。

`Saved/Logs/P3A4_Final_OrdinaryOcclusion.log` 用双人视口单独复测隔墙。Host 的瞄准射线实际命中主路和侧路之间的固定隔墙，持续吹风时墙另一侧原地静止的轻箱位移小于 4 cm。第 1369 行记录 PASS。

## 阶段 3 团队升级

压片机旁的蓝色 `AMouseBlowerUpgradeStation` 复用 E 交互。关卡实例 `Upgrade Price` 默认是 2，UI 绑定 GameState 的余额、阶段和解锁委托，也在绑定时主动读取当前快照。Host 和 Client 均可购买，可以跳过购买直接到橙色开局台。

`AMouseMouseGameMode::TryBuyBlowerUpgrade` 只接受当前场景的已胜利对局和合法买家。已有解锁时直接返回已购买。新购买在 `UMouseTeamSaveGame` 快照同时扣减余额和设置解锁，经 `WriteTeamAssets` 同步写入后才发布 GameState 变更。GameState 在 `FMouseTeamEconomy` 复制余额、长期解锁和本局可用状态，同一旧局内新购买只改变前两项。新地图的 `InitGameState` 从团队槽恢复购买并启用能力。旧版槽缺少可选标签字段时，解锁值默认是 false。

双人隔离槽 `P3A4_Stage3_Duo01` 通过。正常拿第三张卡后从 2 枚鼠片压到 3 枚，两端同一帧各发出 E 交互。服务器只记一次购买，两端余额 1，能力在当前局仍处于等待。Host 随即换图，新局两端为 0/3、3 张原 GUID 鼠卡和 1 枚鼠片，升级可用。该次试玩亦验证了原始偷夹、Client 吹落、拾回和重布。`Saved/Logs/P3A4_Stage3_Duo01.log` 第 1622 行记录 PASS。

`MouseMouse.P3A4.BlowerPurchaseIsSavedOnce` 覆盖对局未结束、余额不足、磁盘失败时状态原样保留、同帧重复请求、同一快照保存扣款与解锁、新世界恢复。此时全量 MouseMouse 自动化 31 项通过，其中 11 项带警告，0 失败。结果见 `Saved/Automation/P3A4Stage3/index.json`。

## 阶段 4 打嗝吸鼠器

`IA_SecondaryUse` 通过已有 `IMC_Default` 映射右键，`BP_FirstPersonCharacter` 的 `Secondary Use Action` 绑定该资产。角色把 Started、Completed 和 Canceled 交给手中道具。P3-A4 中摆放的 `BP_RatBlower` 实例启用 `Allow Suction Upgrade`，由 `AMouseRatBlowerActor` 检查本局团队解锁快照。左键仍用于普通鼓风。

Owning Client 的 `ServerSetSuction` 发送按下和释放。Server 复核持有、库存动作和解锁，驱动吸风、过载预警、反喷和冷却。吸风将同一风锥内的对象拉向喷口。视点到喷口被墙挡住时以视点开始检查遮挡。`TriggerBackfire` 在阈值时读取服务端瞄准，停止吸风计时器，通过 `ApplyWindPulse` 发出单次向外风力，再进入冷却。服务端保持这次右键按下的标记，直到收到释放。换工具、放下及持有人失效会清除模式与计时器。

鼓风机向各端复制模式和方向。`OnRep_WindMode` 用于更新持续气流、提示音、喷口抖动和 Blueprint 事件。单次 `MulticastBackfire` 给已连接且可见此工具的视口播放反喷声和短气流。`Gurgle Sound` 和 `Backfire Sound` 配置在新关实例，源音效为项目内原创合成。默认吸风距离 750 cm，右键按满 2.1 秒反喷，1.45 秒时预警，冷却 1.15 秒。角度、强度、预警和冷却均可在实例中调整。

第二局先把笼放到绿色练习区靠墙位置。一人用右键把鼠或杂物吸回，提前松手可以保留站位。想用反喷围捕时，听到咕噜声后调整瞄准，让鼠处于持工具者与笼之间。笼被吹偏后可以正常拾回换位置。侧路两箱可单独用于比较吸风和反喷对轻、重物件的影响。

### 阶段 4 双人实测

`Saved/Logs/P3A4_Stage4_Duo02.log` 使用实际购买后的存档副本，从独立的 Editor 进程进入第二局。Host 通过游戏视口提前松开右键，箱子被吸回，双方工具状态回到 Idle。随后 Host 的偏喷滑走侧路空笼，Client 看见冷却，笼仍可用。换到练习区后，Host 回收笼并靠墙重布，Client 在阈值前调整方向，服务端反喷将练习鼠推入真实捕获盒。第三个客户端晚加入后读到 0/3、1 鼠片和生效的团队解锁。日志第 1479 行记录 PASS。测试没有调用工具的捕获接口来制造结果。

`MouseMouse.P3A4.SuctionReleaseAndOneBackfire` 验证吸动、提前松手取消计时、预警、阈值前转向、反喷冷却、持续同一次按键只触发一次，以及放下后清除。结果见 `Saved/Automation/P3A4Stage4Aim/index.json`。

`Saved/Logs/P3A4_LegacyReload.log` 读取真实 P3-A3 旧槽的隔离副本。三个原 GUID 鼠卡、两类图鉴及 3 鼠片保持原值，解锁为 false，本局为 0/3。

### 原 P3-A3 入口回归

`Saved/Logs/P3A4_Final_A3Regression02.log` 从未改动的原关卡以双人 Listen Server 复测。偷夹鼠由 AI 自行拆夹和叼夹。Client 用普通风吹落、拾回并重布致死夹，随后把偷夹鼠吹进正常部署的笼并拾第 3 张卡。两端对局均到 3/3。第 1508 行记录 PASS。

## 文件与编辑器配置

- 关卡 `Content/MouseGame/Maps/Lvl_P3A4_TwoRoundPlaytest.umap` 包括压片机旁的橙色开局台、蓝色升级台、侧路轻重箱、可给笼作支撑的挡板、练习区和输入提示。练习鼠采用 `Content/MouseGame/Maps/P3A4/BP_P3A4_PracticeRat.uasset`，父类是 `BP_P3A3_Normal`，它保留普通鼠 AI 并将练习区的闲逛半径设为 35 cm。原 P3-A3 地图仍是独立入口。
- `Content/Input/Actions/IA_SecondaryUse.uasset` 是 Boolean 操作。`IMC_Default` 添加鼠标右键，`BP_FirstPersonCharacter` 在 Input 类别指定该操作。角色把按下与松开交给当前拾取物的 C++ 虚函数，无需在关卡蓝图中写输入处理。[角色输入](../../Source/MouseMouse/MouseMouseCharacter.cpp) · [拾取物接口](../../Source/MouseMouse/Items/MousePickupActor.h)
- 开局台和升级台分别直接使用 `AMouseRoundExit` 与 `AMouseBlowerUpgradeStation`。两者的网格使用 Visibility 阻挡命中，显示文字由 C++ 更新。换局和购买由 GameMode 校验，团队余额及解锁写入现有 SaveGame 槽。[开局台](../../Source/MouseMouse/Core/MouseRoundExit.cpp) · [升级台](../../Source/MouseMouse/Core/MouseBlowerUpgradeStation.cpp) · [GameMode](../../Source/MouseMouse/MouseMouseGameMode.cpp) · [团队存档](../../Source/MouseMouse/Persistence/MouseTeamSaveGame.h)
- `BP_RatBlower` 的父类是 `AMouseRatBlowerActor`。P3-A4 实例的 `Blower|Upgrade` 类别开启升级并可调半角、距离、预警时间与强度。`Blower|Presentation` 配置 `S_BelchVacuum_Gurgle` 和 `S_BelchVacuum_Backfire` 两个 Sound Wave。其他关卡可独立配置是否启用升级。[鼓风机实现](../../Source/MouseMouse/Items/Tools/MouseRatBlowerActor.cpp) · [可调属性](../../Source/MouseMouse/Items/Tools/MouseRatBlowerActor.h)
- 普通风场用既有 CharacterMovement、Chaos 和部署捕获盒。对关卡物理道具，可在 Details 把根网格设为 Movable、开启 Simulate Physics、使用可查询碰撞并在静态网格实例打开 Static Mesh Replicate Movement。对部署工具可调整 `Allow Wind Slide`、`Wind Slide Response` 和 `Wind Slide Braking`。[滑移和捕获范围更新](../../Source/MouseMouse/Capture/MouseDeployableCaptureTool.cpp)
- `UPROPERTY(ReplicatedUsing=…)` 声明状态接收后的回调，`DOREPLIFETIME` 注册属性复制。Owning Client 用 `UFUNCTION(Server, Reliable)` 请求启停，Server 决定持续受力和反喷，其他客户端用复制状态更新表现。风只判定服务器世界实际查得的对象，结果继续经组件移动或物理复制传给各端。[GameState 复制](../../Source/MouseMouse/Core/MouseMouseGameState.cpp) · [鼓风机 RPC](../../Source/MouseMouse/Items/Tools/MouseRatBlowerActor.h)

## 最终验收

- 移出临时 PIE 视口驱动后，用 UE 5.6.1 编译 `MouseMouseEditor Win64 Development` 成功。见 `Saved/Logs/P3A4_FinalBuild.log`。
- `Automation RunTests MouseMouse` 共执行 32 项，21 项无警告通过，11 项带警告通过，0 失败，0 未运行。三个 P3-A4 用例覆盖移动捕获、购买保存和反喷状态。结果见 `Saved/Automation/P3A4Final/index.json` 和 `Saved/Logs/P3A4_FinalAutomation.log`。
- 最终地图导航重建已保存。交付构建重新打开同一张地图，MapCheck 为 0 错误、0 警告。见 `Saved/Logs/P3A4_FinalNav.log` 和 `Saved/Logs/P3A4_DeliveryEditor.log`。
- 单人和双人闭环通过。购买、重开、吹偏后重试、晚加入和原关回归均用实际 PIE 输入。相关日志列于各阶段。本轮验收环境为本机 UE 5.6.1 单人和双人 Listen Server PIE，并含独立进程读档。
