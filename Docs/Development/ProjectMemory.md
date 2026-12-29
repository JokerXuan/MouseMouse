# MouseMouse 项目记忆

每次开始开发前先读本页，再按任务查阅对应报告并核对当前源码。每次完成后更新本页的阶段状态和验证结果。

## 当前基线

- **P3-A8.4.2 偷夹鼠 · 发条包**（2026-12-30）[A101 原速跟拍](P3A842/Heist_A101.mp4) · [口部近景](P3A842/Grip.png) · [Blender](../../ArtSource/Characters/Rats/Thief/Rat_Thief.blend) · [报告](P3A842_ThiefRat_ImplementationReport.md) · [采样](P3A842/Verification.txt)。原 BP_Rat_Thief 和 DA_Rat_Thief 接入修长体型、眼罩与背包。复用绒团鼠 35 骨、材质和 15 段动作，新增 8 段专属动作。原 AI 与持有系统决定归属和中断，表现层按颚骨咬点更新原挂点。A101 致死夹仍是 68 cm 灰盒，换模型时须重标咬合。三体型通过 Blender 和服务端测试。程序驱动 A101 双人 Listen Server PIE 验证拆夹、搬运、追逃、松口、玩家打断、风机、泡泡、起飞板、落地恢复和捕获本体，另测叼夹时第三人晚加入。A101 与 P3A3 地图检查均为 0 错误 0 警告。Win64 Development 双目标构建成功，全量 69/69，13 项带警告，启动仍有两条 Condition failed。隔离旧争抢用例的随机闲逛后，争抢与咬合各复跑 8 次通过。未做真人双机、弱网、打包及同屏压力测试。暂停在偷夹鼠验收。

- **P3-A8.4.1 普通鼠 · 绒团鼠**（2026-12-29）[A101 第一人称原速视频](P3A841/Blink_A101_FP.mp4) · [动图](P3A841/Blink_A101_FP.gif) · [Blender](../../ArtSource/Characters/Rats/Normal/Rat_Normal.blend) · [报告](P3A841_NormalRat_ImplementationReport.md) · [采样](P3A841/Blink_Verification.txt)。两腮补绒，眼睑新增 LidHalf、LidShut。保留 35 骨、15 动作、三体型。普通鼠首次进入 Fleeing 先观察三个决策间隔，约 0.75 秒，朝可见玩家转身、抬头眨眼再逃跑。服务器决定停顿与路径，复用 Motion、StartedAt 和注视目标复制。换人不续期，外力可打断。脚本驱动 A101 单人 PIE 从玄关走入客厅，原始出生点、鼠自由移动、倍率 1。另测双人 Listen Server，两端均采到 Notice、闭眼和 Flee。三体型各复算 406 帧，Map Check 0 错误 0 警告。游戏与编辑器 Win64 Development 构建成功，全量 68/68，含 12 项带警告，P3A841 四项无警告。启动时仍有两条 Condition failed。未测真人双机、弱网、打包和大量鼠同屏。

- **P3-A8.3.2 队员更衣室**（2026-12-29）在 A101 按 C 打开 [更衣室](P3A832/Menu.png)。实装 WBP_CrewCustomization、可转动缩放的独立预览、11 类部件、染色和随机组合。复用 DA_Crew 和 Dress。服务端校验后由所属玩家写个人档，成功才发布 PlayerState 外观。默认 MouseMouse_Appearance.sav，非 Shipping 用 `-MouseAppearanceSlot=Review01` 隔离，团队另设 `-MouseTeamSaveSlot=ReviewTeam01`。Win64 Development 双目标成功，专项 3/3，全量 64/64，12 项带警告与上次相同。编辑器测试前仍有两条既有 Condition failed。A101 Map Check 0 错误 0 警告。程序驱动验证独立游戏进程退出重开、写失败保护、PIE 持物与部署、[双人换装](P3A832/Listen.png)、第三人晚加入、NEXT ROUND 和跨图恢复。未测真人双机、弱网及 Shipping 包。当前只有一个本机个人档，暂停在更衣室验收。见 [实施报告](P3A832_CrewCustomization_ImplementationReport.md) 和 [验证记录](P3A832/Verification.txt)。

