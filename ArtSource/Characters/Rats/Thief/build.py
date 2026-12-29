"""The pilferer. Run this file with Blender 5.3, not the common entry point."""
from math import sin, cos, pi, exp
from types import SimpleNamespace
from pathlib import Path
import runpy

directory=Path(__file__).resolve().parent
job='Rat842'
project='Rat_Thief.blend'
material='Pickpocket'
mesh='SK_Rat_Thief'
prefix='AS_Thief_'
density=.185
palette=dict(Cloud='655D76',Cream='FFE0B2',Rose='FF9975',Petal='E58580',Nose='D76966',
             Lid='281B2A',Smile='452637',Mask='302339',Piping='473750',Biscuit='FFBE64',
             Canvas='277D7A',Shade='194256',Flap='42AA9A',Strap='8F4538',Edge='DA7B42',
             Brass='FFBD39',Key='FFE178',Cord='FFDA9E')

def sculpt(parts,head,body,loft,puff,path,relief):
    # Cut two hand-shaped velvet panels. Their buried centres open at the limbus.
    for i,side in [(-1,'_l'),(1,'_r')]:
        rows=[]
        for r,d in [(0,-1),(.56,-.64),(.62,.099),(.69,.215),(.85,.26),(.96,.235),
                    (1,.116),(1.008,-.24),(.89,-.64),(0,-1.5)]:
            row=[]
            for j in range(56 if r else 1):
                t=j*pi/28
                x=7.86+cos(t)*r*(6.35+.57*sin(t))
                z=30.59+r*(5.36*sin(t)+1.18*cos(t)+.42*i)
                row.append((x*i,relief(x*i,z)+d,z))
            rows.append(row)
        loft('Domino'+side,rows,lambda j,k:'Piping' if j==5 else 'Mask','head','Disguise')
        pts=[(4.26,34.27),(6.25,35.18),(8.71,36.08),(11.12,36.42),(12.41,36.04)]
        arc=[(x*i,z+.81*i+.43*sin(k*.91)*i) for k,(x,z) in enumerate(pts)]
        path('Biscuit brow'+side,[(x,relief(x,z)+.45,z) for x,z in arc],(.84,.28),
             'Biscuit','head','Disguise',12)
    path('Bridge',[(x,relief(x,31.1+x*.12)+.13,31.1+x*.12) for x in (-3,-1,0,1,3)],
         (.72,.72),'Mask','head','Disguise')
    for k in range(2):
        pts=[(-12.1-.52*k,29.73+.39*k),(-12.54-.52*k,30.55+.39*k)]
        path('Mended seam '+str(k),[(x,relief(x,z)+.32,z) for x,z in pts],(.098,.098),
             'Cord','head','Disguise',6)

    # Shape all facial surfaces and both lid deltas in the same coordinate system.
    for ob in parts:
        group=ob.users_collection[0].name
        def form(p):
            x,y,z=p
            if ob.name.startswith('Ear'):
                return (.926*x,y+1.33+.33*(z-36),36+.89*(z-36)-.55)
            if group in ('Face','Head','Disguise'):
                tip=exp(-((z-26)/5.4)**2-(x/6.3)**2)*max(0,min(1,(-y-17)/9))
                return (x*(.89+.019*(z-26)/10),y*1.028-.68-1.18*tip,27+.898*(z-29))
            if ob==body:return (.85*x,y*1.045,17+.885*(z-18))
            if group=='Limbs':
                return (x*.94,y,z)
            return p
        deltas={}
        if ob.data.shape_keys:
            for block in ob.data.shape_keys.key_blocks:
                deltas[block.name]=[form(v.co) for v in block.data]
            ob.shape_key_clear()
        for v in ob.data.vertices:v.co=form(v.co)
        for name,points in deltas.items():
            key=ob.shape_key_add(name=name,from_mix=False)
            key.value=0.
            for v,p in zip(key.data,points):v.co=p
        ob.data.update()
    # A buckled, overstuffed canvas tool roll. Use a soft shoulder anchor and a
    # heavier base on the pelvis, so the top sways with the spine during escape.
    def harness(p,j):
        w=max(0,min(1,(p.z-29)/15))
        return [('pelvis',.84-.48*w),('spine_01',.16+.48*w)]
    def bag(name,p,r,c,rot=(0,0,0),e=.52):
        puff(name,p,r,c,harness,'Loot',e,rot,24,12)
    def cord(name,points,width,c):
        path(name,points,(width,width),c,harness,'Loot',8)
    bag('Canvas satchel',(0,-16.4,32.7),(10.56,7.12,7.54),'Canvas',(12,-5,-4))
    bag('Leather bottom',(0,-17.4,28.17),(10.8,7.35,2.06),'Shade',(12,-5,-4))
    bag('Overfold',(0,-17.36,37.36),(11.08,7.59,3.6),'Flap',(12,-5,-4))
    bag('Pocket',(0,-23.6,30.1),(6.85,1.72,4.42),'Strap',(10,-5,-4))
    bag('Pocket top',(0,-25.15,31.84),(7.04,.86,1.88),'Edge',(11,-5,-4))
    bag('Latch',(0,-26.12,30.9),(1.27,.58,1.24),'Brass',e=.76)
    for i in (-1,1):
        side=str(i)
        cord('Carry loop'+side,[(8*i,-18,35),(10.84*i,-12,33),
            (11.31*i,-8,25),(12.92*i,-6,18),(11.84*i,-6,13),(6.2*i,-7,9.4)],1.17,'Strap')
        bag('Tab'+side,(8.37*i,-22.34,33.98+.7*i),(1.36,1.65,4.84),'Strap',(14,-3,-5))
        bag('Rivet'+side,(8.37*i,-24,33.2+.7*i),(.76,.6,.78),'Brass',e=.88)
    # Oversize winding key scavenged from a toy. It is never a second game pickup.
    cord('Shank',[(3,-17,39),(5.7,-17.5,45)],1.13,'Brass')
    for side in (-1,1):
        cord('Winder'+str(side),[(6+side*2.14+2.31*cos(t*pi/8),-17.5,
             45.16-.91*side+2.24*sin(t*pi/8)) for t in range(17)],.89,'Key')
    cord('Handle',[(-8,-17,39),(-8.2,-16,42.61),(-4,-16,43.26),(-3,-16,39)],.75,'Shade')

