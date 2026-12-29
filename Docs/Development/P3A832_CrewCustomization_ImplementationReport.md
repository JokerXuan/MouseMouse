# P3-A8.3.2 队员更衣室与个人外观保存

2026-12-29，UE 5.6.1，Windows，基线 `main` / `6287554`。复用 [P3-A8.3.1 奶酪队员](P3A831_PlayerCharacter_ImplementationReport.md) 的原始造型、网格、骨架、插槽、材质和动画。没有改地图、鼠种、团队经济或团队存档格式。

![A101 游戏进程中按 C 打开的更衣室](P3A832/Menu.png)

## 在 A101 使用

打开 `/Game/MouseGame/Maps/Lvl_A101_House`，用现有第一人称 Pawn 出生。HUD 右下角有 C 提示。按 C 打开本人的更衣室，游戏继续运行。

- 左侧依次是头型、眼睛、眉毛、鼻子、嘴巴、发型、上衣、裤子、鞋子、手套和饰品。右侧黄色选项为已穿戴项。下方六个数字是快速搭配入口，点选后仍能单独修改。
- 中间按住左键左右拖动，滚轮缩放。拉近时视点逐渐抬向面部。重置会恢复默认外观和初始机位。
- 头型页调身体色。发型、衣裤、鞋和手套可分别上色。先点某件饰品，再点底部色板给它染色，或点“取下当前饰品”。染色栏写明目标。发型和鼻子也可取下。未装备可选部件时色板回到身体。
- 随机搭配、快速搭配、重置和染色只改草稿。取消、C 关闭时丢弃草稿，界面获得键盘焦点时也处理 Esc，PIE 的 Esc 可能被编辑器截获。保存成功才自动关闭，失败保留草稿供重试。
- [厚切方酪、卷云头和圆框眼镜](P3A832/Block.png) · [缺角奶酪、安全帽、墨镜和胡子](P3A832/Helmet.png) · [红色背带衫](P3A832/Dye.png) · [多饰品及眼镜染色](P3A832/Final.png)

## 蓝图、输入与预览

- [WBP_CrewCustomization](../../Content/MouseGame/UI/WBP_CrewCustomization.uasset) 路径为 `/Game/MouseGame/UI/WBP_CrewCustomization`。父类 [UMouseCrewCustomization](../../Source/MouseMouse/UI/MouseCrewCustomization.h)。Designer 里可调画布、字体、位置、配色与 ScaleBox。保留 `UPROPERTY(meta=(BindWidget))` 对应的 Studio、Categories、Options、Colors、Samples、Caption、DyeLabel、Notice、Shuffle、ResetLook、Cancel、SaveLook 名称和类型。操作按钮用 UMouseCrewButton，OnClicked 通知对应回调。
- [AMouseMousePlayerController](../../Source/MouseMouse/MouseMousePlayerController.cpp) 构造时引用 WBP，子蓝图可覆盖 Customization Class。无需改关卡实例。SetupInputComponent 只给本地玩家绑定 C，保留原 Enhanced Input 映射。打开时 [CancelToolInput](../../Source/MouseMouse/MouseMouseCharacter.cpp) 先取消泡泡释放蓄力、部署预览和风机持续输入，再停止 Pawn 接受输入、清键并切换 UIOnly。关闭或 EndPlay 解绑界面、恢复游戏输入、视角和光标。其他控制器独立操作。
- [NativeConstruct 和 Update](../../Source/MouseMouse/UI/MouseCrewCustomization.cpp) 在 UViewport 的独立预览世界生成 AMouseCrewPreview，复用本人 Pawn 的 Wardrobe，设置独立布光。预览没有持物、导航、碰撞或网络复制。拖动只转预览 Actor，滚轮只动预览相机。NativeDestruct 销毁预览 Actor 及随附灯光，Slate 释放视口。
- 正式角色和预览都调用 [UMouseCrewMesh::Dress](../../Source/MouseMouse/Player/MouseAppearance.cpp)。换件先销毁旧模块，身体驱动 Leader Pose，细节挂接同一套 Socket。按当前头型优先使用 FitByHead，缺省使用 Offset。[Blender 源脚本](../../ArtSource/Characters/Player/build.py) 中两种头型共用眼鼻附近截面，冠部不同。[样板数据](../../ArtSource/Characters/Player/wardrobe.py) 没有单独头型修正。截图抽查眼镜、帽子、鼻子与两种头，未发现明显悬空。后续头型改变前脸曲率时要按头型 ID 配置覆盖值。
- Dress 只改材质实例的 Tint。头和眼皮跟随身体色，[材质图](../../ArtSource/Characters/Player/import_crew.py) 用顶点色 Alpha 区分染色和固定区域。对照截图可见眼白、瞳孔、拉链与鞋底保留分色，牙齿也走固定色，未做逐像素比对。第一人称仍仅在持物时显示本地手臂和手套，远端显示全身。没有改胶囊、速度、生命值、相机、HoldPoint 或捕鼠判定。

