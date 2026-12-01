# P2-C 捕获双产物与鼠片加工

实施日期为 2026-12-01。远程 `main` 与本地基线均为 `e7024b380961a91b51faff620322be4d1cb62d01`。项目目录及祖先目录没有适用的 `AGENTS.md`，本次沿用项目长期指令和项目记忆。鼠卡和鼠片归团队共享。实体持有状态表示当前谁在搬运道具，入库和余额均由 GameState 管理。[GitHub 基线提交](https://github.com/JokerXuan/MouseMouse/commit/e7024b380961a91b51faff620322be4d1cb62d01)

## 代码接入点

- `Capture/RatCaptureTypes.h/.cpp` 定义 `FRatCaptureContext`、`ERatCapturedLifeState` 和本阶段原生 Gameplay Tags。`URatCaptureAreaComponent` 把工具配置传给 `TryCapture(Context)`，成功后保留原有 `OnRatCaptured` 与工具 `Triggered` 路径。无参入口默认产出活体，方式为 `Capture.Method.Unspecified`。
- `Rat/MouseRatCharacter.h/.cpp` 管理两个捕获产物类、局部出生偏移和配对提交。`Rat/RatDefinition.h` 提供默认游戏体重及特性标签，蓝图可以配置。
- `Items/RatBody/` 定义 `FCapturedRatBodyData` 与 `AMouseCapturedRatActor`。本体复用鼠卡 GUID、种类键和种子，另存捕获方式、体重和特性。生命状态与加工状态分别建模。体重默认 `0.35 kg`，用于计价入口。
- `Items/MousePickupActor.h/.cpp` 和 `MouseMouseCharacter.cpp` 在建立持有关系前统一检查 `CanBePickedUp()`。`MouseRatCardActor.cpp` 与 GameState 入库入口也检查可拾取状态。正式卡依旧由首次有效拾取触发 P2-B 入库和 P1 结算。
- `Processing/` 的 `AMouseRatPressActor` 负责投料发现、占用、快照、计时和机器表现。`URatProcessingRules::CalculateRatChipYield()` 接收本体快照和受理时生命状态，有效输入当前按统一的 `FixedChipYield` 计价。
- `Core/MouseMouseGameState.h/.cpp` 提交原料消耗、结算去重和余额，并发布本地余额变化。`UI/MouseRoundHUD.h/.cpp` 绑定通知并在绑定后立即读取余额。`MouseMouse.Build.cs` 增加 GameplayTags。
- `Tests/MouseRoundObjectiveTests.cpp` 为旧夹具配置本体类，补上双产物、加工顺序、统一产量、机器争抢与取消、来源去重用例。

## 真实调用链与复制

1. 服务器捕获区域只处理野生 `AMouseRatCharacter`。捕获成功前仍应用 P1 的对局阶段校验。使用 `bDeferConstruction` 与 `CustomPreSpawnInitalization` 建立两件临时产物，预先设置待提交标志。标志进入基类拾取判定，因此构造、BeginPlay 及 `OnActorSpawned` 回调中的拾取请求也受校验。
2. `InitializeWildCapture()` 设置正式鼠卡身份。随后初始化关联本体，分别 `FinishSpawning` 并确认两件产物和原对局上下文有效。失败时销毁临时产物并释放原鼠的捕获保护。成功时先清除两件产物的门槛，再刷新物理和碰撞，最后放下原鼠携带的食物并删除野生鼠。之后首次拾卡触发胜利属于正常结算。
3. 本体持有、丢弃、交接均用现有角色与拾取 Actor 的双向关系。本地鼠标主动作通过本体拥有者连接请求 `ServerThrow()`。服务器检查 Holder、Owner 与角色 `HeldActor`，用服务器瞄准方向调用 `ReleaseHeldPickup()` 后施加固定速度冲量。若释放后本体已进入加工，投掷逻辑跳过冲量。`OnRep_HolderCharacter` 和本体状态的 RepNotify 共用物理刷新逻辑。
4. 服务器投料区域的重叠事件安排下一帧检查。空闲机器仅接收无人持有、可用并通过结算预检查的本体。占用时快照原料和生命状态、保存预计产量、将本体固定在 `ProcessingPoint`。机器通过单次 Timer 完成一批。机器移除时取消 Timer 并释放未消费本体。忙时进入的其他本体在机器恢复空闲后重新扫描。
5. 加工完成的同一次服务器回调中，`TryCommitRatChips()` 校验本体仍由同一机器处理，按 `SourceCardInstanceId` 去重。服务端先把本体标为 `Consumed`，再写入已结算集合，并将整批预计产量一次性计入团队余额。机器清除占用，销毁本体，随后触发余额通知和出料表现。托盘占位片仅用于显示，玩家在 HUD 上看到余额增加。压片路径可独立于卡片 Actor 与卡库运行。
6. 两个产物分别复制，卡片和本体通过值 ID 关联。`FRatPressState` 复制忙闲、服务器结束时间、受理时生命状态与完成次数，客户端根据快照更新压板和出料指示，并在本地状态变化时触发音效。`TeamRatChips` 用 `ReplicatedUsing` 和 `OnTeamRatChipsChanged` 更新客户端，Host 使用显式本地通知。晚加入通过初始复制读取当前快照，HUD 初始化时主动刷新一次。

## 蓝图与灰盒

- `BP_CapturedRat` 继承 `AMouseCapturedRatActor`，使用原生椭球占位 Mesh、`PhysicsActor` 碰撞和拾取挂点。可通过 `BP_OnLifeStateChanged` 替换活体、死体表现。
- `BP_MouseRat` 的本体类设为 `BP_CapturedRat`。本体和鼠卡的相对偏移分别是 `(0, -42, 12)` 与 `(0, 42, 20)`，单位厘米。
- `BP_RatCage` 的捕获区配置为 Alive 和 `Capture.Method.Cage`。`BP_RatLethalTrap` 使用现有工具的占位外观，捕获区配置为 Dead 和 `Capture.Method.Trap`。
- `BP_RatPress` 继承 `AMouseRatPressActor`，包含 Machine、Intake、Processing Point、Platen、Output Point 和 Output Chip。加工时间为 2 秒，引用 `DA_RatProcessingRules`，每具合格本体为 1 鼠片。灰盒通过压板、托盘占位片和合成音效 `S_RatPressStart`、`S_RatChipOutput` 表现加工和出料。蓝图可用 `BP_OnPressStateChanged` 扩展表现。
- `WBP_RoundHUD` 的任务卡增加 `TeamRatChipsText`，显示“团队鼠片：N”。
- `Lvl_FirstPerson` 的 `P2C_Graybox` 文件夹中新增压片机 `(-215, -1170, 0)` 与致死工具 `(-690, -1200, 103)`。两者靠近原活捉笼。保存并重启编辑器后，再次核验了场景实例的捕获标签、四只鼠鼠的本体类、加工规则与音效引用。打开关卡即可复测。

## 操作复测

1. 打开 `Lvl_FirstPerson`，在 Outliner 选择 `P2C_Graybox` 中的压片机，查看附近的活捉笼、致死工具和鼠鼠。双人测试使用 `Play As Listen Server` 与两名玩家。
2. 按 **E** 拾取捕获工具，按住鼠标左键瞄准可部署地面再松开；等鼠鼠进入已激活的捕获区。用两种工具分别捕获，确认每次有一张卡和一个可搬运本体。
3. 先把一张卡留在原处。用 **E** 拾取其本体，靠近投料台放下，或按鼠标左键投向台面。加工约两秒后读 HUD 增量，再回去拾卡。第二对产物先拾卡，再加工本体。
4. 将两具本体连续投入，验证逐件加工与两次入账；尝试在压板工作时按 **E** 取回。三张鼠卡结算后也可继续加工先前捕获的本体。可用 PIE 的 `Add Client` 检查晚加入状态。

## 后续计价入口

活体溢价、捕获方式、个体体重与特性都应在 `URatProcessingRules::CalculateRatChipYield()` 计算。机器在受理时固定输入与预计产量，结算沿用同一快照。游戏体重使用 `BodyMassKg`，物理模拟质量由 Mesh/BodyInstance 决定。

当前的 `ProcessingDuration` 是压制表现的占位时长，默认 2 秒。后续接入动画时，以同一个服务器完成时点对齐动画末帧和全额入账，客户端按复制状态表现出料。

## 实际验证

- UE5.6.1（CL 44394996）`MouseMouseEditor Win64 Development` 最终交付源码构建成功，退出码 0。
- P1、P2-A、P2-B、P2-C 共 13 项自动化通过，退出码 0。新增四项覆盖建对失败与回滚、加工两种顺序和等待队列、统一产量，以及双机争抢、机器移除和重复来源去重。P1/P2-B 的两个非法输入负例各有一条预期警告。结构化结果见 `Saved/Automation/P2C_CaptureBodyAndRatChips/index.json`。
- Listen Server + Client 实际 PIE 网络连接通过。验证驱动在平整测试道上使用保存过的鼠鼠、活捉笼上下文、致死工具上下文及压片机蓝图。两种上下文分别生成 Alive、Dead 本体及关联卡。驱动将 **E**、**鼠标左键**事件送入 Client 的游戏视口，实际走交互输入、拾取 RPC、所有权复制、投掷 RPC 和物理投料。
- Host 和 Client 在加工期间均读到余额 0。一个客户端在加工中加入并看到忙状态与本体 Processing。结算后各端看到本体消失、压片机空闲、完成次数为 1 且 HUD 显示“团队鼠片：1”。随后加入的客户端也直接读到余额和 HUD。为留出加入窗口，本次 PIE 的实例加工时长设为 15 秒。场景配置为 2 秒。
- 联机功能测试使用 `-NoSound`。音效资产导入与场景引用已在最终编辑器中核验。PIE 驱动已移除。日志 `Saved/Logs/P2C_CapturePress_PIE.log` 中的 `P2C-PIE VERIFIED stage=7` 记录了完成断言。