actions=dict(Sneak=18,ApproachTrap=15,StealTrap=23,CarryTrap=14,
             EscapeWithTrap=11,HideTrap=12,Celebrate=10,Suspicious=10)
strides=dict(Sneak=(38.,.424,4.9),ApproachTrap=(42.,.39,4.2),
             CarryTrap=(40.,.4,3.45),EscapeWithTrap=(51.,.32,4.23))

def grab(i,u):
    t=sin(pi*u)**2
    return (-3*i*t,(11.3+1.4*i*sin(6*pi*u))*t,(6+2.11*i*cos(6*pi*u))*t)
reach={'StealTrap':grab}

def pose(clip,u):
    a=2*pi*u
    s=sin(a)
    t=sin(pi*u)**2
    bob=tilt=pitch=yaw=roll=fold=glance=twitch=gasp=swing=0.
    blink=1.
    if clip in ('Sneak','ApproachTrap'):
        bob=-1.53+.49*cos(a*2)
        tilt=3*s
        fold=14+4*s
        pitch=2.54+1.2*sin(2*a)
        yaw=(7 if clip=='Sneak' else 2.5)*sin(a-.27)
        glance=.85*s
        swing=11*sin(a-.6)
        blink=.89+.06*s
    elif clip=='StealTrap':
        bob=-1.68*t
        fold=12+13*t
        glance=sin(2*a)*t
        yaw=-11*glance
        pitch=2+12*t+3*t*sin(3*a)
        twitch=sin(3*a)*t
        blink=1-.38*t
        gasp=.54*t
        swing=7*s
    elif clip in ('CarryTrap','EscapeWithTrap','Celebrate'):
        rush=clip=='EscapeWithTrap'
        bob=-.52+(.76 if rush else .49)*cos(2*a)
        tilt=2.9*sin(a-.8)
        pitch=-4.5+1.8*cos(2*a-.35)
        roll=-1.1*s
        fold=(21 if rush else 9)+5*cos(a-.36)
        gasp=.43
        swing=15*sin(a-.58)
        if clip=='Celebrate':
            pitch-=6*t
            blink=1-.53*t
            roll+=5*t
            twitch=t
    elif clip=='HideTrap':
        bob=-1.63*t
        pitch=12*t
        gasp=.85*t
        yaw=6*s
        swing=-9*s
        blink=1-.55*t
    elif clip=='Suspicious':
        roll=-15*t
        pitch=-9*t
        fold=21*t
        yaw=12*s
        blink=1+.14*t
        glance=s
    return bob,tilt,pitch,yaw,roll,fold,glance,twitch,blink,gasp,swing

if __name__=='__main__':
    runpy.run_path(str(directory.parent/'Normal/build.py'),init_globals={'species':SimpleNamespace(**globals())})
