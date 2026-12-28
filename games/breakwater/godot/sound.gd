extends Node
## Original synthesized interface, engine and impact cues, created once at launch.
var clips={}
var notes={"power":[392,587,784,988],"select":[630],"order":[391,587],"spawn":[440,554,659],"error":[180,124],
    "win":[293,370,440,587,740,880],"lose":[330,264,220,164],"relay":[554,659,880]}
var mute=false
var last_shot=-1
var rng=RandomNumberGenerator.new()

func _ready():
    rng.seed=232
    for key in ["power","select","order","spawn","fire","burst","win","lose","error","relay"]:
        var clip=AudioStreamWAV.new()
        clip.mix_rate=22050
        clip.format=AudioStreamWAV.FORMAT_16_BITS
        var frames={"power":.35,"select":.08,"order":.16,"spawn":.33,"fire":.23,"burst":.55,"win":1.48,"lose":1.4,"error":.16,"relay":.61}[key]
        var n=int(clip.mix_rate*frames)
        var pcm=PackedByteArray()
        pcm.resize(n*2)
        var noise=0.0
        var phase=0.0
        for i in n:
            var t=i/float(clip.mix_rate)
            var p=i/float(n)
            var v=0.
            noise=lerp(noise,rng.randf_range(-1,1),.26)
            if key in ["burst","fire"]:
                var k=1.0 if key=="burst" else 1.76
                phase+=TAU*k*(38+115*exp(-38*t))/clip.mix_rate
                v=(1.32*noise+.41*sin(phase))*exp(-p*4.2)
            else:
                var tones=notes[key]
                var note=p*tones.size()
                phase+=TAU*tones[int(note)]/clip.mix_rate
                v=(sin(phase)+.21*sin(phase*2))*.31*exp(-2.3*fmod(note,1.0))
            v*=clampf(minf(p,1-p)*42,0,1)
            pcm.encode_s16(i*2,clampi(int(v*25000),-32767,32767))
        clip.data=pcm
        clips[key]=clip

func play(key):
    if mute or get_child_count()>14: return
    if key=="fire":
        if Time.get_ticks_msec()-last_shot<64: return
        last_shot=Time.get_ticks_msec()
    var player=AudioStreamPlayer.new()
    player.stream=clips[key]
    player.volume_db=-7.5 if key in ["fire","burst"] else -5.0
    player.pitch_scale=rng.randf_range(.84,1.09) if key in ["fire","burst"] else 1.0
    add_child(player)
    player.finished.connect(player.queue_free)
    player.play()
