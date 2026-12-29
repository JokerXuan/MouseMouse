# P3-A8.4.1 普通鼠「绒团鼠」实施报告

2026-12-29 · 基线 `main@52509b6851733b3db2137ee901898787cb4c3c65` · UE 5.6.1 / Win64 · Blender 5.3.1

## 绒团鼠 · 蓬松脸颊、眼睑和发现反应

[第一人称原速视频，1600 × 902](P3A841/Blink_A101_FP.mp4) · [闭眼原帧](P3A841/Blink_A101_Shut.png) · [对视原帧](P3A841/Blink_A101_Look.png) · [验证摘录](P3A841/Blink_Verification.txt)

![走近、停步、眨眼、抬头与转身起跑，A101 第一人称原速片段](P3A841/Blink_A101_FP.gif)

### 本次实拍

- `/Game/MouseGame/Maps/Lvl_A101_House` 单人 PIE，玩家从玄关出生点开始，客厅的 A101_LoungeRat 自由寻路。脚本向游戏视口输入 W，用 PlayerController 转动视角并在接近时松键。没有传送玩家或鼠、停用移动组件、指定鼠的寻路目标、替换相机或改时间倍率。视角始终属于玩家，FOV 90°，保留任务 HUD 与血条。录制关闭了运动模糊和调试屏幕文字。近处血条占屏较大，未改 UI。
- 视频约 6.6 秒，单次连续采集，静音。约 2.9 秒鼠鼠开始停步回头，3.2 秒眨眼，睁眼看向玩家，约 3.6 秒开始逃跑。世界倍率 1.0，按游戏时间戳把 197 帧映射到 30 fps 的 199 帧，缺少的显示帧复用最近一帧。动图是同段原速节选。重新解码检查过出生、闭眼、睁眼、跑动与离开客厅。
- 单人实测进入 Notice 为 T=3.3130，Flee 为 T=4.0463，约 0.73 秒。之前和之后均采到 250 cm/s。双人同进程 Listen Server 另测，Host 与 Client 均采到 Notice 和 Flee，编号 0089 的采样中两端 LidShut 权重都达到 1。中间过渡权重会存在少量时差。双人验证使用状态采样，主视频来自单人。均为程序驱动的 PIE。

### 改动与复用

- [Blender 工程](../../ArtSource/Characters/Rats/Normal/Rat_Normal.blend)与[制作脚本](../../ArtSource/Characters/Rats/Normal/build.py)。加宽下脸轮廓、抬高两侧颊肉，奶油色向脸侧过渡。短绒集中补在两腮，毛尖朝外下方分束，避开眼角与嘴。总计 19,640 片蒙皮短绒。40 个可编辑网格，导出副本 76,238 顶点、54,136 三角面，最多 3 骨权重，1 个材质槽。
- 上下眼睑用四个网格包覆眼球，沿弧面依次经过 LidHalf 和 LidShut 两组形态键。保留 35 骨层级。Idle 和 LookAround 去掉原先的眼球压缩式眨眼。[导入脚本](../../ArtSource/Characters/Rats/Normal/import_rat.py) 给旧网格的 FBX 导入设置与当前任务都启用 Morph Targets。首轮重导丢失形态并有重复绑定姿势警告，已修正 Blender 网格导出与 UE 重导，最终网格导入 0 错误、0 警告，脚本检查两个形态名。
- 资源在 `/Game/MouseGame/Characters/Rats/Normal/`。改动集中在 Meshes/SK_Rat_Normal、Animations/AS_Rat_Idle 与 AS_Rat_LookAround。原导入脚本同步重建 M_RatVelvet、MI_MilkDrop 并重导两张纹理。Skeleton、ABP、三份体型配置与其余 13 个动作均保持原文件。无需改地图和蓝图引用。[编辑与重建步骤](../../ArtSource/Characters/Rats/Normal/README.md)含眼睑检查。
- [AMouseRatAIController::UpdateFoodBehavior](../../Source/MouseMouse/Rat/MouseRatAIController.cpp) 仍由 Server 决定。仅普通鼠 Rat.Normal 在进入 Fleeing 时先停止旧路径，等待三个决策间隔，当前约 0.75 秒才下发逃跑路径。这给玩家一个实际接近窗口。切换目标不会重新计时，视线丢失结束观察，安全计时沿用原逻辑。外力打断通过 ResetBehavior 清理。偷夹、排球能力不套用停顿。
- [UMouseRatMovementComponent::ComputeOrientToMovementRotation](../../Source/MouseMouse/Rat/MouseRatMovementComponent.cpp) 只在服务端着地观察时朝玩家转身，把最后 15° 留给头与眼睛。沿用原有转速、移动和复制。没有改速度、加速度、碰撞、生命、伤害、捕获及收益。
- [UMouseRatVisual::Sample、UpdateAttention 和 UpdateLids](../../Source/MouseMouse/Rat/MouseRatVisual.cpp) 复用现有复制的 Motion、StartedAt、LookTarget 和 NoticedAt。Notice 借用四足 Idle 并抬头，Flee 提示从实际释放逃跑时开始。按服务器时钟本地驱动 SetMorphTarget，约 68 ms 合眼、38 ms 闭合、139 ms 睁眼。切换动作清理权重。没有新增逐帧网络消息。

### 验证和复查

- [自动化](../../Source/MouseMouse/Tests/MouseRatVisualTests.cpp) 检查两组形态存在，新增 NoticeBlinkAndEscape，验证停步转身、中途换人、眼睑闭合再睁开、起跑时机、同次不重复、包裹打断。Blender 三体型各核对 406 帧基础动作，脚底最低约 0 cm，尾部最低 3.13、1.33、2.70 cm，Float 半径 45.31、46.04、41.38 cm，均小于 47.31 cm。
- A101 Map Check 0 错误、0 警告。移除临时录制代码和依赖，给转身目标补对象有效性检查后构建并执行回归。MouseMouse 和 MouseMouseEditor Win64 Development 成功。全量 MouseMouse 自动化 68/68，56 项无警告、12 项带警告，无失败或漏跑，P3A841 四项均无警告。引擎初始化前原有的两条 Condition failed 仍在，来源未确认。
- 复测时按独立存档启动 A101，从玄关走到茶几旁，接近移动中的普通鼠并低头看它，松开 W 留出约一米。观察停步、抬头、合眼再睁眼、折返逃跑。换第二位玩家从侧面接近，检查观察不会无限续期。没有做真人双机试玩、弱网、打包和大规模同屏负载验证。

