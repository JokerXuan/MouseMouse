"""Render the saved thief with the same studio, heat map and contact probes as Normal."""
from pathlib import Path
import runpy,sys
directory=Path(__file__).resolve().parent
params=runpy.run_path(str(directory/'build.py'))
params['fits']=[('Standard',1,1,0,1),('Slim',1,.85,.45,1.08),('Wide',1,1.2,1.32,.9)]
if '--stride' in sys.argv:
    import bpy
    from mathutils import Vector,Matrix
    from mathutils.bvhtree import BVHTree
    bpy.ops.wm.open_mainfile(filepath=str(directory/params['project']))
    rig=bpy.data.objects['Armature']
    scene=bpy.context.scene
    for obj in scene.objects:
        if obj.type!='MESH':continue
        m=obj.data
        assert len(m.uv_layers)==2 and all(v.normal.length>.99 for v in m.vertices),obj.name
        assert all(abs(sum(g.weight for g in v.groups)-1)<.0001 for v in m.vertices),obj.name
        if m.shape_keys:
            assert all(k.value==0 for k in list(m.shape_keys.key_blocks)[1:]),obj.name
    for name,(stride,stance,_) in params['strides'].items():
        action=bpy.data.actions[name]
        rig.animation_data.action=action
        count=params['actions'][name]
        previous={}
        error=0
        overlap={fit:0 for fit,*_ in params['fits']}
        for frame in range(count):
            scene.frame_set(1+frame)
            for foot in ('fore_l','fore_r','hind_l','hind_r'):
                phase=(frame/count+.5*foot.endswith('_r')+.5*foot.startswith('hind'))%1
                p=rig.pose.bones['paw_'+foot].matrix.translation.copy()
                if 1./count<=phase<stance and foot in previous:
                    delta=p-previous[foot]-Vector((0,stride/count,0))
                    error=max(error,delta.length)
                previous[foot]=p
            for fit,_,width,drop,_ in params['fits']:
                surfaces=[]
                for key in ('02 Pear','Canvas satchel'):
                    obj=bpy.data.objects[key]
                    skin=[]
                    for g in obj.vertex_groups:
                        assert g.name in ('pelvis','spine_01','spine_02')
                        m=rig.pose.bones[g.name].matrix@Matrix.Diagonal((width,1,1,1))
                        m.translation.z-=drop
                        skin.append(m@rig.data.bones[g.name].matrix_local.inverted())
                    verts=[sum(((skin[w.group]@v.co)*w.weight for w in v.groups),Vector()) for v in obj.data.vertices]
                    surfaces.append(BVHTree.FromPolygons(verts,[p.vertices[:] for p in obj.data.polygons]))
                overlap[fit]+=bool(surfaces[0].overlap(surfaces[1]))
        # Fit multiplies stride and animated paw travel by the same StepLength.
        for fit,_,_,_,step in params['fits']:
            print('CONTACT',name,fit,'stance error cm',round(error*step,5),'pack contact frames',overlap[fit],count)
            assert error*step<.01 and overlap[fit]==count
    sys.exit(0)
if '--heist' in sys.argv:
    params['takes']=[('Sneak',2),('ApproachTrap',2),('StealTrap',1),('Celebrate',1),
                     ('CarryTrap',1),('EscapeWithTrap',1),('HideTrap',1)]
    sys.argv.append('--motion')
runpy.run_path(str(directory.parent/'Normal/preview.py'),init_globals=params)
