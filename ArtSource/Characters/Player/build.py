"""Build the original D crew, Blender 5.3. All modelling measurements in cm.
Run from the project root with blender -b -t 6 --factory-startup --python-exit-code 1 -P ArtSource/Characters/Player/build.py
"""
import bpy, bmesh, json, os
from math import sin, cos, pi, copysign, radians
from mathutils import Vector as V, Euler, Matrix, Quaternion
from pathlib import Path
here=Path(__file__).resolve().parent
out=here.parents[2]/'Saved/Temp/A831/fbx'
out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
sc.render.fps=30
sc.frame_start=1
sc.tool_settings.use_keyframe_insert_auto=False
data=bpy.data.armatures.new('SKEL_Crew')
rig=bpy.data.objects.new('Armature',data)
sc.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
def bone(name,head,tail,parent=None):
    b=data.edit_bones.new(name)
    b.head=point(head)
    b.tail=point(tail)
    if parent:b.parent=data.edit_bones[parent]
    b.align_roll(V((0,-1,0)))
def point(p):return (p[0],-p[1],p[2])
bone('root',(0,0,0),(0,0,15))
bone('pelvis',(0,0,71),(0,0,85),'root')
bone('spine',(0,0,85),(0,0,111),'pelvis')
bone('neck',(0,0,111),(0,0,125),'spine')
bone('head',(0,0,125),(0,0,174),'neck')
sides=[(-1,'_r'),(1,'_l')]
for i,s in sides:
    bone('upperarm'+s,(19*i,0,111),(27*i,0,88),'spine')
    bone('lowerarm'+s,(27*i,0,88),(31*i,2,69),'upperarm'+s)
    bone('hand'+s,(31*i,2,69),(31*i,3,55),'lowerarm'+s)
    bone('thigh'+s,(13*i,0,70),(14*i,1,42),'pelvis')
    bone('calf'+s,(14*i,1,42),(15*i,0,15),'thigh'+s)
    bone('foot'+s,(15*i,0,15),(15*i,15,5),'calf'+s)
bpy.ops.object.mode_set(mode='OBJECT')
rig.select_set(False)
palette=dict(Skin='ffca11',Shade='de9506',Teal='116c69',Short='104849',Shoe='146868',Red='ed492e',Orange='ff791e',
    Milk='ffe9c7',White='fff9ed',Ink='301e27',Cocoa='602f29',Mint='46c8b1',Navy='242941',Gold='ffa816',Pink='ff977e',Sky='78f3ff')
mats={}
for key,value in palette.items():
    m=bpy.data.materials.new(key)
    m.diffuse_color=(*(pow(int(value[k:k+2],16)/255,2.2) for k in (0,2,4)),1)
    mats[key]=m
exportmat=bpy.data.materials.new('Crew')
verts,faces,ids,slots=[],[],[],[]
parts={}
T=2*pi
ident=Matrix.Identity(3)
def rot(a):
    return Euler(tuple(radians(i) for i in a)).to_matrix() if not isinstance(a,Matrix) else a
def spin(n):
    return [i*T/n for i in range(n)]
def point(p):
    return (p[0],-p[1],p[2])
def shell(m,rows,center=(0,0,0),a=ident,loop=False):
    if m not in slots:slots.append(m)
    mat=slots.index(m)
    start=len(verts)
    R=rot(a)
    n=len(rows[0])
    for row in rows:
        verts.extend(point(V(center)+R@V(p)) for p in row)
    groups.extend([weight]*(len(verts)-start))
    def face(f):
        faces.append(f)
        ids.append(mat)
    for j in range(len(rows) if loop else len(rows)-1):
        s=start+j*n
        t=start+(j+1)%len(rows)*n
        for i in range(n):
            k=(i+1)%n
            face((s+i,s+k,t+k,t+i))
    if not loop:
        face(tuple(range(start,start+n))[::-1])
        face(tuple(range(len(verts)-n,len(verts))))
def turned(m,p,profile,a=ident,n=32,ratio=1):
    shell(m,[[(r*cos(t),r*sin(t)*ratio,z) for t in spin(n)] for z,r in profile],p,a)
def rod(m,start,end,r,s=None,n=16):
    d=V(end)-V(start)
    turned(m,start,[(0,r),(d.length,r if s is None else s)],d.to_track_quat('Z','Y').to_matrix(),n)
