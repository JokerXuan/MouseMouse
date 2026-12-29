"""Tuft, the common mouse. Blender 5.3, centimetres, face -Y. Run from the repo root.
blender -b --factory-startup --python-exit-code 1 -P ArtSource/Characters/Rats/Normal/build.py
"""
import bpy, bmesh, json, sys
from pathlib import Path
from math import asin, acos, exp, pi, cos, sin, sqrt, copysign, radians
from mathutils import Matrix, Vector as V, Euler

# Optional species art supplied by the sibling build script. Never write to another source folder.
species = globals().get('species')
here = species.directory if species else Path(__file__).resolve().parent
out = here.parents[3] / 'Saved/Temp' / (species.job if species else 'Rat841') / 'fbx'
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = .01
scene.render.fps = 30
scene.frame_start = 1
bpy.context.preferences.filepaths.save_version = 0
def vec(p):
    x,y,z=p
    return V((x,-y,z))
def rotation(angles):
    return Euler(tuple(map(radians, angles))).to_matrix()
def clamp(s):
    return min(1., max(0., s))
def signed(v,p):
    return copysign(abs(v)**p,v)
def mix(a,b,w):
    w=clamp(w)
    return [(a,1-w),(b,w)]
def active(o):
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active=o
def fbx(name, anim=False):
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,axis_forward='-Y',axis_up='Z',
        apply_unit_scale=True,colors_type='LINEAR',mesh_smooth_type='FACE',add_leaf_bones=False,use_mesh_modifiers=False,
        bake_anim=anim,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=False,bake_anim_simplify_factor=0)

# Author the two maps in Blender. Flow lines are brushed into UV space once.
# The game only samples the finished textures, including their filtered mip levels.
def paint_maps():
    import numpy as np
    def texture(name,rgb,linear=False):
        h,w=rgb.shape[:2]
        m=bpy.data.images.new(name,width=w,height=h,alpha=False)
        if linear:m.colorspace_settings.name='Non-Color'
        rgba=np.ones((h,w,4),dtype=np.float32)
        rgba[:,:,:3]=np.clip(rgb,0,1)
        m.pixels.foreach_set(rgba.ravel())
        m.file_format='PNG'
        m.filepath_raw=str(out/(name+'.png'))
        m.save()
        m.pack()
        m.use_fake_user=True
        return m

    # Broad corneal reflection and a softer secondary glint. This patch can slide
    # under both lids. World side is encoded consistently for left and right eyes.
    y,x=np.mgrid[-1.5:1.5:256j,-1.5:1.5:256j]
    r=np.hypot(x,y)
    a=np.arctan2(y,x)
    def layer(base,ink,t):
        w=np.clip(t,0,1)[:,:,None]
        return base*(1-w)+np.asarray(ink)*w
    c=layer([.36,.122,.039],[.062,.016,.012],.54+.72*y+.061*np.sin(73*a+12*r)+.08*np.cos(51*a))
    c=layer(c,[.036,.008,.004],(r-.736)*11.)
    c=layer(c,[.012,.005,.005],(.661-r)*20.)
    c=layer(c,[.25,.24,.32],.46*np.exp(-((x+.32)**2/.19+(y-.36)**2/.081)))
    c=layer(c,[.87,.65,.48],(r-.836)*35.)
    c*=1-.43*(np.clip(r-.89,0,.5)+np.clip(y-.34,0,.4))[:,:,None]
    for dx,dy,rad in [(-.29,.421,.128),(.245,.326,.044)]:
        d=np.hypot(x-dx,y-dy)
        c=layer(c,[1.,.92,.82],(rad-d)*56+.53+.26*np.exp(-d*d/(2*rad*rad)))
    texture('T_RatIris',c)

    # Curved, tapered undercoat strokes, bending away from the nose or the spine.
    rng=np.random.default_rng(8412)
    canvas=np.zeros((2048,2048),np.float32)
    for kind,y0,h,n in [('face',0,1024,152000),('back',1024,768,98000),('paw',1792,256,31000)]:
        x=rng.uniform(0,2048,n)
        y=rng.uniform(0,h,n)
        d=(x-512+1024)%2048-1024
        if kind=='face':
            theta=np.arctan2(y-454,d*.94)+.17*np.sin((y-454)*.024)*np.sign(d)
            # Sweep along the orbital rim and fan out over the cheeks.
            theta+=.42*np.sin((y-497)/33)*np.exp(-((np.abs(d)-156)/101)**2)*np.sign(d)
        elif kind=='back':
            theta=np.arctan2(y-820,d*.69)
        else:
            theta=np.full(n,1.52)+.25*np.sin(x*.073+y*.031)
        theta+=rng.normal(0,.141,n)+.17*np.sin(y*.05+x*.032)
        size=rng.uniform(.57,1.57,n)
        amp=rng.normal(0, .61 if kind=='paw' else 1.,n)
        curve=rng.normal(0,.014,n)
        for j in range(26):
            xi=x.astype(np.int32)%2048
            yi=y.astype(np.int32)
            stroke=(amp*(.86+.14*np.sin(j*.4))*sin(pi*(j+.5)/26)**.48).astype(np.float32)
            ok=(yi>=0)&(yi<h)
            np.add.at(canvas,(y0+yi[ok],xi[ok]),stroke[ok])
            theta+=curve
            x+=np.cos(theta)*size
            y+=np.sin(theta)*size
    for axis in (0,1):
        canvas=canvas*.58+.21*(np.roll(canvas,1,axis)+np.roll(canvas,-1,axis))
    return texture('T_RatFleece',(.5+.37*np.tanh(canvas*1.16))[:,:,None],True)
fibres=paint_maps()

# Art space is (lateral, forward, height); rig coordinates are Blender right-handed.
pal = {'Cloud':'928482','Cream':'EFD2B8','Petal':'FA9681','Rose':'F0967E','Nose':'FF9287','Nostril':'BD4D40',
       'Iris':'70382A','Lid':'523024','Limbus':'391E1C','Rim':'BC806B','White':'EAC6B6','Pupil':'190F14',
       'Cornea':'301F17','Reflection':'5E5564','Honey':'99502A',
       'Milk':'FFFAEB','Smile':'975D47','Mouth':'732F2F','Tongue':'FA8C80','Whisker':'F9E7D2'}
if species: pal.update(species.palette)
def linear(c):
    return tuple(((int(c[i:i+2],16)/255+.055)/1.055)**2.4 for i in [0,2,4])