## 数据与网络

[DA_Crew](../../Content/MouseGame/Characters/Player/Data/DA_Crew.uasset) 有 28 个部件和 6 套预设。FMouseCharacterAppearance 的 Parts 存 FMouseWear 数组，每项为稳定 FName 和 FColor。预设序号仅用于本次点选。维护选项时保留唯一 ID、槽位、材质、网格类型和必要的 Socket，预设 0 保持合法。手套当前有一个模型，可换颜色。

[UMouseWardrobe::Select](../../Source/MouseMouse/Player/MouseWardrobeEditing.cpp) 在副本中替换同槽部件，检查双方 Excludes，保留其他槽位和原槽染色。头发、头饰、耳机三选一，胡子与鼻子互斥，眼镜可叠加。Accepts 检查必选槽、重复、ID、颜色透明度、共享骨架和资源。校验失败保留最后的合法选择。Randomize 从合法默认套装出发，按槽筛选可兼容项，打乱可选槽访问顺序并从 14 色中抽取染色，再做整套校验。

[AMouseCrewPlayerState](../../Source/MouseMouse/Player/MouseAppearanceProfile.cpp) 通过 UFUNCTION(Server/Client, Reliable) 在同一个拥有者连接上完成一次保存。

1. Owning Client 保留草稿和请求 GUID，SubmitPersonalLook 提交完整 ID 和颜色。没有目标玩家参数。
2. ServerSubmitLook 确认 Pawn 和 PlayerState 对应，使用该角色的 DA_Crew 校验。先在服务端 PlayerState 暂存 Approved，单次只接受一笔，再用 ClientWriteLook 指示所属玩家写盘。
3. 本机核对请求 GUID、当前控制权和合法性，仅写本机原先提交的草稿。房主不能下发文件路径。ServerConfirmWrite 只接受当前请求，成功后才把 Approved 发布到 Appearance，手动刷新服务端模型并 ForceNetUpdate。失败保留原公开外观，ClientFinishSave 通知界面。这样避免写盘失败时队友短暂看见未保存的外观。
4. 其他客户端通过 ReplicatedUsing 和 OnRep_Appearance 刷新 Simulated Proxy。原有 BeginPlay、PossessedBy、OnRep_PlayerState 继续补齐 Pawn 与状态的到达顺序。晚加入读取当前复制快照。网络不传网格指针和临时组件。
5. 本地控制器复用目标提示定时器，确认 Pawn、PlayerState、Wardrobe 与初始外观就绪后，每个新 PlayerState 读一次个人档，经 ServerSetAppearance 再校验。非无缝换局和换地图重走此流程。原 CrewPreset 命令仍是临时试穿，需在界面保存才持久化。

## 个人档与隔离