def path(m,ps,r=.6,n=8,loop=False):
    ps=list(map(V,ps))
    rows=[]
    u=None
    for i,p in enumerate(ps):
        v=(ps[(i+1)%len(ps) if loop else min(i+1,len(ps)-1)]-ps[i-1 if loop else max(i-1,0)]).normalized()
        if u is None:u=v.orthogonal()
        w=v.cross(u).normalized()
        u=w.cross(v).normalized()
        rows.append([p+r*(u*cos(t)+w*sin(t)) for t in spin(n)])
    shell(m,rows,loop=loop)
def power(v,e):
    return copysign(abs(v)**e,v)
def puff(m,p,d,e=.55,a=ident,n=16,k=10,waist=0):
    x,y,z=[q*.5 for q in d]
    rows=[]
    for j in range(k+1):
        v=(j/k-.5)*(pi-.05)
        h=power(sin(v),e)
        rows.append([(x*power(cos(t)*cos(v),e)*(1+h*waist),y*power(sin(t)*cos(v),e),z*h) for t in spin(n)])
    shell(m,rows,p,a)
def bead(m,p,r):
    puff(m,p,(r*2,)*3,1,n=16,k=10)
def rect(x,y,z,r,n=6):
    return [(sx*(x-r)+r*cos(t),sy*(y-r)+r*sin(t),z)
            for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1)))
            for j in range(n+1) for t in [(i+j/n)*pi/2]]
def slab(m,p,d,r=1,b=None,a=ident):
    x,y,z=[q*.5 for q in d]
    r=min(x*.98,y*.98,r)
    b=min(r*.98,z*.98,b if b is not None else r*.6)
    rows=[]
    for sign in [-1,1]:
        for i in (range(3,-1,-1) if sign<0 else range(4)):
            ang=i*pi/6
            f=b*(1-cos(ang))
            rows.append(rect(x-f,y-f,sign*(z-b+b*sin(ang)),r-f,4))
    shell(m,rows,p,a)
def seal(m,p,d,r,e=.52,a=ident):
    path(m,[V(p)+rot(a)@V((d[0]*power(cos(t),e)/2,d[1]*power(sin(t),e)/2,0)) for t in spin(64)],r,8,True)
def front(m,x,y,z,w,h,thick=1,r=1,b=.35,angle=0):
    slab(m,(x,y,z),(w,h,thick),r,b,(90,angle,0))
def disc(m,x,y,z,r,depth=1):
    rod(m,(x,y+depth/2,z),(x,y-depth/2,z),r,n=40)

groups=[]
weight=None
stats={}
def active(obj):
    bpy.ops.object.select_all(action='DESELECT')
    bpy.context.view_layer.objects.active=obj
    obj.select_set(True)
def export(name,anim=False):
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,axis_forward='-Y',axis_up='Z',
        apply_unit_scale=True,colors_type='LINEAR',mesh_smooth_type='FACE',add_leaf_bones=False,
        bake_anim=anim,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,bake_anim_simplify_factor=0)
def finish(name,tint='',origin=(0,0,0),cuts=()):
    global weight
    skeletal=name.startswith('SK_')
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    for key in slots:mesh.materials.append(mats[key])
    for p,idx in zip(mesh.polygons,ids):p.material_index=idx
    o=bpy.data.objects.new(name,mesh)
    sc.collection.objects.link(o)
    active(o)
    if skeletal:
        for b in data.bones:o.vertex_groups.new(name=b.name)
        for v,group in zip(mesh.vertices,groups):
            pairs=group(*point(v.co)) if callable(group) else [(group,1)]
            for g,w in pairs:
                if w>0:o.vertex_groups[g].add([v.index],w,'REPLACE')
            assert abs(sum(g.weight for g in v.groups)-1)<1e-4
        o.parent=rig
        o.modifiers.new('Armature','ARMATURE').object=rig
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(mesh);bm.free()
    for pos,r in cuts:
        if name=='SM_Wedge' and pos[1]==0:
            bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=r,depth=86,location=point(pos),rotation=(pi/2,0,0))
        else:
            bpy.ops.mesh.primitive_uv_sphere_add(segments=32,ring_count=20,radius=r,location=point(pos))
        tool=bpy.context.object
        active(o)
        mod=o.modifiers.new('Carve','BOOLEAN')
        mod.object=tool
        mod.operation='DIFFERENCE'
        bpy.ops.object.modifier_apply(modifier=mod.name)
        bpy.data.objects.remove(tool,do_unlink=True)
    mesh=o.data
    bm=bmesh.new()
    bm.from_mesh(mesh)
    for f in bm.faces:f.smooth=True
    for e in bm.edges:e.smooth=e.calc_face_angle(0)<radians(49)
    if cuts:
        bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.008)
        bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>4])
    assert all(e.is_manifold for e in bm.edges),name
    bm.to_mesh(mesh);bm.free()
    mesh.update()
    assert len(mesh.polygons)>0
    uv=mesh.uv_layers.new()
    col=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='CORNER')
    for p in mesh.polygons:
        nx,ny,nz=map(abs,p.normal)
        key=mesh.materials[p.material_index].name
        rgba=(*mats[key].diffuse_color[:3],0) if key!=tint else (1,1,1,1)
        for j in p.loop_indices:
            x,y,z=mesh.vertices[mesh.loops[j].vertex_index].co
            u,v=(x,y) if nz>=max(nx,ny) else ((x,z) if ny>nx else (y,z))
            uv.data[j].uv=(u/48,v/48)
            col.data[j].color=rgba
    o['Tint']=tint
    o['Socket origin cm']=origin
    stats[name]=(len(mesh.vertices),len(mesh.loop_triangles),tint)
    tmp=o.copy()
    tmp.data=o.data.copy()
    sc.collection.objects.link(tmp)
    tmp.data.materials.clear()
    tmp.data.materials.append(exportmat)
    tmp.data.transform(Matrix.Translation(-V(point(origin))))
    active(tmp)
    if skeletal:rig.select_set(True)
    export(name)
    bpy.data.objects.remove(tmp,do_unlink=True)
    parts[name]=o
    verts.clear();faces.clear();ids.clear();slots.clear();groups.clear()
    weight=None
