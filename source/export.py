"""Compile rig packs from the supplied Blender collections.
For the optional catalog use Blender 5.1 with -- <library root> <build folder> --companions.
Blender 4.5 LTS, --factory-startup --disable-autoexec -b -P source/export.py -- <gen1> [destination]
No source .blend is saved. Scene actions run with NLA and embedded scripts disabled.
"""
import bpy, math, sys, struct, io, mathutils, json, time, hashlib
from pathlib import Path
from mathutils import Matrix, Vector
import numpy as np

args = sys.argv[sys.argv.index('--')+1:]
root=Path(args[0])
out=Path(args[1]) if len(args)>1 else Path('assets')
out.mkdir(exist_ok=True,parents=True)
# Source numbers in generations 6+ are development IDs, not the Pokédex number.
extra='--companions' in args
optional={393:'pm0393',133:'pm0133_00',385:'pm0385',587:'pm0587_00',495:'pm0495',722:'pm0841'}
if extra:
    sources_by_id={i:next(root.rglob(name+'.blend')) for i,name in optional.items()}
    roster=list(optional)
else:
    roster=[25,7,1,4,151,129]
# Maximum intervals per motion, including denser sampling of brief contact poses.
clips={0:32,10:48,30:30,100:32,150:9,151:18,155:20,
       280:48,281:35,282:39,320:48,340:41,400:54,410:54,450:46,460:24,461:24,
       462:32,511:36,550:50,560:31}
# Each character carries only the actions used in the cursor.
gestures={25:{340,400,460,461,462},7:{461},1:{410,320,461},4:{400,410},151:{410,450,461,462}}
def store(file,fmt,*v): file.write(struct.pack('<'+fmt,*v))
def mat3x4(m): return [m[r][c]for r in range(3)for c in range(4)]
def get_tag(s):
    # XY/Sun & Moon use an older bone vocabulary.
    if s in ('LEar1','REar1'):return 4
    if s in ('LEar2','REar2'):return 12
    if s in ('RHand','LHand'):return 7
    if s in ('LFoot','RFoot'):return 13
    if s.startswith('Tail'):return 5
    if s in ('spine','Spine1'):return 8
    if s=='Spine2':return 9
    s=s.lower()
    if s=='head':return 1
    if s.endswith('_hand') or ('_index' in s and 'foot' not in s):return 7
    if 'eyelid' in s:return 2
    if 'jaw' in s or 'tongue' in s:return 3
    if s in ('left_ear_01','right_ear_01','left_ear','right_ear'):return 4
    if 'tail_' in s:return 5
    if s=='waist':return 6
    if s=='spine_01':return 8
    if s=='spine_02':return 9
    if s=='neck':return 10
    if s=='hips':return 11
    if '_ear_' in s:return 12
    if s.endswith('_foot'):return 13
    return 0
