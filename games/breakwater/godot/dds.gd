extends RefCounted
## Standalone textures. Read the top mip directly into GPU-compatible blocks.
const LIMIT=4096
const FILE_LIMIT=48*1024*1024
const FOURCC={
    "DXT1": Image.FORMAT_DXT1, "DXT3": Image.FORMAT_DXT3, "DXT5": Image.FORMAT_DXT5,
    "ATI2": Image.FORMAT_RGTC_RG, "BC5U": Image.FORMAT_RGTC_RG
}
var error=""
var bytes=0

func fail(message):
    error=message
    return null

func read_file(path):
    var file=FileAccess.open(path,FileAccess.READ)
    if not file: return fail("Missing DDS file")
    if file.get_length()>FILE_LIMIT: return fail("DDS exceeds 48 MiB")
    return decode(file.get_buffer(file.get_length()))

func decode(data:PackedByteArray):
    if data.size()<128 or data.slice(0,4).get_string_from_ascii()!="DDS " or data.decode_u32(4)!=124 or data.decode_u32(76)!=32:
        return fail("Invalid DDS header")
    var h=data.decode_u32(12)
    var w=data.decode_u32(16)
    if w<1 or h<1 or w>LIMIT or h>LIMIT or data.decode_u32(112)!=0:
        return fail("Expected a 2D texture up to 4096 × 4096")
    var code=data.slice(84,88).get_string_from_ascii()
    if data.decode_u32(80)&4:
        if not FOURCC.has(code): return fail("Unsupported DDS compression "+code)
        var fmt=FOURCC[code]
        bytes=ceili(w/4.)*ceili(h/4.)*(8 if fmt==Image.FORMAT_DXT1 else 16)
        if data.size()<128+bytes: return fail("Incomplete DDS blocks")
        return Image.create_from_data(w,h,false,fmt,data.slice(128,128+bytes))
    var r=data.decode_u32(92)
    var g=data.decode_u32(96)
    var b=data.decode_u32(100)
    var a=data.decode_u32(104)
    if data.decode_u32(88)!=32 or g!=0xff00 or r not in [255,0xff0000] or b!=0xff00ff-r or a not in [0,0xff000000]:
        return fail("Expected RGBA8 or BGRA8 pixels")
    bytes=w*h*4
    if data.size()<128+bytes: return fail("Incomplete DDS pixels")
    var rgba=data.slice(128,128+bytes)
    if r!=255:
        for j in range(0,bytes,4):
            var red=rgba[j+2]
            rgba[j+2]=rgba[j]
            rgba[j]=red
    if a==0:
        for j in range(3,bytes,4): rgba[j]=255
    return Image.create_from_data(w,h,false,Image.FORMAT_RGBA8,rgba)
