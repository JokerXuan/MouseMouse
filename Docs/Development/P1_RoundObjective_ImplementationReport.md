# P1：对局目标、鼠卡收集进度与自动胜利结算开发报告

## 1. 本次实现概况

实施日期：2026-11-23。工程：`D:/Code_UE/MouseMouse`，分支：`main`。开始时 HEAD：`9dbfbb00721ebec2cac0c03fae5c550e4ba36cf8`，提交说明 `Add replicated round state transitions`。本次没有创建 Commit，也没有 Push。

### 开始时的工作区

已执行 `git status --short`、`git branch --show-current`、`git log -1 --format=fuller`。开始时存在以下用户修改，均予以保留：

- `.gitignore`
- `Config/DefaultGame.ini`
- `MouseMouse.uproject`
- `Source/MouseMouse/Rat/MouseRatAIController.h`
- 未跟踪文件 `项目长期指令.txt`

已完整阅读任务指定的全部头文件、实现文件、Build.cs、DefaultEngine.ini 和项目长期指令，并检索调用方。未发现适用的 `AGENTS.md`。以本地源码为准，没有拉取或覆盖远程代码。

### 本次修改及新增文件

- 修改 `Source/MouseMouse/Core/MouseMouseGameState.h/.cpp`：目标快照、复制、通知和只读 Blueprint API。
- 修改 `Source/MouseMouse/MouseMouseGameMode.h/.cpp`：目标配置、权威校验、局内去重、自动胜利。
- 修改 `Source/MouseMouse/Items/RatCard/MouseRatCardActor.h/.cpp`：服务器来源信息及首次拾取接入。
- 修改 `Source/MouseMouse/Rat/MouseRatCharacter.cpp`：对局限制、数据校验、Deferred Spawn、来源初始化及失败保护。
- 新增 `Source/MouseMouse/Tests/MouseRoundObjectiveTests.cpp`：三组真实服务器规则自动化测试。
- 新增本报告。

没有修改 `MouseRatCharacter.h`、捕鼠区、部署工具、基础拾取 Actor、玩家角色、PlayerController、Build.cs、任何 Config 或 Content 二进制资源。UMG 已在现有模块依赖中，无须增加依赖。

### 功能范围

完成 P1-A、P1-B、P1-C 的 C++ 实现：默认 3 张、全队共享、同种可重复贡献、当前局合法捕获卡首次拾取计数、测试卡排除、重复/转交去重、目标达成自动 `FinishRound(true)`、终局冻结及持久状态复制。完成本机构建和 P1-D 的源码核对、自动化测试实现与人工联机验收方案。

Widget Blueprint 尚未创建，双窗口 PIE、真实网络复制、后加入 HUD 显示尚待人工验收。本环境可以启动 UE 命令行并构建，但没有可安全编辑 Widget 图表或操控 PIE 窗口的编辑器工具；没有以文本伪造 `.uasset`。

**开局行为选择：**保留现有 `StartPlay()` 后自动开局，不新增“两名玩家齐备才开始”的大厅规则。两名玩家进入同一服务器即可协作；Host 单独进入也会开始。后加入者继承当前局，不重置目标。

## 2. 原有代码分析

`AMouseMouseGameMode` 原来只在 `StartPlay()` 根据 `bAutoStartRound` 调用 `StartRound()`，再由 GameState 私有 `TryTransitionRoundPhase()` 执行合法状态转换。`FinishRound(bool)` 同样委托 GameState 转换，终局不可重启。已有状态机足够，无须第二套对局系统。

`AMouseMouseGameState` 原来复制 `FMouseRoundState { Phase, RoundId }` 和按 `URatDefinition` 聚合的 `TeamRatCodex`。RoundState 的 RepNotify 广播 `OnRoundStateChanged`，服务器写入时主动调用它。`RegisterCapturedRat()` 维护图鉴种类与数量；`MulticastRatCaptureRegistered()` 只调用 Blueprint 表现事件，并非持久状态。

`URatCaptureAreaComponent` 在服务器 Overlap 后调用 `AMouseRatCharacter::TryCapture()`；只有成功才发 `OnRatCaptured`。部署工具监听此事件，从 Armed 转为 Triggered。工具已有 Held / Inactive / Arming / Armed / Triggered 状态机、服务器部署重算校验、输入端本地预览及状态复制。本次不改变这些行为。

`AMouseRatCharacter::TryCapture()` 原来已有服务器和 `bCaptureInProgress` 防重门，直接 Spawn 卡，再设置 RatDefinition、掉落食物、停止 AI、销毁原鼠鼠。缺少对局阶段和 Definition 有效性检查，普通 Spawn 的卡在 BeginPlay 后才收到身份数据。本次补齐限制并采用 Deferred Spawn。

`AMouseRatCardActor` 继承 `AMousePickupActor`，使用现有物理、移动复制和持有者逻辑。`OnHolderChanged()` 原来在首次进入玩家手中时登记图鉴，用 `bHasRegisteredCapture` 防重，之后广播首次发现/数量。本次保留这一语义，在图鉴成功且置位后请求 GameMode 校验目标。

