# 偷夹鼠 · 发条包

用 Blender 5.3.1 打开 [Rat_Thief.blend](Rat_Thief.blend)。厘米场景，Unit Scale 0.01，足底 Z=0，朝 -Y，导入后在 UE 网格空间朝 +Y。ArtSource 保留分件、骨架、颜料和 23 个 Action。切换到 Action Editor，选择 Armature，末帧重复首帧。检查眼睑时选择 Face 中两侧 Lash 和 Rim，LidHalf 与 LidShut 从 (0,0) 过渡到 (1,0)，再到 (0,1)。

## 编辑

- Head、Face、Body、Limbs、Tail 和 Coat 负责轮廓与短绒，Disguise 中的两片眼罩、补线、鼻梁和眉毛可单独改，Loot 下为背包、包扣、提手和发条钥匙。背包跟随 pelvis 和 spine_01，包底偏向骨盆。发条只属于网格。
- [build.py](build.py) 里 palette 设置颜色，sculpt 同步改变头部、眼睑、四肢和躯干。短绒跟随变形后的皮肤重新采样。pose、strides 和 grab 控制专属片段、着地距离及前爪够取。不要改变骨骼顺序、名称、共享参考姿势或把道具并入 FBX。
- 共用 [普通鼠的生成入口](../Normal/build.py) 及 [检查脚本](../Normal/preview.py)。偷夹鼠入口通过 runpy 传入当前目录、配色、动作和输出位置，不读写普通鼠的 .blend。仅运行本目录的脚本来更新本鼠。手改模型后请先另存，build.py 将覆盖本目录 Rat_Thief.blend。
- 导出副本合并为一槽，保留 Pigment、UV0、Detail、LidHalf 和 LidShut。FBX 使用 -Y Forward / Z Up，逐帧烘焙 30 fps，无新叶骨。FBX 与统计写入 Saved/Temp/Rat842/fbx。现有贴图和 MI_MilkDrop 直接复用。改牙齿后要在 UE 的三个 DA_Thief_* 表现配置里复核 TrapBite，它使用网格参考姿势的厘米坐标。

## 重建与检查

在仓库根目录执行。预览脚本只读已保存工程。默认生成转面、骨架和权重，--fit 复算三种体型，--contacts 测地面接触，--stride 检验权重、法线、步幅和包底接触。--motion 与 --heist 分别生成基础、偷窃动作帧，都写入 Saved/Temp/Rat842/Take*.png，切换前先把上一组另存。

```powershell
$src = 'ArtSource/Characters/Rats/Thief'
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/build.py"
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py" -- --fit
& 'D:/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P "$src/preview.py"
```

编辑器目标编译成功后，核对资产引用、LFS 锁及可写性。常规仅更新指定 FBX。要更新动画再追加如 -RatRefresh=AS_Thief_CarryTrap。首次建库或重写三个表现配置、动画蓝图、DA_Rat_Thief 和 BP_Rat_Thief 时才移除 -RatPolish。保留旧蓝图组件 ID 和拆夹指示器。

```powershell
& 'D:/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' "$PWD/MouseMouse.uproject" -run=pythonscript "-script=$PWD/$src/import_rat.py" -RatAuthoring -RatPolish -RatRefresh=SK_Rat_Thief -EnablePlugins=PythonScriptPlugin -nullrhi -unattended -nop4 -MouseTeamSaveSlot=ThiefArtReview -MouseAppearanceSlot=ThiefArtReview
```

动作切换、实机验收和后续适配见[实施报告](../../../../Docs/Development/P3A842_ThiefRat_ImplementationReport.md)。
