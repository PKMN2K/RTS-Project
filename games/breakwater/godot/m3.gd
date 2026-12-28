extends RefCounted
## MD34 is a section directory. Read typed, bounded slices rather than casting file memory.
const TextureReader=preload("res://dds.gd")
const Visual=preload("res://model_actor.gd")
const Surface=preload("res://hull.gdshader")
const TINT=[Color.WHITE,Color("0088e4"),Color("e63928")]
const AXES=Basis(Vector3.FORWARD,Vector3.LEFT,Vector3.UP)
const BUDGET=64*1024*1024
const MAX_VERTICES=120000
const SCHEMA={
    "MODL":{20:748,21:760,23:784,25:808,26:820,28:844,29:856,30:868},
    "DIV_":{2:52},"REGN":{2:28,3:36,4:40,5:48},"BAT_":{1:14},"MATM":{0:8},
    "MAT_":{15:268,16:280,17:280,18:280,19:340,20:352},
    "LAYR":{20:356,21:356,22:356,24:436,25:468,26:464},
    "BONE":{1:160},"IREF":{0:64},"SEQS":{1:96,2:92},"STG_":{0:24},"STC_":{4:204},
    "SD3V":{0:32},"SD4Q":{0:32},"QUAT":{0:16},"VEC3":{0:12},
    "U16_":{0:2},"U32_":{0:4},"I32_":{0:4},"U8__":{0:1},"CHAR":{0:1}
}
const BIND_AT={20:564,21:576,23:576,25:600,26:612,28:636,29:648,30:660}
# Map-only presentation settings. Keep authored clips and raw DDS bytes untouched.
const ROLES=["Stand","Walk","Attack","Attack Walk","Z","X","C"]
const FINISHES=["Original","Arctic","Copper","Jade","Violet","Graphite"]
const COLORS=["ffffff","84dcff","ffac71","70f4b2","d596ff","94a4b3"]
var routes={}
var paint=0
var error=""
var path=""
var mesh=ArrayMesh.new()
var skin=Skin.new()
var joints=[]
var clips=AnimationLibrary.new()
var images={}
var triangles=0
var texture_bytes=0
var _data:PackedByteArray
var _dir=""
var _table=0
var _sections=0
var _materials={}
var _palette={}
var _files={}
var _channels={}
var _keys=0
var _stc_visits=0
var _vertex_total=0
# A map stores just the chosen model and the material files it actually uses.
const PACK_LIMIT=32*1024*1024
var pack={}
var pack_bytes=0
var _embedded=false
var _collect=false

func fail(why):
    if not error: error=why
    return false

func read_file(filename,collect=false):
    path=filename
    var file=FileAccess.open(filename,FileAccess.READ)
    if not file: return fail("Cannot open "+filename.get_file())
    if file.get_length()>32*1024*1024: return fail("Model exceeds 32 MiB")
    var data=file.get_buffer(file.get_length())
    _collect=collect
    if collect:
        path=filename.get_file()
        pack={"mesh":data}
        pack_bytes=data.size()
    var ok=parse(data,filename.get_base_dir())
    _data=PackedByteArray()
    return ok

# Embedded materials never consult the filesystem, even when a referenced texture is missing.
func read_bundle(label,files,setup={}):
    path=label
    _embedded=true
    pack=files
    for bytes in files.values(): pack_bytes+=bytes.size()
    if not files.has("mesh") or pack_bytes>PACK_LIMIT: return fail("Invalid model bundle")
    for key in files:
        if key!="mesh": _files[key]=key
    var ok=parse(files.mesh,"")
    _data=PackedByteArray()
    if not ok: return false
    if images.size()+1!=files.size(): return fail("Unused model files")
    if not setup is Dictionary or not setup.get("routes",{}) is Dictionary:
        return fail("Expected model settings and action bindings")
    var finish=setup.get("paint",0)
    if typeof(finish) not in [TYPE_INT,TYPE_FLOAT] or not is_finite(finish) or finish<0 or finish>=COLORS.size() or int(finish)!=finish:
        return fail("Unknown model finish")
    for key in setup.get("routes",{}):
        var name=setup.routes[key]
        if key not in ROLES or not name is String or not name or not clips.has_animation(name):
            return fail("Unknown action or clip on "+label)
        routes[key]=name
    paint=int(finish)
    return true