`AMouseMouseCharacter::TryPickupActor()` 在服务器先检查自己手中是否空闲、卡是否已有人持有，再设置自己的 HeldActor、卡 Owner 和 Holder。两个客户端请求在服务器游戏线程串行执行，先成功者占有卡，后到者因 GetHolder 非空失败。`ServerInteract` 仍经距离、接口和视线校验；没有新增客户端报数 RPC。

## 3. 新增成员及真实调用逻辑

### 3.1 AMouseMouseGameState：保存、复制及通知共享快照

新增 `USTRUCT(BlueprintType) FMouseRatCollectionProgress`：

- `RoundId`：0 表示未开始；开局后与 RoundState.RoundId 一致。用于识别进度属于哪一局。
- `RequiredCount`：开局时从 GameMode 配置固定下来；未开始为 0。
- `CollectedCount`：有效卡累计数量；从 0 单调增加，最多 RequiredCount，终局保留。

三个字段均为 `UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly)`，UHT 能识别，Blueprint 可 Break 结构体读取，但不能通过这些字段更改 GameState。Getter 返回值副本，修改副本也不会修改服务器。

GameState 私有 `CollectionProgress` 使用 `UPROPERTY(ReplicatedUsing = OnRep_CollectionProgress)`，在 `GetLifetimeReplicatedProps()` 中用 `DOREPLIFETIME` 注册。没有 owner-only 条件，整个队伍和后加入客户端均可获得当前值。其生命周期随本次 World/GameState，不持久化到磁盘。

`FOnMouseCollectionProgressChanged` 是动态多播委托，携带完整 `NewProgress` 快照，`OnCollectionProgressChanged` 使用 `UPROPERTY(BlueprintAssignable)`。它是**本地委托**，不传网络；网络由复制属性承担。`OnRep_CollectionProgress()` 无参数，读取当前快照，复制到局部值后打印局号与数量，广播给本机监听者。局部值避免重入监听者改变广播参数的引用对象。

新增 `UFUNCTION(BlueprintPure)`：

- `GetCollectionProgress() -> FMouseRatCollectionProgress`：UI 初始化和每次刷新时读取完整目标快照。
- `GetRequiredRatCardCount() -> int32`：目标值便利 Getter。
- `GetCollectedRatCardCount() -> int32`：已收集数便利 Getter。
- `IsRoundSucceeded() -> bool`：只根据权威 RoundState.Phase 是否为 Succeeded 判断成功，不能用 UI 数量替代胜负。

保留 `GetRoundState()`、`OnRoundStateChanged(PreviousState, NewState)`、TeamRatCodex 和图鉴 RPC。

私有 `TryTransitionRoundPhase(ERoundPhase NewPhase, int32 RequiredRatCards = 0) -> bool` 仍只允许 friend GameMode 调用。原来的合法转换不变：Waiting → InProgress → Succeeded 或 Failed。开局要求目标正数，先提交 RoundState 和对应的 CollectionProgress，然后才触发任何服务器本机回调，确保回调读到一致的局号和目标。结束时不清空进度。对局状态仍调用 ForceNetUpdate 和原 RepNotify；开局另主动调用目标 RepNotify。

私有 `IncrementCollectedRatCount() -> bool` 只能由 friend GameMode 调用。它再次检查 Authority、InProgress、局号匹配、正数目标和未达上限；成功只提交 +1 和 ForceNetUpdate，返回 true。**此处暂不广播本机进度**；GameMode 先处理可能的最终胜利，再主动调用 `OnRep_CollectionProgress()`。这样第三张卡的 UI 回调无法抢先将已完成目标的对局结算成失败。

所有目标写入方法都不是 RPC、不是 BlueprintCallable，不向普通客户端公开。服务器 C++ 赋值不会自动触发 RepNotify，所以开局和每次成功登记都显式通知 Listen Server；客户端由复制触发通知。

### 3.2 AMouseMouseGameMode：规则和最终结果

新增 `RequiredRatCards = 3`：`UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Round|Collection", meta=(ClampMin="1", UIMin="1"))`。在 GameMode Blueprint 的 Class Defaults 中配置，开局使用 `FMath::Max(1, RequiredRatCards)` 防御异常默认值。运行中以 GameState 的快照为准，不动态改变正在执行的目标。

新增 `TSet<TWeakObjectPtr<AMouseRatCardActor>> CollectedRatCards`，仅服务器 GameMode 持有。弱对象键包含对象序列号，销毁后的对象不会因为内存地址复用而误认为同一张卡，也不会阻止卡回收。开局从 Waiting 通过检查后清空；本阶段不存在下一局，集合最终随 World 销毁。

`StartRound() -> bool` 仍是 `UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly)`。验证服务器、GameState、Waiting，清空局内去重，再把配置目标传入现有状态转换函数。重复 Start 不会清空已收集数据。BlueprintAuthorityOnly 只限制 Blueprint 调用环境，C++ 仍有 HasAuthority 实际保护。