mats={}
for name,h in pal.items():
    mat=bpy.data.materials.new(name)
    mat.diffuse_color=(*linear(h),1)
    mat.use_nodes=True
    n=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
    n.inputs['Base Color'].default_value=mat.diffuse_color
    # Dyed short nap, satin eyes and a soft peach nose. Coordinates stay on the skin.
    satin=name in ('Limbus','White','Iris','Pupil','Milk','Nose')
    n.inputs['Roughness'].default_value=.28 if satin else .86
    n.inputs['Specular IOR Level'].default_value=.32 if satin else .11
    if name=='Cornea':
        col=mat.node_tree.nodes.new('ShaderNodeVertexColor')
        col.layer_name='Pigment'
        mat.node_tree.links.new(col.outputs['Color'],n.inputs['Base Color'])
        n.inputs['Roughness'].default_value=.24
        n.inputs['Specular IOR Level'].default_value=.19
    elif not satin:
        n.inputs['Sheen Weight'].default_value=.18
        n.inputs['Sheen Roughness'].default_value=.68
        n.inputs['Sheen Tint'].default_value=mat.diffuse_color
        tree=mat.node_tree
        def shader(typ,x,y):
            node=tree.nodes.new('ShaderNode'+typ)
            node.location=(x,y)
            return node
        link=tree.links.new
        col=shader('VertexColor',-840,420)
        col.layer_name='Pigment'
        noise=shader('TexNoise',-860,-20)
        noise.inputs['Scale'].default_value=3.5
        noise.inputs['Detail'].default_value=2
        grain=shader('VectorMath',-1090,-30)
        grain.operation='MULTIPLY'
        grain.inputs[1].default_value=(2.8,.36,.59)
        link(shader('TexCoord',-1350,-30).outputs['Object'],grain.inputs[0])
        link(grain.outputs[0],noise.inputs['Vector'])
        fibre=shader('MapRange',-590,10)
        fibre.inputs['To Min'].default_value=.62
        fibre.inputs['To Max'].default_value=1.38
        nap=shader('TexImage',-862,-511)
        nap.image=fibres
        detail=shader('UVMap',-1122,-514)
        detail.uv_map='Detail'
        link(detail.outputs[0],nap.inputs[0])
        link(nap.outputs[0] if name=='Cloud' else noise.outputs['Fac'],fibre.inputs['Value'])
        dye=shader('MixRGB',-350,410)
        dye.blend_type='MULTIPLY'
        dye.inputs[0].default_value=1
        link(col.outputs['Color'],dye.inputs[1])
        link(fibre.outputs[0],dye.inputs[2])
        link(dye.outputs[0],n.inputs['Base Color'])
        bump=shader('Bump',-330,-220)
        bump.inputs['Strength'].default_value=.28
        bump.inputs['Distance'].default_value=.035
        link(nap.outputs[0] if name=='Cloud' else noise.outputs['Fac'],bump.inputs['Height'])
        link(bump.outputs[0],n.inputs['Normal'])
    mats[name]=mat
skin=bpy.data.materials.new(species.material if species else 'MilkDrop')
data=bpy.data.armatures.new('SKEL_Mouse')
rig=bpy.data.objects.new('Armature',data)
scene.collection.objects.link(rig)
active(rig)
bpy.ops.object.mode_set(mode='EDIT')
def bone(name,head,tip,parent=None):
    b=data.edit_bones.new(name)
    b.head,b.tail=vec(head),vec(tip)
    if parent:b.parent=data.edit_bones[parent]
    b.align_roll(V((0,0,1)) if abs((b.tail-b.head).normalized().z)<.9 else V((0,-1,0)))
sides=[(-1,'_l'),(1,'_r')]
bone('root',(0,0,0),(0,0,6))
bone('pelvis',(0,-13,19),(0,-6,20),'root')
bone('spine_01',(0,-6,20),(0,3,20),'pelvis')
bone('spine_02',(0,3,20),(0,7,22),'spine_01')
bone('neck',(0,7,22),(0,10,26),'spine_02')
bone('head',(0,10,26),(0,20,30),'neck')
bone('jaw',(0,21,27),(0,24,24),'head')
bone('mouth',(0,24.7,25.55),(0,26,25.55),'jaw')
legs={}
for i,s in sides:
    bone('ear'+s,(11*i,9,36),(18*i,7,47),'head')
    bone('eye'+s,(8*i,22.6,30.4),(8*i,24.6,30.4),'head')
    bone('whisker'+s,(14*i,20,26),(19*i,20,26),'head')
    for kind,x,coords,parent in [('fore',8.4,[(5,17),(1,9.5),(8,3.2)],'spine_02'),
                                  ('hind',9.1,[(-14,19),(-7,11),(-15,3.3)],'pelvis')]:
        a,b,c=[(x*i,y,z) for y,z in coords]
        key=kind+s
        legs[key]=(vec(a),vec(b),vec(c),i,kind=='fore')
        bone('upper_'+key,a,b,parent)
        bone('lower_'+key,b,c,'upper_'+key)
        bone('paw_'+key,c,(c[0],c[1]+5,2),'lower_'+key)
tail=[(0,-21,18),(1,-26,15),(3,-30,12),(6,-34,10),(9,-38,9.6),
      (10,-43,10.5),(9,-48,13),(7,-52,16),(6,-56,17.4),(6.5,-60,17)]
for j in range(9):
    bone('tail_%02d'%(j+1),tail[j],tail[j+1],'pelvis' if j==0 else 'tail_%02d'%j)