## 历史记录 · 首次注视和短绒（当时没有逃跑前的停顿）

[观看 A101 实拍视频，1600 × 902，约 15 秒](P3A841/Gaze_A101.mp4) · [概念原图](P3A841/Tuft_Concept.png) · [构建、PIE 采样和自动化摘录](P3A841/Gaze_Verification.txt)

![A101 客厅，Client 横向移动时普通鼠先动眼睛再转头](P3A841/Gaze_A101_Watch.gif)

### 怎么看这三段

- 0–5.8 秒是[近景向左](P3A841/Gaze_A101_Left.png)与[向右](P3A841/Gaze_A101_Right.png)。5.8–11.6 秒换到[队员同框](P3A841/Gaze_A101_Together.png)。两次独立拍摄，分别 104 帧，约按游戏原速播放。为了让同一只鼠在镜头中待够一次往返，脚本摆位后停用这只测试鼠的移动组件，保留原 AI 感知。Client 在游戏视口输入 W，脚本调整行走方向，Host 用旁观机位记录。没有给眼睛或骨骼写入预设目标。
- 11.6 秒之后是[自由逃跑慢放](P3A841/Gaze_A101_Glance.gif)与[惊动瞬间](P3A841/Gaze_A101_Startle.png)。初始摆位后保持移动组件启用，玩家从感知范围外走近。鼠鼠短暂侧视，张嘴、转身后跑出约 2.8 米。59 帧按约半速回放。正常游戏中逃跑很快，玩家未必能看到长时间站立注视。
- 地图为 `/Game/MouseGame/Maps/Lvl_A101_House`。上述均为 UE 5.6.1 同进程双人 Listen Server PIE，脚本驱动。录制时分别以 0.135、0.135、0.065 的世界时间速率采样，按每游戏秒约 18、18、35 帧取主机视口。用 Blender 序列编辑器按 18 fps 拼接原帧，267 帧，静音。Client 侧留状态采样。近景和起跑动图按游戏时钟分别以原速、半速回放。

### 从发现到转头

1. [AMouseRatAIController](../../Source/MouseMouse/Rat/MouseRatAIController.cpp) 的 `UpdateThreatDetection` 继续按现有半径、丢失半径与视线选最近可见玩家。新增的[只读方法 GetVisibleThreat](../../Source/MouseMouse/Rat/MouseRatAIController.h) 只在 Fleeing 且尚未进入脱离视线的安全计时期间返回该玩家。遮挡后，下一次感知更新停止提供目标，原逃跑计时继续。
2. [UMouseRatVisual::Sample](../../Source/MouseMouse/Rat/MouseRatVisual.cpp) 复用原 Tick，在服务端记下目标 Pawn 和发现时间。[LookTarget 与 NoticedAt](../../Source/MouseMouse/Rat/MouseRatVisual.h) 使用 `UPROPERTY(Transient, Replicated)` 和 `DOREPLIFETIME`，仅在目标改变时更新。客户端不自行挑选本地玩家。没有新增 RPC、扫描、AI 等待或移动控制。
3. `UpdateAttention` 在有画面的端把玩家上身方向转进网格局部空间，+Y 指向鼻尖。瞳孔先动，头部随后抬起并转向。站立与奔跑的偏航目标分别限制在 49°、37° 以内，超过侧后方 116° 开始减弱，至 166° 收回。丢失目标后平滑回正。受击、空中、风机、落地与包裹动作清掉偏移，避免拉坏壳内姿势。
4. 游戏线程在 `FRatPose::PreUpdate` 复制数值。求姿时先执行 `Fit`，再由 `Look` 部分抵消原动作中的扫视，叠加头部朝向、左右耳不同步的弹动和胡须轻颤。只改局部骨骼转角。原 35 骨、15 段动画、动画蓝图和三体型配置文件的哈希均未变。

### 眼睛与毛流

- [Blender 工程](../../ArtSource/Characters/Rats/Normal/Rat_Normal.blend)和[重建步骤](../../ArtSource/Characters/Rats/Normal/README.md)。[build.py](../../ArtSource/Characters/Rats/Normal/build.py) 的 `paint_maps` 在第二套 UV 上区分脸、躯干和四肢，毛流绕过眼窝，从鼻梁向两颊散开，背毛沿脊柱两侧走向。耳窝、鼻头和爪垫排除方向纹理。保留 18,608 片蒙皮短绒，收细毛尖，降低轮廓的亮斑。没有独立毛发模拟。
- Blender 里保留 40 个可编辑网格。导出副本去掉四处重复高光，72,454 顶点、51,728 三角面、每顶点最多 3 个骨权重、一个材质槽。眼睛局部 UV 统一方向，瞳孔和高光在眼睑下滑动。首轮实拍发现眼神与鼻尖方向相反、耳窝有放射纹，已校正 UV 与材质分区，重新导入并重录。
- [import_rat.py](../../ArtSource/Characters/Rats/Normal/import_rat.py) 使用 `-RatPolish -RatRefresh=SK_Rat_Normal`。在 `/Game/MouseGame/Characters/Rats/Normal/` 更新 `Meshes/SK_Rat_Normal`、`Materials/M_RatVelvet`、`Materials/MI_MilkDrop`，新增 `Textures/T_RatFleece`（2048²）和 `Textures/T_RatIris`（256²）。每只鼠通过 Custom Primitive Data 0、1 分别驱动 GazeU、GazeV，可共享材质。现有普通鼠沿用原定义，无需重设关卡实例。

### 验证与边界