func u(p): return _data.decode_u32(p)
func h(p): return _data.decode_u16(p)
func f(p): return _data.decode_float(p)
func vec(p): return Vector3(f(p),f(p+4),f(p+8))
func rot(p):
    var q=Quaternion(f(p),f(p+4),f(p+8),f(p+12))
    if not q.is_finite() or q.length_squared()<.000001:
        fail("Invalid bone rotation")
        return Quaternion.IDENTITY
    return (AXES*Basis(q.normalized())*AXES.transposed()).get_rotation_quaternion()

# Return offset, count, element stride and section version. References hold directory indices.
func block(p,tag,required=false):
    if error: return Vector4i.ZERO
    var count=u(p)
    var slot=u(p+4)
    if not count:
        if required: fail("Missing "+tag+" section")
        return Vector4i.ZERO
    if slot>=_sections:
        fail("Bad "+tag+" reference")
        return Vector4i.ZERO
    var entry=_table+16*slot
    var data_at=u(entry+4)
    var version=u(entry+12)
    var stride=SCHEMA[tag].get(version,0)
    var actual=_data.slice(entry,entry+4).get_string_from_ascii().reverse()
    if actual!=tag or not stride:
        fail("Expected %s, got %s v%d"%[tag,actual,version])
        return Vector4i.ZERO
    if data_at<24 or count>u(entry+8) or data_at+count*stride>_table:
        fail("Truncated "+tag+" section")
        return Vector4i.ZERO
    return Vector4i(data_at,count,stride,version)

func string_at(p):
    var b=block(p,"CHAR")
    if b.y>1024:
        fail("Name too long")
        return ""
    return _data.slice(b.x,b.x+b.y).get_string_from_utf8().strip_edges() if b.y else ""

func parse(data:PackedByteArray,folder):
    _data=data
    _dir=folder
    if data.size()<40 or data.slice(0,4).get_string_from_ascii()!="43DM":
        return fail("Choose an MD34 .m3 file")
    _table=u(4)
    _sections=u(8)
    if _sections>65536 or _table<24 or _table+16*_sections>data.size(): return fail("Invalid MD34 directory")
    var root=block(12,"MODL",true)
    if error: return false
    if not _embedded:
        if not DirAccess.dir_exists_absolute(folder): return fail("Texture folder not found")
        for entry in DirAccess.get_files_at(folder):
            if entry.get_extension().to_lower()=="dds": _files[entry.to_lower()]=entry
    if not read_bones(root) or not read_clips(root.x) or not read_geometry(root): return false
    return not error

func read_bones(root):
    var bones=block(root.x+80,"BONE")
    var binds=block(root.x+BIND_AT[root.w],"IREF")
    if bones.y>256 or binds.y!=bones.y: return fail("Expected one inverse bind per bone, up to 256 bones")
    for i in bones.y:
        var p=bones.x+i*bones.z
        var parent=_data.decode_s16(p+20)
        if parent>=i or parent< -1: return fail("Unsupported bone order")
        var bind=binds.x+i*64
        var basis=AXES*Basis(vec(bind),vec(bind+16),vec(bind+32))*AXES.transposed()
        var inverse=Transform3D(basis,AXES*vec(bind+48))
        if not inverse.is_finite() or absf(basis.determinant())<.0000001: return fail("Invalid inverse bind")
        skin.add_bind(i,inverse)
        var s=vec(p+112)
        var origin=AXES*vec(p+32)
        if not origin.is_finite() or not s.is_finite(): return fail("Bad skeleton pose")
        var bone="b%d"%i
        joints.append([bone,parent,origin,rot(p+68),Vector3(s.y,s.z,s.x)])
        for pair in [[28,Animation.TYPE_POSITION_3D],[64,Animation.TYPE_ROTATION_3D],[108,Animation.TYPE_SCALE_3D]]:
            var key=u(p+pair[0])
            if key and key!=0xffffffff: _channels[key]=[NodePath("Rig:"+bone),pair[1]]
    return not error