- **P3-A8.3.1 玩家角色样板**（2026-12-29）D 版奶酪队员已通过 `BP_FirstPersonCharacter` 的 C++ 父类进入 A101。原双 Manny 姿势驱动和相机、HoldPoint 保留，外观使用 17 骨 SKEL_Crew、10 个 Socket、七段动画和 Leader Pose。AMouseCrewPlayerState 校验并复制部件 ID 和颜色，不写入团队存档。DA_Crew 有 28 个选项、6 套预设，可用 `CrewPreset 0` 至 `CrewPreset 5`，或放置 Mouse Crew Preview 检查。Win64 游戏与编辑器构建成功，专项 3/3、全量 61/61，12 项带警告与上轮相同，A101 Map Check 0 错误 0 警告。独立存档、程序输入的单人和双人 Listen Server PIE 实测移动、跳跃、枪、风机、书、两套换装、晚加入及三端俯瞄抓握。未做真人双机与弱网测试。个人外观保存与更衣室进展见 P3-A8.3.2。见 [实施报告](P3A831_PlayerCharacter_ImplementationReport.md)、[Blender 源文件](../../ArtSource/Characters/Player/Crew.blend)、[联机实拍](P3A831/TeamTool.png) 和 [验证记录](P3A831/Verification.txt)。

- 项目使用 UE5.6.1。常用本地构建目标为 `MouseMouseEditor Win64 Development`。
- **P1 对局目标**已接入服务器捕获、鼠卡首次拾取、团队目标进度复制和自动胜利判定。`MouseMouse.P1` 覆盖现有规则。见 [P1 对局目标报告](P1_RoundObjective_ImplementationReport.md)。
- **P1 界面**使用 `WBP_RoundHUD` 和 `WBP_RoundResult`。本地控制器创建 HUD，HUD 通过 GameState 快照和委托更新。单人、双人及后加入验证见 [P1 HUD 报告](P1_HUD_ImplementationReport.md)。
- **P2-A 鼠卡个体结构**已新增 `FRatCardInstance`。共享的 `URatDefinition` 描述鼠种，个体结构通过相同的 `FName RatId` 标记种类，并以 `FGuid InstanceId` 区分每张卡。来源、种子、双亲 ID 和代数已具备字段。2026-11-30 完成 UE5.6.1 编译，新增 3 项与 P1 回归 3 项均通过。见 [P2-A 实施报告](P2A_RatCardInstance_ImplementationReport.md)。
- **P2-B 团队共享库存**由服务端在正常捕获时创建个体，首次有效拾取按 GUID 入库。GameState 复制快照供 Host、Client 和晚加入读取。普通鼠种资产 `DA_Rat_Normal` 的种类键为 `Rat.Normal`。2026-11-30 通过 UE5.6.1 编译、9 项自动化以及双人和晚加入 PIE。见 [P2-B 实施报告](P2B_TeamRatCardInventory_ImplementationReport.md)。
- **P2-C 捕获双产物与鼠片**已接入。服务器生成同源 GUID 的可搬运本体和独立鼠卡，压片机按来源 GUID 单次入账。本体记录活／死、捕获方式、游戏体重、种子和特性。默认每具合格本体加工两秒得 1 鼠片。HUD 读 GameState 共享余额。2026-12-01 通过 UE5.6.1 编译、13 项自动化、Client 视口拾取和物理投料，以及加工中和结算后的晚加入。见 [P2-C 实施报告](P2C_CaptureBodyAndRatChips_ImplementationReport.md)。
- **P2-D 团队存档**已接入。房主默认槽为 `MouseMouse_Team`。正式拾卡和压片结算后同步保存完整鼠卡个体、按 `RatId` 独立累计的正式图鉴和鼠片余额。新局初始化恢复快照，进度重新从零开始。2026-12-01 通过 UE5.6.1 编译、17 项自动化、两次真退出重开和独立客户端联机。见 [P2-D 实施报告](P2D_TeamSaveGame_ImplementationReport.md)。
- **普通鼠鼠 AI 第一轮**已接入。服务端每 0.25 秒更新，优先处理 `Fleeing`，有食物时按 `WaitingForSafeRoute`、`ReturningHome` 执行回窝，空手时在寻食、追食与 `Wandering` 间切换。默认围绕鼠窝 `DepositPoint` 或出生点 500 cm 闲逛，走到点后停 1–3 秒。威胁保留 800 / 1100 cm 迟滞和两秒安全时间，使用场景视线判定。回窝检查路径线段、找备用接近点，受阻时默认每 1.5 秒重试。2026-12-03 UE5.6.1 编译、4 项 AI 自动化和 17 项 P1–P2-D 回归通过。`Lvl_FirstPerson` 双人 PIE 的脚本实测验证了四只鼠闲逛、Client 移动输入、墙后遮挡、30 秒堵路、入笼双产物复制及两端存粮。手工布笼和视觉观察步骤见 [普通鼠鼠 AI 实施报告](OrdinaryRatAI_ImprovementReport.md)。

