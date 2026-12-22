# P3-A7.1 弹射后的连续空中交互

2026-12-22 · UE 5.6.1-44394996 · Windows Win64 · 基线 `5c2b4fa555dbff8d8b7d05e6d52f622c17ef20e8`

入口为 [Lvl_P3A7_LaunchPadPlaytest](../../Content/MouseGame/Maps/Lvl_P3A7_LaunchPadPlaytest.umap)。本次只改了关卡中 `Controls` 和 `P3A7_Combo` 两处文字。UE 保存后重载核对了文字，场景仍有 161 个 Actor。没有修改几何、导航设置、鼠种、伤害参数、活捉门槛、压片倍率或购买规则。

## 复现和根因

先把两项新测试放到旧实现上运行。隔离报告 `Saved/Automation/P3A71_Repro/index.json` 记录 6 项通过、2 项失败。旧进程退出码仍为 0，因此下文以逐项断言和 PIE 采样为准。

1. 板发射后，普通鼠在上升中撞墙，受到 13.4 伤害，剩余 86.6 HP。此时 Z 速度仍有 516.2 cm/s。稍后向上补风，0.14 秒内 Z 速度从 143.8 降到 6.6 cm/s，只剩重力变化。另一条弧线也未通过下降时的真实回球断言。
2. 服务器把板部署在地面，根组件顶面 Z 为 12 cm。偏离板中心 40 cm 处架设 4 cm 厚的静态薄平台，40 cm 箱子底面 Z 为 56 cm。箱底距板面 44 cm，落在 78 cm 范围内。旧版扫描后板进了 Recovering，平台仍在。

旧链路为 `ScanSurface → Launch → ApplyExternalLaunch → StartImpactFlight → HandleImpact → RecordBubbleImpact → FinishImpactFlight`。最后一步对所有正伤害执行，清了飞行、峰值、泡泡历史和接触记录。旧 `bAwaitingImpactLanding` 只在受伤后等待落地，供 `IsExternalMovementActive` 暂停 AI。它不覆盖撞墙前的正常飞行，也没有被风锥和排球碰撞读取。于是 AI 虽然让出了控制，风机仍把裸鼠送入水平分支，`HandleBubbleFlightContact` 也会直接返回。

## 服务器如何处理一段飞行

| 时机 | 源码与行为 |
| --- | --- |
| 起飞 | [AMouseRatCharacter](../../Source/MouseMouse/Rat/MouseRatCharacter.h) 的 `bImpactFlight` 表示连续外力飞行，`bImpactDamageConsumed` 表示本段已经结算正伤害。删除旧等待标记。[ApplyExternalLaunch](../../Source/MouseMouse/Rat/MouseRatBubble.cpp) 中断寻路、释放偷来的工具，设置部署者为 Instigator。 |
| 非致死墙撞 | [UMouseRatMovementComponent::HandleImpact](../../Source/MouseMouse/Rat/MouseRatMovementComponent.cpp) 先给真实碰撞反击机会。未反击才交给 `RecordBubbleImpact`。同一套 [Evaluate](../../Source/MouseMouse/Rat/RatBubbleImpactSettings.cpp) 按碰撞前法向速度或落差算伤害。只有正伤害才先标记已消耗，再扣 HP、检查低血量笼捕、启动硬直并清当前壳。无伤擦碰不消耗机会。 |
| 空中补风 | [AMouseRatBlowerActor::ApplyWindPulse](../../Source/MouseMouse/Items/Tools/MouseRatBlowerActor.cpp) 仍做服务器距离、风锥和遮挡校验。裸鼠的 `IsInImpactFlight()` 保持为真，进入 `ApplyVolleyWind`，可用三维矢量。仍包裹时走 `ApplyBubbleWind`。普通地面鼠沿用水平受力。补风恢复计时取较晚时刻，避免缩短已有硬直。 |
| 空中反击 | `HandleImpact` 和 `ProcessLanded` 都先调用 `HandleBubbleFlightContact`。命中排球鼠后由 [TryVolleyFlight](../../Source/MouseMouse/Rat/MouseRatVolley.cpp) 选方向与目标，`RedirectBubbleFlight` 暂时忽略防守者并记录回球，下个移动步重放速度。即使从正上方压到胶囊，也能在进入 Walking 前返回。主动接近并顶走自由泡泡仍由 AI 的 `UpdateVolleyBehavior` 处理。 |
| 续飞 | `StartImpactFlight` 仅在进入新飞行时初始化来源、峰值和泡泡历史。风与反击只续接运动，`MoveUpdatedComponentImpl` 仍跟踪更高的峰值。Instigator 与防守者分别记录。后续撞墙、落地仍走正常移动碰撞，伤害入口会跳过本段已结算的鼠。 |
| 再次踩板 | 板会接管来源和部署者，清掉旧回球接触。如果原鼠仍在空中，保留本段伤害锁、峰值和泡泡历史。实际落地后再弹射则有新的一次伤害机会。 |
| 结束 | 真正落地时先尝试反击，再尝试伤害，最后 `FinishImpactFlight` 清理飞行、消耗标记、来源、Instigator、峰值、历史、忽略关系及延迟回球。重新包裹、拿起泡泡和成功捕获也结束旧运动。致死时先锁定来源、倍率、历史和回合，再结束飞行，随后 `ResolveBubbleDefeat → CommitCapture` 成对生成产物。 |