def mix(b,a,f):
    f=min(1,max(0,f))
    return [(a,f),(b,1-f)]
def arm(x,y,z):
    s='_r' if x<0 else '_l'
    return mix('hand'+s,'lowerarm'+s,(z-66)/6) if z<76 else mix('lowerarm'+s,'upperarm'+s,(z-82)/12)
def leg(x,y,z):
    s='_r' if x<0 else '_l'
    return mix('calf'+s,'thigh'+s,(z-37)/10) if z>27 else mix('foot'+s,'calf'+s,(z-12)/8)
def belly(x,y,z):return mix('pelvis','spine',(z-80)/12)
def limb(m,rows):
    shell(m,[[(x+r*cos(t),y+r*sin(t),z) for t in spin(16)] for x,y,z,r in rows])
def oval(m,p,d,e=.7,a=ident):puff(m,p,d,e,a,n=12,k=8)
def make_arm(i):
    limb('Skin',[(i*x,y,z,r) for x,y,z,r in [(31,1,66,5),(31,1,71,6),(30,.5,79,6.7),(28,0,85,6.9),(27,0,88,7),(26,0,92,7),(23,0,101,7.6),(19,0,111,7)]])
weight=arm
for i,s in sides:make_arm(i)
finish('SK_ViewArms','Skin')
weight=belly
puff('Skin',(0,0,90),(38,31,51),.8)
weight='neck'
puff('Skin',(0,0,119),(20,22,20))
for i,s in sides:
    weight=arm
    make_arm(i)
    weight=leg
    limb('Skin',[(i*x,y,z,r) for x,y,z,r in [(15,0,11,7),(15,0,20,7.8),(14.6,0,30,8.3),(14,1,39,8.6),(14,1,43,8.5),(14,1,48,8.7),(13,0,60,9),(13,0,69,8)]])
    weight='hand'+s
    oval('Skin',(31*i,2,62),(13,12,16))
    weight='foot'+s
    oval('Skin',(15*i,3,10),(16,21,12))
finish('SK_Body','Skin')
for i,s in sides:
    weight='hand'+s
    oval('Red',(31*i,1,71),(18,18,6),.56,(0,-i*10,0))
    oval('Milk',(31*i,1,68),(17,17,5),.55)
    puff('Milk',(31*i,2,61),(18,17,18),.82)
    for j in [-1,0,1]:
        oval('Milk',((31+j*4.6)*i,4,56+.9*abs(j)),(6.6,12,10-abs(j)),.84,(11,j*i*-6,0))
    oval('Milk',(24*i,7,61),(8,10,12),.86,(-22,-i*25,0))
finish('SK_Gloves','Milk')