- **P3-A1 捕鼠鼓风机**已接入。`BP_RatBlower` 位于 `Lvl_FirstPerson` 压片机旁的 `P3A1_Graybox`。复用 E 拾取和左键按住，服务端每 0.1 秒依服务器瞄准判定 1000 cm / 半角 30° 的风锥，水平限速默认 700 cm/s。野生鼠受力时暂停寻路，最后一次受风后约 0.4 秒重新决策，原有持有和捕获规则继续工作。可吹动无主的物理食物和可用本体。2026-12-03 UE5.6.1 编译通过，24 项自动化全通过。可见双人 PIE 验证正常布笼、Client 持续转向吹入笼、晚加入和断连收风，Host 与 Client 各看到 1 张团队卡、1 鼠片。单人部署和吹捕也已验证。见 [P3-A1 实施报告](P3A1_RatBlower_ImplementationReport.md)。

- **P3-A2 偷夹鼠鼠**已接入。 `DA_Rat_Thief` 的种类键为 `Rat.Thief`， `BP_Rat_Thief` 共用现有角色和 AI。服务器检查捕获盒外的侧向或后向路径，确认拆除后关闭致死夹并附着，受风或到安全位置时释放为 Inactive。通用拾取接口同步清理 Holder、Owner、附着和角色持有引用。 `Lvl_FirstPerson` 的 `P3A2_Graybox` 提供鼠鼠、夹、笼、鼓风机、鼠窝、压片机和部署标记。2026-12-04 UE5.6.1 编译通过，29 项自动化全通过。有渲染双人 Listen Server PIE 跑通实际布置、AI 偷夹、风力追回、入笼、拾卡和压片，并复测鼓风机和致死夹断线交接。独立新进程恢复了 `Rat.Thief` 的同 GUID 卡片、图鉴和鼠片。见 [P3-A2 实施报告](P3A2_ThiefRat_ImplementationReport.md)。

- **P3-A3 偷夹鼠围捕**保存为独立关卡 `/Game/MouseGame/Maps/Lvl_P3A3_ThiefRat`。绿色前区教学，橙色主路试夹追鼠，蓝色侧路绕行布笼。两只普通鼠与一只偷夹鼠提供 3 张本局目标卡。2026-12-08 验证单人误布回收通关、双人侧路与主路分工、Client 吹落及重布并拾第 3 张卡、晚加入、断线后接手及跨进程恢复。本局重开为 0/3，长期库存、图鉴和鼠片从隔离槽恢复。29 项自动化通过。见 [P3-A3 实施报告](P3A3_ThiefRat_PlaytestReport.md)。
- **P3-A4 两局连玩与鼓风机物理互动**使用独立入口 `/Game/MouseGame/Maps/Lvl_P3A4_TwoRoundPlaytest`。胜利后仍能压片，Host 用 E 确认下一局，服务器等待已受理批次并保存团队资产，Client 自动随行。普通风能推动角色、可移动物品和部署夹笼。局末蓝台默认 2 鼠片解锁打嗝吸鼠器，团队从下局起可右键吸风，持续按住则预警并反喷一次。2026-12-10 单人及双人 Listen Server PIE 通过。覆盖同帧购买只扣一次、普通风吹偏后重试、提前松开吸风、偏喷、调整后反喷入笼和晚加入。真实 P3-A3 旧存档恢复及原关偷夹链通过。UE 5.6.1 Win64 Editor 编译成功，最终关卡检查 0 错误、0 警告，32 项自动化通过。见 [P3-A4 实施报告](P3A4_TwoRoundPlaytest_ImplementationReport.md)。

