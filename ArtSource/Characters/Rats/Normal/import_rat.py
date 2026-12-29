"""Run with PythonScriptPlugin and -RatAuthoring after the Blender build.
Fill missing assets. Use -RatRefresh=AS_Rat_Run for each edited FBX. Use -RatPolish to keep existing profiles and blueprints.
"""
import unreal as u, json
from pathlib import Path
REFRESH={k.split('=',1)[1] for k in u.SystemLibrary.get_command_line().split() if k.startswith('-RatRefresh=')}
assert '-RatAuthoring' in u.SystemLibrary.get_command_line()
polish='-RatPolish' in u.SystemLibrary.get_command_line()
base='/Game/MouseGame/Characters/Rats/Normal/'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'Temp/Rat841/fbx'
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
    u.log('RAT841 '+str(t.imported_object_paths))
    m=load(folder+name)
    assert m,name
    if kind=='SK':
        morphs=[x.get_name() for x in m.get_editor_property('morph_targets')]
        u.log('RAT841 eyelids '+str(morphs))
        assert {'LidHalf','LidShut'}<=set(morphs),morphs
        slots=m.get_editor_property('materials')
        assert len(slots)==1
        props(m,materials=[props(slots[0],material_interface=mi)])
    save(m)
    return m

def texture(name,mask=False):
    task=props(u.AssetImportTask(),filename=str(src/(name+'.png')),destination_path=base+'Textures',
               destination_name=name,automated=True,save=False,replace_existing=True)
    tools.import_asset_tasks([task])
    out=load('Textures/'+name)
    assert out and task.imported_object_paths,name
    props(out,srgb=not mask,compression_settings=(u.TextureCompressionSettings.TC_MASKS if mask else u.TextureCompressionSettings.TC_DEFAULT))
    save(out)
    return out