for alt in (False,True):
    weight=belly
    turned('Teal',(0,0,0),[(81,21),(82,23),(89,23),(94,22),(105,20),(112,21),(116,19),(119,13),(120,10)],n=28,ratio=.83)
    weight='spine'
    for i,s in sides:
        weight='upperarm'+s
        puff('Teal',(20*i,0,108),(19,21,23),.74,(0,-i*26,0))
        oval('Milk' if alt else 'Teal',(24*i,0,101),(20,22,7),.5,(0,-i*24,0))
        weight='spine'
        puff('Milk' if alt else 'Teal',(9*i,12.8,115.4),(17,6.3,11),.46,(22,-i*23,0))
    path('Red',[(0,-14,117),(0,-20,119),(0,-23,117),(0,-23,111),(0,-20,108),(0,-15,108)],2.6)
    path('Mint',[(-18,-9,109),(-12,-14,108),(0,-17.2,107),(12,-14,108),(18,-9,109)],.55)
    if alt:
        for i in (-1,1):
            puff('Navy',(13*i,13,103),(6,6,29),.36,(9,-i*6,0))
            oval('Gold',(12*i,16.8,104),(4,2,4))
        puff('Navy',(0,17,98),(29,6,16),.45)
        puff('Orange',(0,20,97),(17,3,9),.4)
    else:
        path('Ink',[(0,16,116),(0,17,107),(0,18,98),(0,19,90)],.97)
        path('Milk',[(0,17,116),(0,17.8,107),(0,19,98),(0,19.4,90)],.5)
        oval('Gold',(0,18.2,109),(3.5,3,6))
        puff('Red',(0,20,104),(6.4,4,9),.45,(0,6,0))
        puff('Milk',(10.8,14.5,106),(11,3,10.7),.43,(5,0,-24))
        for x,z,r in [(10.8,105,2.55),(8.4,107.6,1.35),(13.2,107.6,1.35)]:
            oval('Teal',(x,16.2-.46*(x-10.8),z),(r*2,2.2,r*2),.94)
    finish('SK_Bib' if alt else 'SK_Jacket','Teal')
    weight='pelvis'
    turned('Short',(0,0,0),[(64,15),(65,21),(69,25),(74,26),(81,25),(87,23)],n=28,ratio=.82)
    turned('Milk' if not alt else 'Cocoa',(0,0,0),[(81,24),(82,26),(88,25),(89,23)],n=28,ratio=.84)
    puff('Teal',(0,21,85),(13,5,10),.45)
    oval('Milk' if not alt else 'Gold',(0,23.7,85),(8,1.6,5),.4)
    puff('Milk',(0,-21,85),(4,3,10),.38)
    puff('Short',(10,-18.4,73),(13,4,12),.52,(0,0,22))
    puff('Orange' if not alt else 'Mint',(17,17,80),(14,9,17),.46,(0,4,-34))
    puff('Orange' if not alt else 'Mint',(18,20,84),(15,6,9),.54,(0,4,-34))
    oval('Milk',(19,22.8,82),(4,3,4))
    for i,s in sides:
        weight='thigh'+s
        puff('Short',(13*i,0,64),(26,33,26),.64,(0,-i*3,0))
        puff('Short' if not alt else 'Milk',(13*i,0,55 if not alt else 52),(26.6,32,7),.48)
        if alt:puff('Short',(24*i,0,64),(7,18,15),.45)
    finish('SK_Cargo' if alt else 'SK_Shorts','Short')
    for i,s in sides:
        weight='foot'+s
        x=15*i
        puff('Red' if not alt else 'Navy',(x,5,4.4),(27,38,7),.44)
        for dy in [-9,-2,5,12,19]:
            oval('Red' if not alt else 'Navy',(x,dy,2.1),(24 if dy in (-9,19) else 26,5,4.2),.43)
        puff('Shoe',(x,5,11),(26.8,36,18),.72)
        puff('Shoe',(x,-1,16),(23,24,14 if not alt else 21),.57)
        if alt:
            puff('Orange',(x,-1,23),(25,26,6),.56)
            for j in (0,1):puff('Milk',(x,14-4*j,19.6+j*2.2),(19,3.5,4),.42)
        else:
            puff('Milk',(x,12.5,18.8),(22,9,6.1),.48,(-16,0,0))
        path('Red',[(x,-11,13),(x,-15,19),(x,-15,23),(x,-12,24),(x,-9,20)],1.9)
    finish('SK_Boots' if alt else 'SK_Sneakers','Shoe')