新增私有 C++ `TryRegisterCollectedRatCard(AMouseRatCardActor* RatCard) -> bool`，friend 仅授权 RatCard 类调用；不暴露为 UFUNCTION，不接受客户端 RPC。返回 true 表示**本次卡已推进目标**，false 表示不符合目标条件，不表示拾取失败，也不撤销图鉴。

调用时机：RatCard 首次被玩家拾起、图鉴已成功登记、`bHasRegisteredCapture` 已置位，且尚未广播图鉴表现事件时。

检查项目：

1. GameMode / 卡均有 Authority；卡存活、同一 World、RatDefinition 有效，且已通过本卡的图鉴登记门。
2. GameState 有效，当前 InProgress 且 RoundId > 0。
3. 私有 CaptureRoundId 等于当前 RoundId，目标快照局号也相同。
4. RequiredCount > 0 且 CollectedCount 未达目标。
5. Holder 是 AMouseMouseCharacter，且该角色 HeldActor 确实指向此卡。
6. 局内弱对象集合中没有此卡。

成功路径：先加入去重集合 → GameState 提交计数 → 达标则 `FinishRound(true)` → 主动通知服务器本机进度。若内部增量拒绝则移除刚加入的键并返回 false。所有步骤在服务器游戏线程完成，没有异步客户端报数。

`FinishRound(bool bSucceeded) -> bool` 保留原实现，最终结果仍由 `TryTransitionRoundPhase()` 决定。终局以后目标门禁和状态机同时拒绝后续计数/重复结算。未新增自动失败条件，原本开发用的显式 `FinishRound(false)` API 仍合法。

### 3.3 AMouseRatCardActor：保留图鉴一次性语义，独立校验目标

新增私有普通 C++ `int32 CaptureRoundId = INDEX_NONE`。刻意不使用 UPROPERTY：不参与资源序列化、不复制、不暴露 Blueprint，不允许客户端填写。地图放置或普通 Spawn 的卡始终默认无来源。仅 friend `AMouseRatCharacter` 可调用私有来源初始化，GameMode 可读取校验。

`InitializeCaptureSource(int32 InRoundId) -> void`：仅 Authority、BeginPlay 前、未登记图鉴、未设置过来源、InRoundId > 0 且 RatDefinition 有效才写入。由正常 TryCapture 的 Deferred Spawn 路径在 FinishSpawning 前调用，没有任何客户端输入参与。

原 `SetRatDefinition(URatDefinition*) -> void` 仍是服务器 C++ API，额外在卡已盖来源局号或已登记图鉴后拒绝改变身份，避免同一有效捕获卡被运行时换种。未盖章的测试卡仍可在首次拾取前配置定义。RatDefinition 本身仍复制给客户端，用于表现。

`OnHolderChanged(ACharacter* OldHolder, ACharacter* NewHolder)` 仍由基础拾取 SetHolder 在服务器同步调用；客户端 OnRep_HolderCharacter 只负责附件、碰撞、物理，不触发 Gameplay 登记。

调用流程保留：Authority → Super → 新 Holder 为玩家、Definition 有效、未登记 → 找 GameState → `RegisterCapturedRat()` → 成功后置 `bHasRegisteredCapture=true`、ForceNetUpdate → 请求 GameMode 目标校验 → 原 `MulticastRatCaptureRegistered()`。

`bHasRegisteredCapture` 原有的 Replicated / VisibleInstanceOnly / BlueprintReadOnly 属性不变，含义仍为“此物理卡已成功登记图鉴”。它**不代表此卡符合目标**。预放卡首次拾取仍登记图鉴和首次发现；目标拒绝它后也不会把该标志恢复为 false。终局后第一次拾起其他有效卡仍可更新图鉴，但目标进度冻结。这是有意保留的原行为。

来源与去重均随物理 Actor 和本局 World 存活，没有永久库存实例 ID。即使同一张卡丢弃十次、转交其他玩家，也只登记图鉴一次、推进目标最多一次。

### 3.4 AMouseRatCharacter：正常捕获身份的唯一生产入口

未新增类或头文件成员；继续使用现有服务器 `bCaptureInProgress`。它不复制，开始转换前置位，Spawn/完成构造失败时复位；转换成功后原鼠鼠销毁，标志保持 true，阻止同帧多个捕鼠区重入。

`TryCapture() -> bool` 仍由服务器捕鼠区调用。新增 `IsActorBeingDestroyed()`、RatDefinition 有效性、卡类有效性与非 Abstract 检查，以及当前 World 确有 MouseMouseGameMode / GameState 且 InProgress 的检查。失败返回 false，因此工具不会收到 OnRatCaptured，也不会误变为 Triggered。

成功路径记录当前 RoundId → 设置防重 → `SpawnActorDeferred<AMouseRatCardActor>` → `SetRatDefinition` → `InitializeCaptureSource` → `FinishSpawning` → 验证新卡仍有效且对局未在构造中改变 → 原有 dropped 状态初始化、放下食物、清理 CarriedFood、停止 AI 移动、Destroy 原鼠鼠，返回 true。