- 三体型各检查 406 帧 Blender 基础动作。足底最低值约 0 cm，尾部最低值依次为 3.13、1.33、2.70 cm，Float 最大半径依次为 45.31、46.04、41.38 cm，均小于样板壳半径 47.31 cm。此检查没有遍历游戏中所有头部叠加角度。
- 双人近景 104 帧中，前 17 帧在发现前，余下 87 帧两端均选中 Client。第 33、63 帧头部偏航输入分别为 −30.8°、+29.1°，水平瞳孔输入为 −0.388、+0.357。两端近景偏航差中位数 0.1°，最大 4.7°。自由逃跑时快速转身最大差 10.1°。这里比较的是采样时的局部控制量，网络平滑与取样时序会使姿势存在瞬时差异。
- A101 Map Check 0 错误、0 警告。双人回归中 Client 使用鼓风机，Host 部署起飞板和发射泡泡，脚本将鼠放至板上，另对第二只鼠调用外力发射撞墙。两端采到 Wind、Launch、Hit、Land 和 Float。分段摆位验证，未把这些步骤当成连续人工游玩。
- [VisiblePlayerAttention](../../Source/MouseMouse/Tests/MouseRatVisualTests.cpp) 在服务端临时世界放置实体墙和两个玩家，验证遮挡、最近可见目标、眼头方向、脱离视线后的记忆期、重新发现和包裹清理。移除临时探针后，MouseMouse 和 MouseMouseEditor Win64 Development 均构建成功。`Automation RunTests MouseMouse` 完成 67 项，55 项无警告，12 项带警告，0 失败、0 漏跑。P3A841 三项均无警告。引擎初始化前仍有两条 `LogAutomationTest: Error: Condition failed`，未定位来源，未归入上述用例。
- 人工复查可在独立测试槽开 A101 双人 PIE，让 Host 从一侧观察客厅，Client 从约 3 米外横向走近普通鼠，再绕到门后。看眼睛先动、耳朵轻弹、转身时停止向后拧头，遮挡后收回。快速瞬间可以录屏慢放。项目中没有保留拍摄时的定身、摆位、机位控制或编辑器依赖。尚未验证真人双机、弱网、打包和大量鼠同屏性能。

## 历史记录 · 绒团鼠第一轮外观与预制张望

![A101 单人 PIE，四足待机、收爪、歪头再落回四足](P3A841/Tuft_A101_Live.gif)

先看[确认的概念图](P3A841/Tuft_Concept.png)与[客厅张望原图](P3A841/Tuft_A101_Curious.png)。上方动图来自正式地图的单人 PIE，脚本在客厅摆位、停止测试鼠的寻路计时并固定取景。世界时间速率设为 0.24，按每游戏秒 15 张采集 66 帧，在动图中按游戏节奏回放。动作由原有状态机切换。下方游戏图片来自同进程双人 Listen Server 的主机视口，远端另做状态采样。

| 内容 | 查看 |
| --- | --- |
| A101 体态 | [四足近景](P3A841/Tuft_A101_Beauty.png) · [侧身](P3A841/Tuft_A101_Profile.png) · [后侧](P3A841/Tuft_A101_Back.png) · [抬身](P3A841/Tuft_A101_Ask.png) · [队员比例](P3A841/Tuft_A101_Scale.png) |
| A101 体型与通道 | [三种体型](P3A841/Tuft_A101_Shapes.png) · [跑动](P3A841/Tuft_A101_Running.png) · [茶几](P3A841/Tuft_A101_Table.png) · [床底](P3A841/Tuft_A101_Bed.png) · [三只包裹](P3A841/Tuft_A101_Shells.png) · [捕获后](P3A841/Tuft_A101_Captured.png) |
| A101 工具 | [风机](P3A841/Tuft_A101_Wind.png) · [起飞板](P3A841/Tuft_A101_Launch.png) · [空中](P3A841/Tuft_A101_Flight.png) · [撞墙](P3A841/Tuft_A101_Wall.png) · [泡泡枪命中](P3A841/Tuft_A101_Bubble.png) |
| Blender 形体 | [正面](P3A841/Tuft_Front.png) · [侧面](P3A841/Tuft_Side.png) · [背面](P3A841/Tuft_Rear.png) · [斜侧](P3A841/Tuft_Portrait.png) · [歪头](P3A841/Tuft_Curious.png) · [坐姿](P3A841/Tuft_Sit.png) |
| Blender 动作 | [骨架](P3A841/Tuft_Rig.png) · [权重](P3A841/Tuft_Weights.png) · [迈步](P3A841/Tuft_Stride.png) · [惊吓](P3A841/Tuft_Air.png) · [受击](P3A841/Tuft_Hit.png) · [93 帧动作选段](P3A841/Tuft_Motion.gif) |

### 造型与表演

- [可编辑工程](../../ArtSource/Characters/Rats/Normal/Rat_Normal.blend)与[重建、导出和复查步骤](../../ArtSource/Characters/Rats/Normal/README.md)。在 [build.py](../../ArtSource/Characters/Rats/Normal/build.py) 中，`facepoint` 用连续圆顶收出眼窝、短鼻梁和双颊，头部主体约宽 37.7、高 33.6 cm。暖灰背毛过渡到奶油色下巴和腹部，粉色耳窝带内褶。无领巾和别针。四肢用不同截面处理肩、肘、后胯与脚腕，趾沟直接塑在掌面。
- 第一轮重做仍有整圈眼白和固定笑脸，正面像在发呆。改为 `radial` 从瞳孔向上下眼睑求交，虹膜下缘由脸颊截断。用顶点色区分瞳孔、琥珀色虹膜、反光和眼白，另留可编辑的高光与眼睑。缩小笑线，受惊时收起嘴角、露出口腔。耳朵、牙齿与胡须仍能独立编辑。
- `animate` 在 Idle 和 LookAround 中错开眼部挪动、头部转向与单侧耳朵的抽动。抬身压低重心，两爪有高度差，尾巴从侧边卷起，再眨眼回望。视线变化烘焙在动作里，没有接入实时追踪玩家的逻辑。四足移动保留原有步态和步长驱动。
- `groom` 给头、耳缘、身体和四肢添加 18,608 片渐尖短绒，通过三角面重心坐标从皮肤取色、法线和骨权。全身 40 个可编辑网格，合并副本 72,798 顶点、52,400 三角面，最多 3 个骨影响。一个 UE 材质槽。顶点色 Alpha 从旧版焦糖染色区调整为眼、鼻反光权重，`M_RatVelvet` 与 `MI_MilkDrop` 配套更新。短绒依赖蒙皮，没有单独毛发模拟或新增 Tick。

### 沿用的运行时接口

