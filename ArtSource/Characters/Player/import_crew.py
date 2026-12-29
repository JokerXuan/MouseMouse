"""Run with PythonScriptPlugin and -CrewAuthoring after the Blender build.
Fill missing assets. Explicitly list edited FBX stems in REFRESH for reimports.
"""
import unreal as u, json
from pathlib import Path
REFRESH=set()
assert '-CrewAuthoring' in u.SystemLibrary.get_command_line()
base='/Game/MouseGame/Characters/Player/'
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/'Temp/A831/fbx'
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
def fabric():
    ml=u.MaterialEditingLibrary
    mat=make('Materials/M_Crew',u.Material,u.MaterialFactoryNew())
    ml.delete_all_material_expressions(mat)
    props(mat,used_with_skeletal_mesh=True)
    def node(typ,x,y,**kw):
        return props(ml.create_material_expression(mat,getattr(u,'MaterialExpression'+typ),x,y),**kw)
    def link(a,b,pin,out=''):
        assert ml.connect_material_expressions(a,out,b,pin),pin
    def output(a,ch):
        assert ml.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+ch))
    tint=node('VectorParameter',-960,80,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))
    col=node('VertexColor',-960,-160)
    dye=node('LinearInterpolate',-650,0)
    link(col,dye,'A')
    link(tint,dye,'B')
    link(col,dye,'Alpha','A')
    grain=node('TextureSample',-950,380,texture=lib.load_asset('/Game/MouseGame/Environment/A101/Textures/T_A101_Grain'),sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    strength=node('ScalarParameter',-670,590,parameter_name='Weave',default_value=.06)
    sub=node('Subtract',-650,380,const_b=.5)
    link(grain,sub,'A','G')
    mul=node('Multiply',-460,360)
    link(sub,mul,'A')
    link(strength,mul,'B')
    add=node('Add',-280,300,const_b=1)
    link(mul,add,'A')
    paint=node('Multiply',-160,-120)
    link(dye,paint,'A')
    link(add,paint,'B')
    output(paint,'BASE_COLOR')
    glow=node('Multiply',-200,90,const_b=.045)
    link(dye,glow,'A')
    output(glow,'EMISSIVE_COLOR')
    output(node('ScalarParameter',-190,530,parameter_name='Roughness',default_value=.53),'ROUGHNESS')
    ml.recompile_material(mat)
    save(mat)
    pal=dict(Skin='ffca11',Teal='116c69',Short='104849',Shoe='146868',Milk='ffe9c7',Ink='301e27',Cocoa='602f29',Red='ed492e',Orange='ff791e',Navy='242941',Gold='ffa816',Plain='ffffff')
    for key,c in pal.items():
        mi=make('Materials/MI_'+key,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        ml.set_material_instance_parent(mi,mat)
        ml.set_material_instance_vector_parameter_value(mi,'Tint',u.LinearColor(*[(int(c[i:i+2],16)/255)**2.2 for i in (0,2,4)],1))
        if key in ['Teal','Short']:
            ml.set_material_instance_scalar_parameter_value(mi,'Weave',.44)
            ml.set_material_instance_scalar_parameter_value(mi,'Roughness',.76)
        ml.update_material_instance(mi)
        save(mi)
def fbx(name,skel):
    kind=name[:2]
    folder='Animations/' if kind=='AS' else 'Meshes/'
    existing=load(folder+name)
    if existing and name not in REFRESH:return existing
    t=props(u.AssetImportTask(),filename=str(src/(name+'.fbx')),destination_path=base+folder,destination_name=name,automated=True,save=False,replace_existing=True,replace_existing_settings=True)
    typ=dict(AS='ANIMATION',SK='SKELETAL_MESH',SM='STATIC_MESH')[kind]
    opt=props(u.FbxImportUI(),automated_import_should_detect_type=False,import_mesh=kind!='AS',import_as_skeletal=kind!='SM',import_animations=kind=='AS',import_materials=False,import_textures=False,create_physics_asset=False,mesh_type_to_import=getattr(u.FBXImportType,'FBXIT_'+typ))
    if kind!='SM' and skel:props(opt,skeleton=skel)
    if kind=='SK':
        props(opt.skeletal_mesh_import_data,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,vertex_color_import_option=u.VertexColorImportOption.REPLACE)
    if kind=='SM':
        props(opt.static_mesh_import_data,combine_meshes=True,auto_generate_collision=False,generate_lightmap_u_vs=False,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,vertex_color_import_option=u.VertexColorImportOption.REPLACE)
    if kind=='AS':
        props(opt.anim_sequence_import_data,import_bone_tracks=True,use_default_sample_rate=True)
    props(t,options=opt,factory=u.FbxFactory())
    tools.import_asset_tasks([t])
    u.log('CrewImport '+str(t.imported_object_paths))
    m=load(folder+name)
    assert m,name
    if kind!='AS':
        mi=load('Materials/MI_'+(stats[name][2] or 'Plain'))
        if kind=='SK':
            slots=m.get_editor_property('materials')
            assert len(slots)==1
            props(m,materials=[props(slots[0],material_interface=mi)])
        else:m.set_material(0,mi)
    save(m)
    return m
if not load('Materials/M_Crew'):
    fabric()
body=fbx('SK_Body',None)
skeleton=body.get_editor_property('skeleton')
if '/Meshes/' in skeleton.get_path_name():
    save(skeleton)
    lib.make_directory(base+'Skeleton')
    assert lib.rename_loaded_asset(skeleton,base+'Skeleton/SKEL_Crew')
    save(body)
save(skeleton)
for name in stats:
    if name!='SK_Body':fbx(name,skeleton)
for name in ['Idle','Walk','Run','Jump','Fall','Land','Turn']:
    seq=fbx('AS_'+name,skeleton)
    u.log('CrewClip '+name+' '+str(seq.get_play_length()))
u.log('CrewImport complete '+str(skeleton))