[UMousePlayerAppearanceSaveGame](../../Source/MouseMouse/Persistence/MousePlayerAppearanceSaveGame.cpp) 只保存版本 1 和当前 Look。由于项目没有跨机器账号标识，采用服务器发起、拥有者本机落盘的方式。默认位置 `Saved/SaveGames/MouseMouse_Appearance.sav`。同一 Windows 用户和游戏存档目录共用一个默认个人档。非 Shipping 可用 `-MouseAppearanceSlot=Review01` 追加测试后缀。单进程 PIE 后续客户端再附加 `_PIE1`、`_PIE2` 等，按实例区分。不同进程共用同一目录时应指定不同测试后缀。

序列化使用 SaveGameToMemory，外层加签名和 CRC，限制 64 KiB。读取必须走本类 Read。Windows 先写同目录临时文件，再用 MoveFileExW 替换。只读、无效 ID 或损坏文件不会被当作有效新外观。与 UMouseTeamSaveGame、鼠卡 GUID 和工具许可没有互相引用。团队测试另用 `-MouseTeamSaveSlot=ReviewTeam01`。

## 运行检查

[验证记录](P3A832/Verification.txt) 摘出原始日志、测试统计与截图 SHA-256。实机画面均来自 UE，D3D12，程序驱动。操作由临时非交付验证代码注入 GameViewportClient 按键，在目标窗口命中检测后向 Slate 路由按钮事件，直接向更衣室 Slate 控件发拖动和滚轮事件。截图使用 Slate TakeScreenshot 或游戏视口截图。脚本为复现站位移动了测试角色，为双人合影设置了观察相机。换装保存经过界面和正常网络调用。

| 环境 | 方法和实际结果 |
| --- | --- |
| 构建及静态检查 | 移除临时制图和输入代码及编辑器依赖后，Build.bat 构建 MouseMouseEditor 与 MouseMouse Win64 Development 均成功。A101 Map Check 为 0 错误、0 警告。没有修改几何和导航 |
| 专项自动化 | MouseMouse.P3A832 共 3/3，0 警告。Choices 覆盖无效选择回滚、双向互斥、染色和 128 次随机。PersonalSave 在单独的临时槽验证写读、拒绝覆盖、只读目标与 CRC。Widget 在临时世界加载实际 WBP 并检查视口和四个操作按钮 |
| 全量回归 | MouseMouse 共 64/64，52 项无警告，12 项带警告，0 失败、0 漏跑。与 CrewFinalSuite 对比，警告用例名及各自警告数相同。编辑器初始化在开始测试前仍有两条 LogAutomationTest 的 Condition failed，上一阶段日志也有，原因未定位。结果按队列和 index.json 统计 |
| 单人 PIE | A101，团队槽 UI832_WardrobeSolo2。按 C 后 W、E、左键未导致移动或拾取。保存后 E 拿枪，[第一人称持枪](P3A832/Grip.png)可见手套与染色手臂。再次开界面，Q 和左键后枪仍在手。取消后 Q 放下，W 和空格恢复，位移 51.1 cm，Jump 采样 Z 180.1 cm。此轮后又优化了预览构图，正式截图来自随后运行的游戏进程 |
| 起飞板输入 | 单人 PIE，UI832_WardrobePad，测试夹具用 TryPickupActor 拿起已解锁的板。长按左键进入预览，C 打开界面并松键，板仍在手。界面内再按 Q 与左键，持有不变。关闭后相同站位再次长按并释放，板进入 Ready |
| 游戏进程 A | UnrealEditor-Cmd.exe -game，A101，Final832 原来无档。依次点预设、拖动和缩放、随机两次、重置，逐一操作 11 个分类并染色。鼠标事件使距离 190 → 170 → 190，角度 18.7° → -17.2°。预览碰撞与复制均为 0。保存厚切方酪、兔耳和圆框等 12 项。读回一致，进程退出 |
| 进程 B 重开 | 新进程、同一 Final832 个人槽、不同空团队槽，先加载再按 C。[刚恢复时的画面](P3A832/Restart.png) 与 [存前草稿](P3A832/Final.png) 的部件和颜色逐项匹配，随机后取消仍与文件一致 |
| 写入失败 | 第三个游戏进程载入独立只读副本 Fail832。随机后保存返回 success=0，[界面提示失败](P3A832/Failure.png)且仍打开，正式 PlayerState 与文件内容未变，取消成功。测试前后副本 SHA-256 一致 |
| Listen Server | A101 单进程双人 PIE，Final832 房主恢复紫色兔耳队员。客户端从默认开始，[在自己的窗口编辑](P3A832/Client.png)时房主可走动，保存橙色、安全帽、墨镜、胡子和绿色翻领工装。房主外观未变，两个世界各核对两名玩家。加入第三人后，三个世界各按 PlayerId 比较三名玩家的 ID、颜色、实际网格和挂点 |
| 换局与跨图 | 为隔离外观测试，服务端调用 FinishRound(true) 创造胜利条件。房主对准 A101 的 NEXT ROUND 面板实际发送 E，走 RequestNextRound、团队保存及非无缝 ServerTravel。新 A101 通过三端比对后，服务器换到 Lvl_P3A7_LaunchPadPlaytest，再次通过三端比对。此项未重走三次捕鼠 |
| 团队隔离 | 独立槽 UI832_WardrobeNetFinal 由已存在的测试档 A101_Ride01 复制。编辑前后、NEXT ROUND 后、换图后共 4 次读取运行与磁盘快照。8 组均为相同 3 张卡的 GUID、鼠种和种子，三种正式图鉴各 1，鼠片 0，风机许可关、起飞板许可开。换局按原流程重写测试档，比较的是业务数据。默认 MouseMouse_Team.sav 哈希前后一致 |