# Both cheek profiles share the same face-bearing arc. Change the crown and silhouette around it.
def face(name,tint='',socket=(0,0,155),cuts=()):finish('SM_'+name,tint,socket,cuts)
for alt in (False,True):
    prof=[(-33,5,5),(-32,20,14),(-30,29,20),(-27,34,23),(-23,37,25),(-18,38,26.4),(-12,37.5,27),(-6,36,27),(0,33,26),(6,30,24.7),(12,26,22),(18,22,19),(24,17,15),(29,11,10),(32,6,6),(33,1,1)]
    if alt:prof=prof[:9]+[(6,32,24.7),(12,31,22),(18,30,19),(24,28,15),(29,25,11),(32,19,7),(33,11,3)]
    shell('Skin',[[(x*power(cos(t),.85),y*power(sin(t),.85),155+z) for t in spin(56)] for z,x,y in prof])
    cuts=[((-28,20.4,137),4),((-21,22.7,135),2.4),((5.5,15.8,178),4.1),((11.5,17.7,172),2.5)]
    if alt:cuts.extend([((-19,0,188),6),((23,-14,171),5)])
    else:cuts.extend([((19,0,181),9),((5,-15,178),3.9)])
    face('Block' if alt else 'Wedge','Skin',cuts=cuts)
for mode in range(3):
    for i,s in sides:
        x=i*13.6
        puff('White',(x,24.7,148),(13,6.8,11 if mode!=2 else 13),.96,n=20,k=12)
        oval('Ink',(x+(1.85 if mode!=2 else -.5),28,148.8),(4.3 if mode!=2 else 3.4,2,4.6),.92)
        oval('White',(x+(2.5 if mode!=2 else .2),28.98,149.6),(.98,.5,.98))
        if mode==1:puff('Skin',(x,25.6,151.3),(14,7,6.9),.62,(0,i*9,0))
    face(['SideEye','Squint','Surprise'][mode],'Skin')
for alt in (False,True):
    for i,s in sides:
        angle=(22 if i>0 else -9)*(-1 if alt else 1)
        puff('Cocoa' if alt else 'Ink',(13*i,23.4,158 if i>0 else 156),(10,3.9,3.4 if alt else 2.65),.54,(0,-angle,-i*14))
    face('Worry' if alt else 'Chief','Cocoa' if alt else 'Ink')
for name,r,col in [('Button',3.1,'Orange'),('Berry',4,'Red')]:
    oval(col,(0,28,145),(r*2.1,r*1.7,r*1.55),.88)
    face(name,col)
puff('Ink',(0,26.8,139),(9,2.4,2.5),.55,(0,-3,0))
face('Deadpan')
path('Ink',[(-5,26.8,140),(-3,27,139),(1,27,139.2),(4,26.9,140.6),(6,26.8,143)],1.15)
face('Smirk')
puff('Ink',(0,26.7,139),(13,3,9),.74)
oval('Pink',(1,28,136.6),(8,1.5,3))
oval('White',(-2,28,142),(4,1.5,3))
face('Laugh')
top=(0,0,185)
for i in [-1,0,1]:
    puff('Cocoa',(8*i,4,187+2*i),(15,21,19),.86,(0,36,0))
face('Quiff','Cocoa',top)
for i in range(5):
    puff('Cocoa',((i-2)*6,2,187+(2-i)*1.5),(11,24,16),.84,(-13,25,0))
face('Tuft','Cocoa',top)
puff('Gold',(0,0,181),(51,46,32),.72,n=24)
puff('Gold',(0,6,173),(57,55,6),.48,n=24)
puff('Gold',(0,0,186),(8,47,26),.54)
oval('Milk',(0,22,182),(11,4,9))
face('Helmet','Gold',top)
for i in (-1,1):
    puff('Milk',(12*i,0,200),(13,11,46),.77,(0,15*i,0))
    puff('Pink',(12*i,4,201),(8,5,35),.78,(0,15*i,0))
path('Milk',[(-23,0,169),(-15,0,181),(0,0,187),(15,0,181),(23,0,169)],2.3)
face('Bunny','Milk',top)
for alt in (False,True):
    for i in (-1,1):
        if alt:
            puff('Navy',(14*i,30,148),(25,4,16),.48)
            puff('Sky',(14*i-4,32,151),(6,1,1.4),.5,(0,-30,0))
        else:path('Navy',[(i*14+11*cos(t),30,148+11*sin(t)) for t in spin(32)],1.43,10,True)
        path('Navy',[(24*i,30,149),(31*i,23,150),(36*i,10,150),(35*i,1,150)],1.28)
    path('Navy',[(-4,30,148),(0,31,149),(4,30,148)],1.38)
    face('Shades' if alt else 'Round','Navy',(0,29,148))