Deferred Spawn 与 FinishSpawning 均明确指定 `ESpawnActorScaleMethod::MultiplyWithRoot`，使用不含鼠鼠缩放的 Transform，保持原卡 Blueprint 默认尺寸。该签名已核对本机 UE5.6.1 的 World.h / Actor.h 并实际编译。

Definition/卡类/局状态无效时不进入转换；Spawn 失败时不丢食物、不停 AI、不销毁原鼠鼠；卡在 construction/BeginPlay 中被销毁或对局发生变化时清理新卡，原鼠鼠保留。TryCapture 成功才触发工具原有后续事件。

### 3.5 自动化测试文件

新增三个 `IMPLEMENT_SIMPLE_AUTOMATION_TEST`，用 `WITH_DEV_AUTOMATION_TESTS` 包裹，不引入运行时测试管理器，不改变生产 API。测试使用 UE 原生 `FTestWorldWrapper` 创建和释放临时 Game World，加载已有 BP_FirstPersonGameMode / BP_FirstPersonCharacter / BP_TestCard，调用真实 StartRound、TryCapture、TryPickupActor、ReleaseHeldPickup。通过反射配置原本 Blueprint 可配置的默认字段，不伪造私有 CaptureRoundId，不直接修改目标进度。

生成新卡通过测试临时 OnActorSpawned 委托取得，不新增全图扫描。测试直接执行服务器 C++，没有模拟网络连接，不等价于 Host/Client RPC 或复制测试。测试依赖上述现有资产路径，将来重命名资产时应同步更新。

## 4. 完整 Gameplay 调用链

```mermaid
sequenceDiagram
    participant GM as Server GameMode
    participant GS as Replicated GameState
    participant Tool as Server CaptureArea / Tool
    participant Rat as Server RatCharacter
    participant Card as Server RatCard
    participant Player as Server PlayerCharacter
    participant UI as Host / Client HUD
    GM->>GM: StartPlay → StartRound
    GM->>GS: TryTransitionRoundPhase(InProgress, RequiredRatCards)
    GS->>GS: RoundId=1, Progress=(1,3,0)
    GS-->>UI: State replication + local notifications
    Tool->>Rat: TryCapture()
    Rat->>GS: Verify InProgress / current RoundId
    Rat->>Card: Deferred Spawn → definition → private CaptureRoundId → FinishSpawning
    Rat->>Rat: Drop food → stop AI → destroy rat
    Rat-->>Tool: true → OnRatCaptured → Triggered
    Note over GS,Card: Card exists but objective remains unchanged until pickup
    UI->>Player: Local input → existing ServerInteract validation
    Player->>Card: TryPickupActor → SetHolder(player)
    Card->>GS: RegisterCapturedRat(definition)
    Card->>Card: bHasRegisteredCapture=true
    Card->>GM: TryRegisterCollectedRatCard(this)
    GM->>GM: Validate provenance, holder, phase, weak-key dedup
    GM->>GS: IncrementCollectedRatCount
    opt Third valid card
        GM->>GM: FinishRound(true)
        GM->>GS: Existing transition → Succeeded
    end
    GM->>GS: OnRep_CollectionProgress for Listen Server
    Card->>GS: Original codex multicast presentation
    GS-->>UI: Persistent RoundState / CollectionProgress replication
    UI->>GS: Read both current snapshots on either event
    UI->>UI: Update progress; show success from Phase
```

客户端不持有 GameMode。UI 只读 GameState，客户端输入只走原交互/部署 RPC。Simulated Proxy 只接收状态及表现。图鉴 Multicast 即使漏掉、晚加入收不到，也不影响目标、胜负及持久图鉴快照。

## 5. UE5.6.1 Blueprint 配置教程

以下为待在编辑器执行的配置步骤；不是本次已经生成的 `.uasset`。建议关闭旧编辑器后加载新编译 DLL，避免旧 Blueprint 引用缓存未刷新。

### 5.1 GameMode / GameState / 鼠鼠和地图

