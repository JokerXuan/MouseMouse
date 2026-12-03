# 普通鼠鼠 AI 第一轮完善实施报告

## 实现范围

本轮在现有 `AMouseRatAIController` 和 `AMouseRatCharacter` 上增加闲逛、视线感知与安全回窝。食物拾取、持有和鼠窝入账仍走原有方法。捕获区仍捕获野生鼠 Actor，P1 对局和 P2 团队资产规则沿用原有实现。

- `Source/MouseMouse/Rat/MouseRatCharacter.h/.cpp` 保存出生点，提供闲逛和回窝参数。
- `Source/MouseMouse/Rat/MouseRatAIController.h/.cpp` 执行服务端状态切换、路线选择与复查。蓝图可用 `GetFoodBehaviorState()` 读取服务端控制器的当前状态。
- `Source/MouseMouse/Tests/MouseRatAITests.cpp` 添加临时世界测试，使用 Recast 构建用于行为验证的导航网格。

## 状态与调用链

`OnPossess()` 在服务端启动现有的 0.25 秒 Timer。`OnUnPossess()` 清除 Timer 和决策状态。`UpdateFoodBehavior()` 每次按以下顺序处理。

1. `UpdateThreatDetection()` 首先检查玩家。有效威胁打断当前任务，进入 `Fleeing`。`UpdateFleeing()` 尝试离威胁更远的完整路径。失去视线或超过退出距离后，安全计时期间可走完已选逃跑路径。
2. `ResumeFromFleeing()` 按当前携带情况恢复任务。空手鼠进入 `Wandering` 并立即重新扫描食物。携带鼠进入 `WaitingForSafeRoute` 先检查回窝路径。
3. 携带食物时，`UpdateWaitingForSafeRoute()` 负责规划，`UpdateReturningHome()` 负责执行和复查。没有鼠窝或安全路线时保留食物与原有鼠窝归属。路线恢复后进入 `ReturningHome`，到有效距离后调用 `AMouseRatCharacter::TryDepositCarriedFood()`，由 `AMouseRatNest::TryStoreFood()` 验证双方持有关系并入账。
4. 空手且有目标时，`UpdateMovingToFood()` 沿用已有移动和 `TryPickupFood()`。空手且无目标时，`UpdateSeekingFood()` 每秒最多扫描一次可用食物，成功取得目标后切到 `MovingToFood`。其余时间由 `UpdateWandering()` 选择或执行闲逛动作。

旧流程会在没有食物时停下，携带后每次更新都强制进入 `ReturningHome`。现在 `Wandering` 和 `WaitingForSafeRoute` 都能持续多个 Timer 周期。

## 闲逛、威胁与路线

**闲逛。** `PostInitializeComponents()` 记下出生位置。闲逛优先取鼠窝 `DepositPoint`，没有鼠窝时取出生点。AI 投影中心点后用 `GetRandomReachablePointInRadius()` 取候选，拒绝过近或越界的点，再检查从鼠鼠当前位置到候选的完整路径。圈内鼠鼠的路径点都必须位于活动圈内。从远处出生或逃到圈外的鼠鼠可以绕过地形，沿完整路径走回圈内的目标。到达目标后停留 1–3 秒，搜索失败或移动提前终止时按重试间隔再选点。停留使用移动停止表现。

**威胁。** 服务端遍历玩家控制器的有效角色，选择符合距离和视线条件的玩家。首次感知半径 800 cm，当前威胁持续有效的半径 1100 cm，连续失去视线或超出范围 2 秒后恢复任务。视线从鼠鼠的位置发到玩家角色中心，忽略双方 Actor。阻挡 `Visibility` 的静态和动态实体可以遮挡。当前过滤掉模拟物理的组件和高度低于 50 cm 的碰撞组件，墙和闭合货架需有相应场景碰撞。静止玩家同样参与判断。

**回窝。** `FindSafeHomePath()` 先验直接路径。对每一段路线，`IsHomeSegmentSafe()` 先求玩家到线段的最近点，再用视线检查该点及其安全距离范围内的其他采样点。路线预判使用进入半径加 50 cm。直达不可用时，最多尝试鼠窝周围 8 个接近点，分别检查鼠鼠到接近点、接近点到窝的完整路径，选择安全路线中总长度最短的一条。移动使用已经检查过的 `FNavPathSharedPtr`。执行中约每 0.75 秒复查余下路径和备用路线后半段。路线暴露、导航失效或鼠窝变化时暂停，按默认 1.5 秒间隔重新规划。自动导航重算已关闭，新的路径仍需经过安全检查。

`AAIController::RequestMove()` 直接使用通过检查的路径，后续由 `UPathFollowingComponent` 驱动移动。`FNavPathSharedPtr` 让控制器与寻路组件可以共享同一条已验证路径。`FAIMoveRequest` 的容差控制停止位置，拾取与存粮最终仍由已有角色和鼠窝校验。`UENUM(BlueprintType)` 暴露状态类型，`UFUNCTION(BlueprintPure)` 暴露读取接口，`UPROPERTY(EditDefaultsOnly)` 允许在蓝图类默认值调参。运行时状态和路线由服务端控制器保存，各端沿用鼠鼠移动、食物持有和鼠窝存粮复制。

## 编辑器配置

打开 `Content/MouseGame/Blueprints/BP_MouseRat.uasset` 的 **Class Defaults**。