path('Navy',[(38*cos(t*pi/24),-1,150+41*sin(t*pi/24)) for t in range(25)],2.25,10)
for i in (-1,1):
    for c,x,d in [('Navy',37,26),('Orange',41,25),('Milk',45,15)]:
        puff(c,(x*i,0,150),(7,d,d+2),.7)
face('Phones','Orange',(0,0,150))
for i in (-1,1):
    puff('Cocoa',(7*i,30,140),(17,8,9),.78,(0,18*i,0))
    oval('Cocoa',(14*i,29,139),(9,6,6),.76,(0,-30*i,0))
face('Whiskers','Cocoa',(0,29,148))

# Local pose keys are derived from desired rest-space rotations, independent of bone roll.
active(rig)
rig.animation_data_create()
for clip,frames in [('Walk',28),('Run',18),('Jump',10),('Fall',24),('Land',9),('Turn',16),('Idle',62)]:
    a=bpy.data.actions.new(clip)
    a.use_fake_user=True
    rig.animation_data.action=a
    sc.frame_end=frames+1
    for k in range(frames+1):
        u=k/frames
        v=sin(T*u)
        a1=abs(v)
        angles={}
        drop=0
        for i,s in sides:
            w=v*i
            hip=knee=shoulder=elbow=lean=spread=toe=0
            if clip in ('Walk','Run'):
                fast=clip=='Run'
                hip=-(36 if fast else 21)*w-(12 if fast else 5)
                knee=8+(56 if fast else 32)*max(0,cos(T*u)*i)
                shoulder=(36 if fast else 20)*w
                elbow=-34 if fast else -9
                lean=8 if fast else 3
                toe=-.6*(hip+knee)
                drop=(4 if fast else 2)*a1-2
            if clip=='Idle':
                shoulder=2*w-2
                drop=.58*v
                lean=1.1*v
            if clip=='Jump':
                hip=(-26+18*i)*u
                knee=40*u
                spread=47*u
                shoulder=-29*u
                lean=7*u
            if clip=='Fall':
                hip=-26+18*i+5*w
                knee=40+7*w
                spread=47+6*v
                shoulder=-29
                lean=7
            if clip=='Land':
                t=sin(pi*u)
                hip=-32*t
                knee=62*t
                toe=-30*t
                drop=-9*t
                lean=11*t
                spread=18*t
            if clip=='Turn':
                hip=-18*max(0,w)
                knee=33*max(0,w)
                toe=-12*max(0,w)
                shoulder=10*w
                drop=-1.5*a1
            angles.update({'thigh'+s:(hip,0,0),'calf'+s:(knee,0,0),'foot'+s:(toe,0,0),
                'upperarm'+s:(shoulder,-i*spread,0),'lowerarm'+s:(elbow,0,0)})
        angles['spine']=(lean,0,10*v if clip=='Turn' else 0)
        angles['head']=(-.7*lean,v*1.4 if clip=='Idle' else 0,5*v if clip=='Turn' else 0)
        for b in rig.pose.bones:
            R=b.bone.matrix_local.to_quaternion()
            b.rotation_quaternion=R.inverted() @ rot(angles.get(b.name,(0,0,0))).to_quaternion() @ R
            b.keyframe_insert('rotation_quaternion',frame=k+1)
            if b.name=='pelvis':
                b.location=R.inverted()@V((0,0,drop))
                b.keyframe_insert('location',frame=k+1)
    sc.frame_set(1)
    export('AS_'+clip,True)
# Store assembled default. Static modules parented to head, other variants individually hidden.
for name,o in parts.items():
    if name.startswith('SM_'):
        o.parent=rig
        o.parent_type='BONE'
        o.parent_bone='head'
        o.matrix_parent_inverse=(rig.matrix_world@rig.pose.bones['head'].matrix@Matrix.Translation((0,data.bones['head'].length,0))).inverted()
    if name not in ('SK_Body','SK_Gloves','SK_Jacket','SK_Shorts','SK_Sneakers','SM_Wedge','SM_SideEye','SM_Chief','SM_Deadpan'):
        o.hide_set(True)
        o.hide_render=True
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        view=area.spaces.active
        view.shading.color_type='MATERIAL'
        view.region_3d.view_distance=310
        view.region_3d.view_location=(0,0,93)
        view.region_3d.view_rotation=Euler((1.5,0,.32)).to_quaternion()
        view.clip_end=5000
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(here/'Crew.blend'),compress=True)
(out/'stats.json').write_text(json.dumps(stats,indent=2))
print('CREW',stats)