1. 打开现有 `/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode`，Class Settings 中确认父类为 MouseMouseGameMode。
2. Class Defaults → Game State Class 设为 `MouseMouseGameState`，或继承它的现有 Blueprint；不要设回 GameStateBase。`Round → Auto Start Round` 为 true，`Round → Collection → Required Rat Cards` 为 3。
3. 确认 Default Pawn Class 为现有 BP_FirstPersonCharacter；Player Controller Class 使用继承 MouseMousePlayerController 的现有 Blueprint。如果目前没有此 Controller Blueprint，在 Content Browser → Blueprint Class → All Classes → MouseMousePlayerController 创建 `BP_MouseMousePlayerController`，保留输入 Mapping Context 配置，并设入 GameMode。不要丢弃原 Controller 的输入和触屏设置。
4. Project Settings → Maps & Modes 确认默认 GameMode 是上述 BP。当前 DefaultEngine.ini 已指向 BP_FirstPersonGameMode；还需检查测试地图 World Settings 的 GameMode Override，避免地图覆盖为其他模式。不要额外在 Level Blueprint 重复调用 StartRound。
5. 打开 `/Game/MouseGame/Blueprints/BP_MouseRat`，确认父类 MouseRatCharacter；Class Defaults 中 Rat Definition 指向 `/Game/MouseGame/Data/Rats/DA_Rat_Normal`，Rat Card Class 指向继承 MouseRatCardActor 的有效卡 Blueprint。目前工程有 `/Game/MouseGame/Blueprints/BP_TestCard`，可继续用于捕获生成；是否计目标取决于生成来源，不取决于名称。
6. 若要区分正式卡资产，可在编辑器创建 `BP_RatCard`，父类 MouseRatCardActor，设置 Mesh、材质、碰撞和物理，再设为 Rat Card Class。禁止添加“拾起时自己给目标 +1”的 Blueprint 逻辑。
7. 场景放置至少 4 只有效鼠鼠、现有捕鼠工具、2 个 PlayerStart 和原有导航/地面。额外卡便于测试终局后的拾取。可以额外放置一个 BP_TestCard 验证其不计目标。

### 5.2 创建 WBP_RoundResult

1. Content Browser 在 `/Game/MouseGame/UI` 右键 → User Interface → Widget Blueprint → User Widget，命名 `WBP_RoundResult`。父类 `UUserWidget`，不需要 C++ UI 基类。
2. Designer：Canvas Panel 为根，添加居中的 Border / TextBlock，文本设为“对局成功”。根 Visibility 设置 `Not Hit-Testable (Self & All Children)`，避免阻挡游戏输入。
3. 只展示结果，无须 Tick、RPC、GameMode 引用、切图或输入模式切换。编译保存。

### 5.3 创建 WBP_RoundHUD 的控件与变量

1. 同样创建父类 UserWidget 的 `WBP_RoundHUD`。Canvas Panel → 左上角 TextBlock `TXT_Collection`（勾 Is Variable），默认文本“正在同步目标…”。可再放 TextBlock `TXT_Phase` 显示阶段（非必需）。根设置 Not Hit-Testable。
2. Graph 增加 `BoundGameState`（MouseMouseGameState Object Reference）、`BindRetryHandle`（Timer Handle）、`ResultWidget`（WBP_RoundResult Object Reference）。均为本机 Widget 变量，不勾 Replication。
3. 新建无参数函数 `RefreshRoundHUD`、无参数 Custom Event `TryBindRoundState`；后面分别实现。
4. 从 BoundGameState 拉出 `Bind Event to On Collection Progress Changed`，在 Event 引脚选择 Add Custom Event，命名 `HandleCollectionChanged`，自动带 `NewProgress` 结构体参数；事件执行口直接连 `RefreshRoundHUD`。
5. 同样创建 `Bind Event to On Round State Changed` 的匹配事件 `HandleRoundChanged(PreviousState, NewState)`，执行口也连 `RefreshRoundHUD`。两个事件都重新读取完整当前快照，不以事件参数拼接另一个状态。

### 5.4 初始化和可靠绑定节点

`Event Construct → TryBindRoundState`。不要用 Tick 或 Text 属性每帧绑定。

`TryBindRoundState` 的执行流程：

1. `Get Game State → Cast To MouseMouseGameState`。
2. Cast Failed：`Is Timer Active by Handle(BindRetryHandle) → Branch`。false 时执行 `Set Timer by Event`，Time=0.2、Looping=true，Event 绑定 `TryBindRoundState`，Return Value 保存到 BindRetryHandle；true 时返回。默认 TXT_Collection 保持同步中。这个短时 Timer 只在 GameState 不可用期间存在。
3. Cast Success：比较 `BoundGameState == As MouseMouseGameState`。已是同一对象时跳过重复绑定，清除重试 Timer，再 Refresh。
4. 如果旧 BoundGameState 有效且是另一个对象，用 `Unbind Event from On Collection Progress Changed` 与 `Unbind Event from On Round State Changed`，指定**自己的对应 Custom Event**。不要用 Unbind All Events 清除其他 UI 监听者。
5. `Set BoundGameState = As MouseMouseGameState` → 依次执行上述两个 Bind Event 节点 → `Clear and Invalidate Timer by Handle(BindRetryHandle)` → `RefreshRoundHUD`。

绑定后立即 Refresh 是必须步骤：初始复制可能在 Widget 创建前已经完成，后加入玩家尤其不能只等未来的 RepNotify。GameState 已存在但复制值尚未到达时也先绑定，后续任意一个 OnRep 会再次刷新。

`Event Destruct`：Clear and Invalidate Timer → 若 BoundGameState 有效，则针对自己的两个处理事件分别 Unbind → 若 ResultWidget 有效则 Remove from Parent → 清空两个对象引用。这样再次创建 HUD 不积累监听。

### 5.5 RefreshRoundHUD 节点连接