- [导入脚本](../../ArtSource/Characters/Rats/Normal/import_rat.py) 用 `-RatPolish` 更新 `/Game/MouseGame/Characters/Rats/Normal/` 下的 `Meshes/SK_Rat_Normal`、两份材质资产及 Animations 中 Idle、LookAround、Eat、Flee、Jump、Land、Hit、Launch、Float、Wind 十段序列。对照本轮开始的文件哈希，原 `Skeleton/SKEL_Rat`、`Blueprints/ABP_Rat_Normal`、三份 Data 配置及其余五段动画保持原样。15 个动作键和 35 骨的父子关系沿用旧版。
- `DA_Rat_Normal` 仍引用 `DA_Rat_Normal_Visual`。[UMouseRatVisual::Sample](../../Source/MouseMouse/Rat/MouseRatVisual.cpp) 在服务器读移动、AI、持食、受击和包裹状态。原 `DOREPLIFETIME_CONDITION` 初始同步 Profile，`DOREPLIFETIME` 同步 Motion、StartedAt 等。`FRatPose::PreUpdate` 按路程或服务器时间推进动作，`Evaluate` 混合后交给 `Fit` 调整躯干宽度、腿长与步幅。表现网格继续关闭碰撞和导航影响。没有修改胶囊、AI、移动、生命、捕获、经济或网络权威。
- 保留标准、宽短腿和小型三份配置。宽短腿只横向放宽骨盆和脊柱、压低躯干并调整脚步，头部和尾巴维持各自比例。以后更长的脊柱、尾链或超出原步态可解决的肢长差异可以单独重定向或用变体骨架，继续提供相同的动作键。

### 实测记录

[preview.py](../../ArtSource/Characters/Rats/Normal/preview.py) 的 `--fit` 按三份配置复算每种 406 帧，含短绒。初次圆颅挡住耳窝，压低坐姿后腹部绒毛曾沉到地面以下。外移耳窝、调整骨盆和收短腹毛后，三组采样的全身最低点均约为 0 cm，标准鼠粉色耳窝最小净空 0.752 cm。

| 体型 | 躯干宽 cm | Idle 首帧高 cm | 张望峰值高 cm | 尾链表面最低 cm | Float 最大半径 cm |
| --- | ---: | ---: | ---: | ---: | ---: |
| 标准 | 30.16 | 56.14 | 73.47 | 3.13 | 45.31 |
| 宽短腿 | 37.70 | 54.34 | 71.67 | 1.33 | 46.04 |
| 小型 | 24.38 | 48.28 | 63.18 | 2.70 | 41.38 |

- UE 5.6.1 导入 0 错误 0 警告。正式地图 `/Game/MouseGame/Maps/Lvl_A101_House` 的 Map Check 为 0 错误 0 警告。单人 TuftSolo 和双人 TuftFit 使用隔离档，临时生成两只测试鼠，脚本调用 MoveToLocation 和 TryWrapInBubble。三者共享原胶囊半径 14.28、半高 36.96 cm，泡泡半径 47.31 cm。解包后导航进临时致死捕获区，三张卡与本体 GUID 匹配，客户端三份 Rest 配置与动画实例通过检查。捕获截图有前景物件遮挡，取景时本体仍在物理运动。
- 双人 TuftTools 通过游戏视口输入 E 和左键，Host 部署板，Client 持风机吹鼠。脚本把原鼠摆入触发区，板面触发后落地记录 42.4 HP。Host 再用泡泡枪命中。第二只鼠经 ApplyExternalLaunch 与实墙碰撞，空中 73.09 HP。另采到厨房鼠拿面包，两端均为 Eat。此处血量仅为这次采样，未改伤害参数。
- 双人 TuftRoute 用两个起点分段向原 AI 控制器下发导航目标，13 个检查点全部到达，覆盖茶几下、沙发周围和床底。两端匹配到 Flee、Sprint、LookAround、Turn 等动作。只核对动作键、配置和实例，未测逐骨逐帧同步。
- 已移除临时取景驱动并按备份校验 Build.cs。MouseMouseEditor Win64 Development 构建成功。[普通鼠两项自动化](../../Source/MouseMouse/Tests/MouseRatVisualTests.cpp) 两次均成功。首次全量 65/66，[起飞板用例](../../Source/MouseMouse/Tests/MouseLaunchPadTests.cpp) 第 107 行 Wrap passenger 失败。该用例用临时 Rat_Test 定义，未指定新外观。未改测试或玩法，原构建单独复跑 1/1，全量复跑 66/66，含 12 个带警告用例，与上版警告用例名一致。启动时自动化队列前另有两条既有 Condition failed。首次失败的原因未确定，保留[原始采样摘录](P3A841/Tuft_Verification.txt)。

### 复看与边界

1. 打开 A101，用单人 PIE 或 2 人 Play As Listen Server。启动参数指定独立槽，例如 `-MouseTeamSaveSlot=TuftReview01 -MouseAppearanceSlot=TuftReview01`。现有普通鼠会直接使用新外观，无需手工给关卡实例换网格。远离客厅鼠，观察它停步约 2.4 秒后的动作。鼠仍在移动或处于其他优先状态时，不一定触发张望。
2. 在 UE 动画编辑器播放 AS_Rat_LookAround，核对约 0.7 秒的收爪和约 1 秒的眨眼，再切到 AS_Rat_Launch 看压耳和张嘴。让 Client 从侧面吹鼠，Host 观察奔跑、风压、泡泡和落地。三种体型对比仅用临时实例，正式关卡仍使用标准体型。
3. 美术仍有差距。实时近景中耳缘毛束在逆光下略硬，前爪趾节比概念图简化。导出顶点和三角面增加，没有做大量鼠同屏性能测试或专用远景 LOD。采样未穷尽动画混合、狭窄空间与所有接触角度。未做真人双机、弱网、打包或独立游戏目标构建。未修改正式地图、导航资产、玩家源工程与正式团队档。

## 历史记录 · 奶糖鼠 B 第二版

本节及其后的尺寸、着色和验证结论仅对应旧版，现用模型见上方绒团鼠。

![A101 客厅张望，第二版双人 PIE 视口](P3A841/V2_A101_Curious.png)