[IsExternalMovementActive](../../Source/MouseMouse/Rat/MouseRatCharacter.cpp) 在包裹、飞行、待结算死亡或恢复计时未到时保持为真。[AI 决策](../../Source/MouseMouse/Rat/MouseRatAIController.cpp) 因而不能在半空抢回路径控制。仅等待硬直结束的地面鼠不会凭空获得三维补风或回球资格。

## 板面遮挡与贴地接触

[AMouseLaunchPad::ScanSurface](../../Source/MouseMouse/Items/Tools/MouseLaunchPad.cpp) 保留服务器的 0.04 秒扫描、140 × 140 cm 板面、78 cm 高度、原物去重与离板重入。只有 Ready、尚未发射、满足 `CanLaunch` 的候选才追加查询。

- `IsSurfaceBlocked` 在原物根碰撞体的 XY 投影下，取物理底座顶面。弹簧装饰会动画，不能作为服务器判据。从包围盒下方向上对组件做 `LineTraceComponent`，优先用实际底面，未命中时用包围盒底部。贴板及跨过底座的贴地箱保留接触容差。
- 对有间隙的目标，从板面查到目标底面内 1 cm。多命中结果中，只拒绝与目标相互阻挡的静态组件或 WorldStatic 物体。板与目标自身被忽略。遮挡者不会让板消耗冷却，也不会把从未发射的箱子标记为已发射。检测按底面投影的竖直线判断，边缘在平台上但投影点悬空的部分支撑不等同于整层平台。
- 实测发现另一个贴地问题。非弹跳的 `UProjectileMovementComponent` 会把贴地箱首次扫掠报告的 `bStartPenetrating=1, PenetrationDepth=0` 当作停止。板现在只对已经交给飞行组件、底部仍触及底座高度的物体做 0.5 cm 向上扫掠，保留头顶碰撞。角色继续使用原来的移动路径。

## 网络与 UE 宏

玩家在本机操作 E、Q、左键、移动和瞄准，部署沿用 `UFUNCTION(Server, Reliable)` 的 `ServerRequestDeploy`。服务器校验持有与放置，`HasAuthority()` 限制扫描及结算。两个飞行标记是服务器 C++ 字段，无新 RPC 或存档字段。客户端通过角色运动复制、`UPROPERTY(ReplicatedUsing=...)` 的板状态、HP 与包裹状态，以及 `DOREPLIFETIME` 注册的持有槽、载荷和防守者还原表现。`UFUNCTION(NetMulticast, Unreliable)` 的回球提示只做表现。