- **P3-A5 泡泡打包枪与碰撞击败**使用独立入口 `/Game/MouseGame/Maps/Lvl_P3A5_BubbleImpactPlaytest`。服务端管理泡泡弹道、鼠鼠 100 HP、包裹、碰撞前速度和有效下落高度。正常交互 E 可活捉泡泡鼠，鼓风机可三维推动泡泡鼠，也可拨动飞行泡泡。生命值归零时锁定最后一击，随后成对生成鼠卡和同 GUID 的本体。普通摔落 ×1、重撞墙 ×2、高坠 ×3，旧本体按 ×1，压片机继续按来源 GUID 入账和保存。2026-12-10 UE 5.6.1 Editor 编译与 35 项自动化通过。实际单人活捉和轻摔复打、双人互换装备、HP 复制、×2 和 ×3 转手结算及 P3-A4 联机回归均通过。见 [P3-A5 实施报告](P3A5_BubbleImpact_ImplementationReport.md)。

- **P3-A5.1 低血量活捉**在服务端 `CommitCapture` 统一要求 Alive 结果满足 `0 < HP ≤ 10`。满血仍可被泡泡包裹，血条下方用复制的 HP 显示门槛或 E 活捉。活捉笼拒绝高血量鼠后保持 Armed，受伤跨入门槛时重查仍在范围内的鼠。P3-A5 侧路低台，以及 P3-A3、P3-A4 主路北侧的低台，均可把满血演练鼠一次吹落至 5 HP。2026-12-11 UE 5.6.1 编译和 37 项自动化通过，实际 PIE 验证三个关卡的 E 活捉、P3-A5 双人笼捕及同帧 E 只生成一对产物。复测步骤见 [P3-A5.1 实施报告](P3A51_LowHealthLiveCapture_ImplementationReport.md)。

- **P3-A6 排球鼠鼠与泡泡搬运**使用独立入口 `/Game/MouseGame/Maps/Lvl_P3A6_VolleyRatPlaytest`。`Rat.Volley` 能主动接近自由泡泡并顶走，也会拦截飞行物，把原物按实际碰撞反击给射手或队友。玩家 E 拾起装鼠或装物泡泡，短按 Q 放下，长按 Q 蓄力后松手投掷。装鼠泡泡持有时左键活捉依然要求 `0 < HP ≤ 10`。飞行后撞击和风击使用同一套伤害评估，未包裹的排球鼠可被吹撞墙并入地面活捉笼。2026-12-11 在 UE 5.6.1 实际单人和双人 PIE 跑通三只鼠的捕获、拾卡、压片和新一局资产恢复，验证 Client 实际被回球击中、Client 拾取与蓄力投掷及主动顶球。正式编译、40 项自动化和 Map Check 通过。见 [P3-A6 实施报告](P3A6_VolleyRat_ImplementationReport.md)。

- **P3-A6.1 空中反击与泡泡释放**沿用 `/Game/MouseGame/Maps/Lvl_P3A6_VolleyRatPlaytest`，新增 A/B 练习位、裸箱平台和近距反弹墙。服务端在排球鼠附近检查离地刚体，真实扫掠命中才反击，支持风吹裸箱、撞墙后的二次飞行和从正上方落下的装鼠泡泡。手持时外壳与原物共用持物点，只占一个槽。**E 拿泡泡枪 → 左键包裹 → 短按 Q 放枪 → E 拿泡泡**。短按 Q 按身体和局部支撑轻放，蓄力松手按视线投掷。手持到期也检查支撑，台外零初速仍记录落差。2026-12-16 UE 5.6.1 正式构建、导航保存及 Map Check 通过。5 项定向、45 项全量均通过，11 项既有用例带警告。双人 Listen Server PIE 跑通双方搬运、轻放、投掷和到期，真实回球命中 Client，三次捕获、拾卡、压片和 NEXT ROUND 后双方 0/3、恢复 3 卡 3 图鉴 3 鼠片。另实测 Client 吹裸箱离台，双方均看到原箱被顶回。见 [P3-A6.1 修复与验证报告](P3A61_VolleyBubbleFix_ImplementationReport.md)。