| 观察点 | 第一版 | 第二版 |
| --- | --- | --- |
| A101 地毯，同侧机位 | [折角腿与高光](P3A841/A101_Side.png) | [圆腿与侧脸](P3A841/V2_A101_Profile.png) |
| A101 表情 | [旧版近景](P3A841/A101_Front.png) | [四足待机](P3A841/V2_A101_Beauty.png) · [抬身张望](P3A841/V2_A101_Curious.png) |
| Blender 正交侧面 | [旧轮廓](P3A841/Side.png) | [站姿](P3A841/V2_Side.png) · [抬身](P3A841/V2_Sit.png) · [迈步](P3A841/V2_Stride.png) |
| Blender 表情与运动 | [旧张望](P3A841/Curious.png) | [正面](P3A841/V2_Front.png) · [斜侧](P3A841/V2_Portrait.png) · [背面](P3A841/V2_Rear.png) · [好奇](P3A841/V2_Curious.png) · [惊吓](P3A841/V2_Air.png) · [受击](P3A841/V2_Hit.png) · [93 帧预览](P3A841/V2_Motion.gif) |
| 结构与适配 | [旧权重](P3A841/Weights.png) | [骨架](P3A841/V2_Rig.png) · [权重](P3A841/V2_Weights.png) · [三种体型](P3A841/V2_A101_Shapes.png) · [泡泡](P3A841/V2_A101_Shells.png) · [捕获本体](P3A841/V2_A101_Captured.png) |
| 工具互动 | [旧版吹风](P3A841/A101_Wind.png) | [风机](P3A841/V2_A101_Wind.png) · [起飞](P3A841/V2_A101_Flight.png) · [装鼠泡泡](P3A841/V2_A101_Bubble.png) |

- [build.py](../../ArtSource/Characters/Rats/Normal/build.py) 原来沿折线放置前后肢截面。现在用不同的曲线塑出略弯的前臂和大腿外侧的圆弧，按高度把肩胯、膝弯、腕部的权重过渡到躯干和爪骨。每个脚掌用一块连续曲面压出两条趾沟，保留独立足骨。脸颊向两侧舒展，眼睛、腮红、短胡须与笑线沿脸面投射，眼睛缩减凸度，保留单点高光。源工程含 33 个编辑网格、13,162 顶点、26,192 三角面，每点最多 3 组权重，仍用原有 35 骨、15 动作、一个 UE 材质槽。
- Idle 轻微歪头。LookAround 保持后爪落点，抬起前身，颈部抵消骨盆俯仰，前爪在胸前靠拢，尾根独立补偿。受惊时口腔向前展开，避免只露舌尖。只更新 SK_Rat_Normal、10 个有变化的动作和普通鼠材质。[导入脚本](../../ArtSource/Characters/Rats/Normal/import_rat.py) 的 `-RatPolish` 模式复用 Skeleton、ABP、两种测试体型及正式配置。无 C++ 运行时代码、AI、胶囊、判定、经济或复制变更。
- `Materials/MI_MilkDrop` 改用普通鼠专用的 `Materials/M_RatVelvet`，共 23 个普通鼠资产。复用 T_A101_Grain 的蓝通道细斑点，减少规则织纹。Roughness 0.90、SpecularLevel 0.12，Fuzz 控制掠射角柔光。绒感来自材质，未生成毛发。Blender 预览使用程序噪声和微凹凸，游戏颜色以 A101 室内实拍为准。
- [preview.py](../../ArtSource/Characters/Rats/Normal/preview.py) 的 `--fit` 复算三种体型各 406 帧。首次抬身时宽短腿尾尖穿地约 1.34 cm，调整尾根后最小净空 1.31 cm。另对标准鼠耳窝的粉色顶点逐帧查最近头部表面，调整耳根和张望摆幅后最小有符号距离 0.424 cm。仅检查采样帧，未覆盖 UE 混合帧或全部家具边缘。

| 体型 | 躯干宽 cm | Idle 首帧高 cm | 张望峰值高 cm | 尾部最低 cm | Float 最大半径 cm |
| --- | ---: | ---: | ---: | ---: | ---: |
| 标准 | 27.71 | 56.33 | 72.85 | 3.11 | 45.50 |
| 宽短腿 | 34.64 | 54.53 | 71.05 | 1.31 | 46.22 |
| 小型 | 22.40 | 48.44 | 62.65 | 2.67 | 41.54 |

### 第二版验证

- A101 同进程双人 Listen Server，临时相机和脚本驱动，隔离测试档。VelvetFit 在客厅临时摆位、暂停寻路决策计时，等待原有状态机切换 Idle 和 LookAround。三体型随后接受移动指令，调用包裹入口，壳半径 47.31 cm。解包后与临时捕获区重叠，三份本体的远端 Rest 和三张关联卡均核对成功。
- VelvetTools 由 Host 输入部署起飞板，Client 拾取鼓风机吹动普通鼠。脚本将原鼠摆入板面范围，触发弹射，着地后 42.1 HP。Host 泡泡枪命中。另一只鼠由外力入口起飞并撞实墙，空中降至 64.09 HP。两端采到 Wind、Launch、Hit、Float 等相同动作键。没有逐骨锁步测量。
- 复看时打开 A101，远离客厅鼠并等待它停下观察，或在动画编辑器直接播放 AS_Rat_LookAround 的第 22 帧附近，再看 Run 的侧面。地毯会遮住部分脚底。未做真人双机、弱网、打包或全屋通道复测。
- 临时取景驱动已移除，Build.cs 恢复原内容。首次增量构建仍包含已移除的驱动，刷新构建清单后 MouseMouseEditor Win64 Development 构建成功。A101 Map Check 零错误、零警告。全量 `Automation RunTests MouseMouse` 通过 66/66，含 P3A841 两例。12 项带警告与首版一致。启动期仍有两条队列前的 Condition failed。未重新构建游戏目标。见[第二版记录](P3A841/V2_Verification.txt)。

## 以下为第一版交付记录

保留原始数据和图像供对比。当前工程的尺寸、网格数、材质与验证范围以最上方绒团鼠为准。

![第一版 A101 客厅的奶糖鼠，正式地图 PIE](P3A841/A101_Front.png)

## 1. 交付与查看

打开 `/Game/MouseGame/Maps/Lvl_A101_House`，在大纲搜索 `A101_LoungeRat`、`A101_KitchenRat`，选中后按 F 聚焦。在 PIE 中靠近普通鼠可观察逃跑。两只原有实例继续使用 `BP_A101_Normal` 与 `DA_Rat_Normal`，由引用生效，无需重放 Actor 或手动绑定。未改地图、玩家源文件、偷夹鼠和排球鼠资产。