func read_clips(root):
    var seq=block(root+16,"SEQS")
    var lists=block(root+28,"STC_")
    var groups=block(root+40,"STG_")
    if seq.y>256 or (seq.y and groups.y!=seq.y): return fail("Invalid sequence groups")
    for i in seq.y:
        var p=seq.x+seq.z*i
        var start=u(p+20)
        var duration=u(p+24)-start
        var label=string_at(p+8)
        for mark in ["/",":",",","[","]","\\"]: label=label.replace(mark,"_")
        if duration<=0 or duration>3600000 or not label: return fail("Invalid sequence name or time")
        if clips.has_animation(label): label+=" "+str(i)
        var anim=Animation.new()
        anim.length=duration*.001
        if not u(p+32)&1: anim.loop_mode=Animation.LOOP_LINEAR
        var refs=block(groups.x+i*groups.z+12,"U32_")
        if refs.y>256: return fail("Too many sequence collections")
        var seen={}
        for j in refs.y:
            var idx=u(refs.x+j*4)
            if idx>=lists.y: return fail("Bad animation collection index")
            var stc=lists.x+lists.z*idx
            var ids=block(stc+20,"U32_")
            var links=block(stc+32,"U32_")
            _stc_visits+=ids.y
            if ids.y!=links.y or _stc_visits>120000: return fail("Invalid animation table")
            for k in ids.y:
                var channel=u(ids.x+4*k)
                if not _channels.has(channel) or seen.has(channel): continue
                var ref=u(links.x+4*k)
                var type=ref>>16
                if type not in [2,3]: continue
                if not read_track(anim,stc,ref&65535,type==3,_channels[channel],start): return false
                seen[channel]=true
        clips.add_animation(label,anim)
    return not error

func read_track(anim,stc,index,is_rotation,channel,start):
    if is_rotation!=(channel[1]==Animation.TYPE_ROTATION_3D): return fail("Wrong animation channel type")
    var tracks=block(stc+(84 if is_rotation else 72),"SD4Q" if is_rotation else "SD3V",true)
    if index>=tracks.y: return fail("Missing animation track")
    var p=tracks.x+index*tracks.z
    var times=block(p,"I32_",true)
    var keys=block(p+20,"QUAT" if is_rotation else "VEC3",true)
    _keys+=times.y
    if not times.y or keys.y!=times.y or _keys>200000: return fail("Invalid keyframe data")
    var id=anim.add_track(channel[1])
    anim.track_set_path(id,channel[0])
    var before=-1
    for j in times.y:
        var t=_data.decode_s32(times.x+4*j)
        if t<before: return fail("Key times out of order")
        before=t
        var pos=keys.x+keys.z*j
        var time=maxi(0,t-start)*.001
        if is_rotation: anim.rotation_track_insert_key(id,time,rot(pos))
        else:
            var value=vec(pos)
            if not value.is_finite(): return fail("Invalid animation vector")
            if channel[1]==Animation.TYPE_POSITION_3D: anim.position_track_insert_key(id,time,AXES*value)
            else: anim.scale_track_insert_key(id,time,Vector3(value.y,value.z,value.x))
    return not error