1. `Is Valid(BoundGameState) → Branch`，false 返回。true：分别调用 `Get Round State` 和 `Get Collection Progress`，保存到函数 Local Variables（各读一次，避免多个 Pure 节点重复展开），然后 `Break MouseRoundState`、`Break MouseRatCollectionProgress`。
2. 检查 `RoundState.RoundId > 0 AND Progress.RoundId == RoundState.RoundId AND Progress.RequiredCount > 0`。true：`Format Text` 使用 `鼠卡收集 {Collected}/{Required}`，两个引脚分别接 CollectedCount / RequiredCount → `TXT_Collection → Set Text`。false 显示“正在同步目标…”；若 Phase 为 Waiting，可显示“等待对局开始”。
3. 结果独立判断：`RoundState.Phase == Succeeded → Branch`，或调用 `Is Round Succeeded`。true 且 ResultWidget 无效：`Create Widget(WBP_RoundResult, Owning Player = Get Owning Player)` → 保存 ResultWidget → `Add to Player Screen(ZOrder=10)`。已有实例时不重复创建。false 时如存在旧结果则 Remove from Parent 并清空引用。
4. 不要用 `CollectedCount >= RequiredCount` 创建胜利结果，也不要调用 GameMode 的 FinishRound。结果只由复制的 RoundState 决定。

**复制顺序处理：**RoundState 和 CollectionProgress 是两个独立属性，不承诺到达顺序。两个委托都调用同一个刷新函数；阶段先到时可以先显示成功，目标文本暂显示同步中，等目标快照到达后更新为 3/3；进度先到时先显示 3/3，直到 Phase 到达才显示成功。任何顺序最终一致，无需客户端状态机或 Multicast 兜底。

### 5.6 在本机 PlayerController 创建 HUD

1. 打开上述实际使用的 Controller Blueprint，新增变量 `RoundHUD`（WBP_RoundHUD Object Reference）。
2. `Event BeginPlay → Parent: BeginPlay`（保留父类触屏初始化）→ `Is Local Controller → Branch`。
3. true → `Is Valid(RoundHUD)`，无效时：`Create Widget(Class=WBP_RoundHUD, Owning Player=Self)` → Set RoundHUD → `Add to Player Screen(ZOrder=0)`。
4. 不使用 Has Authority 来决定是否创建 UI：Listen Server Host 是 Authority 也需要 HUD，远端客户端没有 Authority 也需要 HUD。远端玩家在服务器上的 Controller 不应创建 HUD。
5. 如果已有其他 BeginPlay 逻辑，用 Sequence 接入，保留原输入配置。不要从 GameMode 或每只鼠鼠创建 Widget。

## 6. 验证结果及可重复步骤

### 6.1 实际构建

确认 `D:/UE_5.6/Engine/Build/Build.version` 为 **5.6.1 / CL 44394996**。本机 VS2022 MSVC 14.38.33145、Windows SDK 10.0.22621.0。

实际执行：

```powershell
& 'D:\UE_5.6\Engine\Build\BatchFiles\Build.bat' MouseMouseEditor Win64 Development '-Project=D:\Code_UE\MouseMouse\MouseMouse.uproject' -WaitMutex -NoHotReloadFromIDE
```

结果：**Succeeded，退出码 0**。首次核心构建实际运行 UHT（WarningsAsErrors）、C++ 编译并链接 DLL；加入测试后修正了一个测试文件中的反射查询函数名，使用 UE5.6 的 FindFProperty 后最终测试代码也编译链接成功。产物 `Binaries/Win64/UnrealEditor-MouseMouse.dll`。不把中间失败冒充通过，也没有关闭编译错误检查。

### 6.2 实际自动化运行

执行命令（无界面，不保存 Content）：

```powershell
& 'D:\UE_5.6\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'D:\Code_UE\MouseMouse\MouseMouse.uproject' -unattended -nullrhi -nosound -nosplash -nop4 -stdout -FullStdOutLogOutput '-ExecCmds=Automation RunTests MouseMouse.P1' '-TestExit=Automation Test Queue Empty' '-ReportExportPath=D:\Code_UE\MouseMouse\Saved\Automation\P1' '-abslog=D:\Code_UE\MouseMouse\Saved\Logs\P1_Automation.log'
```

实际运行结果：**三组测试全部 Success，退出码 0**。结构化报告 `Saved/Automation/P1/index.json`：`succeeded=2`、`succeededWithWarnings=1`、`failed=0`、`notRun=0`，完成时间为 2026-11-23 16:20:58（上海时间）。其中 1 条 Warning 来自特意把 RatDefinition 设为无效的负例，内容为 `Capture rejected ... invalid RatCardClass or RatDefinition`，这是预期拒绝日志，该组没有测试 Error。

可核查文件：`Saved/Logs/P1_Automation.log`、`Saved/Automation/P1/index.json`、`Saved/Automation/P1/index.html`。SharedCollectionAndVictory 与 PreplacedCardsAndRepeatedPickup 无测试 Warning / Error；CaptureValidationAndRoundGates 有上述 1 条预期 Warning，Error=0。Saved 内是本地生成验证产物，通常被 Git 忽略；本报告记录最终结果便于代码评审。