- **P3-A7 鼠鼠起飞板与组合捕鼠**使用独立入口 `/Game/MouseGame/Maps/Lvl_P3A7_LaunchPadPlaytest`。旧存档的板许可默认关闭。胜利后花 3 鼠片买团队许可，保存后解锁，下局由服务器在 TEAM SUPPLY 发 1 块，晚加入不增发。E 拿板，长按左键预览，松开沿箭头部署，Q 丢弃保持未部署。玩家、三种鼠、自由泡泡、箱子和可用本体均可起飞。板发射记 `Capture.Method.LaunchPadImpact`，风和反击保留来源与峰值，泡泡残留单独记录。2026-12-18 UE 5.6.1 Win64 Development 游戏及编辑器构建通过，导航已保存，Map Check 0 错误、0 警告。专项 6 项、全量 51 项通过，12 项带警告。程序输入驱动的单人和双人 Listen Server PIE 验证首局压片购买、换局单板、双方换手送装鼠泡泡上板、补风、回球命中、误踩、登高和晚加入。最后修复手持泡泡时玩家被误过滤的问题，正式构建和自动化已复测。见 [P3-A7 实施报告](P3A7_LaunchPad_ImplementationReport.md) 和 [验证摘录](P3A7_Verification.txt)。

- **P3-A7.1 连续空中交互**沿用 `Lvl_P3A7_LaunchPadPlaytest`，只更新两处提示文字。服务器用 `bImpactFlight` 维持到落地的飞行资格，`bImpactDamageConsumed` 限制本段只结算一次正伤害。非致死墙撞后仍能补风、被顶回，空中再次进板也不重复扣血。板按原物底面检查静态遮挡，并处理贴地箱的零深度接触。2026-12-22 游戏和编辑器 Win64 Development 构建成功，专项 9/9、全量 54/54，分别 1、12 项带警告，Map Check 0 错误、0 警告。程序输入驱动的双人 Listen Server PIE 通过双方抱鼠踩板、分工送泡泡补风、裸鼠撞墙后补风、撞墙后回球、晚加入、三鼠捕获压片及购买换局。回球场景在 PIE 开始时临时加墙，未存入地图。未做真人手操。见 [P3-A7.1 报告](P3A71_ContinuousFlightFix_Report.md) 与 [验证摘录](P3A71_Verification.txt)。

- **A101 住宅初版**是第一张正式可玩灰盒，手动打开 `/Game/MouseGame/Maps/Lvl_A101_House`。初版保留原启动地图和全部测试关。扩容前八区净面积 134.55 ㎡，主循环为客厅、厨房、储物间、走廊、客厅，次循环经走廊、卧室回客厅。7 扇房门及冰箱门、洗衣机盖复用 `AMouseHingedDoor`，35 件杂物复用持有槽。地图局部动态导航，三处鼠窝及隐藏点、三种共 4 只鼠、目标 3 卡，许可和下一局补给沿用原团队规则。2026-12-22 正式 Win64 游戏与编辑器构建通过，Map Check 0 错误 0 警告，专项 2/2、全量 56/56 成功，12 项带警告。程序输入单人 PIE 连走两循环与支线，双人 Listen Server PIE 验证门、持物、晚加入、夹笼、包裹和回球、三鼠压片、购买换局及起飞。双人操作使用受控起点，未做真人完整两局。见 [A101 实施报告](A101_House_Graybox_ImplementationReport.md) 和 [实测摘录](A101_Verification.txt)。