func map_at(p,required=false):
    var layer=block(p,"LAYR",required)
    if not layer.y: return null
    var filename=string_at(layer.x+4).replace("\\","/").get_file().to_lower()
    if not filename and not required: return null
    if not _files.has(filename):
        fail("Place "+(filename if filename else "a diffuse DDS")+" beside the model")
        return null
    if not images.has(filename):
        var decoder=TextureReader.new()
        var image
        if _embedded:
            image=decoder.decode(pack[filename])
        elif _collect:
            var file=FileAccess.open(_dir.path_join(_files[filename]),FileAccess.READ)
            if not file or file.get_length()+pack_bytes>PACK_LIMIT:
                fail("Check DDS files and the 32 MiB map asset limit")
                return null
            pack[filename]=file.get_buffer(file.get_length())
            pack_bytes+=pack[filename].size()
            image=decoder.decode(pack[filename])
        else: image=decoder.read_file(_dir.path_join(_files[filename]))
        texture_bytes+=decoder.bytes
        if not image or texture_bytes>BUDGET:
            fail(filename+" · "+(decoder.error if decoder.error else "Texture budget exceeds 64 MiB"))
            return null
        images[filename]=ImageTexture.create_from_image(image)
    return images[filename]

func material(index,refs,mats,tinted):
    if _materials.has(index): return _materials[index]
    if index>=refs.y:
        fail("Invalid material reference")
        return null
    var ref=refs.x+8*index
    if u(ref)!=1 or u(ref+4)>=mats.y:
        fail("Choose a standard M3 material")
        return null
    var p=mats.x+u(ref+4)*mats.z
    var offset=12 if mats.w==20 else 0
    var gloss=0 if mats.w==15 else 12
    var mat=ShaderMaterial.new()
    mat.shader=Surface
    mat.set_shader_parameter("tinted",tinted)
    mat.set_shader_parameter("team_mask",u(p+20)==0)
    var diffuse=map_at(p+52+offset,true)
    if not diffuse: return null
    mat.set_shader_parameter("diffuse",diffuse)
    for spec in [["specular_map",76,"has_specular"],["emissive",88+gloss,"has_emission"],["normal_map",160+gloss,"has_normal"]]:
        var tex=map_at(p+spec[1]+offset)
        if error: return null
        if tex:
            mat.set_shader_parameter(spec[0],tex)
            mat.set_shader_parameter(spec[2],true)
            if spec[0]=="normal_map": mat.set_shader_parameter("normal_bc5",tex.get_format()==Image.FORMAT_RGTC_RG)
    _materials[index]=mat
    return mat

func read_geometry(root):
    var p=root.x
    var flags=u(p+96)
    var tinted=bool(flags&0x200)
    var sets=4 if flags&0x100000 else 3 if flags&0x80000 else 2 if flags&0x40000 else 1
    if flags&0x40000000: sets+=1
    var stride=28+4*sets+(4 if tinted else 0)
    var raw=block(p+100,"U8__",true)
    var div=block(p+112,"DIV_",true)
    var lookup=block(p+124,"U16_")
    var mat_at=p+(288 if root.w==20 else 300)
    var refs=block(mat_at,"MATM",true)
    var mats=block(mat_at+12,"MAT_",true)
    if error: return false
    if raw.y%stride or sets>4: return fail("Unsupported M3 vertex format")
    var faces=block(div.x,"U16_",true)
    var regions=block(div.x+12,"REGN",true)
    var batches=block(div.x+24,"BAT_",true)
    if error or batches.y>128: return fail("Too many surfaces")
    for i in batches.y:
        var batch=batches.x+batches.z*i
        var index=h(batch+4)
        if index>=regions.y: return fail("Unknown region")
        var mat=material(h(batch+10),refs,mats,tinted)
        if not mat: return false
        if not add_region(regions.x+index*regions.z,regions.w,raw,faces,lookup,stride,tinted,mat): return false
    if mesh.get_aabb().size.length()<.00001 or mesh.get_aabb().size.length()>100000: return fail("Model bounds out of range")
    return triangles>0