原始编辑器启动日志另有框架的两条 `Condition failed`，退出时 SourceControl 对临时 `/Temp` 世界报告目录不在仓库内；这些发生在 P1 用例事件范围之外。未隐瞒或据此宣称“引擎所有日志零错误”；P1 三组的结构化测试状态均 Success，进程退出码为 0。本次只把这些结果认定为服务器规则回归通过，未据此认定网络或 UI 验收通过。

测试组：

- **实际通过** `MouseMouse.P1.SharedCollectionAndVictory`：在两个独立临时世界测试 A 收 2 张/B 收 1 张，以及 B 收 2 张/A 收 1 张；捕获未拾取不计数；第三张自动胜利；重复结算、改写结果、下一局拒绝；提前捕获的第四张卡终局拾取仍可更新图鉴、目标保持 3/3；同种定义聚合为单个图鉴项。
- **实际通过** `MouseMouse.P1.PreplacedCardsAndRepeatedPickup`：普通生成的无来源卡等同预放卡，不计目标但登记图鉴；正常来源卡十次交替拾取/转交仅计一次；另一个玩家尝试取走已持有卡被拒绝；图鉴不重复累加。
- **实际通过（1 条预期 Warning）** `MouseMouse.P1.CaptureValidationAndRoundGates`：Waiting 不能捕获或结算；配置 0 防御性钳制为 1；开局快照局号一致；重复开局拒绝；无效 Definition 不销毁鼠鼠且不加进度；显式失败仍为不可逆终局，终局拒绝捕获。

### 6.3 源码静态检查

- 已核对 `.generated.h` 位置、USTRUCT / UFUNCTION / UPROPERTY / 动态委托的 UHT 可识别性，由真实 UHT 构建进一步验证。
- 已核对目标和阶段均 DOREPLIFETIME，目标修改仅由 GameMode friend 路径执行，来源没有 Blueprint setter、Edit 属性或客户端 RPC。
- 已核对原工具状态机及 ServerRequestDeploy 未改；捕获失败不触发 OnRatCaptured，基础拾取和 ServerInteract 距离/视线校验未改。
- 已核对阶段和进度各自持久复制，HUD 设计不要求通知顺序；晚加入读取完整快照；Host 本地显式 RepNotify。
- 已核对无新增 Tick、Gameplay RPC、全图 Actor 扫描、倒计时或自动切图。
- 本次修改的 7 个生产源码文件 `git diff --check -- <上述文件>` 实际通过，无空白错误；有 Git 的 LF/CRLF 提示，不是编译错误。全仓检查另发现用户原有 `Config/DefaultGame.ini:10: new blank line at EOF`，没有擅自修复该用户文件。
- 最终分支与 HEAD 仍为 main / 9dbfbb00721ebec2cac0c03fae5c550e4ba36cf8；`git diff --name-only -- Content` 无输出，所有用户原有未提交文件仍在工作区。

### 6.4 双人 PIE 场景与状态

以下是真实联机的**待人工验证项**。自动化中的两个玩家 Actor 没有真实网络连接，不能称为 Host/Client 联机通过。

1. **正常捕获三只自动胜利**：双窗口按正常工具部署捕获、拾取三卡；预期双方 0/3 → 1/3 → 2/3 → 3/3，Phase=Succeeded，结果只出现一次。服务器规则有自动化覆盖；实际工具碰撞/窗口 UI 待验收。
2. **Host 两张、Client 一张**：Host 拾起前两张，Client 拾起第三张；预期结果一致。规则中的 A/B 分配有覆盖，跨网 RPC/复制待验收。
3. **Client 两张、Host 一张**：交换贡献者，预期同上；状态同上。
4. **一张卡反复拾取十次**：两端交替丢下拾起，预期始终仅 +1、图鉴该物理卡仅 +1。规则有覆盖，跨网表现待验收。
5. **两玩家同时拾取同一卡**：同时按交互；只一个玩家持有，目标 +1。服务器已持有互斥有覆盖，真实并发 RPC 竞态待验收。
6. **鼠鼠捕获但卡未拾取**：停留 0/3，工具可以 Triggered。规则有覆盖，真实捕鼠工具表现待验收。
7. **预放置测试卡**：拾取可登记图鉴，目标仍 0/3。无来源卡规则有覆盖，地图预放实例待验收。
8. **达成目标后再次拾取**：提前生成第四张合法卡，前三张胜利后再拾第四张，目标仍 3/3；首次图鉴可正常增加。规则有覆盖，跨网待验收。
9. **2/3 时后加入**：先由 Host 收两张，再启动外部 Client 连接。预期新 HUD 初始化即显示 2/3、InProgress；不能重置 Host 进度。仅静态复制/API 检查，尚未真实联机运行。
10. **胜利后加入**：Host 达成胜利后新 Client 连接；预期直接 3/3 与成功 UI，无需新的拾取/Multicast。仅静态复制/API 检查，尚未真实联机运行。
11. **无效 RatDefinition**：使用临时测试 BP 把 Definition 设 None；捕获返回 false、不生成有效卡、原鼠鼠不销毁、工具不因本次失败 Triggered。核心规则有覆盖，工具 Overlap 待验收。
12. **同一鼠鼠受多个捕获区影响**：在编辑器布置两个 Armed 区域重叠，鼠鼠进入；最多一张卡。连续 TryCapture 的服务器防重有覆盖，同帧真实碰撞与两个工具表现待验收。