| 视角 | 原始图像 |
| --- | --- |
| Blender 工程渲染 | [正面](P3A841/Front.png) · [侧面](P3A841/Side.png) · [背面](P3A841/Rear.png) |
| 表情和动作 | [好奇](P3A841/Curious.png) · [受惊](P3A841/Air.png) · [撞击](P3A841/Hit.png) · [93 帧动作预览](P3A841/Motion.gif) |
| 骨骼和蒙皮 | [姿态骨投影](P3A841/Rig.png) · [权重热图](P3A841/Weights.png) |
| UE A101 实拍 | [近景](P3A841/A101_Front.png) · [侧面](P3A841/A101_Side.png) · [背面](P3A841/A101_Back.png) · [和奶酪队员比身高](P3A841/A101_Scale.png) |
| A101 活动与外力 | [茶几下](P3A841/A101_Table.png) · [床下](P3A841/A101_Bed.png) · [客户端吹风](P3A841/A101_Wind.png) · [起飞板](P3A841/A101_Launch.png) · [墙面接触](P3A841/A101_Wall.png) · [泡泡枪](P3A841/A101_Bubble.png) |
| 三种体型 | [正面](P3A841/A101_Shapes.png) · [斜侧](P3A841/A101_Angle.png) · [运动](P3A841/A101_Running.png) · [包裹](P3A841/A101_Shells.png) · [捕获本体](P3A841/A101_Captured.png) |
| 验证记录 | [构建、动作、输入、服务端与客户端采样](P3A841/Verification.txt) |

`A101_*.png` 为 UE 视口原图，使用临时观察相机。正交三视图、动画 GIF 和骨架、蒙皮图来自保存的 Blender 工程。GIF 为分段抽帧预览，播放节奏以 UE 中实际速度为准。骨架图按真实姿态骨首尾作正交叠加，权重图取右耳、第一段脊柱、右前后小腿和偶数尾骨的权重和，蓝低红高。

## 2. 模型与骨架

[可编辑工程](../../ArtSource/Characters/Rats/Normal/Rat_Normal.blend) · [制作与导出](../../ArtSource/Characters/Rats/Normal/build.py) · [预览与测量](../../ArtSource/Characters/Rats/Normal/preview.py) · [UE 导入](../../ArtSource/Characters/Rats/Normal/import_rat.py) · [操作说明](../../ArtSource/Characters/Rats/Normal/README.md)

保留 B 版的焦糖背、奶油脸、凹耳窝、可可色眼睛和小门牙。默认无领巾、无奶酪别针。为四足跑动把躯干放平，脸宽约 36 cm，脸壳高约 26 cm，标准站姿含耳高约 52.49 cm，鼻尖至尾尖纵向跨度约 87.55 cm。躯干纵深约 38 cm，弯尾沿骨链长约 44 cm。大耳朵和脸壳与身体高度重叠，这套比例只用于普通鼠。

- 45 个独立编辑网格，导出副本合成单材质槽 Skeletal Mesh。源网格 8,476 顶点，16,772 三角面，每点最多两组骨权重。构造时检查封闭流形、重算法线、检查 UV0 覆盖所有面角和权重和。UE 顶点数可能受 UV 接缝影响。
- 源工程保留眼壳、瞳孔、高光、鼻子、笑线、门牙、胡须、舌头、耳朵和足趾的可编辑对象。眼、耳、胡须、下巴和口腔有动画控制。瞳孔与高光随眼骨，未做逐个五官的游戏内编辑器。
- 独立 35 骨。主链 `root → pelvis → spine_01 → spine_02 → neck → head`，头接 `jaw → mouth` 和成对的 `ear`、`eye`、`whisker`。前肢接第二段脊柱，后肢接骨盆，`upper / lower / paw` 分前后和左右。骨盆接 `tail_01 … tail_09`。源工程 1 单位为 1 cm，足底是原点高度，FBX 保留顶点色、法线、骨骼和逐帧动作。
- 支撑相让足端按步幅匀速后移，摆动相抬爪，两段肢体指向膝部及落点。奔跑用对角交替，冲刺缩短支撑相并提高摆动，耳朵后压，尾巴逐节滞后。泡泡中抬高身体、四爪内收并卷尾。首轮壳内最大距离 53.33 cm，修正后标准体型降到 45.50 cm。

## 3. UE 资产与表现入口

资源根路径为 `/Game/MouseGame/Characters/Rats/Normal/`，共 22 个资产。

| 相对路径 | 作用 |
| --- | --- |
| `Meshes/SK_Rat_Normal`、`Skeleton/SKEL_Rat` | 独立鼠骨架与蒙皮，不依赖人形骨架，无新 Physics Asset |
| `Materials/MI_MilkDrop` | 复用 `/Game/MouseGame/Characters/Player/Materials/M_Crew`，顶点色控制区域，Tint、Weave、Roughness 控制主色和质感 |
| `Blueprints/ABP_Rat_Normal` | 以 `UMouseRatAnim` 为父类，通过原生代理求姿势。动画逻辑在 C++，没有平行维护一套蓝图状态机 |
| `Animations/AS_Rat_*` | 15 条同骨架、无 Root Motion 的序列 |
| `Data/DA_Rat_Normal_Visual` | 正式普通鼠表现，包含 Mesh、AnimClass、Motions、StrideCm 和适配参数 |
| `Data/DA_Rat_Fit_Wide`、`Data/DA_Rat_Fit_Small` | 两份同种测试配置，不注册图鉴、能力或新的原生鼠种 |

改造前，A101 普通鼠由胶囊下的 15 个静态部件拼出轮廓。继承的 CharacterMesh0 使用隐藏的 SKM_GrenadeLauncher，占用原 Carry Point 的父节点位置，没有鼠动画蓝图。现在 `/Game/MouseGame/Maps/A101/BP_A101_Normal` 只隐藏已核实无碰撞的旧展示部件，保留组件 ID 和实例关系。原父节点仍承担角色网络平滑和持物相对空间。原鼠种资产 `/Game/MouseGame/Data/Rats/DA_Rat_Normal` 新增 VisualProfile 引用，RatId 保持 Rat.Normal。重载正式地图检查到两只普通鼠的 SK_Rat_Normal，偷夹鼠和排球鼠没有绑定该网格。