func add_region(p,version,raw,faces,lookup,stride,tinted,mat):
    var first=h(p+4) if version==2 else u(p+8)
    var count=h(p+6) if version==2 else u(p+12)
    var idx=p+(8 if version==2 else 16)
    var begin=u(idx)
    var total=u(idx+4)
    var base=h(idx+10)
    var bones=h(idx+12)
    var scale=f(p+40)/16. if version==5 else 1.
    var offset=f(p+44) if version==5 else 0.
    _vertex_total+=count
    if not count or not total or total%3 or (first+count)*stride>raw.y or begin+total>faces.y or base+bones>lookup.y:
        return fail("Invalid region bounds")
    if _vertex_total>MAX_VERTICES or triangles+total/3>240000: return fail("Model exceeds the geometry budget")
    if not is_finite(scale) or not is_finite(offset): return fail("Invalid UV transform")
    var pos=PackedVector3Array()
    var normals=PackedVector3Array()
    var tangents=PackedFloat32Array()
    var colors=PackedColorArray()
    var uv=PackedVector2Array()
    var indices=PackedInt32Array()
    var weights=PackedFloat32Array()
    var ids=PackedInt32Array()
    for i in count:
        var v=raw.x+(first+i)*stride
        var pt=AXES*vec(v)
        if not pt.is_finite() or pt.length()>100000: return fail("Bad vertex position")
        pos.append(pt)
        normals.append(direction(v+20))
        var tangent=direction(v+stride-4)
        tangents.append(tangent.x)
        tangents.append(tangent.y)
        tangents.append(tangent.z)
        tangents.append(1. if _data[v+23]>127 else -1.)
        var xy=v+(28 if tinted else 24)
        uv.append(Vector2(_data.decode_s16(xy),_data.decode_s16(xy+2))*(scale/2048.)+Vector2.ONE*offset)
        if tinted: colors.append(Color8(_data[v+26],_data[v+25],_data[v+24],_data[v+27]))
        if bones:
            var sum_w=0
            for j in 4: sum_w+=_data[v+12+j]
            for j in 4:
                var weight=_data[v+12+j]
                var local=_data[v+16+j] if weight else 0
                if local>=bones: return fail("Invalid local bone index")
                var bone=h(lookup.x+2*(base+local))
                if bone>=joints.size(): return fail("Invalid bone lookup")
                ids.append(bone)
                weights.append(float(weight)/sum_w if sum_w else float(j==0))
    for i in range(0,total,3):
        var entry=faces.x+(begin+i)*2
        for j in [0,2,1]:
            var value=h(entry+2*j)
            if value>=count: return fail("Triangle outside its region")
            indices.append(value)
    var arrays=[]
    arrays.resize(Mesh.ARRAY_MAX)
    arrays[Mesh.ARRAY_VERTEX]=pos
    arrays[Mesh.ARRAY_NORMAL]=normals
    arrays[Mesh.ARRAY_TANGENT]=tangents
    arrays[Mesh.ARRAY_TEX_UV]=uv
    arrays[Mesh.ARRAY_INDEX]=indices
    if tinted: arrays[Mesh.ARRAY_COLOR]=colors
    if bones:
        arrays[Mesh.ARRAY_BONES]=ids
        arrays[Mesh.ARRAY_WEIGHTS]=weights
    mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays)
    mesh.surface_set_material(mesh.get_surface_count()-1,mat)
    triangles+=total/3
    return true

func direction(p):
    return AXES*(Vector3(_data[p],_data[p+1],_data[p+2])/127.5-Vector3.ONE).normalized()

func instantiate(team):
    if not _palette.has(team):
        var materials=[]
        for i in mesh.get_surface_count():
            var mat=mesh.surface_get_material(i).duplicate()
            mat.set_shader_parameter("team",TINT[team])
            mat.set_shader_parameter("finish",Color(COLORS[paint]))
            materials.append(mat)
        _palette[team]=materials
    var actor=Visual.new()
    actor.configure(self,_palette[team])
    return actor
