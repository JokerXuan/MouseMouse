# 绒团鼠 · 普通鼠美术源文件

直接在 Blender 5.3.1 打开 [Rat_Normal.blend](Rat_Normal.blend)。默认无领巾和别针。模型用厘米，场景 Unit Scale 为 0.01，足底为 Z=0，面朝 -Y。导入本项目后网格朝 +Y，UMouseRatVisual 在胶囊空间偏航 -90°。

## 编辑与预览

- Outliner 按 Head、Face、Body、Limbs、Tail、Coat 分组，保留 40 个编辑网格。圆顶、眼窝、鼓起的脸颊和短口鼻在同一曲面上。Blender 用放射环线和顶点色预览虹膜，保留独立的高光和眼睑。UE 导出副本省去四处高光几何，改用带高光的虹膜贴图。修改 facepoint 或眼形后一起检查眼睑、嘴角、牙齿、胡须和耳根。sleeve 把四肢过渡到躯干与脚掌，每个脚掌有两条趾沟。
- Coat 下的 Down | directional tufts 是可单独隐藏的有向绒毛。groom() 用固定种子在蒙皮表面按面积采样，在脸颊补采发束，避免扫过眼角和鼻尖。每束用一片尖三角，按重心坐标继承法线、UV 位置、颜色和骨权，导出时与皮肤共用一个材质槽。手工挪动皮肤顶点时毛根不会自动吸附到新表面，需要一起编辑或从脚本重建。
- 选 Armature 打开 Dope Sheet 的 Action Editor。切换 Idle、LookAround、Walk、Run、Sprint、Flee、Turn、Eat、Jump、Land、Hit、Launch、Float、Wind、Rest。30 fps，末帧重复首帧，循环预览时将结束帧设为末帧减一。Idle、LookAround 与发现玩家时的自然眨眼由 UE 混合两组形态键驱动。默认隐藏叠加显示，可用视口右上角的叠加显示按钮切换，查看骨架时打开 In Front。
- 顶点组名对应骨名，在 Weight Paint 里检查过渡。build.py 的 pal 与插值函数设定底色。Pigment 的 RGB 储存颜色，Alpha 为 0 的绒面接收毛流，约 0.29 用于耳窝、爪垫等，0.6 为鼻头，1 为眼球。UE 的 M_RatVelvet 通过 MI_MilkDrop 调节 Tint、Weave、Fuzz、EyeRoughness 和 EyeSpecularLevel。重导时配套更新网格、贴图和材质。
- UV1 名为 Detail。paint_maps() 生成的 T_RatFleece（2048²，线性）按脸、躯干和肢体分区。毛束借用毛根处的纹理坐标。眼球在同一通道使用统一方向的局部投影，T_RatIris（256²，sRGB）可以在眼睑下平移。两张图均已打包进 .blend，PNG 随脚本导出到 Saved/Temp/Rat841/fbx。
- 运行时 UMouseRatVisual 保留本组件 Custom Primitive Data 的 0、1 两个浮点数给 GazeU、GazeV。改眼形后既要看 Blender 闭眼帧，也要在 UE 中左右移动玩家，检查两眼同向、瞳孔和鼻尖同向。玩家注视、惊动时耳朵和胡须的叠加动作只在游戏里运行。
- LookAround 的出发点是四足站立。眼睛先向一侧移动，抬身收爪，歪头停顿，单侧耳朵抽动，眨眼后回看。后爪保持接地，颈部反向补偿。第 22 帧附近看张望。查看眼睑时在 Face 中选中 Lash 和 Rim 的左右四个网格，用形态键预览。LidHalf 和 LidShut 权重从 (0,0) 过渡到 (1,0)，再到 (0,1) 时两眼闭合，开眼反向。用 preview.py --lids 输出三张预览，半闭和全闭时暂时隐藏 Blender 独立高光。坐姿用躯干带动肩部，尾根另设高度，不要让尾巴随骨盆向下翻。用 preview.py --draft 快看表情和运动，--sit 检查抬身中段和侧面，--fit 检查标准鼠耳窝与头部的间距，以及三体型的足底、尾尖、张望高度和泡泡半径。检查值只对应当前 A101 样板。
- UV0 给主体部件独立分区，毛束沿用下层皮肤区域，允许重叠。手工绘制高清贴图前另做等密度展开。保留各部件独立编辑能力，避免把未来特殊鼠的头身和骨长锁死。

## 重建与交接

在仓库根目录运行。build.py 会从头生成并写入本目录的 Rat_Normal.blend。先另存手工改动。只看已保存模型时直接运行 preview.py。

```powershell
$src = 'ArtSource/Characters/Rats/Normal'
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/build.py"
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py" -- --lids
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py" -- --contacts
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py" -- --fit
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py"
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py" -- --motion
```

- build.py 的 fbx 函数按选择集输出，-Y 前、Z 上、应用单位，保留法线与线性顶点色，不追加叶骨。使用 Blender 5.3 的 FBX 导出器，在本次网格导出期间跳过只有网格的重复绑定姿势，保留完整骨架绑定，随后恢复导出函数。仅合并导出副本，角色与骨架一起导出，动画只选骨架，单 Action 逐帧烘焙。不要把手工修改的源文件再用 build.py 覆盖。
- 中间件在 Saved/Temp/Rat841/fbx。stats.json 记录片段长度。preview.py 单独打开已保存工程，不回写。--contacts 测量每帧变形顶点，--fit 以三份样板参数复算蒙皮和壳内半径，--motion 渲染动作帧。Rig 图按姿态骨首尾投影，Weights 图用部分顶点组的实际权重着色。
- 在编辑器目标构建成功后，核对 Git LFS 锁和资产可写性。import_rat.py 会重新导入上述两张贴图，重建专用主材质节点并设置实例。下方命令只用于已接入的项目，指定 -RatPolish 跳过已有骨架、三份表现配置、动画蓝图、DA_Rat_Normal 和 BP_A101_Normal 的保存。首次建库时才去掉 -RatPolish 以执行这些配置写入。先确认材质图没有未备份的手工修改。重导时同时设置原网格与任务的 import_morph_targets，并检查 LidHalf、LidShut 均存在。已有 FBX 资产默认跳过，更新动作时在命令尾部加 -RatRefresh=AS_Rat_Run 等参数。准备重新导入的资产必须与骨架层级相容。

```powershell
& 'D:/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' "$PWD/MouseMouse.uproject" -run=pythonscript "-script=$PWD/$src/import_rat.py" -RatAuthoring -RatPolish -RatRefresh=SK_Rat_Normal -RatRefresh=AS_Rat_Idle -RatRefresh=AS_Rat_LookAround -EnablePlugins=PythonScriptPlugin -nullrhi -unattended -nop4 -MouseTeamSaveSlot=RatArtCheck -MouseAppearanceSlot=RatArtCheck
```

验证步骤、三种体型、截图和边界见[项目报告](../../../../Docs/Development/P3A841_NormalRat_ImplementationReport.md)。
