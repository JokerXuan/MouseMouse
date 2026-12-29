"""Studio turnarounds and rig inspection. No edits are saved to the working .blend."""
from pathlib import Path
import bpy, sys, json
from mathutils import Vector as V
here=globals().get('directory',Path(__file__).resolve().parent)
out=here.parents[3]/'Saved/Temp'/globals().get('job','Rat841')
bpy.ops.wm.open_mainfile(filepath=str(here/globals().get('project','Rat_Normal.blend')))
s=bpy.context.scene
rig=bpy.data.objects['Armature']
parts=[o for o in s.objects if o.type=='MESH']
s.render.engine='CYCLES'
s.cycles.samples=14
s.cycles.use_denoising=True
s.cycles.max_bounces=4
s.world=bpy.data.worlds.new('Studio')
s.world.use_nodes=True
s.world.node_tree.nodes.get('Background').inputs[0].default_value=(.93,.8,.68,1)
s.world.node_tree.nodes.get('Background').inputs[1].default_value=.37
s.view_settings.view_transform='AgX'
s.view_settings.look='AgX - Medium High Contrast'
def aim(obj,p):
    obj.rotation_euler=(V(p)-obj.location).to_track_quat('-Z','Y').to_euler()
for p,a,r in [((-54,-64,95),110000,68),((61,-35,51),23500,70),((-22,52,83),311000,51)]:
    bpy.ops.object.light_add(type='AREA',location=p)
    light=bpy.context.object
    light.data.color=(1.,.75,.56) if p[1]>0 else (1.,.94,.91)
    light.data.energy=a;light.data.shape='DISK';light.data.size=r
    aim(light,(0,0,24))
bpy.ops.mesh.primitive_plane_add(size=32000,location=(0,0,-.15))
floor=bpy.data.materials.new('Paper')
floor.use_nodes=True
floor.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(.94,.71,.58,1)
floor.node_tree.nodes.get('Principled BSDF').inputs['Emission Color'].default_value=(1.,.73,.58,1)
floor.node_tree.nodes.get('Principled BSDF').inputs['Emission Strength'].default_value=.51
bpy.context.object.data.materials.append(floor)
bpy.ops.object.camera_add()
cam=s.camera=bpy.context.object
cam.data.type='ORTHO'
cam.data.clip_end=40000
def pose(name='Idle',frame=1):
    rig.animation_data.action=bpy.data.actions[name]
    s.frame_set(frame)
def render(name,loc=(78,-139,57),target=(0,3,25),width=87,res=840):
    # Back off along the same ray so low orthographic views start above the floor.
    cam.location=V(target)+(V(loc)-V(target))*5;aim(cam,target)
    cam.data.ortho_scale=width
    s.render.resolution_x=res;s.render.resolution_y=int(res*.75)
    s.render.filepath=str(out/(name+'.png'))
    bpy.ops.render.render(write_still=True)
if '--lids' in sys.argv:
    pose('Idle',1)
    s.cycles.samples=6
    for j,amount in enumerate([0,.5,1.]):
        for obj in parts:
            if obj.data.shape_keys:
                keys=obj.data.shape_keys.key_blocks
                keys['LidHalf'].value=1-abs(2*amount-1)
                keys['LidShut'].value=max(0,2*amount-1)
            if obj.name.startswith(('Light','Spark')):obj.hide_render=amount>0
        render('Blink%d'%j,(25,-115,52),(0,12,31),56,760)
    sys.exit(0)