def rig(i):
    started=time.time()
    f=sources_by_id[i] if extra else root/('pm%04d_00.blend'%i)
    bpy.ops.wm.open_mainfile(filepath=str(f),load_ui=False,use_scripts=False)
    sc=bpy.context.scene
    arm=next(o for o in sc.objects if o.type=='ARMATURE')
    meshes=[o for o in sc.objects if o.type=='MESH' and not o.hide_render]
    if not arm.animation_data:arm.animation_data_create()
    arm.animation_data.use_nla=False
    arm.animation_data.action=None
    for b in arm.pose.bones: b.matrix_basis=Matrix.Identity(4)
    sc.frame_set(1)
    use=set()
    for obj in meshes:
        for g in obj.vertex_groups:
            b=arm.data.bones.get(g.name)
            while b is not None and b.name not in use:
                use.add(b.name); b=b.parent
    bones=[b for b in arm.data.bones if b.name in use]
    ids={b.name:j for j,b in enumerate(bones)}
    n=len(bones)
    assert 2<n<=96
    bind=io.BytesIO()
    for j,b in enumerate(bones):
        parent=ids[b.parent.name] if b.parent else -1
        assert parent<j
        store(bind,'ii12f',parent,get_tag(b.name),*mat3x4(b.matrix_local.inverted()))
    # Keep original PNG streams. In particular, layer masks in the eye shaders carry
    # independent RGB and alpha channels and must never be premultiplied by a decoder.
    matmap={}; mats=[]; sources=[]; digests={}
    def register_image(im):
        if not im or not im.packed_file:return -1
        d=im.packed_file.data; h=hashlib.sha256(d).digest()
        if h not in digests:
            digests[h]=len(sources);sources.append(d)
        return digests[h]
    def matindex(m):
        if m.name in matmap:return matmap[m.name]
        ns=m.node_tree.nodes
        refs=[-1]*4
        for node in ns:
            if node.type!='TEX_IMAGE' or not node.image:continue
            for j,tag in enumerate(['_alb.png','_ao.png','_lym.png','_msk.png']):
                if tag in node.image.name:refs[j]=register_image(node.image)
        if i==587:
            img=next(n.image for n in ns if n.type=='TEX_IMAGE' and n.image and '_col' in n.image.name)
            refs[0]=register_image(img)
        assert refs[0]>=0,(i,m.name)
        palette=[]
        for j in range(4):
            node=ns.get('Mix (Legacy)'+('.%03d'%j if j else ''))
            on=node and node.inputs[0].is_linked and not node.inputs[2].is_linked
            palette.extend(list(node.inputs[2].default_value[:3]) if on else [-1.0]*3)
        typ=1 if 'eye' in m.name.lower() else 2 if 'fire' in m.name else 0
        # Newer material rigs provide palette channels on a node group.
        # Only the albedo mask is used for a lit body. Emissive channels
        # are a second effect and may be white on an otherwise tinted mesh.
        if extra and typ==1:
            node=next((n for n in ns if n.type=='GROUP' and n.inputs.get('BaseColorLayer1')),None)
            if node:
                palette=[x for j in range(1,5) for x in node.inputs[f'BaseColorLayer{j}'].default_value[:3]]
        # Small pupils need the same contrast as the original six, even
        # at 32 px. Retain each iris hue and its authored catch light.
        if extra and typ==1:
            if i==722:palette[3:6]=[.025,.021,.024]
            if i==385:palette[:9]=[.012,.015,.021,.013,.025,.036,.052,.083,.12]
            if i==393:palette[:3]=[.022,.107,.277]
        if extra and typ!=1:refs[2]=-1
        if i==587 and m.name=='Mouth':typ=6
        item=struct.pack('<i4i12f',typ,*refs,*palette)
        if item not in mats:mats.append(item)
        matmap[m.name]=mats.index(item)
        return matmap[m.name]
    vert=io.BytesIO();tris=io.BytesIO()
    vcount=0;tcount=0
    for obj in meshes:
        mesh=obj.data
        mesh.calc_loop_triangles()
        uv=mesh.uv_layers.active.data
        rel=arm.matrix_world.inverted() @ obj.matrix_world
        rot=rel.to_3x3().inverted().transposed()
        remap={}; group=[ids.get(g.name,-1) for g in obj.vertex_groups]
        for triangle in mesh.loop_triangles:
            mat=matindex(mesh.materials[triangle.material_index])
            tri=[]
            for li in triangle.loops:
                vi=mesh.loops[li].vertex_index
                coords=tuple(uv[li].uv)
                # Gen 5 uses a mirrored half-face UV node. Bake that
                # transform, keeping the other atlas cells for expressions.
                if i==587:
                    kind=mesh.materials[triangle.material_index].name
                    u,v=coords
                    if 'Eye' in kind:coords=(min(u,.5-u)*2,v)
                    elif kind=='Mouth':coords=(abs(u-.25)*1.9+.004,v)
                normal=mesh.corner_normals[li].vector
                key=(vi,coords,tuple(round(d,4)for d in normal))
                if key not in remap:
                    v=mesh.vertices[vi]
                    indices=sorted([(g.weight,group[g.group])for g in v.groups if group[g.group]>=0 and g.weight>0], reverse=True)[:4]
                    total=sum(t[0]for t in indices)
                    assert total>1e-7
                    indices+=[(0,0)]*(4-len(indices))
                    store(vert,'8f4B4f',*(rel@v.co),*(rot@normal).normalized(),coords[0],1-coords[1],
                          *(idx for _,idx in indices),*(w/total for w,_ in indices))
                    remap[key]=vcount;vcount+=1
                tri.append(remap[key])
            flag=1 if 'tuta' in obj.name else 0
            store(tris,'HHHBB',*tri,mat,flag)
            tcount+=1
    assert vcount<65535
    actions={int(a.name[13:18])-(20000 if i==151 else 0):a for a in bpy.data.actions if len(a.name)>18 and a.name[13:18].isdigit()}
    if extra:
        standard={0,10,30,100,150,151,155,280,281,282,320,400,410,450,461,511,550,560}
        clips.update({510:22,520:46,521:31,522:33,300:38,20000:46,20030:52,20100:24,20550:42,10030:50,10100:36})
        standard.update({520,521,522})
        if i==385: actions={k-20000:v for k,v in actions.items() if k>=20000}
        if i==393: standard.update({10030,10100})
        if i==722: standard.update({20000,20030,20100})
        if i==587:
            mapping={0:'kw01_wait01',10:'kw33_moveA01',30:'fi20_walk01',100:'fi21_run01',
                150:'kw32_happyA01',151:'kw32_happyB01',155:'ba01_land01',280:'kw21_sleepA01',
                281:'kw21_sleepB01',282:'kw20_drowseC01',320:'kw35_playA01',400:'ba20_buturi01',
                410:'kw60_touch01',450:'ba21_tokusyu01',461:'kw50_eatB01',511:'kw20_drowseB01',
                520:'ba41_down01',550:'kw32_happyB01',560:'kw36_mad01',20000:'ba10_waitA01'}
            actions={code:next(a for a in bpy.data.actions if a.name.endswith(name)) for code,name in mapping.items()}
            standard=set(actions)
        active={k:clips[k] for k in sorted(standard)}
        assert not set(active)-set(actions),(i,set(active)-set(actions))
    elif i==129:
        active={k+10000:clips[k] for k in (0,10,30,100,280,281,282,410,450,550,560)}
        active[511]=clips[511]
        active[0]=clips[0]
    else:
        codes={0,10,30,100,150,151,155,280,281,282,511,550,560}|gestures[i]
        active={k:clips[k] for k in sorted(codes)}
    tracks={}
    report={}
    for code,interval in active.items():
        a=actions.get(code)
        if not a:continue
        arm.animation_data.action=None
        for b in arm.pose.bones:b.matrix_basis=Matrix.Identity(4)
        arm.animation_data.action=a
        if a.slots:arm.animation_data.action_slot=a.slots[0]
        lo,hi=a.frame_range
        # In this collection a loop ends with a one-frame hold after
        # returning to the initial pose. Keep the seam, omit the hold.
        cyclic = '_loop.' in a.name and hi-lo>2
        if extra and (code%10000 in (0,30,100,281)):interval=102
        if cyclic:
            hi-=1
            if code%10000 in (30,100):
                interval=100
            elif code%10000 in (0,281):
                interval=56
        steps=max(1,min(int(hi-lo),interval))
        anim=[]; path=[]; eyes=[]
        for stamp in np.linspace(lo,hi,steps+1):
            sc.frame_set(int(stamp),subframe=float(stamp-int(stamp)))
            active_arm=arm.evaluated_get(bpy.context.evaluated_depsgraph_get())
            mm=active_arm.matrix_world
            poses=active_arm.pose.bones
            p=poses.get('origin',poses.get('Origin',poses.get('waist')))
            path.append(list((mm@p.matrix).translation))
            data=[]
            for b in bones:
                a0=poses[b.name]
                m=(a0.parent.matrix.inverted_safe() if a0.parent else mm)@a0.matrix
                t,r,s=m.decompose()
                data.append([*t,r.x,r.y,r.z,r.w,*s])
            anim.append(data)
        arr=np.array(anim,dtype='<f4')
        if code%10000 in (30,100):
            # Remove travel at the sampled origin. Foot contacts, root
            # height and lateral articulation stay in the original rig.
            travel=np.array(path)-np.array(path[0])
            travel[:,2]=0
            delta=travel[-1]
            if delta@delta>1e-8:
                arr[:,0,:3]-=np.outer(travel@delta/(delta@delta),delta)
            # The supplied files have a separate origin child, with the
            # opposite translation in its rotated parent. Collapse the pair
            # to keep local channels periodic even when two clips blend.
            if ids.get('origin',ids.get('Origin'))==1 and bones[1].parent==bones[0]:
                for j in range(len(arr)):
                    q=arr[j,0,3:7]
                    v=mathutils.Quaternion((q[3],*q[:3])).inverted()@Vector(arr[j,0,:3]-arr[0,0,:3])
                    arr[j,1,:3]+=np.array(v)/arr[j,0,7:10]
                    arr[j,0,:3]=arr[0,0,:3]
        # A gliding Emolga carries 23 cm of vertical travel in the source.
        # Keep the relative motion here; the live run/landing envelopes add altitude.
        if i==587 and code in (100,20000,400,450,520):
            arr[:,0,2]-=.233
        # Remove tiny drift in mocap loop endpoints without a final snap.
        if extra and code%10000 in (0,30,100,281,461):
            if i==587 and code==461: pass
            else:
                signs=(arr[0,:,3:7]*arr[-1,:,3:7]).sum(1)<0
                close=arr[0].copy()
                close[signs,3:7]*=-1
                delta=close-arr[-1]
                for j,u in enumerate(np.linspace(0,1,len(arr))):
                    arr[j]+=delta*(u*u*(3-2*u))
                    q=arr[j,:,3:7]
                    q/=np.maximum(1e-8,np.linalg.norm(q,axis=1))[:,None]
        assert np.isfinite(arr).all()
        # Opposite quaternion signs represent the same rotation.
        for u in range(1,len(arr)):
            opposite=(arr[u,:,3:7]*arr[u-1,:,3:7]).sum(1)<0
            arr[u,opposite,3:7]*=-1
        if cyclic:
            er=max(float(np.max(np.abs(arr[-1,:,:3]-arr[0,:,:3]))),
                   float(np.max(1.0-np.abs((arr[-1,:,3:7]*arr[0,:,3:7]).sum(1)))))
            if er>.0002: print('Seam',i,code,er,flush=True)
            if code%10000 in (30,100,0): assert er<.001,(i,code,er)
        # Static joints have a single sample. Animated joints stay in local space
        # so the viewer can crossfade poses before applying forward kinematics.
        track=io.BytesIO()
        dyn=np.max(np.abs(arr-arr[:1]),axis=(0,2))>1e-5
        store(track,'IIIf',code,steps+1,int(dyn.sum()),float((hi-lo)/(30 if i==587 else 60)))
        track.write(dyn.astype('u1').tobytes())
        track.write(arr[0].tobytes())
        track.write(arr[1:,dyn,:].tobytes())
        tracks[code]=track.getvalue()
        report[code]=[a.name,steps+1,int(dyn.sum()),np.round(np.array(path)[-1]-path[0],3).tolist()]
    dest=out/('%03d.pet'%i)
    with dest.open('wb') as pack:
        pack.write(b'PETRIG04')
        store(pack,'7I',i,n,vcount,tcount,len(mats),len(sources),len(tracks))
        pack.write(bind.getvalue());pack.write(vert.getvalue());pack.write(tris.getvalue())
        for mat in mats:pack.write(mat)
        for src in sources:store(pack,'I',len(src));pack.write(src)
        for track in tracks.values():pack.write(track)
    print('OK %03d: %d bones / %d vertices / %d triangles / %d surfaces / %d clips / %.2f MB / %.1fs'%(i,n,vcount,tcount,len(mats),len(tracks),dest.stat().st_size/1e6,time.time()-started),flush=True)
    if extra or Path('checks').is_dir():
        ((out if extra else Path('checks'))/('rig%03d.json'%i)).write_text(json.dumps(dict(animations=report,surfaces=matmap,bones=list(ids)),indent=1))
for k in roster:
    if extra and len(args)>3 and str(k) not in args[3:]:continue
    rig(k)
