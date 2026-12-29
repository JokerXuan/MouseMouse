# P3-A8.3.1　D 版奶酪队员与模块化外观

2026-12-29 · Unreal Engine 5.6.1 · Blender 5.3.1 · [GitHub 基线 12795d2](https://github.com/JokerXuan/MouseMouse/commit/12795d2c39f4a5e10c9adafb2a089c6dc4cd7f97)

![正式 A101 的默认队员](P3A831/Hero.png)

## 先看实机

所有图片来自正式地图 `/Game/MouseGame/Maps/Lvl_A101_House` 的 D3D12 PIE。截图时关闭屏幕 HUD，保留世界空间文字。第一人称来自原玩家相机，外部视角用临时 CameraActor 拍正在运行的 Pawn。运行中用受控起点、朝向、视口按键与外观请求取样，未保存临时相机或改动地图。单人、双人和加入后的世界分别使用真实玩家对象。

| 检查项 | A101 截图 |
| --- | --- |
| 默认角色 | [正面](P3A831/Front.png) · [侧面](P3A831/Profile.png) · [背面](P3A831/Rear.png) · [斜正面](P3A831/Hero.png) |
| 换装 | [青色耳机](P3A831/Cyan.png) · [紫色方头、眼镜和头发](P3A831/Plum.png) · [橙色安全帽、墨镜和胡子](P3A831/Orange.png) |
| 自身视野 | [平视客厅](P3A831/FirstPerson.png) · [低头 69°](P3A831/Down.png) |
| 泡泡枪 | [第一人称](P3A831/Gun.png) · [外观与抓握](P3A831/HoldGun.png) |
| 鼓风机 | [第一人称](P3A831/Blower.png) · [外观与抓握](P3A831/HoldBlower.png) |
| 客厅书本 | [第一人称](P3A831/Book.png) · [外观与抓握](P3A831/HoldBook.png) |
| Listen Server | [房主与客户端](P3A831/Listen.png) · [第三人加入后房主观察客户端持枪](P3A831/TeamTool.png) |

![房主与客户端穿着两套不同服装](P3A831/Listen.png)

## 查看与换装

1. 打开 A101，选择两名玩家和 Play As Listen Server。建议使用独立的 `-MouseTeamSaveSlot=CrewReview`。出生时两端都是 D 版。游戏窗口内打开控制台，在自己的窗口输入 `CrewPreset 1` 或 `CrewPreset 2`。回默认用 `CrewPreset 0`。指令由角色的 `UFUNCTION(Exec)` 提供，内部走同一个服务端 RPC。程序验收直接调用该函数，未模拟控制台字符输入。
2. 单独检查正侧背时，在空白关卡的放置面板搜索 **Mouse Crew Preview**，拖出 `AMouseCrewPreview`。选中后在 Appearance 的 **Preset** 填 0–5，按 F 聚焦，环绕检查。也可并排放置多份预览。编辑器预览走与玩家相同的 Dress 函数，没有玩家碰撞、持有槽或输入。请勿把样板演员保存进 A101。
3. 在内容浏览器打开 [DA_Crew](../../Content/MouseGame/Characters/Player/Data/DA_Crew.uasset)。在 Presets 复制一整套，编辑 Parts 每项的 Id 与 Color，然后保存并用新的数组下标测试。只想改预览时，把完整 Parts 复制到预览演员的 Override。清空 Override 返回预设。至少包含身体、头、眼、眉、嘴、上衣、裤子、鞋、手套各一项。鼻子、头发和配件可选，同槽只能一件。
4. 在 Styles 增加部件时指定唯一且不随中文显示名改变的 Id，填 Label、Slot、Garment 或 Detail、Material、Socket、Offset。Excludes 指定互斥槽。例子中帽子、耳机、头发互斥，胡子和鼻子互斥，眼镜可与安全帽共存。新头型若改变脸部曲面，在各五官的 FitByHead 以头型 ID 填替代的插槽局部变换。换头后同时检查侧面、抬眉与眼镜间距。
5. Body 控制皮肤、头壳和眼皮色，头壳与眼睛条目的 Color 不单独覆盖皮肤。Hair、Upper、Lower、Shoes、Gloves 与各配件使用自己的颜色，保留白眼、瞳孔、拉链和鞋底等固定色。Color 的 Alpha 保持 255。无效请求被拒绝，保留上一套。

| Preset | 主要部件 |
| --- | --- |
| 0 | 黄色 Wedge，侧目，队长眉，平嘴，翻领短袖与搭扣鞋 |
| 1 | 青色 Wedge，惊讶眼，露齿笑，耳机，背带衫、多袋裤和雨靴 |
| 2 | 紫色 Block，八字眉，歪嘴笑，圆框眼镜，卷发和纽扣鼻 |
| 3 | 橙色 Wedge，眯眼，安全帽、墨镜和胡子，多袋裤与雨靴 |
| 4 | 粉色 Wedge，兔耳、莓果鼻和露齿笑 |
| 5 | 绿色 Block，斜刘海、背带衫与搭扣鞋 |

## 模型与资产

[可编辑的 Crew.blend](../../ArtSource/Characters/Player/Crew.blend) 含 17 骨 Armature、29 个网格和 7 个有关键帧的 Action。默认集合里切换部件的眼睛图标即可对照，替换件及视角用手臂初始隐藏。保留 Blender 编辑材质。工作单位 0.01 m，正面 −Y，UE 导入后网格正面 +Y，继承角色网格的 −90° 偏航。程序建模入口见 [build.py](../../ArtSource/Characters/Player/build.py)。未使用第三方角色素材。

- 以 D 版四视图为准，圆角楔形奶酪有真实贯穿缺口和浅孔，眼球与瞳孔、高低眉、短嘴形成紧张表情。青绿工装有翻领、卷边、徽章、大拉链、腰包、后提环和厚底鞋。头型、五官、头发和装饰可拆。默认裸头高 66 cm，宽 76 cm，深 54 cm，鞋底至头顶约 188 cm，头占约 **35.1%**。胶囊仍为半径 34 cm、半高 96 cm，手套、头部及配饰能超出胶囊轮廓，不扩大移动和交互范围。
- Blender 重开测得默认外观 27,280 个三角形。基础身体 2,552、手套 3,240、上衣 4,148、裤子 4,108、鞋 5,056、楔形头 5,252、眼眉嘴 2,924。第一人称手臂另有 504 个三角形，复用现有手套。逐网格检查 UV 层覆盖面角、闭合边、法线、权重和各段动作的骨位变化。UV 为按局部主轴投影的重复纹理坐标，允许重叠，后续如需烘焙独占贴图须另展 UV。关节用邻骨渐变权重，袖口、鞋、手指等随相应骨骼，暂未制作逐指抓握。
- UE 目录 [Characters/Player](../../Content/MouseGame/Characters/Player) 有 51 个资产。Meshes 下有 9 个 Skeletal Mesh 和 20 个 Static Mesh，Skeleton/SKEL_Crew、Animations 下七段 AS_*、Materials 下一个 M_Crew 和十二个 MI_*，Data 下一个 DA_Crew。模型使用顶点色和 Alpha 染色遮罩，材质参数为 Tint、Weave、Roughness。织纹复用 A101 的 T_A101_Grain 绿色通道。每件蒙皮网格一个材质槽。没有额外物理资产、导航阻挡或复杂碰撞。
- 道具仍使用原来地图的模型。未创建新玩家蓝图子类，沿用 `/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter` 和 `BP_FirstPersonGameMode`。A101 既有扩容、语言和接缝修正保留。

| 槽 | 样例 ID |
| --- | --- |
| 身体、手套 | Body、Gloves |
| 头型 | Wedge、Block |
| 眼睛、眉毛 | SideEye、Squint、Surprise ／ Chief、Worry |
| 鼻、嘴 | Button、Berry ／ Deadpan、Smirk、Laugh |
| 头发 | Quiff、Tuft |
| 上装、裤装、鞋 | Jacket、Bib ／ Shorts、Cargo ／ Sneakers、Boots |
| 饰品 | Helmet、Bunny、Round、Shades、Phones、Whiskers |

## 骨架和动作

根骨 root → pelvis → spine → neck → head，spine 分出两条 upperarm → lowerarm → hand，pelvis 分出两条 thigh → calf → foot。左右后缀分别为 _l、_r。头壳和五官通过同一个 HeadSocket 对齐，两个头型保留相同的眼嘴承载曲面。插槽已经保存在 Skeleton 中。[校准代码](../../Source/MouseMouse/Player/MouseCrewSockets.cpp) 用绑定姿势逆变换求局部位置和旋转。下表为网格参考姿势中的目标坐标，单位 cm，Z 从鞋底起算。

| Socket | 父骨 | X, Y, Z |
| --- | --- | --- |
| HeadSocket | head | 0, 0, 155 |
| HairSocket、HatSocket | head | 0, 0, 185 |
| GlassesSocket | head | 0, 29, 148 |
| EarAccessorySocket | head | 0, 0, 150 |
| BackpackSocket | spine | 0, −20, 105 |
| ChestAccessorySocket | spine | 0, 19, 104 |
| WaistAccessorySocket | pelvis | 0, 23, 85 |
| LeftHandSocket | hand_l | 31, 4, 61 |
| RightHandSocket | hand_r | −31, 4, 61 |

[MouseCrewAnim.cpp](../../Source/MouseMouse/Player/MouseCrewAnim.cpp) 使用原生 UAnimInstance 与 FAnimInstanceProxy。PreUpdate 在游戏线程抓取速度、离地状态、偏航和持物位置，Evaluate 采样真实导入的 UAnimSequence，切换时混合约 0.11 秒。速度超过 5 cm/s 走，超过 320 cm/s 跑，沿用原有 600 cm/s 上限。Jump 与 Fall 按竖直速度区分，落地播放约 0.24 秒 Land。原地转动触发 Turn，Idle 对时使用 GameState 服务器时间。没有增加冲刺键。服装、鞋、手套走 Leader Pose。两段手臂按实际道具坐标伸展，泡泡枪和风机各有抓握目标，普通杂物按碰撞根组件包围尺寸估算。

[MouseMouseCharacter.cpp](../../Source/MouseMouse/MouseMouseCharacter.cpp) 保留原 ACharacter、Enhanced Input、CharacterMovement、ABP_Unarmed → ABP_FP_Copy 的相机驱动链。原两个 Manny 组件只隐藏自身，继续更新姿势。相机仍挂在第一人称 head，原偏移、控制旋转、FOV 和 HoldPoint (80, 0, −20) 保留。新 Crew 接在网络平滑网格下，抵消其参考姿势的平面偏移。第三人称完整模型对拥有者隐藏并投影，第一人称持物时单独显示 SK_ViewArms 和同色手套，沿用道具世界投影。空手低头不会看到头壳、颈部或衣领。可见骨架直接用原生动画实例，不需要另做 AnimBP 图。

## 联机职责

[MouseAppearance.h](../../Source/MouseMouse/Player/MouseAppearance.h) 与 [MouseAppearance.cpp](../../Source/MouseMouse/Player/MouseAppearance.cpp) 定义外观数据、组件、预览和 PlayerState。[GameMode](../../Source/MouseMouse/MouseMouseGameMode.cpp) 选择 AMouseCrewPlayerState。

- Owning Client 可用 CrewPreset 或 Blueprint 调用 ServerSetAppearance。FMouseCharacterAppearance 只传 FMouseWear 数组，每条是稳定 FName 和 FColor。预设数组下标只用于本地选取。
- Server 通过 UMouseWardrobe::Accepts 检查有效 ID、数量、重复与互斥槽、材质、Alpha、基础必选项与共享骨架。成功后写入 PlayerState，主动刷新服务器端模型，并 ForceNetUpdate。外观独立于团队存档、鼠卡与鼠片。CopyProperties 用于 PlayerState 迁移，本轮没有跨非无缝换局或重启后的外观存档。
- 客户端通过 ReplicatedUsing 和 DOREPLIFETIME 收到数据。OnRep_Appearance、OnRep_PlayerState、BeginPlay 和 PossessedBy 覆盖不同的到达顺序，Simulated Proxy 和晚加入者按同一张表组装。姿势按现有移动复制和持物关系本地求值，不传骨骼矩阵。
- 复测发现拥有者俯瞄 −12° 时，未激活相机的远端枪口原来仍水平。角色 Tick 只在非本地持物时取服务端 ControlRotation 或代理 BaseAimRotation，沿原相机和 HoldPoint 附着链补足方向。保持本地视角、实际道具所有权、射击判定和交互距离。

## 验证记录

[原始日志摘录、构建结果和资产 SHA256](P3A831/Verification.txt) 包括 Blender 重开、UE 读回、状态采样、两次独立存档 PIE、自动化与地图检查。核对前 GitHub main 和工作区 HEAD 一致，已有未提交的 A101 工作保留。仓库内没有找到 AGENTS.md。

| 项目 | 实测结果 |
| --- | --- |
| Blender | 重开 .blend，29 个网格均通过闭合与极小面检查，所有蒙皮权重归一，七段动作分帧采样有变化。缺角沿深度贯穿，边缘半径最小采样 8.98 cm |
| 最终构建 | 移除临时 PIE 驱动及 UnrealEd 依赖后，MouseMouseEditor 与 MouseMouse Win64 Development 均 Succeeded |
| 专项自动化 | `Automation RunTests MouseMouse.P3A831` 为 3/3，0 警告。Wardrobe 检查合法组合和拒绝路径，Rig 检查插槽、同序骨骼、材质槽和七段动画，Preview 在临时世界逐套换装检查组件残留、碰撞及 Leader Pose |
| 全量自动化 | `Automation RunTests MouseMouse` 为 61/61，49 项无警告，12 项带警告。与本机上一轮 Height_Full 对比，带警告用例名字相同。新增三项都成功 |
| Map Check | 正式 A101，0 错误、0 警告。没有编辑关卡几何、碰撞或导航 |
| 单人 PIE | 独立槽 Art831_CrewFinalPlay。验证默认及预设 1–3、原生视角、低头、转向、W 加速行走与跑步、空格跳跃和落地。地面 Z 98.1、最高采样 187.8 cm，观察到 Jump → Fall → Land → Idle。E 拾取泡泡枪与风机，分别 Q 释放，E 拿书后左键投出，脱手速度采样 994.7 cm/s |
| 双人及晚加入 PIE | 独立槽 Art831_CrewAim。单进程 Listen Server，先检查默认，再由房主选 2、客户端选 1。第三人连接后，逐世界按 PlayerId 比较整套 ID、颜色、实际网格和服装跟随，三方分别为 12、10、9 个选项。实按键由程序注入，Client 的 W 和空格触发起跳、下落，房主和客户端在升降采样点分别同为 Jump 和 Fall |
| 联机持物 | 第三人连接后，客户端 E 拿起原泡泡枪，俯瞄 −12°，三端枪口俯仰均为 −12°。以枪为坐标系，三端左手均约 (−0.76, −15.65, 0.32)，右手约 (−12.23, 15.15, −2.65) cm。晚加入端偏航 109.69°，拥有者与房主为 110°。随后客户端 Q 释放，确认两侧持有槽清空 |

![本地风机视角](P3A831/Blower.png)

**证据范围。** 自动化里预览测试用临时游戏世界。实际截图和按键验证都来自打开 A101 后的 PIE。为分项取景和靠近原场景拾取物，临时驱动安排站位、视角和取样时刻，E、Q、鼠标、W 和空格经游戏视口送入。没有直接赋值最终持有关系、速度或动画状态。场景原有移动逻辑没有慢走键，Walk 是加速中间阶段。双人画面来自房主窗口，其他视口以状态采样核对。

**修正和限制。** 初次读回发现材质未写回、颜色顺序错误，已修正。重导材质曾触发已被默认对象引用的资源断言，现用独立创作参数且保留已有主材质。一次风机起点在补给区外，改到台前后重新执行。后续修正贯穿缺角、鞋带、低头遮挡、抓握包围盒与远端俯仰。UE 启动阶段有两条 `LogAutomationTest: Error: Condition failed`，上一轮 Height_FinalCheck 也有同样记录，尚未定位来源。它们在测试队列前出现，正式自动化报告没有失败项。

未进行真人双机、打包版试玩、弱网延迟测试或全组合逐帧穿模检查。物品脱手验证依据前后附着、速度和实机截图，没有对每个释放帧做几何求交。移动预测和网络量化可能造成起跳顶点附近短暂相位差，早期一次采样曾出现服务器 Jump、客户端 Fall，不作逐帧完全同步保证。现有全身骨架与第一人称 Manny 驱动仍计算，后续可针对大量玩家做性能分析。手套是有手指造型的整体手骨，瞳孔随眼型、牙齿随嘴型切换，尚无独立指节或面部绑定。没有新增商城、定制界面、外观云存档、鼠鼠模型、其他房间美术或复杂 LOD。

## 美术维护

正常查看直接打开 UE 内容或 Blender 源文件。重建前另存手工编辑，`build.py` 会重新生成并覆盖同名 .blend。Blender 后台运行会把 FBX 和统计放在 `Saved/Temp/A831/fbx`。UE Python 创作命令用 `-CrewAuthoring -SCCProvider=None -EnablePlugins=PythonScriptPlugin -run=pythonscript` 加 `-script=<绝对路径>`，不要把创作参数用于正常游戏。先用 [import_crew.py](../../ArtSource/Characters/Player/import_crew.py) 补齐缺失的模型、骨架、材质和动作，需要重导时把 FBX 名称（去扩展名）填入 REFRESH。仅在需要重置样板时执行 [wardrobe.py](../../ArtSource/Characters/Player/wardrobe.py)，会重写样板预设、样式和插槽。导入后用正常启动参数重开，跑专项测试并在 A101 复核。
