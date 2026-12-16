# P3-A6 排球鼠鼠与泡泡搬运

> 2026-12-16 修订指引。当前版本的原生物理反击、上方落球、轻放与手持到期规则，以及双人复测记录见 [P3-A6.1 修复报告](P3A61_VolleyBubbleFix_ImplementationReport.md)。下面保留原阶段的实现与验证记录。
>
> 在同一张 `Lvl_P3A6_VolleyRatPlaytest` 中，**E 拿泡泡枪 → 左键包裹 → 短按 Q 放下枪 → E 拿泡泡**。拿到泡泡后，短按 Q 轻放，按住 Q 再松开投掷，或对 `0 < HP ≤ 10` 的装鼠泡泡按左键正式活捉。出生区负 Y 方向的 A/B 练习位可分别尝试仰头轻放和按住 Q 等到期。高台向外放手仍有真实落差。

## 入口与操作

UE 5.6.1，开发基线 `83642fc`。在内容浏览器打开 `/Game/MouseGame/Maps/Lvl_P3A6_VolleyRatPlaytest` 后运行 PIE。关卡复用了泡泡试玩关的出生点、工具、低台、蓝色高台、橙墙、鼠窝、压片机和 **NEXT ROUND** 台，保存了本关的导航数据。三张本局卡来自普通鼠、偷夹鼠和排球鼠。关卡默认入口设置继续沿用项目现有配置。

- 出生区用 **E** 拾泡泡枪。对普通鼠或轻箱按左键发射。靠近自由泡泡按 **E**，原鼠或原箱和外壳一起进入同一个手持槽。短按 **Q** 轻放，长按 **Q** 后松手按瞄准方向投掷。装鼠泡泡在手上按左键尝试活捉，原始生命值须在 `0 < HP ≤ 10`。
- 双人进橙色主路。A 站到试射标记，用泡泡枪瞄准橙色护额的排球鼠。B 站在侧前方的回球标记旁，避开 A 的出射线。排球鼠可以回击任意一个合适目标。B 可横移躲开，只有球实际撞到 B 才会套上控制泡泡。短暂受控时仍可转头，也会被鼓风机推动。
- 验证主动接近时，在排球鼠视线内约 2–5 米放一个自由泡泡，人退到 155 cm 之外。观察排球鼠改道靠近、朝泡泡低头准备，再把整颗泡泡顶走。可换成由另一人把有鼠的泡泡蓄力投向它，确认原鼠仍在泡泡里。低台旁可比较短按、半蓄力和满蓄力。上高台后朝平台外短按 Q 可观察实际坠落。
- 对排球鼠用鼓风机朝橙墙吹。试验场单次撞击伤害上限为 95，撞得够重可把满血排球鼠打到 5 HP。让它进入已经部署的活捉笼，或使用致死夹。回收同一 GUID 的鼠卡与本体，再把本体投入压片机。胜利后由 Host 在压片机旁对橙色 **NEXT ROUND** 台按 **E**，当前地图重载为 0/3。

## 飞行与反击

`URatDefinition::Volley` 控制能力。`DA_Rat_Volley` 的种类键为 `Rat.Volley`，特性为 `Rat.Trait.Volley`。`BP_Rat_Volley` 继承现有练习鼠 Blueprint 和 `AMouseRatCharacter`，复用日常移动、游荡、逃跑和捕获。橙色护额会在准备时下压，在反击方向上伸出。蓝图可响应 `BP_OnVolley` 增加音效或动画。

`UMouseDeflectableFlight` 继承 `UProjectileMovementComponent`。泡泡弹、备用射击玩法 `AShooterProjectile`，以及经 `LaunchPhysicalActor` 抛出的原道具和已捕获本体，都在 `HandleBlockingHit` 中先调用 `TryVolleyFlight`。接受拦截后先替换飞行速度，再返回 `AdvanceNextSubstep`，原 Actor 和组件继续模拟。泡泡包裹、射击伤害和物理停止处理改由 `OnProjectileStop` 执行。对野生鼠泡泡，`UMouseRatMovementComponent::HandleImpact` 在常规角色碰撞处理前调用同一反击入口，下一个移动步继续使用回球速度。飞行组件短暂忽略本次接触的防守者，离开接触后恢复。连续从两面打过来的其他球仍可被反击。