bpy.ops.object.mode_set(mode='OBJECT')
rig.show_in_front=True
data.display_type='OCTAHEDRAL'
parts=[]
stats={}
# Each surface is a closed ring loft with its own UV tile, including inner ear bowls and toe pads.
def loft(name, rows, color, bind, group, paint=None):
    n=len(rows[1])
    verts=[]; loops=[]; uvs=[]; faces=[]; colors=[]
    for row in rows:
        loops.append(list(range(len(verts),len(verts)+len(row))))
        verts.extend(vec(p) for p in row)
    for j,(a,b) in enumerate(zip(loops,loops[1:])):
        for k in range(n):
            t=(k+1)%n
            quad=[(a[k%len(a)],k,j),(a[t%len(a)],k+1,j),(b[t%len(b)],k+1,j+1),(b[k%len(b)],k,j+1)]
            if len(a)==1:quad.pop(0)
            if len(b)==1:quad.pop()
            faces.append([q[0] for q in quad])
            uvs.append([(q[1]/n,q[2]/(len(rows)-1)) for q in quad])
            colors.append(color(j,k) if callable(color) else color)
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    keys=list(dict.fromkeys(colors))
    for key in keys:mesh.materials.append(mats[key])
    o=bpy.data.objects.new(name,mesh)
    col=bpy.data.collections.get(group)
    if col is None:
        col=bpy.data.collections.new(group);scene.collection.children.link(col)
    col.objects.link(o)
    tile=len(parts)
    assert tile<100
    uv=mesh.uv_layers.new(name='UV0')
    detail=mesh.uv_layers.new(name='Detail')
    uv=mesh.uv_layers['UV0']
    pigment=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='CORNER')
    for poly,c,coords in zip(mesh.polygons,colors,uvs):
        poly.material_index=keys.index(c)
        poly.use_smooth=True
        for idx,(u,v) in zip(poly.loop_indices,coords):
            uv.data[idx].uv=((tile%10+.025+u*.95)/10,(tile//10+.025+v*.95)/10)
            p=mesh.vertices[mesh.loops[idx].vertex_index].co
            if name.startswith('Eye'):
                side=1 if p.x>0 else -1
                detail.data[idx].uv=(.5+((p.x-7.89*side)/3.27+.065*side)/3,.5+(p.z-30.55)/9.81)
            elif name=='01 Round head':
                detail.data[idx].uv=(u,.004+.492*v)
            elif name=='02 Pear':
                detail.data[idx].uv=(u,.504+.367*v)
            else:
                detail.data[idx].uv=(u*.31,.88+.116*v)
            pigment.data[idx].color=(paint(vec(verts[mesh.loops[idx].vertex_index]),v*(len(rows)-1)) if paint else swatch(c))
    bm=bmesh.new();bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    assert all(e.is_manifold for e in bm.edges),name
    bm.to_mesh(mesh);bm.free();mesh.update()
    for j,indices in enumerate(loops):
        for vi in indices:
            pairs=bind(vec(mesh.vertices[vi].co),j) if callable(bind) else [(bind,1.)]
            for key,value in pairs:
                if value>.000001:
                    assert data.bones.get(key), key
                    g=o.vertex_groups.get(key) or o.vertex_groups.new(name=key)
                    g.add([vi],value,'REPLACE')
            assert abs(sum(g.weight for g in mesh.vertices[vi].groups)-1)<.0001
    o.parent=rig
    o.modifiers.new('Deform','ARMATURE').object=rig
    parts.append(o)
    return o
def swatch(c):
    return (*mats[c].diffuse_color[:3],1. if c=='Cornea' else .6 if c=='Nose' else 0. if c in ('Cloud','Cream') else .29)
def fade(a,b,f):
    t=clamp(f)
    t=t*t*(3-2*t)
    return tuple(x+(y-x)*t for x,y in zip(swatch(a),swatch(b)))
def rings(profile,steps=2):
    # Ease the contour between hand-placed cross sections, retaining the two poles.
    knots=list(map(V,profile))
    result=[]
    for j,(b,c) in enumerate(zip(knots,knots[1:])):
        a,d=knots[max(0,j-1)],knots[min(len(knots)-1,j+2)]
        for k in range(steps):
            t=k/steps
            result.append(.5*(2*b+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t**3))
    return result+[knots[-1]]
def spin(n):
    return [2*pi*i/n for i in range(n)]
def puff(name,p,r,c,b,group='Face',e=.94,rot=(0,0,0),n=16,m=10):
    R=rotation(rot)
    rows=[]
    for j in range(m+1):
        a=pi*j/m-pi/2
        rows.append([V(p)+R@V((r[0]*signed(cos(a)*cos(t),e),r[1]*signed(cos(a)*sin(t),e),r[2]*signed(sin(a),e)))
                      for t in spin(1 if j in (0,m) else n)])
    return loft(name,rows,c,b,group)
def path(name,points,r,c,b,group='Face',n=10,sub=3):
    # Smooth Catmull-Rom swept section with transported normal.
    pts=list(map(V,points)); samples=[]
    for j in range(len(pts)-1):
        a,d=pts[max(0,j-1)],pts[min(len(pts)-1,j+2)]
        v,w=pts[j:j+2]
        for k in range(sub):
            t=k/sub
            samples.append(.5*(2*v+(-a+w)*t+(2*a-5*v+4*w-d)*t*t+(-a+3*v-3*w+d)*t**3))
    samples.append(pts[-1])
    rows=[];normal=None
    for j,p in enumerate(samples):
        tangent=(samples[min(j+1,len(samples)-1)]-samples[max(0,j-1)]).normalized()
        normal=tangent.orthogonal().normalized() if normal is None else (normal-tangent*normal.dot(tangent)).normalized()
        radius=r[0]+(r[1]-r[0])*j/(len(samples)-1)
        if j==0:rows.append([p-tangent*radius*.72])
        rows.append([p+radius*(normal*cos(t)+tangent.cross(normal)*sin(t)) for t in spin(n)])
    rows.append([p+tangent*radius*.72])
    return loft(name,rows,c,b,group)

# The crown is a full dome. Local volumes shape the sockets, brow and short double muzzle.
def gauss(x,z,rx,rz):
    return exp(-((x/rx)**2+(z/rz)**2))

def facepoint(a,t):
    h=sin(a)
    x=18.84*cos(a)*cos(t)*(1-.035*h+.083*gauss(h+.31,0,.247,1))
    z=30.45+16.82*h
    y=10.73+15.62*cos(a)*sin(t)-.93*h
    side=abs(x)
    if sin(t)>0:
        swell=2.81*gauss(side-1.96,z-26.5,3.21,2.57)+.98*gauss(x,z-27.7,2.35,2.68)
        apples=2.17*gauss(side-9.55,z-25.65,7.45,3.1)
        socket=1.13*gauss(side-8.03,z-30.89,4.13,3.61)
        brow=.65*gauss(side-8.19,z-34.35,4.5,2.35)
        y+=sin(t)*(swell+apples-socket+brow)
    return (x,y,z)

def coat(p,j):
    x,y,z=p
    x=abs(x)
    bib=clamp((y-6)/16)*gauss(x,z-21.45,11.38,6.12)
    snout=gauss(x-2.5,z-26,5.59,3.45)
    eye=gauss(x-8.14,z-30.6,3.8,3.55)
    brow=gauss(x-7.87,z-34.8,3.67,1.89)
    cheek=gauss(x-10.7,z-26.4,3.42,2.02)
    fluff=gauss(x-13.1,z-24.7,6.8,3.9)*clamp((y-6)/10)
    base=fade('Cloud','Cream',clamp(bib+.74*snout+.48*brow+.39*fluff))
    shell=clamp((y-15)/7)
    return tint(base,'Rose',.34*cheek*shell,1-.68*eye*shell-.24*gauss(x-2.03,z-24.56,2.91,.61)*shell)

def tint(rgba,key,t,light=1.):
    return tuple((a*(1-t)+b*t)*light for a,b in zip(rgba[:3],swatch(key)[:3]))+(rgba[3],)

head=loft('01 Round head',[[facepoint(pi*(j/50-.5),t) for t in spin(1 if j in (0,50) else 88)]
                            for j in range(51)],'Cloud','head','Head',coat)
def torso(p,j):
    y=p.y
    return mix('pelvis','spine_01',(y+13)/9) if y<-4 else mix('spine_01','spine_02',(y+4)/9)
trunk=rings([(5.37,0,0,-7.45),(5.73,4.4,6.26,-7.43),(6.89,8.28,10.6,-7.41),(8.76,11.4,14.77,-7.33),
             (11.56,13.4,17.12,-7.24),(14.57,14.5,18.63,-7.3),(18.2,15.08,19.73,-7.78),
             (21.94,14.46,19.54,-8.13),(25.4,13.43,18.73,-8.54),(28.54,11.59,16.19,-9.54),
             (31.37,8.76,12.17,-10.51),(33.13,5.49,7.61,-11.1),(33.98,2.57,3.69,-11.46),(34.22,0,0,-11.61)])
def chest(p,j):
    # Cream fur recedes at the flank and follows the underside up to the throat.
    return fade('Cloud','Cream',clamp((19.32-p.z+.28*(p.y+3))/11.2)*gauss(p.x,0,10.12,1))
body=loft('02 Pear',[[(w*cos(t),y+d*sin(t)+.65*clamp((-y-d*sin(t)-19)/5),z+.04*w*sin(t)) for t in spin(48 if w else 1)]
                     for z,w,d,y in trunk],'Cloud',torso,'Body',chest)
def relief(x,z):
    hit,point,_,_=head.ray_cast(V((x,-55,z)),V((0,1,0)))
    assert hit,(x,z)
    return -point.y
def project(obj,center,depth):
    for v in obj.data.vertices:
        p=v.co
        p.y=-relief(p.x,p.z)-depth+(p.y+center)
    obj.data.update()
def marking(name,points,r,c,b):
    path(name,[(x,relief(x,z)+d,z) for x,z,d in points],r,c,b,n=8)

for i,s in sides:
    # Swept pink bowl and a rolled rim, with a fold in the lower inner quadrant.
    profile=[(0,-3.08),(.4,-2.84),(.73,-2.3),(.9,-1.6),(.976,-.64),(1,.37),(.992,1.43),
             (.964,2.13),(.924,2.63),(.87,2.8),(.83,2.62),(.79,2.22),(.74,1.69),(.59,1.14),(.32,.73),(0,.57)]
    R=rotation((6,i*12,-i*29))
    def cup(r,depth,t):
        x,z=r*cos(t),r*sin(t)
        pleat=gauss(x*i+.43,z+.56,.36,.22)*clamp(depth+1)
        return V((19.39*i,11.8,42.06))+R@V((10.32*x*(1+.078*z),depth+1.27*pleat+.43,11.24*z))
    ear=loft('Ear'+s,[[cup(r,d,t) for t in spin(44 if r else 1)] for r,d in profile],
             lambda j,k:'Petal' if j>=10 else 'Cloud','ear'+s,'Head',
             lambda p,j:tint(fade('Cloud','Petal',(j-8.25)/2.24),'Nostril',
                              .53*clamp((j-10)/3)*clamp((p.z-33.3)/13)))
    # Iris cut by a raised cheek, not a concentric button. Paint the continuous
    # cornea in local coordinates so it survives the one-slot FBX export.
    def eye_pos(u,v,depth=0.):
        x=(7.89+3.27*u)*i
        z=29.68+(4.07 if v>0 else 1.47)*v-.31*u-.23*u*u
        h=(z-30.45)/16.82
        a=asin(h)
        theta=acos(x/facepoint(a,0)[0])
        skin_y=facepoint(a,theta)[1]
        return V((x,skin_y+.169+1.066*(1-u*u-v*v)+depth,z))
    def iris(p,j):
        u=(abs(p.x)-7.89)/3.27
        z=p.z-29.68+.31*u+.23*u*u
        v=z/(4.07 if z>0 else 1.47)
        # Both pupils fix on a nearby point just to one side of the viewer.
        a=u+.072-.013*i
        b=(z-.84)/3.27
        d=sqrt(a*a+b*b)
        white=fade('White','Rim',.16+.78*(u*u+v*v))
        amber=fade('Iris','Honey',(.3-b)*1.04+.18*cos(27*a+14*b))
        amber=tint(amber,'Limbus',clamp((d-.709)*9))
        pupil=fade('Pupil','Reflection',gauss(a-.38*i,b-.31,.39,.35)*.88)
        pupil=tint(pupil,'Iris',.34*clamp((-b-.15)*6))
        c=tuple(x+(y-x)*clamp((d-.621)*15) for x,y in zip(pupil,amber))
        c=tuple(x+(y-x)*clamp((d-.814)*23) for x,y in zip(c,white))
        c=tint(c,'Lid',clamp((u*u+v*v-.92)*8))
        c=tint(c,'Reflection',.28*gauss(a+.1*i,b-.42,.51,.23))
        return (*c[:3],1.)
    # Use radial loops at both iris boundaries. Intersect each ray with the
    # actual lid aperture, shortening the lower arcs where the cheek occludes them.
    def radial(t):
        def uv(r):
            z=.84+3.27*r*sin(t)
            return -.072+.013*i+r*cos(t), z/(4.07 if z>0 else 1.47)
        l,r=0.,1.6
        for k in range(18):
            mid=(l+r)*.5
            a,b=uv(mid)
            if a*a+b*b<1:l=mid
            else:r=mid
        radii=[0,.18,.33,.45,.55,.608,.666,.739,.783,.812,.852,.89,.937,.98]
        line=[eye_pos(*uv(min(d,l*(.84+.009*j)))) for j,d in enumerate(radii)]
        line.extend([eye_pos(*uv(l)),eye_pos(*uv(l),-.31),eye_pos(*uv(l*.75),-2.12),eye_pos(*uv(0),-3.05)])
        return line
    glass=list(zip(*(radial(t) for t in spin(52))))
    glass[0]=glass[0][:1]
    glass[-1]=glass[-1][:1]
    loft('Eye'+s,glass,'Cornea','eye'+s,'Face',iris)
    for name,u,v,r in [('Light',-.311*i-.06,.63,.481),('Spark',.34*i-.04,.41,.126)]:
        puff(name+s,eye_pos(u,v,.012),(r,r*.48,r*.91),'Milk','eye'+s,n=12,m=8)
    # Arched lids wrap the cornea. Two samples along the arc keep the lip
    # outside the convex lens at intermediate weights, even in profile.
    for upper in (True, False):
        def lid_rows(closed):
            rows=[]
            for j in range(33):
                u=-cos(pi*j/32)
                h=sin(pi*j/32)
                if j in (0,32):
                    rows.append([eye_pos(u,0,.064)])
                    continue
                border=(1 if upper else -1)*h
                seam=(-.225+(.038 if not upper else -.045))*h*h
                lip=border*(.952 if upper else .918)*(1-closed)+seam*closed
                # From the dark leading edge, over a soft fold to the buried return.
                ring=[]
                for w,d in [(0,.23),(.032,.276),(.093,.267),(.22,.222),(.4,.192),
                            (.58,.166),(.76,.113),(.93,.072),(1.,-.14),(1.,-.45),(.48,-.41),(0,-.12)]:
                    end=border*(1.22 if upper else 1.36)
                    v=lip+(end-lip)*w
                    ring.append(eye_pos(u,v,d*(.37+.63*h)))
                rows.append(ring)
            return rows
        def band(j,k):
            if k in (0,1,11):return 'Lid' if upper else 'Rim'
            if k==2:return 'Rim'
            return 'Cloud' if upper else 'Cream'
        lid=loft(('Lash' if upper else 'Rim')+s,lid_rows(0.),band,'eye'+s,'Face')
        lid.shape_key_add(name='Basis')
        for key,amount in [('LidHalf',.5),('LidShut',1.)]:
            block=lid.shape_key_add(name=key,from_mix=False)
            coords=[vec(p) for row in lid_rows(amount) for p in row]
            assert len(block.data)==len(coords)
            for v,p in zip(block.data,coords):v.co=p
    # Whiskers fan out from each cheek, ivory with needle-thin tips.
    for q in range(3):
        x=5.75+q*.4
        z=26.91-.63*q
        y=relief(x,z)-.16
        path('Silk%d'%q+s,[(x*i,y-.1,z),(i*9.45,y+.71,z+.68-.48*q),
                            (i*14.72,y+.48,z+1.45-1.58*q),(i*(19.9-1.11*q),y-.85,z+.72-1.79*q)],
             (.097,.029),'Whisker','whisker'+s,n=6)
    marking('Smile'+s,[(0,25.27,.24),(.64*i,24.91,.24),(1.38*i,24.67,.28),
            (2.37*i,24.62,.25),(3.24*i,25.07+.12*i,.156),(3.88*i,25.59+.26*i,.051)],
            (.092,.034),'Smile','jaw')
    tooth=puff('Tooth'+s,(.56*i,26,24.23),(.563,.39,.694),'Milk','jaw',e=.56,rot=(0,-i*3,0))
    project(tooth,26,.018)
nose=puff('Rose nose',(0,29.32,27.08),(1.83,1.22,1.23),'Nose','head',e=.87,n=28,m=14)
for v in nose.data.vertices:v.co.x*=1+(v.co.z-27.08)*.215
for i,s in sides:
    puff('Dimple'+s,(.945*i,30.28,26.96),(.21,.124,.135),'Nostril','head',rot=(0,i*35,0),n=12,m=8)
marking('Philtrum',[(0,26.51,.19),(0,25.91,.17),(0,25.2,.18)],(.106,.076),'Smile','head')
puff('Gasp',(0,28.17,24.43),(1.38,.36,1.28),'Mouth','mouth')
puff('Tongue',(0,28.47,23.91),(.79,.144,.36),'Tongue','mouth')

# A relaxed forearm and broad, folded haunch. The soft upper mass follows the
# trunk at its root, the knee through the middle and the paw at the cuff.
front=[(19.4,6.4,6.2,0),(18.7,6.34,6.52,2.76),(16.58,6.27,7.46,3.92),
       (14.31,6.18,8.16,4.03),(11.97,6.11,8.54,3.81),(9.58,6.29,8.75,3.51),
       (7.56,6.83,8.78,3.21),(5.24,7.72,8.63,2.97),(3.45,8.35,8.4,2.65),
       (2.81,8.4,8.4,1.97),(2.47,8.47,8.4,0)]
rear=[(24.68,-14.46,8.48,0),(24.21,-14.36,8.94,2.48),(22.93,-14.06,8.72,4.74),
      (20.62,-13.68,8.9,5.83),(17.6,-13.18,9.1,6.58),(14.44,-12.78,9.32,6.63),
      (11.69,-12.56,9.67,6.14),(9.42,-12.52,10.12,5.14),(7.51,-13.16,10.04,4.28),
      (5.41,-14.18,9.65,3.57),(3.51,-14.63,9.17,3.11),(2.67,-14.62,9.1,2.43),(2.33,-14.8,9.1,0)]
for key,(a,b,c,i,fore) in legs.items():
    A,B,C=map(vec,[a,b,c])
    def sleeve(p,j):
        hip='spine_02' if fore else 'pelvis'
        thigh,shin,foot=['%s_%s'%(name,key) for name in ('upper','lower','paw')]
        # Cubic falloff for both hidden junctions and visible folds.
        def ease(t):
            t=clamp(t)
            return t*t*(3-2*t)
        trunk=ease((p.z-(12 if fore else 18))/(7 if fore else 9))
        cuff=ease((6.55-p.z)/3.84)
        knee=ease(((13 if fore else 14)-p.z)/(7 if fore else 8.5))
        return [(hip,trunk),(thigh,(1-trunk)*(1-knee)),(shin,(1-trunk)*knee*(1-cuff)),(foot,(1-trunk)*knee*cuff)]
    rows=[]
    for z,y,x,r in rings(front if fore else rear):
        r*=1.066 if fore else 1.15
        ry=r*(1.15 if fore else 1.39-.39*clamp((11-z)/7))
        rows.append([(i*x+r*cos(q),y+ry*sin(q),z) for q in spin(24 if r else 1)])
    loft('Limb_'+key,rows,'Cloud',sleeve,'Limbs',lambda p,j:fade('Petal','Cloud',(p.z-3.21)/1.87))
    # One mitten per foot. Two shallow furrows keep the toes in the same contour.
    rows=[]
    for j in range(15):
        t=pi*(j/14-.5)
        row=[]
        for q in spin(56 if 0<j<14 else 1):
            x=signed(cos(q),.9)
            y=signed(sin(q),.9)
            fold=exp(-((abs(x)-.36)/.105)**2)*max(0,y)**1.6
            h=signed(cos(t),.85)
            row.append((C.x+x*h*(2.99 if fore else 3.71),
                        C.y+1.57+(y*(4.77 if fore else 5.31)-1.19*fold)*h,
                        (1.86 if fore else 1.99)*(1+signed(sin(t),.69))-1.09*fold*h*sin(t)))
        rows.append(row)
    loft('Pad_'+key,rows,'Petal','paw_'+key,'Limbs')
def whip(p,j):
    t=max(0,(j-1)/5-.5)
    a=int(t)
    if a>=8: return [('tail_09',1)]
    return mix('tail_%02d'%(a+1),'tail_%02d'%(a+2),t-a)
path('Velvet tail',tail,(1.51,.276),'Petal',whip,'Tail',14,5)

# Short guard hairs. One tapered blade takes its colour, smooth normal and
# barycentric weights from the actual skin triangle. No live hair simulation.
def groom():
    from random import Random
    from bisect import bisect
    rng=Random(841)
    rnd=rng.random
    pts=[];faces=[];normals=[];brush=[];uvs=[];weights=[]
    for source in parts:
        name=source.name
        if source==head: count=24500
        elif source==body: count=5960
        elif name.startswith('Ear'):count=1510
        elif name.startswith('Limb'):count=830
        else:continue
        mesh=source.data
        mesh.calc_loop_triangles()
        tri=list(mesh.loop_triangles)
        areas=[];a=0
        for f in tri:
            a+=f.area
            areas.append(a)
        pigments=mesh.color_attributes['Pigment'].data
        texture=mesh.uv_layers['Detail'].data
        for attempt in range(round(count * species.density) if species else count):
            f=tri[bisect(areas,rnd()*a)]
            vs=[mesh.vertices[i] for i in f.vertices]
            k=sqrt(rnd());h=rnd()
            ratio=[1-k,k*(1-h),k*h]
            p=sum((w*v.co for v,w in zip(vs,ratio)),V())
            n=sum((w*v.normal for v,w in zip(vs,ratio)),V()).normalized()
            x,y,z=vec(p)
            cheek=0.
            if source==head:
                # Keep the exposed eyes, smile and nostrils clean.
                if y>16 and ((abs(x)<7.3 and 22.5<z<29.1) or gauss(abs(x)-8.12,z-30.4,3.7,3.9)>.31):
                    continue
                cheek=gauss(abs(x)-16.65,z-25.6,5.7,4.6)*clamp((y-4)/7)
                if attempt>=(9850*species.density if species else 9850) and rnd()>cheek:continue
                flow=V((x*.105,1.15,(z-28)*.085-.13))
                # Fan outward in uneven locks, then tuck the tips under the cheek.
                flow.y-=1.86*cheek
                flow.z+=cheek*(.27*sin(2.1*z+.45*y)+.11*sin(3.4*y)-.24)
                length=.95+.73*clamp((22-y)/8)
                length+=.96*cheek
                if z>44.8:flow=V((.67,.51,1.12))
            elif source==body:
                if y>5 and z>18:continue
                flow=V((x*.037,1,-.71))
                length=1.33
            elif name.startswith('Ear'):
                if mesh.materials[f.material_index].name=='Petal':continue
                flow=V((.049*x,.18,(z-39)*.115))
                length=.97
            else:
                if z<5.6 or (x*n.x<0 and z>10):continue
                flow=V((x*.025,.32,-1))
                length=.93
            flow-=n*flow.dot(n)
            tangent=flow.normalized() if flow.length>.001 else n.orthogonal().normalized()
            width=tangent.cross(n).normalized()
            direction=tangent+width*(rnd()-.5)*.48+n*(.18+.31*rnd()+.22*cheek)
            length*=.55+rnd()*.94
            if source==body and y< -21 and z<14: length*=.38
            if source==body and z<8: length*=.21+.79*clamp((z-6)/2)
            point=p+direction*length
            side=width*(.037+.052*rnd())*(1+.38*cheek)
            root=p-.066*n
            # Give the silhouette a few longer, finer tips with a natural sweep.
            if source==head and z>46 and abs(x)<3.5:
                point+=V((.55+.42*x,.34,.95+rnd()*1.53))
            i=len(pts)
            pts.extend((root-side,root+side,point))
            faces.append((i,i+1,i+2))
            normal=(n+tangent*(rnd()-.5)*.23).normalized()
            normals.extend((normal,normal,normal))
            rgb=sum((w*V(pigments[idx].color[:3]) for idx,w in zip(f.loops,ratio)),V())
            value=.79+.31*rnd()
            for gain in (value,value,value+.21+.095*cheek):
                brush.append((*[min(1.,k*gain) for k in rgb],0.))
            tex=sum((w*texture[idx].uv for idx,w in zip(f.loops,ratio)),V((0,0)))
            uvs.extend((tex,tex+V((.0008,0)),tex+V((.0004,.0022))))
            skin={}
            for v,w in zip(vs,ratio):
                for group in v.groups:
                    bone=source.vertex_groups[group.group].name
                    skin[bone]=skin.get(bone,0.)+group.weight*w
            weights.append(skin)
    mesh=bpy.data.meshes.new('Short coat')
    mesh.from_pydata(pts,[],faces)
    mesh.materials.append(mats['Cloud'])
    mesh.polygons.foreach_set('use_smooth',[True]*len(faces))
    uv=mesh.uv_layers.new(name='UV0')
    attr=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='CORNER')
    for i,(color,tex) in enumerate(zip(brush,uvs)):
        uv.data[i].uv=tex
        attr.data[i].color=color
    mesh.uv_layers.new(name='Detail',do_init=True)
    mesh.normals_split_custom_set_from_vertices(normals)
    mesh.update()
    obj=bpy.data.objects.new('Down | directional tufts',mesh)
    col=bpy.data.collections.new('Coat')
    scene.collection.children.link(col)
    col.objects.link(obj)
    for i,skin in enumerate(weights):
        for key,w in skin.items():
            group=obj.vertex_groups.get(key) or obj.vertex_groups.new(name=key)
            group.add(faces[i],w,'REPLACE')
        assert abs(sum(skin.values())-1)<.0001 and len(skin)<=4
    obj.parent=rig
    obj.visible_shadow=False
    obj.modifiers.new('Deform','ARMATURE').object=rig
    parts.append(obj)
    stats['blades']=len(faces)

if species:
    species.sculpt(parts, head, body, loft, puff, path, relief)
groom()

# Keep all edit objects. Join only copies into a single draw section for the game.
bpy.ops.object.select_all(action='DESELECT')
copies=[]
for obj in parts:
    if obj.name.startswith(('Light','Spark')):continue  # Catchlights travel with the UE iris.
    tmp=obj.copy()
    tmp.data=obj.data.copy()
    scene.collection.objects.link(tmp)
    tmp.data.materials.clear();tmp.data.materials.append(skin)
    tmp.select_set(True)
    copies.append(tmp)
bpy.context.view_layer.objects.active=copies[0]
bpy.ops.object.join()
game=copies[0]
game.name=species.mesh if species else 'SK_Rat_Normal'
assert set(game.data.shape_keys.key_blocks.keys())=={'Basis','LidHalf','LidShut'}
stats.update(bones=len(data.bones),objects=len(parts),vertices=len(game.data.vertices),triangles=len(game.data.loop_triangles),
             weighted=max(len(v.groups) for v in game.data.vertices),uv=len(game.data.uv_layers[0].data))
assert stats['uv']==len(game.data.loops) and game.data.uv_layers[1].name=='Detail'
active(game);rig.select_set(True)
# Blender 5.3 emits a second, mesh-only BindPose for shape keys. This one
# skinned export needs just the complete armature pose. Restore the hook
# immediately so other exports in this Blender session remain untouched.
from io_scene_fbx import export_fbx_bin
bind_pose=export_fbx_bin.fbx_data_bindpose_element
def skinned_pose(root,obj,mesh,scene_data,arm_obj=None,*args,**kwargs):
    if arm_obj is not None:
        return bind_pose(root,obj,mesh,scene_data,arm_obj,*args,**kwargs)
active(game);rig.select_set(True)
try:
    export_fbx_bin.fbx_data_bindpose_element=skinned_pose
    fbx(game.name)
finally:
    export_fbx_bin.fbx_data_bindpose_element=bind_pose
bpy.data.objects.remove(game,do_unlink=True)
active(rig)

# Author in-place motion. Foot paths are linear throughout stance. Solve two links to each target.
def bend(a,b,c,target,pole):
    l1=(b-a).length;l2=(c-b).length
    line=target-a
    d=max(abs(l1-l2)+.001,min(l1+l2-.001,line.length))
    axis=line.normalized()
    across=(pole-axis*pole.dot(axis)).normalized()
    dist=(d*d+l1*l1-l2*l2)/(2*d)
    return a+axis*dist+across*sqrt(max(0,l1*l1-dist*dist))
def animate(clip,u):
    w=2*pi*u
    wave=sin(w)
    tap=sin(pi*u)**2
    roll=pitch=yaw=tilt=turn=fold=lift=tailSwing=gasp=0.
    stretch=1
    blink=1.
    sit=glance=twitch=0.
    bob=.35*wave
    if clip=='Idle':
        tilt=1.6*wave
        glance=gauss(u-.35,0,.124,1)-.58*gauss(u-.76,0,.09,1)
        twitch=gauss(u-.29,0,.041,1)
        yaw=-8.3*gauss(u-.41,0,.144,1)+4.5*gauss(u-.78,0,.09,1)
        roll=-5.2+5.7*sin(w); pitch=-4.2+3.2*cos(w)+1.37*sin(3*w)
    if clip=='LookAround':
        # Rise over the planted heels, keeping the tail down as a counterweight.
        sit=1-(1-tap)**3
        # Notice something, pause with a tilted head, then flick the other ear.
        glance=gauss(u-.224,0,.132,1)-.89*gauss(u-.62,0,.106,1)
        twitch=gauss(u-.325,0,.044,1)-.89*gauss(u-.726,0,.054,1)
        yaw=15.2*gauss(u-.293,0,.147,1)-19*gauss(u-.69,0,.111,1)
        roll=-4.8+21.5*gauss(u-.45,0,.172,1)-4.8*gauss(u-.72,0,.105,1)
        pitch=-3.3-7.8*gauss(u-.18,0,.09,1)+4.8*gauss(u-.418,0,.13,1)
        fold=6*tap;stretch=1+.061*tap
    if clip=='Turn':
        yaw=12*tap;roll=7*tap;turn=8*tap;tailSwing=-14*tap;bob=.6*tap
    if clip=='Eat':
        pitch=16+9*sin(w*2);bob=-.7-.65*cos(w*2);gasp=.66*(1+sin(w*2))*.5
        blink=1-.86*tap;fold=-4*cos(w*2)
    if clip in ('Jump','Launch','Float'):
        lift=tap if clip=='Jump' else 1.
        pitch=(-18+7*wave)*lift
        fold=(31+4*wave)*lift
        tilt=11*wave*lift;gasp=lift;stretch=1.19
        bob=(1+1.2*wave)*lift
    if clip in ('Land','Hit'):
        bob=(-2.8 if clip=='Land' else -2.3)*tap;pitch=(14 if clip=='Land' else -19)*tap
        blink=1-.93*tap;roll=9*tap;fold=41*tap;gasp=tap
    if clip=='Wind':
        tilt=12*sin(w);fold=38+8*cos(w*2);gasp=.72;pitch=-8;bob=-1+.58*cos(w*2);tailSwing=12*wave
    if clip=='Rest':
        blink=.075;pitch=8;fold=23;bob=-2+.19*wave
    speeds={'Walk':(22.,.59,2.6),'Run':(44.,.39,4.4),'Sprint':(60.,.28,6.1),'Flee':(65.,.265,6.7)}
    if species: speeds.update(species.strides)
    fast=clip in ('Flee','Sprint')
    if clip in speeds:
        bob=(1.48 if fast else .71)*cos(2*w+.25)
        tilt=2.7*wave
        pitch=(3.5 if fast else 1.6)*sin(w*2)
        fold=26 if fast else 6
        if clip=='Flee':gasp=.87;stretch=1.18;pitch-=7;fold+=9
    if species and clip in species.actions:
        bob,tilt,pitch,yaw,roll,fold,glance,twitch,blink,gasp,tailSwing=species.pose(clip,u)
    M={}
    def setbone(name,angles=(0,0,0),scale=(1,1,1),pos=None):
        b=data.bones[name]
        parent=M[b.parent.name]@b.parent.matrix_local.inverted() if b.parent else Matrix.Identity(4)
        rest=parent@b.matrix_local
        mat=rotation(angles).to_4x4()@rest
        mat.translation=rest.translation if pos is None else pos
        M[name]=mat@Matrix.Diagonal((*scale,1))
    setbone('root')
    setbone('pelvis',(-55*sit,tilt*.3,0),pos=vec((0,-13,19+bob-2.48*sit)))
    setbone('spine_01',(0,roll*.2,turn*.4))
    setbone('spine_02',(0,tilt*.4,turn*.6))
    setbone('neck',(pitch*.35+16*sit,0,yaw*.3))
    setbone('head',(pitch*.65+39*sit,roll*.8+tilt*.4,yaw*.7))
    setbone('jaw',(gasp*6,0,0),scale=(1-.13*gasp,1-.074*gasp,1))
    setbone('mouth',scale=(.87,.86+.39*gasp,.06+gasp*1.24))
    for i,s in sides:
        ear=fold+3*sin(w+i*.5)+(-6*i*tap if clip=='LookAround' else 0)
        ear+=max(0,i*twitch)*14-2.5*abs(twitch)
        setbone('ear'+s,(-ear,-i*ear*.52,0))
        # Eye bones point along the viewing axis; their third local axis is vertical.
        eye='eye'+s
        opened=blink*stretch*(1+.054*i*glance)
        setbone(eye,scale=(stretch,1,opened))
        # Slide along the cheek before the skull catches up. Close onto the lower lid.
        head_delta=M['head']@data.bones['head'].matrix_local.inverted()
        M[eye].translation+=head_delta.to_3x3()@V((.39*glance,.21*i*glance,.94*(opened-1)+.15*twitch))
        setbone('whisker'+s,(0,i*(2.6*wave+gasp*6),0))
    for key,(a,b,c,i,fore) in legs.items():
        upper='upper_'+key;lower='lower_'+key;paw='paw_'+key
        setbone(upper)
        start=M[upper].translation
        target=c.copy()
        if clip in speeds:
            stride,stance,step=speeds[clip]
            phase=(u+(.5 if i==1 else 0)+(.5 if not fore else 0))%1
            if fast:phase=(u+(.12 if i==1 else 0)+(.5 if not fore else 0))%1
            if phase<stance:
                target.y+=stride*(phase-stance*.5)
            else:
                swing=(phase-stance)/(1-stance)
                target.y+=.5*stride*stance*cos(pi*swing)
                target.z+=step*sin(pi*swing)**1.5
        elif species and clip in species.reach and fore:
            target+=vec(species.reach[clip](i,u))
        elif clip=='Turn':
            target.z+=3*max(0,wave*i*(1 if fore else -1))
            target.x+=2*wave
        elif sit and fore:
            target=target.lerp(vec((i*3.93,10.52+1.48*(1-sit),27.64+.53*i*sin(2*w)+.56*wave)),sit)
        elif sit:
            target+=vec((-i*1.21,2.76,0))*sit
        elif clip=='Eat' and fore:
            target=vec((i*4,18,15+1.5*sin(w*2)))
        elif lift:
            target+=V((i*3,-(4 if fore else -4),5+i*2*wave))*lift
        elif clip=='Wind':
            target.x+=i*1.48
        pole=V((0,1 if fore else -1,0))
        if sit and fore:pole=V((i*.38*sit,1,0))
        knee=bend(start,b,c,target,pole)
        # Small stretch at extension keeps the paw target pinned despite spine bounce.
        for n,origin,end,r0,r1 in [(upper,start,knee,a,b),(lower,knee,target,b,c)]:
            q=(r1-r0).rotation_difference(end-origin)
            mat=q.to_matrix().to_4x4()@data.bones[n].matrix_local
            mat.translation=origin
            M[n]=mat
        mat=data.bones[paw].matrix_local.copy()
        if sit and fore:
            # Fold about the sculpted elbow rather than the old running pole.
            elbow=vec((i*8.8,6.3,9.65))
            pivot=vec((i*8.75,7.64,22.49))
            weight=sit
            for name,axis,goal in [(upper,a-elbow,vec((-.46*i,-3.7,7.44))),
                                   (lower,c-elbow,vec((-4.82*i,2.88,5.15)))]:
                q=axis.rotation_difference(goal)
                rest=data.bones[name].matrix_local
                folded=q.to_matrix().to_4x4()@rest
                folded.translation=pivot+q@(rest.translation-elbow)
                M[name]=M[name].lerp(folded,weight)
            mat=rotation((-18*sit,-i*19*sit,-i*34*sit)).to_4x4()@mat
        if fore and clip=='Eat':mat=rotation((-52,0,-i*24)).to_4x4()@mat
        mat.translation=target;M[paw]=mat
    for j in range(9):
        a=(2+1.5*fast)*sin(w-j*.44)
        yawTail=(tailSwing*.26+4.2*sin(w-j*.43))*(1 if j else .5)
        if clip in ('Float','Rest'):
            # Fold the tip towards the flank while inside the protective shell.
            yawTail=21+1.6*sin(w-j*.44)
            a=1.1 if j<4 else .75
        if sit:
            # Sweep the tip out from behind the body, then curl it up with delayed follow.
            yawTail+=sit*(32. if j<3 else 6. if j<5 else -5.)
            a+=sit*(-4. if j>4 else 0.)
        if j==0 and sit:
            setbone('tail_01',(a+55*sit,0,yawTail),pos=vec((0,-21,18-4.25*sit+bob)))
        else:
            setbone('tail_%02d'%(j+1),(a,(17. if j>3 else 0.)*sit,yawTail))
    if clip=='Float':
        for name,mat in M.items():
            if name!='root':mat.translation.z+=10
    for pb in rig.pose.bones:
        base=pb.bone.matrix_local
        if pb.parent:base=M[pb.parent.name]@pb.parent.bone.matrix_local.inverted()@base
        loc,q,scale=(base.inverted()@M[pb.name]).decompose()
        if q.dot(pb.rotation_quaternion)<0:q.negate()
        pb.location=loc;pb.rotation_quaternion=q;pb.scale=scale

stats['clips']={}
clips=dict(Idle=72,Walk=22,Run=12,Sprint=9,Flee=9,Turn=10,Eat=32,LookAround=52,Jump=16,
           Land=10,Hit=12,Launch=20,Float=48,Wind=16,Rest=66)
if species: clips.update(species.actions)
rig.animation_data_create()
for clip,frames in clips.items():
    action=bpy.data.actions.new(clip)
    action.use_fake_user=True
    rig.animation_data.action=action
    scene.frame_end=frames+1
    for k in range(frames+1):
        animate(clip,k/frames)
        for b in rig.pose.bones:
            for attr in ['location','rotation_quaternion','scale']:
                b.keyframe_insert(attr,frame=k+1)
    scene.frame_set(1)
    if not species or clip in species.actions:
        fbx((species.prefix if species else 'AS_Rat_')+clip,True)
    stats['clips'][clip]=frames
rig.animation_data.action=bpy.data.actions['Idle']
scene.frame_end=clips['Idle']
scene.frame_set(1)
data.display_type='STICK'
rig.show_in_front=False
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        space=area.spaces.active
        space.shading.color_type='VERTEX'
        space.shading.show_specular_highlight=False
        space.overlay.show_overlays=False
        space.region_3d.view_distance=118
        space.region_3d.view_location=(0,3,25)
        space.region_3d.view_rotation=Euler((1.36,0,.45)).to_quaternion()
        space.clip_end=5000
bpy.ops.wm.save_as_mainfile(filepath=str(here/(species.project if species else 'Rat_Normal.blend')),compress=True)
(out/'stats.json').write_text(json.dumps(stats,indent=2))
print('Tuft',stats)
