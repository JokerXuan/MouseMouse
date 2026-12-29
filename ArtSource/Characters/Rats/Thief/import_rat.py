"""Import the second species with the existing rig and shader. Run via UE -RatAuthoring."""
import unreal as u, json
from pathlib import Path
REFRESH={k.split('=',1)[1] for k in u.SystemLibrary.get_command_line().split() if k.startswith('-RatRefresh=')}
assert '-RatAuthoring' in u.SystemLibrary.get_command_line()
polish='-RatPolish' in u.SystemLibrary.get_command_line()
shared='/Game/MouseGame/Characters/Rats/Normal/'
base='/Game/MouseGame/Characters/Rats/Thief/'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'Temp/Rat842/fbx'
stats=json.loads((src/'stats.json').read_text())
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
def props(o,**d):
    for k,v in d.items():o.set_editor_property(k,v)
    return o
def save(o):
    assert lib.save_loaded_asset(o,False),o
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
def load(name):
    return lib.load_asset(base+name) if lib.does_asset_exist(base+name) else None
def make(name,cls,factory):
    return load(name) or tools.create_asset(name.split('/')[-1],base+name.split('/')[0],cls,factory)
def fbx(name,skel):
    kind=name[:2]
    folder='Animations/' if kind=='AS' else 'Meshes/'
    existing=load(folder+name)
    if existing and name not in REFRESH:return existing
    t=props(u.AssetImportTask(),filename=str(src/(name+'.fbx')),destination_path=base+folder,destination_name=name,automated=True,save=False,replace_existing=True,replace_existing_settings=True)
    typ=dict(AS='ANIMATION',SK='SKELETAL_MESH')[kind]
    opt=props(u.FbxImportUI(),automated_import_should_detect_type=False,import_mesh=kind!='AS',import_as_skeletal=kind!='SM',import_animations=kind=='AS',import_materials=False,import_textures=False,create_physics_asset=False,mesh_type_to_import=getattr(u.FBXImportType,'FBXIT_'+typ))
    if kind!='SM' and skel:props(opt,skeleton=skel)
    if kind=='SK':
        props(opt.skeletal_mesh_import_data,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
              vertex_color_import_option=u.VertexColorImportOption.REPLACE,import_morph_targets=True)
        # Atomic reimport reads the mesh's stored FBX options as well as the task.
        if existing:
            props(existing.get_editor_property('asset_import_data'),import_morph_targets=True)
    if kind=='AS':
        props(opt.anim_sequence_import_data,import_bone_tracks=True,use_default_sample_rate=True)
    props(t,options=opt,factory=u.FbxFactory())
    tools.import_asset_tasks([t])
    u.log('RAT842 '+str(t.imported_object_paths))
    m=load(folder+name)
    assert m,name
    if kind=='SK':
        morphs=[x.get_name() for x in m.get_editor_property('morph_targets')]
        u.log('RAT842 eyelids '+str(morphs))
        assert {'LidHalf','LidShut'}<=set(morphs),morphs
        slots=m.get_editor_property('materials')
        assert len(slots)==1
        props(m,materials=[props(slots[0],material_interface=mi)])
    save(m)
    return m

rig=lib.load_asset(shared+'Skeleton/SKEL_Rat')
mi=lib.load_asset(shared+'Materials/MI_MilkDrop')
assert rig and mi
mesh=fbx('SK_Rat_Thief',rig)
assert mesh.get_editor_property('skeleton')==rig
clips={}
for key,n in stats['clips'].items():
    name='AS_Thief_'+key
    clip=fbx(name,rig) if (src/(name+'.fbx')).exists() else lib.load_asset(shared+'Animations/AS_Rat_'+key)
    assert clip and clip.get_editor_property('skeleton')==rig,key
    assert abs(clip.get_play_length()-n/30)<.01,key
    clips[key]=clip
if not polish:
    factory=props(u.AnimBlueprintFactory(),target_skeleton=rig,parent_class=u.MouseRatAnim)
    abp=make('Blueprints/ABP_Rat_Thief',u.AnimBlueprint,factory)
    u.BlueprintEditorLibrary.compile_blueprint(abp)
    save(abp)
    def profile(name,**kwargs):
        p=make('Data/DA_Thief_'+name,u.MouseRatVisualProfile,props(u.DataAssetFactory(),data_asset_class=u.MouseRatVisualProfile))
        props(p,mesh=mesh,anim_class=abp.generated_class(),motions=clips,body_reach_cm=32.,
              trap_bite=u.Vector(0,30.98,22.68),
              stride_cm=dict(Walk=22.,Run=44.,Sprint=60.,Flee=65.,Sneak=38.,ApproachTrap=42.,
                             CarryTrap=40.,EscapeWithTrap=51.),**kwargs)
        save(p)
        return p
    standard=profile('Visual')
    profile('Slim',trunk_width=.85,shorten_legs_cm=.45,step_length=1.08)
    profile('Wide',trunk_width=1.2,shorten_legs_cm=1.32,step_length=.90)
    definition=lib.load_asset('/Game/MouseGame/Data/Rats/DA_Rat_Thief')
    props(definition,visual_profile=standard)
    save(definition)
    # Keep legacy SCS component IDs for placed instances. Do not hide the gameplay tell.
    bp=lib.load_asset('/Game/MouseGame/Blueprints/BP_Rat_Thief')
    sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
    fn=u.SubobjectDataBlueprintFunctionLibrary
    old=set('Body Head Muzzle Nose EyeL EyeR EarL EarR PawFL PawFR PawRL PawRR Tail Pack PackStrap'.split())
    for h in sub.k2_gather_subobject_data_for_blueprint(bp):
        obj=fn.get_associated_object(fn.get_data(h))
        if isinstance(obj,u.StaticMeshComponent) and obj.get_name().startswith('Thief'):
            key=obj.get_name().removesuffix('_GEN_VARIABLE')[5:]
            assert obj.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION,key
            old.remove(key)
            props(obj,visible=False,hidden_in_game=True)
    assert not old,old
    u.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
    u.log('RAT842 ready '+str(standard)+' '+str(rig)+' '+str(abp.generated_class()))