`TryVolleyFlight` 只在服务器执行。候选需持有有效 Controller、处于范围和视线内，出射方向也需离开接触面。它在候选中按权重抽样。默认搜索玩家范围 1250 cm，原发射者权重 1，试玩资产的其他玩家权重 6。找不到目标时按接触法线选择弹开方向。方向确定后随真实物体运动。`GetInstigator()` 保存来源，`FMouseVolleyResult` 的 `Defender`、`Target` 和 `Velocity` 描述这一次反击。带鼠泡泡在角色上保存相应的反击者和目标。回球击中玩家时，泡泡弹通过 `ApplyBubbleControl` 生效，物理道具使用 `ApplyVolleyKnockback`，备用射击弹沿用 `ApplyDamage`。主游戏角色目前没有独立 HP 系统，控制效果由原生角色移动与实际碰撞驱动。

`AMouseRatAIController::UpdateVolleyBehavior` 使用现有 0.25 秒行为计时器。它每 0.5 秒检查约 620 cm 内有视线的自由泡泡，通过 NavMesh 接近，并在近处预备约一个 AI 步长。近身压力或外力会清除这条主动任务，之后沿用游荡或逃跑。被动拦截由每颗飞行物的扫掠碰撞触发，独立于寻路状态和主动顶球间隔。

## 泡泡、捕获与权限

`AMousePackedPropShell` 继承 `AMousePickupActor`。空闲时外壳跟随鼠角色或物理道具，里面的 Actor 维持自身移动。持有时外壳占用角色现有的 `HeldActor` 槽，里面的 Actor 停止角色移动或物理模拟后附着到外壳。放下时重新把外壳挂到原对象，恢复原对象的移动。原本体的 GUID 和捕获元数据跟着原 Actor，压片机用 `CanBePickedUp` 排除包裹中的本体。

自由泡泡按附近支撑面向上浮约 25 cm，水平随机漂移目标速度约 15 cm/s。玩家有足够向前速度且贴近时，服务端赋予带 ±8° 变化的轻推速度，并按时间衰减。强风、蓄力、排球反击和离开高处后切入危险飞行，悬浮控制此时暂停。野生鼠移动组件只记录真实飞行中的最高点和入射速度。强力飞行的泡泡到期后仍能结算撞击。排球鼠可直接吃到风击造成的撞墙伤害，致死结果记录 `Capture.Method.WindImpact`。生命值跨进活捉窗口时会重查重叠的活捉区域。

`AMouseMouseCharacter` 用 Enhanced Input 的 `Started`、`Completed` 和 `Canceled` 分别处理 Q 按下、释放和取消。`ServerStartBubbleDrop` 与 `ServerFinishBubbleDrop` 都校验原外壳仍由同一角色持有。服务端记录开始时刻，用松手时的瞄准做安全位置扫掠，约 0.2 秒内轻放，约 1.2 秒达到 1100 cm/s 上限，起始投掷速度约 350 cm/s。Owning Client 立即画出蓄力条。满蓄力继续等待松手。约 12 秒的外壳寿命从包裹开始计算，末段闪烁，销毁、到期和持有人失效走持物清理。原有普通物品的 Q 输入仍由原处理函数释放。

源码中的 `HasAuthority()` 约束选目标、速度、伤害、持有和捕获。`TWeakObjectPtr` 用来跟踪可能到期销毁的外壳和接触对象，安全读取需检查 `Get()`。`UPROPERTY(ReplicatedUsing=…)` 配合 `DOREPLIFETIME` 复制捕获载荷引用、持有、包裹、受控和准备状态。Owning Client 发出输入 RPC 并绘制即时蓄力，其他客户端从 CharacterMovement、Actor 移动及附着复制和状态回调看结果。一次顶球通过不可靠 Multicast 通知表现。风锥遇到外壳和里面的对象时按同一个实际载荷去重。

捕获走 `AMouseRatCharacter::TryCapture` 和 `CommitCapture`。鼠卡初次拾取经过 `AMouseMouseGameMode::TryRegisterCollectedRatCard`，压片继续通过 `AMouseRatPressActor` 和 `AMouseMouseGameState::TryCommitRatChips`。项目仍用同一规则算产量，服务端存档后发布团队进度和资产。地面夹笼使用原捕获区域。主游戏地图、主 GameMode 和团队存档格式沿用原配置。

## 可调资产和验证记录