[AMousePackedPropShell::FindForActor](../../Source/MouseMouse/Items/Tools/MousePackedPropShell.cpp) 沿用基线的 `GetPayload() == &Actor` 校验。抱鼠玩家有附着壳，壳的 Payload 仍是鼠。板只对玩家调用 `LaunchCharacter`，已附着的原鼠不会独立起飞。鼠泡泡的可见外壳是原鼠上的 `UMouseBubbleVisualComponent`，壳 Actor 自带的物品球体此时应隐藏。无需修改蓝图节点或鼠种 Data Asset。

## 服务器临时世界自动化

[MouseLaunchPadTests.cpp](../../Source/MouseMouse/Tests/MouseLaunchPadTests.cpp) 在 `WITH_DEV_AUTOMATION_TESTS` 下用 `IMPLEMENT_SIMPLE_AUTOMATION_TEST` 注册。沿用 `FCourt`，以 0.02 秒步长推进临时世界。测试会准备角色位置、鼠种和场地，调用部署、鼓风机或发射接口。飞行伤害和反击都需要实际移动与阻挡接触。这里没有可供观察的独立网络客户端。

| 新用例 | 核对内容 |
| --- | --- |
| `SurfaceObstruction` | 偏心薄平台挡住箱子，连续 12 帧仍 Ready，箱底 56 cm。删掉平台后同一箱子无需离板重入即可起飞。另一个贴地箱从 Z=20 升至 163.2 cm。自由泡泡的原鼠底部始于 Z=74，确认原载荷得到向上速度。旧 `DeployContactAndRecovery` 同时覆盖正常踩板、抱鼠玩家和自由鼠。 |
| `ContinuousFlightAfterWall` | 两条弧线撞墙后均余 86.6 HP。另一名持风机玩家令裸鼠 Z 速度由 143.8 增至 300.4 cm/s。另一路在壳破后由排球鼠接到下降的原鼠，回球 Y 速度约 −653 cm/s。断言部署者不变、寻路空闲、落地不再扣血、无捕获、清理完成。落地后单独调用一次发射接口，真实摔落后余 34.4 HP。 |
| `AirbornePadReentry` | 近墙起跳，鼠落回已经冷却好的板区，尚未接地就再起飞。第二次撞到墙时 Z 速度仍有 594.6 cm/s，HP 保持 64.3。 |

## 双人 Listen Server 实际运行

**程序输入驱动，有渲染的 D3D12 PIE。** 单机同进程，Play As Listen Server，2 人。编辑器载入保存后的目标关卡。每次用不同的 `-MouseTeamSaveSlot=P3A71_<名称>`，已购场景复制此前的隔离档 `P3A7_Duo01.sav`，不写默认团队槽。通过各自视口 `InputKey` 按下和释放 W、E、Q、左键等，控制器设置视角，走实际交互、部署、RPC、物理移动和网络复制。没有通过写 HP、设置飞行标志、改速度或伪造 HitResult 产生验收结果。

[验证摘录](P3A71_Verification.txt) 按文件名给出原始时间戳、输入、两端状态及测试结果。完整采样保留在本机 `Saved/Logs/P3A71_<名称>.log`。同进程的两端记录在一个文件，状态按 Host / Client 顺序写入。服务器独有的飞行资格与 AI 不要求在客户端有同名值。板的 1、3、4 分别代表 Held、Ready、Recovering。

### A　抱着装鼠泡泡直接踩板

双方分别从补给点 E 拿板、长按左键朝 −X 部署在约 (716, −776, 7)，等两端都为 Ready。操作方拿侧路枪，左键射击矮台上的普通鼠，短 Q 放枪，E 拿装鼠泡泡，保持持有按 W 走过板。另一端同步采样。两次均只发射了玩家，发射日志为 `wrapped=0`。从进板前到落地均检查两端的槽位、Holder、原鼠 Payload、共用持物点、壳可见性和玩家未被判成载荷。服务器原鼠没有独立飞行。

