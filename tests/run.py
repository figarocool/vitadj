#!/usr/bin/env python3
import os, pathlib, subprocess, tempfile, wave, math, struct
root=pathlib.Path(__file__).resolve().parents[1]
def run(args,**kw): return subprocess.run(args,check=True,**kw)
with tempfile.TemporaryDirectory(prefix='vitadj-test-') as tmp:
    d=pathlib.Path(tmp)
    # Eight seconds of percussive pulses at 120 BPM, not a static tone.
    with wave.open(str(d/'beat.wav'),'wb') as w:
        w.setparams((2,2,44100,0,'NONE','not compressed'))
        buf=bytearray()
        for i in range(44100*8):
            t=i/44100; env=math.exp(-(t%0.5)*35)
            value=int(20000*env*math.sin(2*math.pi*220*t))
            buf+=struct.pack('<hh',value,value)
        w.writeframes(buf)
    run(['ffmpeg','-v','error','-i',str(d/'beat.wav'),'-c:a','libmp3lame',str(d/'beat.mp3')])
    run(['ffmpeg','-v','error','-f','lavfi','-i','sine=frequency=330:duration=2:sample_rate=22050','-ac','1','-c:a','libmp3lame',str(d/'mono.mp3')])
    run(['ffmpeg','-v','error','-f','lavfi','-i','color=c=red:s=32x32','-frames:v','1','-q:v','3','-y',str(d/'cover.jpg')])
    def syncsafe(n): return bytes(((n>>21)&127,(n>>14)&127,(n>>7)&127,n&127))
    picture=b'\x00image/jpeg\x00\x03\x00'+(d/'cover.jpg').read_bytes()
    frame=b'APIC'+struct.pack('>I',len(picture))+b'\x00\x00'+picture
    tag=b'ID3\x03\x00\x00'+syncsafe(len(frame))+frame
    (d/'art.mp3').write_bytes(tag+(d/'beat.mp3').read_bytes())
    (d/'invalid.mp3').write_text('This is not an MP3')
    flags=subprocess.check_output(['pkg-config','--cflags','--libs','sdl2','libmpg123'],text=True).split()
    run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-Isrc','tests/audio_test.c','src/audio.c','src/record.c','-o',str(d/'audio-test'),*flags,'-lm'],cwd=root)
    env={**os.environ,'SDL_AUDIODRIVER':'dummy','ASAN_OPTIONS':'detect_leaks=0'}
    run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Isrc','tests/geometry_test.c','src/tonearm.c','src/platter.c','-lm','-o',str(d/'geometry-test')],cwd=root)
    run([str(d/'geometry-test')],cwd=root)
    ui_flags=subprocess.check_output(['pkg-config','--cflags','--libs','sdl2','SDL2_ttf','libmpg123','libjpeg','libpng'],text=True).split()
    run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-Isrc','tests/input_test.c','src/audio.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'input-test'),*ui_flags,'-lm'],cwd=root)
    run([str(d/'input-test'),str(d/'beat.mp3'),str(d/'mono.mp3'),str(d/'art.mp3')],cwd=root,env={**env,'SDL_VIDEODRIVER':'dummy'})
    run([str(d/'audio-test'),str(d/'beat.mp3'),str(d/'mono.mp3'),str(d/'invalid.mp3'),str(d/'art.mp3')],cwd=root,env=env)
    # Brani per la serata DJ: cassa e basso sul tempo, charleston in levare, rullante ogni due battute.
    music=d/'music'; music.mkdir(); jobs=[]
    for n,(bpm,ms) in enumerate([(124,310),(126,120),(128,200),(138,400),(90,250),(95,100)]):
        b=60/bpm; u=f'mod(t-{ms/1000}+{b},{b})'; h=f'mod(t-{ms/1000}+{b*1.5},{b})'; r=f'mod(t-{ms/1000}+{b*3},{b*2})'
        expr=f'0.6*sin(2*PI*52*{u})*exp(-12*{u})+0.15*sin(2*PI*82*{u})*exp(-6*{u})+0.12*(random(0)*2-1)*exp(-60*{h})+0.15*(random(1)*2-1)*exp(-20*{r})'
        jobs.append(subprocess.Popen(['ffmpeg','-v','error','-f','lavfi','-i',f"aevalsrc='{expr}':d=45:s=44100",'-ac','2','-c:a','libmp3lame',str(music/f'{n}_{bpm}_{ms}.mp3')]))
    assert not any([j.wait() for j in jobs])
    run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-Isrc','tests/dj_test.c','src/audio.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'dj-test'),*ui_flags,'-lm'],cwd=root)
    run([str(d/'dj-test'),str(music)],cwd=d,env={**env,'SDL_VIDEODRIVER':'dummy'})
    run(['cc','-D__PSP__','-std=gnu99','-Wall','-Wextra','-Isrc','tests/stream_test.c','src/audio.c','src/record.c','-o',str(d/'stream-test'),*flags,'-lm'],cwd=root)
    run([str(d/'stream-test'),str(d/'beat.mp3')],cwd=root,env=env)
    run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Isrc','tests/picker_test.c','src/desktop.c','-o',str(d/'picker-test')],cwd=root)
    zenity=d/'zenity'
    for exitcode,expected in [(0,0),(1,2),(5,3)]:
        zenity.write_text('#!/usr/bin/env python3\nimport sys\nprint("/tmp/Il mio brano – l\\\'estate.mp3")\nsys.exit('+str(exitcode)+')\n');zenity.chmod(0o755)
        result=subprocess.run([str(d/'picker-test')],env={**os.environ,'PATH':str(d)+':'+os.environ['PATH']},text=True,capture_output=True)
        assert result.returncode==expected,(result.returncode,result.stderr)
        if expected==0:assert result.stdout.strip()=="/tmp/Il mio brano – l'estate.mp3"
    print('Picker tests passed: Unicode/spaces/apostrophes, cancel, error')