## 4. 调用链、复制与玩法边界

1. [URatDefinition](../../Source/MouseMouse/Rat/RatDefinition.h) 的 `UPROPERTY(EditAnywhere, BlueprintReadOnly)` 暴露可选表现资产。`TObjectPtr` 保留反射系统可追踪的资产引用。[AMouseRatCharacter](../../Source/MouseMouse/Rat/MouseRatCharacter.cpp) 创建 RatVisual 子组件，OnConstruction 与 PostInitializeComponents 分别覆盖编辑器构造和游戏初始化。
2. [UMouseRatVisual::ApplyProfile](../../Source/MouseMouse/Rat/MouseRatVisual.cpp) 根据胶囊半高与参考尺寸换算显示变换，处理 UE 网格朝向和 CharacterMovement 地面间隙。只读胶囊，网格 NoCollision、无重叠、无导航阻挡。A101 Actor 缩放 0.42，胶囊半径 14.28 cm、半高 36.96 cm，地面样本 Root Z 为 0.15 cm。头、耳、尾会超出胶囊轮廓，捕获和通行仍用既有胶囊。
3. [AI 控制器](../../Source/MouseMouse/Rat/MouseRatAIController.cpp) 的 UpdateFoodBehavior、UpdateWandering、EnterFleeing、UpdateFleeing 和回巢逻辑未改。服务端视觉组件 Sample 读取控制器、速度、偏航、生命下降、离地、包裹和持食变化。移动由现有 CharacterMovement 决定。动画接口如下。

| 信号 | 表现 |
| --- | --- |
| 暂停或警觉 | Idle 呼吸眨眼，LookAround 歪头扫视，未添加锁定玩家的新 AI 决策 |
| 低速、常速、低速急转 | Walk、Run、Turn。Actor 偏航仍由移动组件负责 |
| 进入逃跑、持续奔逃 | Flee 短促惊吓，接 Sprint |
| TryPickupFood 取得食物 | Eat 短时咀嚼，移动时保留步态并叠加颈部以上动作。随后仍走 TryDepositCarriedFood |
| 自然离地、外力腾空、被包裹、地面吹动 | Jump、Launch、Float、Wind。包裹优先。风力恢复计时本身不会使静止鼠继续播放 Wind |
| 扣血与落地 | Hit 优先于 Land。受伤并落地时优先显示挤眼缩身，空中受伤可回 Launch |
| 捕获或击败的本体 | Rest 闭眼蜷尾，保留原物理球，按重力方向校正显示，避免滚动后倒立 |

4. [UMouseRatMovementComponent::HandleImpact](../../Source/MouseMouse/Rat/MouseRatMovementComponent.cpp) 仍先处理回球和 RecordBubbleImpact，之后把同次静态墙接触交给 RememberSurface。用法线将超过半径的视觉部分向外让开，离开接触区或包裹后释放偏移。未追加射线扫描，未改飞行、生命、速度、伤害次数或 AI 的控制权。
5. [CommitCapture](../../Source/MouseMouse/Rat/MouseRatCharacter.cpp) 在原有成对生成流程中将表现配置交给 [AMouseCapturedRatActor](../../Source/MouseMouse/Items/RatBody/MouseCapturedRatActor.cpp) 的独立展示组件。保持物理根、拾取、倍率和来源 GUID 不变。Rest 以独立均匀比例适配原本体尺寸，不继承物理根的非等比拉伸。鼠卡、团队存档没有新增外观字段。
6. [UMouseRatVisual](../../Source/MouseMouse/Rat/MouseRatVisual.h) 使用 `UCLASS`、`UPROPERTY(ReplicatedUsing=ApplyProfile)`、`UFUNCTION` 和 `DOREPLIFETIME_CONDITION(..., COND_InitialOnly)` 发送初始表现引用。服务器直接应用，远端按复制通知恢复。Motion、StartedAt 和量化墙面法线只在值变化时随组件复制，无逐帧可靠 RPC。客户端只消费表现，玩家所属端仍经原工具输入和 RPC 请求使用，模拟代理不需要远端 AIController。
7. `FRatPose::PreUpdate` 在游戏线程读取快照，非步态参考服务器时间，步态按水平行进距离除以世界步幅推进。Evaluate 只采样序列、过渡和适配骨骼，动作不会反向写速度或判定。动作切换存在网络延迟，步态相位按各端速度积分，未做逐骨逐帧锁步。

## 5. 体型试验与扩展规范

![同一骨架，左小型、中宽躯干短腿、右标准型](P3A841/A101_Shapes.png)

| 样板 | 整体比例 / 躯干宽度系数 / 降低重心 cm / 步长系数 | 躯干宽 cm | 含耳高 cm | 尾部最低 Z cm | Float 最大半径 cm |
| --- | --- | ---: | ---: | ---: | ---: |
| 标准 | 1 / 1 / 0 / 1 | 26.40 | 52.49 | 5.19 | 45.50 |
| 宽躯干短腿 | 1 / 1.25 / 1.8 / 0.86 | 33.00 | 50.69 | 3.39 | 46.22 |
| 小型 | 0.86 / 0.94 / 0 / 0.93 | 21.34 | 45.14 | 4.46 | 41.54 |

尺寸来自 Blender 的 Idle 首帧。每种配置按源权重和 Fit 的骨骼变换复算 406 帧，最低足底约为 0。壳内最大距离按 Float 稳定循环计算，均小于 UE 实测 47.31 cm。这个检查不覆盖 UE 过渡混合、物理滚动或所有斜坡。原胶囊是移动和交互的近似体，无法包住全部外伸细节，小型配置也保留了头顶空间。两份测试配置只证明在现有通道和规则下可以适配，不能直接作为极端体型的碰撞标准。