| 操作方与日志 | 第 10 次空中采样的玩家中心 Z，Host / Client | 双端同时高于 180 cm 且板在冷却的样本 | 落地 |
| --- | --- | --- | --- |
| Client · `ClientFinal` | 326.7 / 331.4 cm | 26 | 仍持有，壳可见，22.8 秒通过 |
| Host · `HostFinal` | 321.8 / 326.9 cm | 27 | 仍持有，壳可见，21.8 秒通过 |

早期 `HostRide` 依据角色名配对，把客户端里的持风机玩家读成了 Host。改用两端 PlayerState 的 PlayerId 匹配后，交换操作者重跑。采样检查组件状态，不能替代真人对画面遮挡和插值的评价。

### B　自由装鼠泡泡接力

`Split` 按两人分工执行。Host 部署板并拾取鼓风机。Client 拿枪包普通鼠、短 Q 放枪、E 搬运，在板后约 1.4 m 对准板面短 Q。服务器发射 `BP_P3A4_PracticeRat_C_0`，`wrapped=1`，Instigator 是 Host。Host 从 (518, −531) 附近瞄向侧上方吹风。两次脉冲让 Z 速度分别从 271.1 升到 483.0、从 417.7 升到 655.6 cm/s，第二次 Y 速度达到 −845.2 cm/s。两端都确认离手、外壳可见且仍指向原鼠，16 次采样同时处于空中。落差 537.2 cm，练习鼠按既有伤害上限剩 5 HP。

随后 Client 持枪踩板仍保留枪。第三人实际晚加入，三个世界各只有一块 Ready 板，Yaw 分别为 −178.55°、−178.59°、−178.59°。另一次 `RelayFinal` 由 Client 自己部署和送泡泡，Host 补风，同样通过。

### C1　未包裹的普通鼠撞墙后补风

`Wind2` 使用关卡原有南墙，Client 将板朝南放在约 (693, −1202, 7)。拿枪包鼠、放枪、E 搬至板后，等待手里的泡泡自然到期。原鼠落入板区时日志为 `wrapped=0`，100 HP。撞墙后 Z=196.6，剩 83.14 HP。Host 从侧下方瞄准，向场内偏转并按左键，竖直速度由 222.1 升到 402.7 cm/s，水平速度变为 (422.1, 103.4)。两端都读到侧向上升，48 次空中采样后均在 Z=39.11，HP 仍是 83.14，无鼠卡或本体。首次 `Wind1` 沿墙吹，鼠在外围墙拼接处短暂进入地面模式，随后又掉下，未满足脚本对场地地板的要求。这次复测改变了站位和瞄准，保留了原关卡几何。

### C2　撞墙后被排球鼠顶回

`Volley2` 为了让上升段先撞墙、下降段再碰到场内原排球鼠，在输入开始前给两端 PIE 世界各加一个临时 BlockAll 静态碰撞盒。中心 (1211, 85, 313)，半尺寸 (8, 110, 210) cm，底面高于地上防守者。没有把该盒写入关卡，也没有移动防守者。复测同一布局时可在关卡副本中放同尺寸静态方块，或运行专项中的固定碰撞场景。

Host 在约 (1114, 85, 7) 向 +X 部署，短 Q 将装鼠泡泡放上板。原鼠从 100 HP 撞至 89.64 HP，破壳后继续飞。撞墙后约 1.17 秒，两端均出现 `BP_Rat_Volley_C_0` 防守者，原鼠 X 速度分别为 −329.2 / −329.0 cm/s。回球又进入已就绪的板，发生第二次发射，Host 随后用 E 回收板。原鼠再一次被顶回，直至落地，91 次空中采样中保持原部署者，未提前恢复寻路，最终 HP 89.64 / 89.64，0 卡 0 本体。

