"""Reset the sample wardrobe and calibrate sockets in UE after FBX import.
Use -CrewAuthoring. This replaces edited presets, styles and authored socket transforms.
"""
import unreal as u
assert '-CrewAuthoring' in u.SystemLibrary.get_command_line()
base='/Game/MouseGame/Characters/Player/'
lib=u.EditorAssetLibrary
def load(path):
    a=lib.load_asset(base+path)
    assert a,path
    return a
def props(o,**d):
    for k,v in d.items():o.set_editor_property(k,v)
    return o
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
sk=load('Skeleton/SKEL_Crew')
u.SystemLibrary.execute_console_command(world,'MouseMouse.FitCrewSockets')
assert lib.save_loaded_asset(sk,False)
factory=props(u.DataAssetFactory(),data_asset_class=u.MouseWardrobe)
wardrobe=load('Data/DA_Crew') if lib.does_asset_exist(base+'Data/DA_Crew') else u.AssetToolsHelpers.get_asset_tools().create_asset('DA_Crew',base+'Data',u.MouseWardrobe,factory)
entries=[]
def add(slot,ids,labels,socket='',excludes=()):
    for key,label in zip(ids.split(),labels.split(),strict=True):
        name=('SM_' if socket else 'SK_')+key
        mesh=load('Meshes/'+name)
        if socket:
            dye=mesh.get_material(0)
        else:
            palette=dict(Body='Skin',Gloves='Milk',Jacket='Teal',Bib='Teal',Shorts='Short',Cargo='Short',Sneakers='Shoe',Boots='Shoe')
            dye=load('Materials/MI_'+palette[key])
            slots=mesh.get_editor_property('materials')
            slot0=props(slots[0],material_interface=dye)
            props(mesh,materials=[slot0])
            assert lib.save_loaded_asset(mesh,False)
        assert dye,key
        item=props(u.MouseStyle(),id=key,label=label,slot=getattr(u.MouseSlot,slot),material=dye,excludes=[getattr(u.MouseSlot,x) for x in excludes])
        if socket:props(item,detail=mesh,socket=socket+'Socket')
        else:props(item,garment=mesh)
        entries.append(item)
add('BODY','Body','奶酪队员')
add('HEAD','Wedge Block','缺角奶酪 厚切方酪','Head')
add('EYES','SideEye Squint Surprise','瞟一眼 眯眼 震惊','Head')
add('BROWS','Chief Worry','自信眉 八字眉','Head')
add('MOUTH','Deadpan Smirk Laugh','平嘴 歪嘴笑 露齿笑','Head')
add('NOSE','Button Berry','纽扣鼻 莓果鼻','Head')
add('HAIR','Quiff Tuft','卷云头 斜刘海','Hair',['HAT','EARS'])
add('UPPER','Jacket Bib','翻领工装 背带衫')
add('LOWER','Shorts Cargo','卷边短裤 多袋工装裤')
add('GLOVES','Gloves','奶油手套')
add('SHOES','Sneakers Boots','搭扣鞋 雨靴')
add('HAT','Helmet Bunny','安全帽 兔耳朵','Hat',['HAIR','EARS'])
add('GLASSES','Round Shades','圆框眼镜 墨镜','Glasses')
add('EARS','Phones','耳机','EarAccessory',['HAIR','HAT'])
add('BEARD','Whiskers','神气胡子','Glasses',['NOSE'])
def wear(name,hexcolor):
    r,g,b=(int(hexcolor[j:j+2],16) for j in (0,2,4))
    return props(u.MouseWear(),id=name,color=u.Color(r=r,g=g,b=b,a=255))
def look(keys,skin,upper,lower,shoes,extra):
    colors=[skin,skin,skin,'321c23','301e27',upper,lower,shoes,'ffe9c7']+extra.split()
    return props(u.MouseCharacterAppearance(),parts=[wear(k,c) for k,c in zip(keys.split(),colors,strict=True)])
presets=[
    look('Body Wedge SideEye Chief Deadpan Jacket Shorts Sneakers Gloves','ffca11','116c69','104849','146868',''),
    look('Body Wedge Surprise Chief Laugh Bib Cargo Boots Gloves Phones','43dcdf','138789','253951','126575','ff791e'),
    look('Body Block SideEye Worry Smirk Jacket Shorts Sneakers Gloves Round Quiff Button','c993fa','3663a0','292d50','4a389c','302341 583339 f07f5b'),
    look('Body Wedge Squint Chief Smirk Bib Cargo Boots Gloves Helmet Shades Whiskers','ff9222','287977','153f4e','2e5659','f8c32a 232137 632820'),
    look('Body Wedge SideEye Worry Laugh Jacket Cargo Boots Gloves Bunny Berry','f9a8bf','b53850','392847','b63958','ffedd0 e54335'),
    look('Body Block Surprise Chief Laugh Bib Shorts Sneakers Gloves Tuft','8ce3a1','3479c3','28406f','235988','672833')]
props(wardrobe,styles=entries,presets=presets,view_arms=load('Meshes/SK_ViewArms'),motions={k:load('Animations/AS_'+k) for k in 'Idle Walk Run Jump Fall Land Turn'.split()})
assert lib.save_loaded_asset(wardrobe,False)
u.log('CrewData '+str(len(entries))+' styles '+str(len(presets))+' presets')