- `Content/MouseGame/Data/Rats/DA_Rat_Volley.uasset` 配置主动搜索范围、近身压力、回球速度和队友权重。`Content/MouseGame/Blueprints/BP_Rat_Volley.uasset` 提供鼠种实例，关卡实例可调生命值、威胁距离和撞击伤害。物品包裹时长在 `AMouseBubbleProjectile` 的 `Packed Prop Duration`，鼠包裹时长在 `Bubble Duration`，采样得到的高度和速度随场景支撑面变化。
- 新增原生文件为 `Items/Tools/MouseDeflectableFlight.*` 和 `Rat/MouseRatVolley.cpp`。改动包括 `MousePackedPropShell`、`MouseBubbleProjectile`、`MouseRatBlowerActor`、`MousePickupActor`、`MouseCapturedRatActor`、玩家角色、控制器和交互组件、鼠角色与移动组件、AI、捕获上下文及备用射击弹。新增和更新的服务器自动化位于 `Tests/MouseRoundObjectiveTests.cpp`。
- 构建目标为 `MouseMouseEditor Win64 Development`。自动化入口为 `Automation RunTests MouseMouse`。使用 `-MouseTeamSaveSlot=独立槽名` 隔离 PIE。联机复测用两个玩家、**Play As Listen Server**，用客户端视口实际走到站位测试，服务端和客户端各对照一次工具、HP 与团队 HUD。

### 已执行的真实 PIE

- 单人 `Saved/Logs/P3A6_Solo03.log`。从正常出生点用 E 拿枪、左键射击，排球鼠把泡泡回给射手并实际套住玩家。受控恢复后替换鼓风机，将排球鼠吹撞橙墙至 5 HP。实际布笼捕获排球鼠、致死夹捕获普通鼠和偷夹鼠，拿齐三张卡并压片，包括胜利后的第三具本体。`NEXT ROUND` 通过真实 E 交互重载地图，确认 0/3 和已保存的 3 张卡、3 项图鉴及 3 枚鼠片。
- 双人 `Saved/Logs/P3A6_Duo03.log`。Host 射击，排球鼠回球实际撞中 Client，两端同时显示受控，客户端自动恢复。Client 吹撞排球鼠形成 5 HP，Host 布笼，Client 拾卡和投料。完成三次捕获与压片后，Client 拾第 3 张卡产生胜利。Host 按 E，两端重新进入 0/3，恢复 3 张卡、3 项图鉴和 3 枚鼠片。
- 主动顶球 `Saved/Logs/P3A6_Active01.log`。真实泡泡枪包裹橙墙附近的轻箱。排球鼠由 `Wandering` 进入 `ApproachingBubble`，实际走近后进入 `PreparingVolley`，再把同一个轻箱连同泡泡顶出去。保存的地图重新打开执行 Map Check 为 0 错误、0 警告。
- Client 拾取和蓄力 `Saved/Logs/P3A6_Charge02.log`。客户端实际包裹并用 E 拿起侧路轻箱，按住 Q 期间手持槽继续有效，松开后服务端释放同一个箱子。记录的出手速度约 1100 cm/s。测试发现缩放道具可能遮住外壳的交互射线。修复后外壳保持自己的世界缩放，射线先打到原箱时也可通过包裹关系识别外壳，服务端再次核对关联和可拾状态。

### 正式构建与回归

- 移出临时 PIE 输入驱动后，UE 5.6.1 Win64 Development 编译通过。`Saved/Logs/P3A6_FinalNav.log` 记录最终地图的导航构建和保存，`Saved/Logs/P3A6_FinalMapCheck.log` 记录重新打开地图并执行 Map Check，结果为 0 错误、0 警告。
- `Automation RunTests MouseMouse` 共 40 项通过，0 失败，11 项既有用例带警告。P3-A6 用例覆盖前后相近时间的真实弹道、选择与实际命中分离、原载荷和来源保留、未包裹排球鼠的风击结算、敏感练习鼠轻浮和轻放、半蓄力与上限、到期及失去控制器时的安全释放。报告为 `Saved/Automation/P3A6Final/index.json`。
- 备用 Shooter 变体的飞行物分支经正式编译，手动验收集中在本轮主游戏试玩关。要复测该分支，可在编辑器打开 Shooter 变体的关卡，放入 `BP_Rat_Volley`，用变体自带武器从不同方向打向排球鼠，再对照回球命中后的原有伤害入口。