def velvet():
    """One rat-only shader. Vertex RGB is the painted base, alpha selects cornea and nose response."""
    nap_map=texture('T_RatFleece',True)
    eye_map=texture('T_RatIris')
    mat=make('Materials/M_RatVelvet',u.Material,u.MaterialFactoryNew())
    ml.delete_all_material_expressions(mat)
    props(mat,used_with_skeletal_mesh=True)
    def node(typ,x,y,**kw):
        return props(ml.create_material_expression(mat,getattr(u,'MaterialExpression'+typ),x,y),**kw)
    def link(a,b,pin,out=''):
        assert ml.connect_material_expressions(a,out,b,pin),pin
    def output(a,ch):
        assert ml.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+ch))
    def param(name,val,x,y):
        return node('ScalarParameter',x,y,parameter_name=name,default_value=val)
    col=node('VertexColor',-1390,-380)
    tint=node('VectorParameter',-1390,-110,parameter_name='Tint',default_value=u.LinearColor(1.,1.,1.,1.))
    dyed=node('Multiply',-860,-310)
    link(col,dyed,'A')
    link(tint,dyed,'B')
    # The detail channel holds groom coordinates and eye-local UVs on the corneas.
    uv=node('TextureCoordinate',-1470,300,coordinate_index=1)
    grain=node('TextureSample',-1240,280,texture=nap_map,
               sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(uv,grain,'UVs')
    centered=node('Subtract',-940,285,const_b=.5)
    link(grain,centered,'A','B')
    fibre=node('Multiply',-690,280)
    link(centered,fibre,'A')
    link(param('Weave',.79,-950,490),fibre,'B')
    # A diffuse, grazing lift that preserves the value of the dark facial features.
    edge=node('Fresnel',-990,18,exponent=3.,base_reflect_fraction=0.)
    rim=node('Multiply',-690,8)
    link(edge,rim,'A')
    link(param('Fuzz',.39,-966,155),rim,'B')
    nap=node('Add',-444,26)
    # Only the coat receives full directional fibres. Skin and pads retain a soft grain.
    skin=node('Multiply',-922,654,const_b=3.65)
    link(col,skin,'A','A')
    amount=node('Saturate',-708,652)
    link(skin,amount,'')
    velvet_only=node('LinearInterpolate',-494,376,const_b=0.)
    link(fibre,velvet_only,'A')
    link(amount,velvet_only,'Alpha')
    link(velvet_only,nap,'A')
    link(rim,nap,'B')
    strength=node('Add',-287,46,const_b=1.)
    link(nap,strength,'A')
    paint=node('Multiply',-100,-199)
    link(dyed,paint,'A')
    link(strength,paint,'B')
    # CPD 0/1 are written only by UMouseRatVisual, independently per component.
    aim=node('AppendVector',-931,-815)
    for k,axis in enumerate(['U','V']):
        shift=node('ScalarParameter',-1250,-914+k*164,parameter_name='Gaze'+axis,
                   use_custom_primitive_data=True,primitive_data_index=k,default_value=0.)
        link(shift,aim,'A' if k==0 else 'B')
    lens=node('Add',-691,-881)
    link(aim,lens,'A')
    link(uv,lens,'B')
    iris=node('TextureSample',-425,-886,texture=eye_map,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    link(lens,iris,'UVs')
    bias=node('Subtract',-615,-536,const_b=.8)
    link(col,bias,'A','A')
    boost=node('Multiply',-394,-536,const_b=5.)
    link(bias,boost,'A')
    mask=node('Saturate',-181,-536)
    link(boost,mask,'')
    finish=node('LinearInterpolate',158,-298)
    link(paint,finish,'A')
    link(iris,finish,'B')
    link(mask,finish,'Alpha')
    output(finish,'BASE_COLOR')
    fill=node('Multiply',-103,252,const_b=.045)
    link(finish,fill,'A')
    output(fill,'EMISSIVE_COLOR')
    for x,name,matte,glass,channel in [
            (480,'Roughness',.89,.30,'ROUGHNESS'),(790,'SpecularLevel',.12,.17,'SPECULAR')]:
        response=node('LinearInterpolate',-112,x)
        link(param(name,matte,-507,x),response,'A')
        link(param('Eye'+name,glass,-507,x+132),response,'B')
        link(col,response,'Alpha','A')
        output(response,channel)
    ml.recompile_material(mat)
    save(mat)
    return mat

ml=u.MaterialEditingLibrary
mi=make('Materials/MI_MilkDrop',u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
ml.set_material_instance_parent(mi,velvet())
ml.set_material_instance_vector_parameter_value(mi,'Tint',u.LinearColor(1.,1.,1.,1.))
ml.set_material_instance_scalar_parameter_value(mi,'Weave',.79)
ml.set_material_instance_scalar_parameter_value(mi,'Roughness',.89)
ml.update_material_instance(mi)
save(mi)
existing_rig=load('Skeleton/SKEL_Rat')
if polish:assert existing_rig
mesh=fbx('SK_Rat_Normal',existing_rig)
skeleton=mesh.get_editor_property('skeleton')
if polish:assert skeleton==existing_rig
if '/Meshes/' in skeleton.get_path_name():
    save(skeleton)
    lib.make_directory(base+'Skeleton')
    assert lib.rename_loaded_asset(skeleton,base+'Skeleton/SKEL_Rat')
    save(mesh)
if not polish:save(skeleton)
clips={}
for key,n in stats['clips'].items():
    clip=fbx('AS_Rat_'+key,skeleton)
    assert abs(clip.get_play_length()-n/30)<.01, (key,clip.get_play_length())
    assert clip.get_editor_property('skeleton')==skeleton
    clips[key]=clip
if polish:
    u.log('RAT841 visual refresh '+str(REFRESH)+' '+str(skeleton))
else:
    factory=props(u.AnimBlueprintFactory(),target_skeleton=skeleton,parent_class=u.MouseRatAnim)
    abp=make('Blueprints/ABP_Rat_Normal',u.AnimBlueprint,factory)
    u.BlueprintEditorLibrary.compile_blueprint(abp)
    save(abp)
    def profile(name,**kwargs):
        p=make('Data/DA_Rat_'+name,u.MouseRatVisualProfile,props(u.DataAssetFactory(),data_asset_class=u.MouseRatVisualProfile))
        props(p,mesh=mesh,anim_class=abp.generated_class(),motions=clips,
              stride_cm={'Walk':22.,'Run':44.,'Sprint':60.,'Flee':65.},**kwargs)
        save(p)
        return p
    normal=profile('Normal_Visual')
    profile('Fit_Wide',trunk_width=1.25,shorten_legs_cm=1.8,step_length=.86)
    profile('Fit_Small',visual_scale=.86,trunk_width=.94,step_length=.93)
    definition=lib.load_asset('/Game/MouseGame/Data/Rats/DA_Rat_Normal')
    props(definition,visual_profile=normal)
    save(definition)
    # Retire only the original A101 normal-rat blockout pieces. Retain SCS IDs for existing instances.
    bp=lib.load_asset('/Game/MouseGame/Maps/A101/BP_A101_Normal')
    sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
    fn=u.SubobjectDataBlueprintFunctionLibrary
    old=set('Body Head Muzzle Nose Tail EarL InnerL EyeL PawL ToeL EarR InnerR EyeR PawR ToeR'.split())
    for h in sub.k2_gather_subobject_data_for_blueprint(bp):
        obj=fn.get_associated_object(fn.get_data(h))
        if isinstance(obj,u.StaticMeshComponent):
            key=obj.get_name().removesuffix('_GEN_VARIABLE')
            if key in old:
                assert obj.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION,key
                props(obj,visible=False,hidden_in_game=True)
                old.remove(key)
    assert not old,old
    u.BlueprintEditorLibrary.compile_blueprint(bp)
    save(bp)
    u.log('RAT841 ready '+str(normal)+' '+str(skeleton)+' '+str(abp.generated_class()))