if '--fit' in sys.argv:
    # Reference calculation for FRatPose::Fit using editable weights and Blender matrices.
    import numpy as np
    from mathutils import Matrix
    raw=[]; names=[]; bindings={}
    for obj in parts:
        for v in obj.data.vertices:
            for g in v.groups:
                bindings.setdefault(obj.vertex_groups[g.group].name,[]).append((len(raw),g.weight))
            raw.append([*v.co,1])
            names.append(obj.name)
    raw=np.array(raw)
    bindings={key:(np.array([i for i,w in pairs]),np.array([w for i,w in pairs])[:,None]) for key,pairs in bindings.items()}
    def indexes(prefix):return np.array([i for i,x in enumerate(names) if x.startswith(prefix)])
    paws=indexes(('Pad','Toe'))
    whip=indexes('Velvet')
    body=indexes('02 Pear')
    # The warm outer rim can merge into the head, the pink bowl must stay outside it.
    from mathutils.bvhtree import BVHTree
    skull=bpy.data.objects['01 Round head'].data
    tree=BVHTree.FromPolygons([v.co for v in skull.vertices],[p.vertices[:] for p in skull.polygons])
    cups=[]
    for side in ('_l','_r'):
        obj=bpy.data.objects['Ear'+side]
        pink={vi for poly in obj.data.polygons if obj.data.materials[poly.material_index].name=='Petal'
              for vi in poly.vertices}
        cups.append((obj.name.lower(),[obj.data.vertices[vi].co.copy() for vi in pink]))
    worst={}
    for name,size,width,drop,step in globals().get('fits',[('Standard',1,1,0,1),('Wide',1,1.25,1.8,.86),('Small',.86,.94,0,.93)]):
        lowest=tail_min=paw_min=100.
        shell=top=0
        count=0
        for a in bpy.data.actions:
            for i in range(1,int(a.frame_range[1])):
                pose(a.name,i)
                count+=1
                p=np.zeros((len(raw),3))
                for k,(ii,w) in bindings.items():
                    m=rig.pose.bones[k].matrix.copy()
                    base=rig.data.bones[k].matrix_local
                    m.translation.z-=0 if k.startswith('paw_') else drop/2 if k.startswith('lower_') else drop
                    if k.startswith(('upper_','lower_','paw_')):
                        m.translation.x*=1+(width-1)*.65
                    if k.startswith('paw_') and a.name in ['Walk','Run','Sprint','Flee',*globals().get('strides',{})]:
                        m.translation.y=base.translation.y+(m.translation.y-base.translation.y)*step
                    if k.startswith(('pelvis','spine_')):
                        m=m@Matrix.Diagonal((width,1,1,1))
                    p[ii]+=(raw[ii]@np.asarray(m@base.inverted())[:3,:].T)*w*size
                if name=='Standard':
                    inv=rig.data.bones['head'].matrix_local@rig.pose.bones['head'].matrix.inverted()
                    gap=100.
                    for ear,points in cups:
                        local=inv@rig.pose.bones[ear].matrix@rig.data.bones[ear].matrix_local.inverted()
                        for pt in points:
                            sample=local@pt
                            q,n,_,_=tree.find_nearest(sample)
                            gap=min(gap,(sample-q).dot(n))
                    worst[a.name]=min(gap,worst.get(a.name,100.))
                z=p[:,2].min()
                if z<min(lowest,-.01):
                    idx=p[:,2].argmin()
                    print('Below ground',name,a.name,i,names[idx],raw[idx],p[idx])
                lowest=min(lowest,z)
                tail_min=min(tail_min,p[whip,2].min())
                paw_min=min(paw_min,p[paws,2].min())
                if a.name=='LookAround':top=max(top,p[:,2].max())
                if a.name=='Float':
                    shell=max(shell,np.linalg.norm(p-[0,0,38.96],axis=1).max())
                if i==1 and a.name=='Idle':
                    print('SIZE',name,'xyz span',np.ptp(p,axis=0),'torso width',np.ptp(p[body,0]))
        if name=='Standard':
            print('BOWL clearance', {k:round(v,3) for k,v in worst.items()})
            assert min(worst.values())>0, worst
        print('FIT',name,count,'min Z mesh / paw / tail, Float radius, LookAround height',*[round(float(x),4) for x in [lowest,paw_min,tail_min,shell,top]])
        assert lowest>=-.01 and tail_min>0 and shell<47.31 and top<73.92, name
    sys.exit(0)
if '--contacts' in sys.argv:
    # Measure the deformed vertices, including the tail tip, not object origins.
    dg=bpy.context.evaluated_depsgraph_get()
    for a in bpy.data.actions:
        paws=[];tail=[];shell=[];lows=[]
        for i in range(1,int(a.frame_range[1])):
            pose(a.name,i)
            def points(obj):
                item=obj.evaluated_get(dg)
                return [item.matrix_world@v.co for v in item.data.vertices]
            paws.append(min(p.z for obj in parts if obj.name.startswith('Pad') for p in points(obj)))
            tail.append(min(p.z for p in points(bpy.data.objects['Velvet tail'])))
            lows.append(min(p.z for obj in parts if obj.name.startswith('Limb') or obj.name.startswith('02') for p in points(obj)))
            if a.name=='Float':
                shell.append(max((p-V((0,0,38.96))).length for obj in parts for p in points(obj)))
        print('CONTACT',a.name, 'lowest paw range, tail min, limbs & belly min, shell radius',
              [round(x,3) for x in [min(paws),max(paws),min(tail),min(lows),max(shell,default=0)]])
    sys.exit(0)