- **P3-A8.2.1 客厅视觉样板**于 2026-12-28 保存到 `/Game/MouseGame/Maps/Lvl_A101_House`。当时只更新 7 × 6 m 客厅，其他七区保留灰盒，待用户审图后再决定是否推广。[Blender 源文件](../../ArtSource/A101/A101_Lounge.blend) 含 20 个原创网格，UE 资产在 `/Game/MouseGame/Environment/A101/`。可见家具和阻挡体分开，茶几底净高从 44 调为 79.5 cm，桌腿参与导航，原五件 AMouseHouseholdProp 换模并调整质量与简单碰撞。无正式源码或蓝图逻辑改动。已重建导航，Win64 游戏和编辑器构建成功，Map Check 0 错误 0 警告，专项 2/2、全量 56/56 成功，12 项带警告与灰盒基线一致。程序输入单人和双人 Listen Server PIE 覆盖进门、鼠实际穿桌绕沙发、电视柜通路、杂物投放、夹笼部署、踩板起飞、泡泡推抱投与风力。交互分项使用受控起点，未做真人双人试玩。见 [报告和截图](P3A821_LivingRoom_ArtPass_Report.md)、[第一人称实拍](P3A821/07_FirstPerson.png) 与 [实测记录](P3A821/Verification.txt)。

- **A101 当前尺寸与语言**（2026-12-28）已在 `Lvl_A101_House` 扩大八区，水平各轴 2 倍，墙高 4.8 m，净面积 538.20 ㎡，客厅 14 × 12 m。家具与简单碰撞按组调整，35 件杂物放大至 1.2 倍，玩家、鼠和工具规格及移动速度保持原值。其余七区保留灰盒美术。地图文字、门和商店等提示由 `Config/DefaultGame.ini` 的 `[MouseMouse.MapText]` 设置，默认 `Language=zh-Hans`，可用 `-MouseMapLanguage=en` 启动英文版。中英表在 `Content/MouseGame/Localization/Map/`。导航已重建，Win64 游戏及编辑器构建成功，Map Check 0 错误 0 警告，A101 3/3、全量 57/57 成功，12 项带警告与原基线一致。程序驱动 PIE 覆盖单人走图、鼠绕行、双人进门、双面门提示、五件杂物投放及工具部署。见 [扩容记录](P3A822_HouseScaleAndLanguage.md)、[第一人称](P3A822/FirstPerson.png) 和 [互动实拍](P3A822/Gameplay.png)。

- **A101 支撑面与穿插检查**（2026-12-28）全屋已校正模型、简单碰撞、桌脚与墙饰接缝，茶几底部净高约 98.7 cm。Win64 双目标构建成功，Map Check 零错误零警告，A101 4/4、全量 58/58，其中 12 项带警告。之后调整模型或缩放时，先按实际底面和支撑面定位，墙饰与桌面避免同向共面，保持视觉表面和物理承重面一致。保存地图并重建导航后，运行 `Automation RunTests MouseMouse.A101.VerticalClearance`。新家具和替换件要更新 [接缝配对](../../Source/MouseMouse/Tests/MouseHouseGeometryTests.cpp)，不要靠整体上移掩盖局部冲突。另在 PIE 用低视角移动检查曲面、地毯和墙饰，核对物品落稳、鼠道及部署。见 [修复记录](P3A822_HouseScaleAndLanguage.md#全屋高度和重合面修复) 和 [35 件杂物对照](P3A822/PropHeight.csv)。

## 团队共享决定

鼠卡和经济均归团队共享。持有场景鼠卡的玩家控制当前物理道具，鼠卡入库后的归属仍是团队。后续经济功能沿用此归属。

压制完成时，服务器一次性把整批鼠片直接计入团队余额。当前用 2 秒加工时长占位。未来压制动画与这次结算共用同一完成时点，托盘上的鼠片仅用来表现出料。

## 下一次接入时

团队资产运行时由 GameState 持有和复制，跨局由房主槽恢复。界面订阅库存或余额变化时，也读取一次当前快照。预放测试卡只影响本局图鉴显示，正式历史另存。P1 目标完成后冻结，已有本体仍可加工。后续育种或商店变动沿用团队归属，资产提交后保存完整快照。开发时可用 `-MouseTeamSaveSlot=槽名` 隔离验证，运行 `MouseMouse.DumpTeamSave` 查看活跃和落盘数据。