![A101 客厅合影，左为房主，右为客户端](P3A832/Listen.png)

## 手工复测

1. 在仓库根目录用 PowerShell 启动独立测试，如下。首次使用新后缀。保持该个人后缀，下一次只换团队后缀即可检查隔离。去掉 `-game` 可进入编辑器。

   ```powershell
   & 'D:/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe' "$PWD/MouseMouse.uproject" /Game/MouseGame/Maps/Lvl_A101_House -game -MouseTeamSaveSlot=ReviewTeam01 -MouseAppearanceSlot=Review01
   ```
2. 按 C，分别试头型、耳机、发型、安全帽、眼镜。确认取下互斥项时有提示，眼镜保留。染色并放大看眼白、瞳孔、牙齿、鞋底。先取消重开，再保存退出，重启查看。持工具时重复开关，确认没有误丢、发射或部署。
3. 编辑器内选 Play As Listen Server，两人、单进程。各自保存不同外观，在对方屏幕上观察走跳、手持和转向。第三人 Late Join 后检查两位先加入者。用 MouseMouse.DumpTeamSave 取快照。正常完成目标，由房主 E 交互换局，核对重生后的外观和团队资产。
4. C++ 重编后可在控制台分别执行 `Automation RunTests MouseMouse.P3A832` 与 `Automation RunTests MouseMouse`，读最终队列结果。测试源码见 [MouseCrewCustomizationTests.cpp](../../Source/MouseMouse/Tests/MouseCrewCustomizationTests.cpp)。修改蓝图后注意 BindWidget 的名称和类型，选项缺失时检查 DA_Crew 的 ID、槽位、互斥与资源引用。

## 边界

- 程序驱动验证覆盖真实游戏进程与 PIE。没有真人双机、弱网、断线发生在写盘与回执之间、打包后 Shipping、所有排列的逐帧穿模或全分辨率测试。断线时本机可能已经写盘，重连按本机有效档向新服务器申请恢复。
- 本版只存当前一套，未实现账号绑定、云同步、分屏多用户、商城、解锁、鼠卡外观或新增模型。界面与部件名使用简体中文，HUD 快捷键提示随现有地图语言表切换。新发型或饰品超出当前构图时需要复核全身机位。