if '--motion' in sys.argv:
    s.cycles.samples=5
    n=0
    for clip,step in globals().get('takes',[('LookAround',4),('Walk',2),('Run',1),('Sprint',1),('Launch',2),('Hit',1),('Land',1),('Eat',2)]):
        for i in range(1,int(bpy.data.actions[clip].frame_range[1]),step):
            pose(clip,i)
            render('Take%03d'%n,(132,-110,59),(0,11,34),114,456)
            n+=1
    sys.exit(0)
if '--draft' in sys.argv:
    s.cycles.samples=9
    pose('LookAround',22)
    render('Test1',(23,-189,46),(0,9,35),111)
    pose('Idle',1)
    render('Test2',(177,17,41),(0,17,26),104)
    render('Test3',(75,-149,62),(0,3,28),92)
    pose('Launch',8)
    render('Test4')
    pose('Run',5)
    render('Test5',(149,-117,42),(0,8,25),93)
    sys.exit(0)
if '--sit' in sys.argv:
    for frame in (6,12,22,36):
        pose('LookAround',frame)
        render('Close%d'%frame,(55,-169,39),(0,8,32),113,728)
    render('Profile',(180,16,39),(0,16,33),108)
    sys.exit(0)
pose()
if 'project' in globals():
    render('Quarter',(130,-120,59),(0,10,24),100,1064)
render('Front',(0,-160,36),(0,0,27.6),86)
render('Side',(180,16,31),(0,16,26),108)
render('Rear',(-34,180,56),(0,14,27.5),95)
pose('LookAround',22)
render('Curious',(13,-165,44),(0,10,35.4),110,1120)
pose('LookAround',25)
render('Sit',(185,16,39),(0,17,35.4),113)
pose('Idle',8)
render('Portrait',(89,-144,58),(0,4,26.7),92,1120)
pose('Launch',5)
render('Air',target=(0,4,30),width=99)
pose('Run',6)
render('Stride',(148,-46,43),(0,12,26),110)
pose('Hit',7)
render('Hit',target=(0,4,28),width=99)

# Project the actual pose bones towards the camera for an orthographic X-ray overlay.
pose('Idle',1)
location=(152,-51,73)
center=(0,14,25)
cam.location=location
aim(cam,center)
def clay(name,c):
    m=bpy.data.materials.new(name)
    m.use_nodes=True
    m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*c,1)
    return m
teal=clay('Bone',(.006,.33,.39))
orange=clay('Axial',(.96,.21,.045))
ghost=clay('Clay',(.63,.68,.69))
for obj in parts:
    for slot in obj.material_slots:slot.material=ghost
for b in rig.pose.bones:
    p,q=b.head.copy(),b.tail.copy()
    offset=(V(location)-V(center)).normalized()*50
    axis=(q-p).normalized()
    r=axis.orthogonal().normalized()*min(.96,.13*(q-p).length)
    t=axis.cross(r)
    verts=[x+offset for x in [p,q]+[p.lerp(q,.27)+w for w in (r,t,-r,-t)]]
    mesh=bpy.data.meshes.new(b.name)
    mesh.from_pydata(verts,[],[(0,j+2,(j+1)%4+2) for j in range(4)]+[(1,(j+1)%4+2,j+2) for j in range(4)])
    rod=bpy.data.objects.new('Rig '+b.name,mesh)
    s.collection.objects.link(rod)
    rod.visible_shadow=False
    mesh.materials.append(orange if b.name.startswith(('head','spine','pelvis','tail','neck')) else teal)
render('Rig',location,center,110,1120)
for ob in s.objects:
    if ob.name.startswith('Rig '):ob.hide_render=True
# Show the actual weight of selected non-adjacent joints on every vertex.
heat=bpy.data.materials.new('Weights')
heat.use_nodes=True
tree=heat.node_tree
col=tree.nodes.new('ShaderNodeVertexColor')
col.layer_name='Weight'
tree.links.new(col.outputs['Color'],tree.nodes.get('Principled BSDF').inputs['Base Color'])
anchors=[V((.021,.031,.32)),V((.005,.57,1)),V((.04,.98,.21)),V((1,.85,.02)),V((.94,.03,.018))]
for ob in parts:
    attr=ob.data.color_attributes.new(name='Weight',type='FLOAT_COLOR',domain='POINT')
    for v in ob.data.vertices:
        w=sum(g.weight for g in v.groups if ob.vertex_groups[g.group].name in
              ['ear_r','spine_01','lower_fore_r','lower_hind_r','tail_02','tail_04','tail_06','tail_08'])
        i=min(3,int(w*4))
        attr.data[v.index].color=(*anchors[i].lerp(anchors[i+1],4*w-i),1.)
    for slot in ob.material_slots:slot.material=heat
render('Weights',location,center,110,1120)