补充回归：配置目标为 1 或 5；Waiting/InProgress/终局重复 Start/Finish；工具拿起取消布防、丢弃、部署、Triggered 再拾起；玩家胜利后仍可移动；结果不会切图。目标配置/阶段门禁部分有规则测试，完整操作表现仍待编辑器验证。

### 6.5 最短联机验收路径

1. 完成第 5 节两个 Widget 与实际 Controller 的配置，确认 GameState Class 正确。地图至少 4 只有效鼠鼠、2 个 PlayerStart，使用现有工具流程。
2. Play 下拉 → Number of Players=2、Net Mode=Play As Listen Server、New Editor Window (PIE)。首次验收可开 Run Under One Process，最终再关闭它检验多进程行为。
3. Host 正常捕获并拾起两张卡（每次拿新物品前先放下手中物品），确认双方显示 2/3。Client 捕获并拾第三张，确认双方 3/3 和成功；玩家仍可移动，不切地图。
4. 退出重开本局，交换收集顺序。再用一张卡交替拾取十次，验证去重；拾预放卡验证排除。
5. 后加入请用独立进程：Host 打开测试地图 `?listen`，Client 控制台 `open 127.0.0.1:7777`（以实际 Host 端口为准）。分别在 2/3 和 Succeeded 时连接；每个客户端自己的 Controller 创建 HUD，绑定后立即读取快照。
6. 日志筛选 `LogMouseMouse`：`Round 1 collection: 2/3 (Server/Client)`、`InProgress -> Succeeded`。网络可能合并中间属性更新，不要求每个客户端逐次收到所有 +1 通知；最终快照和结果必须一致。

## 7. 风险与后续接口

### 身份边界

RoundId 是当前 World 的对局编号。本阶段从 0 到 1 且终局不可再开始；不同地图/新服务器也可能是 RoundId=1。因此它只能验证卡属于当前对局，不能用于永久唯一标识。CaptureRoundId 则是某物理卡的服务器来源局号，不是卡实例 ID。

未来永久 `RatCardInstanceId` 应由可信服务器产生独立 GUID/持久 ID，结合玩家归属和存储层；不能拿 RatDefinition.RatId（种类 ID）、RoundId、Actor 名称或弱对象地址替代。未来存档读出的卡不应自动拥有当前局捕获来源。

### 团队图鉴和个人库存

TeamRatCodex 是本局 GameState 的团队种类统计与首次发现表现源；当前仍包括合法测试卡的图鉴登记。它不是个人库存，不记录单卡永久归属、交易、属性或存档。个人卡库存以后由权威个人数据层承担，展示/图鉴可以订阅同一服务器收集结果，但不要复用团队 CapturedCount 当作个人卡数量。

本阶段物理卡拾取一次后即永久完成该卡的目标/图鉴登记。未来如果支持消耗、复制、持久化或下一局，需要明确重新定义目标资格并更新去重生命周期，不能仅移除 bHasRegisteredCapture。

### 金币结算接入

未来单卡收益可以在 GameMode 成功登记卡后接入服务器奖励逻辑，并区分“捕获奖励”“目标贡献奖励”“首次发现奖励”的触发条件；预放卡与终局卡不应误领奖励。最终通关奖励应挂到 `FinishRound` **成功转换结果**的服务器分支，用 RoundId/独立结算键防重，再复制玩家货币。不要在客户端 HUD、图鉴 Multicast 或进度 RepNotify 中发币，这些事件会在多端执行、可能合并或因晚加入重复观察。

### 当前明确未实现

- 不重开下一局、不重新初始化终局，不自动失败、不强制倒计时。
- 不实现个人库存、SaveGame、永久实例 ID、金币、商店、经验或奖励系统。
- 不增加大厅就绪/最低人数门槛、会话创建、Steam 联机、断线重连身份恢复或地图切换。
- 不创建大型 C++ HUD 管理器，不修改二进制 Blueprint；Widget 创建与节点配置由第 5 节在编辑器完成。
- 没有宣称真实双客户端网络、延迟/丢包、后加入 UI 或视觉效果已通过测试。

### P2 进入条件

当前 C++ 已有可编译的规则入口和持久复制接口，未发现阻止 P2 代码开发的结构问题。P1 完整体验验收仍以两个 Widget 配置与真实双人/后加入联机测试为门槛；这些未验收项不应被当作“已完成的端到端联机测试”。如果 P2 涉及永久库存或金币，先明确服务器奖励、卡实例身份和持久化边界。