- **Rat → Wandering** 的 `WanderRadius` 为 500 cm，`WanderPauseMin` 和 `WanderPauseMax` 为 1、3 秒，`WanderAcceptanceRadius` 为 40 cm，`WanderRetryInterval` 为 1.5 秒。
- **Rat → Home** 的 `SafeRouteRetryInterval` 为 1.5 秒，`ReturnApproachRadius` 为 650 cm。关卡中的鼠鼠可指定 `HomeNest`，未指定时服务端按需选择最近的窝。
- **Rat → Threat** 沿用 `ThreatDetectionRadius` 800 cm、`LoseThreatRadius` 1100 cm、`SafeTimeBeforeResume` 2 秒及 `FleeDistance` 800 cm。
- 在关卡中按 **P** 检查 NavMesh 是否覆盖鼠鼠、鼠窝的 `DepositPoint` 及侧路。在墙、门、闭合货架上确认实体碰撞阻挡 `Visibility`。想让装饰通透时，可以让其碰撞忽略该通道。
- 在 Output Log 输入 `Log LogMouseMouse Verbose` 查看状态、目标、等待原因、备用路线和恢复日志。屏幕上的移动、停留和存粮可分别在 Host 与 Client 视口观察。

## 验证记录

### 编译和自动化

- UE 5.6.1 Win64 Development 的 `MouseMouseEditor` 构建通过。
- `Automation RunTests MouseMouse` 共 21 项全通过，含新增 AI 测试 4 项，以及 P1、P2-A、P2-B、P2-C、P2-D 的 17 项。新增测试覆盖出生点与鼠窝闲逛、食物打断、双玩家视线和迟滞、定点堵路、返回途中遇到堵路、逃跑保留食物、替代路线和让路后存粮。
- 21 项中有 6 项带警告，来源是回归中的捕获及坏档拒绝用例、无窝测试，以及临时导航世界的 Crowd Manager 提示。测试详情见 `Saved/Automation/OrdinaryRatAI/index.json`。

### Listen Server PIE

使用现有 `Lvl_FirstPerson` 和两个 PIE 实例建立真实网络连接，使用独立存档槽。临时驱动设置玩家和夹具的位置，从 Client 游戏视口送入 **W** 键事件，再从两端读取移动和状态。

- **A、B** 移除食物后观察 60.1 秒，四只鼠都移动了至少 100 cm。所跟踪鼠鼠反复走动和停下，534 次采样都能在 Client 找到对应位置。Client 在无遮挡处靠近时，服务端鼠鼠进入 `Fleeing`。Client 视口走动约 216 cm 时，服务端对应队友移动约 206 cm。见 `Saved/Logs/OrdinaryRatAI_ListenPIE_Final.log`。
- **C、D** 用 PIE 临时实体墙遮挡约 533 cm 外的队友，鼠鼠在安全计时后回到 `Wandering`。携带原面包的鼠鼠在守卫面前持续等待约 30 秒，位置保持稳定。见 `Saved/Logs/OrdinaryRatAI_ListenPIE_Final.log`。
- **E** 两个玩家分开站位触发逃跑。驱动把现有关卡的活捉笼放到可到达的逃跑路段并置为已部署，鼠鼠自行移动进入捕获区。笼子变为 `Triggered`，Client 确认鼠卡和本体关联同一个 GUID `E9F2A521-4D5D-022A-A307-15927DC46824`。见 `Saved/Logs/OrdinaryRatAI_ListenPIE_Final.log`。
- **F** 守卫离开后，鼠鼠恢复回窝，两端存粮均为 1。见 `Saved/Logs/OrdinaryRatAI_ListenPIE_Final.log`。

上述为脚本布置的真实双人 PIE，使用无渲染模式。手工复测仍要用可见的两个窗口，检查实际观察体验及玩家自行布笼、封路和赶鼠的操作节奏。临时验证驱动已移除。

## Windows 编辑器手工复测

若编辑器在编译前已打开，重新启动编辑器以载入本次 C++ 模块。打开 `/Game/FirstPerson/Lvl_FirstPerson`，设 **Number of Players = 2**、**Net Mode = Play As Listen Server**，用 **New Editor Window** 进入 PIE。用临时副本或在 PIE 期间操作布置，原地图无需保存。开发时可设置独立 `-MouseTeamSaveSlot`。

1. **A** 暂时移走所有食物，两名玩家退到感知范围外。一分钟内观察鼠鼠是否多次走动、停顿、换位，围绕窝活动。有需要时清空鼠窝配置并移走可用鼠窝，复测出生点兜底。
2. **B** 在 Client 窗口走入开阔区，距鼠鼠约 500–700 cm，然后站定。鼠鼠应开始逃跑，Host 同时看到其移动。
3. **C** 让 Client 站到有实体碰撞的墙后，保持相近距离。无遮挡的玩家也退开。刚失去视线的鼠鼠经过约两秒后恢复任务。
4. **D** 把面包放在鼠鼠容易够到的位置。玩家站在鼠鼠与鼠窝之间，离鼠鼠超过 800 cm，使正前方回窝路线暴露。堵约 30 秒，观察鼠鼠选侧路，或留在安全位置并持续持有面包。
5. **E** 一人堵主路，一人站到侧路出口，留一条通向开着的活捉笼的逃生方向。确认两人站位能影响鼠鼠的路线，进笼后仍生成本体与鼠卡。
6. **F** 玩家离开通道并退到范围外。确认灰盒鼠鼠恢复回窝并存粮，两端的携带状态消失且窝的存粮值一致。