初版 `Volley1` 在反击后的第二次板发射时重新开放伤害，HP 从 92.72 降至 43.61。根据这次失败修正了 `ApplyExternalLaunch`，保留连续运动的消耗标记，并补上 `AirbornePadReentry`。

### 双人回归

- `Active2` 中 Client 对侧台上的 `P3A61_WindCrate` 开枪，排球鼠主动接近自由泡泡。日志出现 `ApproachingBubble → PreparingVolley → Wandering`，原箱上的飞行组件记录了防守者，壳仍指向同一箱子。首次 `Active` 在拿枪时超时，调整接近路线并选取侧台的练习箱后重跑通过。
- `Charge` 中 Client 用枪包裹练习箱，短 Q 放枪，E 搬原箱，按住 Q 约 1.2 秒后松开。持有期间槽位不变，松手后槽位清空，原箱速度 (996.94, −464.87, −16.33) cm/s。
- `Economy` 从全新的独立槽开始，0 鼠片、无许可、无板。泡泡枪来球被反击，Client 和服务器都确认玩家受控。风吹排球鼠撞墙至 5 HP 后布笼，普通鼠与偷夹鼠用夹。按每张卡的 InstanceId 查找本体的 SourceCardInstanceId，三次分别匹配 `1D230446…`、`F37C619A…`、`41258990…`，每具倍率为 ×1。Client 拾卡并压片，3 卡、3 本体、余额 3。Client 购买后两端余额 0，已解锁、本局不可用。Host 确认下一局，恢复 3 卡、3 图鉴、0 鼠片，双方 0/3、许可可用，补给点各看到同一块 Inactive 板。全程 83.3 秒。×2、×3 结算另由自动化验证。

## 正式交付版本验证

双人验收完成后把临时 `TemporaryPadPIE71.cpp` 移回本机 `Saved/Temp/P3A71/`，恢复原 `MouseMouse.Build.cs`。交付源码没有测试控制台命令和 UnrealEd 依赖。未再改玩法代码。按 [P3-A7 交付版本复测](P3A7_LaunchPad_ImplementationReport.md#交付版本复测) 的构建、隔离槽和命令行参数执行，结果如下。

| 执行项 | 实际结果 | 本机证据 |
| --- | --- | --- |
| MouseMouse Win64 Development | Succeeded | `Saved/Logs/P3A71_Game.log` |
| MouseMouseEditor Win64 Development | Succeeded | `Saved/Logs/P3A71_Editor.log` |
| `Automation RunTests MouseMouse.P3A7` | 9/9，通过 8、带警告通过 1、失败 0、未跑 0 | `Saved/Automation/P3A71_Verify/index.json` |
| `Automation RunTests MouseMouse` | 54/54，通过 42、带警告通过 12、失败 0、未跑 0 | `Saved/Automation/P3A71_Regression/index.json` |
| 目标关卡 `MAP CHECK NODIALOG` | 0 错误、0 警告 | `Saved/Logs/P3A71_MapCheck.log` |

专项警告来自 `LegacyTeamPurchaseAndSupply` 故意把测试槽设成只读，验证写失败不扣款。全量另有无效捕获输入、坏档保护、旧购买写失败、临时世界导航及缺失鼠窝等警告。编辑器在 `Initializing Engine` 之前依然打印两条 `LogAutomationTest: Error: Condition failed`，与 P3-A7 历史记录相同，未定位原因。保存提示文字和 PIE 退出期间出现过 CrowdManager 未找到 Recast 的警告。未改关卡几何，未重建导航。

## 验证边界

没有真人双人手操、人工逐帧目视或听音、跨机器弱网、独立进程联机或打包版实测。双人数据来自程序输入驱动的真实 PIE，外壳可见性取自组件状态。C2 同时有临时世界和临时加墙的双人碰撞记录，未在完全沿用原几何的场地上复现相同回球路径。
