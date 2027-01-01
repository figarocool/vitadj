#!/usr/bin/env python3
import os, pathlib, subprocess, tempfile, wave, math, struct
from concurrent.futures import ThreadPoolExecutor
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
    flags=subprocess.check_output(['pkg-config','--cflags','--libs','sdl2','libmpg123','vorbisfile','flac','opus','ogg'],text=True).split()
    ui_flags=subprocess.check_output(['pkg-config','--cflags','--libs','sdl2','SDL2_ttf','libmpg123','libjpeg','libpng','vorbisfile','flac','opus','ogg'],text=True).split()
    env={**os.environ,'SDL_AUDIODRIVER':'dummy','ASAN_OPTIONS':'detect_leaks=0'}
    def audio():
        run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-Isrc','tests/audio_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','-o',str(d/'audio-test'),*flags,'-lm'],cwd=root)
        run([str(d/'audio-test'),str(d/'beat.mp3'),str(d/'mono.mp3'),str(d/'invalid.mp3'),str(d/'art.mp3')],cwd=root,env=env)
    def geometria():
        run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Isrc','tests/geometry_test.c','src/tonearm.c','src/platter.c','-lm','-o',str(d/'geometry-test')],cwd=root)
        run([str(d/'geometry-test')],cwd=root)
    def comandi():
        run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-Isrc','tests/input_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'input-test'),*ui_flags,'-lm'],cwd=root)
        run([str(d/'input-test'),str(d/'beat.mp3'),str(d/'mono.mp3'),str(d/'art.mp3')],cwd=root,env={**env,'SDL_VIDEODRIVER':'dummy'})
    def formati():
        # La stessa nota in tutti i formati, piu' un file rovinato e uno che non sta in memoria in stereo.
        songs=d/'formati'; songs.mkdir(); tone=['ffmpeg','-v','error','-f','lavfi','-i','aevalsrc=0.5*sin(2*PI*440*t)|0.5*sin(2*PI*440*t):d=3:s=48000']
        kinds=[('a.mp3','-ar 44100'),('b.mp3','-ar 48000'),('c.wav','-ar 44100'),('d.wav','-c:a pcm_s24le'),('e.wav','-c:a pcm_f32le -ar 96000'),('f.wav','-c:a pcm_u8 -ar 22050'),('g.aiff','-ar 44100'),('h.flac','-ar 44100'),('i.flac','-sample_fmt s32 -ar 96000'),('j.ogg','-c:a libvorbis -q:a 6'),('k.opus','-c:a libopus -b:a 128k'),('l.wav','-c:a pcm_s32le')]
        done=[subprocess.Popen([*tone,*opt.split(),str(songs/name)]) for name,opt in kinds]; assert not any([p.wait() for p in done])
        run([*tone[:6],tone[6].replace('d=3','d=30'),'-ar','44100',str(songs/'lungo.flac')]); run([*tone[:6],tone[6].replace('d=3','d=30'),'-c:a','libmp3lame','-q:a','4',str(songs/'lungo2.mp3')])
        (songs/'rotto.wav').write_bytes(b'RIFF\x10\x00\x00\x00WAVEfmt '); (songs/'rotto.flac').write_bytes(b'fLaC'+bytes(200)); (songs/'rotto.ogg').write_bytes(b'OggS'+bytes(200))
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-DTRACK_LIMIT=4000000u','-Isrc','tests/features_test.c','src/audio.c','src/lang.c','src/formats.c','-o',str(d/'features-test'),*flags,'-lm'],cwd=root)
        run([str(d/'features-test'),*map(str,sorted(songs.iterdir()))],cwd=d,env=env)
    def tasti():
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-fsanitize=address,undefined','-Isrc','tests/buttons_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'buttons-test'),*ui_flags,'-lm'],cwd=root)
        run([str(d/'buttons-test')],cwd=d,env={**env,'SDL_VIDEODRIVER':'dummy'})
    def tasti_psp():
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-fsanitize=address,undefined','-Isrc','tests/keys_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'keys-test'),*ui_flags,'-lm'],cwd=root)
        (d/'psp').mkdir(); run([str(d/'keys-test')],cwd=d/'psp',env={**env,'SDL_VIDEODRIVER':'dummy'})
    def aggiornamento():
        # Un VPK finto con gli stessi nomi di quello vero.
        import zipfile
        with zipfile.ZipFile(d/'finto.vpk','w',zipfile.ZIP_DEFLATED) as z:
            for name,size in (('sce_sys/param.sfo',900),('eboot.bin',300000),('assets/font.ttf',200000),('sce_sys/livearea/contents/bg.png',90000)): z.writestr(name,os.urandom(size//2)+bytes(size-size//2))
        extra=subprocess.check_output(['pkg-config','--cflags','--libs','sdl2','libcurl','zlib'],text=True).split()
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-g','-fsanitize=address,undefined','-DDJ_UPDATES','-DDJ_VERSION="0.6"','-Isrc','tests/update_test.c','src/update.c','-o',str(d/'update-test'),*extra],cwd=root)
        (d/'installata').mkdir(); run([str(d/'update-test'),str(d/'finto.vpk'),str(d/'installata')+'/'],cwd=d,env=env)
    def notte():
        # MP3, poi WAV con un limite piccolo per vederlo dividersi.
        def lunga(f): return float(subprocess.check_output(['ffmpeg','-v','error','-i',str(f),'-f','s16le','-ac','1','-ar','8000','-'],stderr=subprocess.STDOUT).__len__())/16000
        for kind,extra in (('mp3',[]),('wav',['-DRECORD_ONLY_WAV','-DRECORD_WAV_LIMIT=4000000ull'])):
            w=d/('notte-'+kind); w.mkdir(); src=['src/audio.c','src/lang.c','src/record.c','src/formats.c']
            run(['cc','-std=gnu99','-O2','-Wall','-Wextra','-g','-fsanitize=address,undefined',*extra,'-Isrc','tests/night_test.c',*src,'-o',str(w/'night-test'),*flags,'-lm'],cwd=root)
            run([str(w/'night-test'),str(d/'beat.mp3')],cwd=w,env=env)
            mp3,secs,path,listing=(w/'esito.txt').read_text().split(); secs=int(secs)
            if kind=='mp3': assert abs(lunga(w/path)-(secs+1))<.2,lunga(w/path); assert (w/path).stat().st_size<(secs+2)*24000
            else:
                parts=sorted((w/'recordings').glob(pathlib.Path(path).stem.rsplit('-',1)[0]+'*.wav')); total=0
                for q in parts:
                    with wave.open(str(q)) as x: total+=x.getnframes(); assert q.stat().st_size==44+x.getnframes()*4
                assert total>=(secs+1)*44100
            got=lunga(w/('spento.'+kind)); print('spento a meta\':',kind,round(got,1),'secondi salvati')
            assert got>(secs/2-1 if kind=='mp3' else 1)
            assert '01:02:03  Città di vetro' in (w/listing).read_text()
    def lingue():
        # Ogni frase che il programma traduce deve stare nel dizionario.
        import re
        table=set(re.findall(r'^ \{"((?:[^"\\]|\\.)*)",',(root/'src/lang.c').read_text(),re.M)); main=(root/'src/main.c').read_text()
        used=set(re.findall(r'\bT\("((?:[^"\\]|\\.)*)"\)',main))|set(re.findall(r'\bmessage\("((?:[^"\\]|\\.)*)"\)',main))
        for name in ('vita_help','psp_help','pc_help'): used|=set(re.findall(r'"((?:[^"\\]|\\.)*)"',main.split(name+'[]={')[1].split('};')[0]))
        for name in ('audio.c','formats.c','record.c','desktop.c'): used|=set(x for x in re.findall(r'(?:snprintf\(error,cap,|\btr\()"((?:[^"\\]|\\.)*)"',(root/'src'/name).read_text()) if x!='%s')
        assert used<=table,sorted(used-table)
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-fsanitize=address,undefined','-Isrc','tests/lang_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'lang-test'),*ui_flags,'-lm'],cwd=root)
        (d/'lingue').mkdir(); run([str(d/'lang-test'),str(root/'assets/font.ttf')],cwd=d/'lingue',env={**env,'SDL_VIDEODRIVER':'dummy'})
    def controller():
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-fsanitize=address,undefined','-Isrc','tests/controller_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'controller-test'),*ui_flags,'-lm'],cwd=root)
        (d/'pad').mkdir(); run([str(d/'controller-test')],cwd=d/'pad',env={**env,'SDL_VIDEODRIVER':'dummy'})
    def serata():
        # Brani per la serata DJ: cassa e basso sul tempo, charleston in levare, rullante ogni due battute.
        music=d/'music'; music.mkdir(); jobs=[]
        for n,(bpm,ms) in enumerate([(124,310),(126,120),(128,200),(138,400),(90,250),(95,100)]):
            b=60/bpm; u=f'mod(t-{ms/1000}+{b},{b})'; h=f'mod(t-{ms/1000}+{b*1.5},{b})'; r=f'mod(t-{ms/1000}+{b*3},{b*2})'
            expr=f'0.6*sin(2*PI*52*{u})*exp(-12*{u})+0.15*sin(2*PI*82*{u})*exp(-6*{u})+0.12*(random(0)*2-1)*exp(-60*{h})+0.15*(random(1)*2-1)*exp(-20*{r})'
            jobs.append(subprocess.Popen(['ffmpeg','-v','error','-f','lavfi','-i',f"aevalsrc='{expr}':d=45:s=44100",'-ac','2','-c:a','libmp3lame',str(music/f'{n}_{bpm}_{ms}.mp3')]))
        assert not any([j.wait() for j in jobs])
        run(['cc','-std=gnu99','-O1','-Wall','-Wextra','-Werror','-g','-fsanitize=address,undefined','-Isrc','tests/dj_test.c','src/audio.c','src/lang.c','src/formats.c','src/record.c','src/desktop.c','src/tonearm.c','src/platter.c','-o',str(d/'dj-test'),*ui_flags,'-lm'],cwd=root)
        run([str(d/'dj-test'),str(music)],cwd=d,env={**env,'SDL_VIDEODRIVER':'dummy'})
    def psp():
        run(['cc','-D__PSP__','-std=gnu99','-Wall','-Wextra','-Isrc','tests/stream_test.c','src/audio.c','src/lang.c','src/record.c','-o',str(d/'stream-test'),*flags,'-lm'],cwd=root)
        # Un suono che cambia sempre: se la cache perde un pezzo, i campioni non tornano.
        run(['ffmpeg','-v','error','-f','lavfi','-i',"aevalsrc='0.4*sin(2*PI*(200*t+9*t*t))|0.4*sin(2*PI*(300*t+7*t*t))':d=40:s=44100",'-q:a','4',str(d/'vario.mp3')])
        run([str(d/'stream-test'),str(d/'vario.mp3')],cwd=root,env=env)
    def selettore():
        run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-Isrc','tests/picker_test.c','src/desktop.c','src/lang.c','-o',str(d/'picker-test'),*flags],cwd=root)
        zenity=d/'zenity'
        for exitcode,expected in [(0,0),(1,2),(5,3)]:
            zenity.write_text('#!/usr/bin/env python3\nimport sys\nprint("/tmp/Il mio brano – l\\\'estate.mp3")\nsys.exit('+str(exitcode)+')\n');zenity.chmod(0o755)
            result=subprocess.run([str(d/'picker-test')],env={**os.environ,'PATH':str(d)+':'+os.environ['PATH']},text=True,capture_output=True)
            assert result.returncode==expected,(result.returncode,result.stderr)
            if expected==0:assert result.stdout.strip()=="/tmp/Il mio brano – l'estate.mp3"
        print('Picker tests passed: Unicode/spaces/apostrophes, cancel, error')
    # Gruppi indipendenti, quattro alla volta: se uno fallisce si vede comunque l'esito degli altri.
    with ThreadPoolExecutor(4) as pool: jobs=[pool.submit(f) for f in (serata,tasti,tasti_psp,lingue,controller,formati,comandi,audio,geometria,psp,selettore,aggiornamento,notte)]
    for job in jobs: job.result()