- 在编辑器复制表现资产，设置 VisualScale、TrunkWidth、ShortenLegsCm、StepLength、StrideCm。将测试用鼠种定义副本的 VisualProfile 指向新资产，再赋给临时普通鼠实例，重新 PIE。不要直接替换正式 DA 来比较多个个体。初始配置在出生前选定，未开发运行时换体型功能。
- `FRatPose::Fit` 在组件空间单独调整躯干、膝部和足端，再转换回父骨局部空间。按当前绑定姿势的参考爪位调步幅，足端保留高度。步长缩短时，同样速度自然提高频率。新鼠种可替换动作和参考步长。身体宽度不决定力量，腿长不改变速度，移动与 HP 仍归 Gameplay。
- 偷夹鼠可复用基础步态，另外校准搬夹时的口部和持物点。排球鼠需额外核对头顶接触、准备顶球和反击。两者本轮均未换模。骨架层级和绑定差异较小时复用核心骨名和行为键，单独校准肩髋、脚掌、头和尾巴。长躯干需要新增脊柱段、尾链变长或接地点明显漂移时，另建 Skeleton Variant 和对应 Mesh、ABP、动作集，必要时使用 IK Rig / IK Retargeter。沿用动作键，按该骨架重做适配，不强行播放普通鼠骨长的数据。
- 如确需更大或更小碰撞，由服务器单独配置并复核寻路代理、家具净空、夹笼范围、包裹和摆放。没有从视觉缩放推导胶囊，也未实现遗传系统。

## 6. 实际检查

全程使用独立测试档。工具测试复制已有起飞板许可测试档到单独槽。临时 PIE 驱动放在编辑器构建中，完成后移除并恢复 Build.cs，再构建和跑自动化。保留的专项用例见 [MouseRatVisualTests.cpp](../../Source/MouseMouse/Tests/MouseRatVisualTests.cpp)。

| 范围 | 结果 |
| --- | --- |
| Blender 5.3.1 | 生成可编辑工程，重新打开渲染，检查权重、法线、UV 和动作。use_nodes 有后续版本弃用提示 |
| UE 导入及重载 | 22 个新资产，重载 A101 复核两个普通鼠及两个特殊鼠，Map Check 0 错误 0 警告。未改静态几何和导航阻挡，无需重建地图 |
| Win64 Development | MouseMouseEditor、MouseMouse 均成功 |
| `Automation RunTests MouseMouse.P3A841` | 2/2。RigAndActions 检查真实资产、骨名、动作、材质槽和 Root Motion。FitBubbleAndCapture 在服务端临时世界按三份配置检查胶囊、移动、泡泡、活捉门槛和同源本体。三组低速输入都测得 50 cm/s 和 Walk |
| `Automation RunTests MouseMouse` | 66/66，54 项无警告，12 项带警告，带警告的用例名与 WardrobeRegression 一致。零失败、零漏跑。启动期仍有两条既有 `LogAutomationTest: Error: Condition failed`，出现在测试队列前，原因未定位 |
| 单人 PIE · MilkSingleE | 在 A101 进行三种体型的移动、包裹和捕获，三组均产生匹配的卡和本体 |
| 双人 Listen Server · MilkRouteE | 自然闲逛，靠近玩家触发 Flee → Sprint。单独暂停决策计时并用现有 AI 的 MoveToLocation 走 13 个检查点，覆盖茶几下、沙发绕行、鼠道和床下。卧室单独布置起点。茶几图中桌腿遮挡了部分鼠身。两端均采到 Idle、LookAround、Turn、Run、Flee、Sprint、Jump、Land |
| 双人 Listen Server · MilkGameE | 厨房普通鼠选食、叼取面包、回巢入库，双方采到 Eat。Host 用 E 和左键部署起飞板，Client 拾取并吹风，水平速度样本 409.78 cm/s。将同一只普通鼠放入板面扫描区，真实起飞，落地后约 42 HP。Host 再用泡泡枪命中，双方采到 Wind、Launch、Hit、Float |
| 单独撞墙 · MilkGameE | 用第二只普通鼠从既有 ApplyExternalLaunch 入口给初速度，撞 A101 实墙。上升时 HP 降至 62.29，Z 速度仍为 284.26 cm/s，随后 Hit → Launch → Land → Idle，落地无再次扣血。未直接设置 HP 或动画状态 |
| 双人 Listen Server · MilkFitE | 标准原鼠和两只测试实例均用 A101 尺寸出生，转向后 Y 从 484 到约 667。调用 TryWrapInBubble 验证同一载荷和壳半径。自然解包后走入临时配置为致死夹的 URatCaptureAreaComponent，真实重叠产生 3 个不同 GUID 和 3 张关联卡。按 GUID 核对 Client 本体的 Profile、Rest 与动画实例 |

### 排查及边界

- 初版程序测试中，未被控制器接管的临时鼠处于 MOVE_None，无法包裹。改用现有 PlaceBubbleTestRat 在测试地面初始化移动。另一次 PIE 误把门洞选作撞墙点，改用实体墙段。两次均未改玩法门槛。
- 试验变体最初在 BeginPlay 后缩放，造成泡泡过大。最终用正确的出生变换重测。物理球倒立和撞墙脸部穿插也在复测后修正。静态墙只使用最近一次有效接触的水平法线，狭角、动态障碍、尾尖或极端变形仍可能短暂相交。捕获图中的大白色占位物是原有鼠卡，未替换鼠卡模型。
- PIE 是本机同进程脚本驱动，使用输入事件、临时摆位、指定导航目标与观察相机，未做真人双机、弱网、迟加入、长期压力、打包或逐帧足底滑移误差测试。三体型捕获用真实重叠区域，未逐一手动部署夹笼。低血量活捉在临时世界验证。Walk 的稳定慢速样本也来自临时世界。未将其计为真人或双人实操。

## 7. 人工复测

1. 用隔离的 `-MouseTeamSaveSlot=RatReview01 -MouseAppearanceSlot=RatReview01` 启动编辑器。打开 A101，先单人 PIE，在厨房远观普通鼠取食，再靠近观察急转和逃跑。检查足底、头朝向和尾尖。
2. 设两人 Play As Listen Server。Client 对客厅鼠吹风，Host 观察真实移动与风吹表情。由 Host 拿泡泡枪命中，对照壳中原鼠和蜷尾。低血量前后分别试活捉，确认包裹不计入捕获。
3. 在有起飞板许可且已换局的测试槽部署板，诱导普通鼠踩板，检查弹起、撞墙、落地和后续寻路。用夹或低血量活捉后对照本体和卡，检查物理释放、朝向及拾取。
4. 要看变体，复制上述配置后在临时实例测试。新比例先测脚掌、尾链、鼠道、泡泡和捕获区，再决定是否采用专用骨架。
