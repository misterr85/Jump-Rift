from pathlib import Path
import numpy as np
import wave

ROOT=Path(__file__).resolve().parent.parent/'outputs'/'JumpRift'/'Content'/'Duel'/'Audio'
RATE=32000
rng=np.random.default_rng(2217)
TAU=2*np.pi
def time(sec):
    return np.arange(max(1,round(sec*RATE)))/RATE
def noise(n):
    return rng.normal(0,0.55,n)
def hz(note):
    return 440*2**((note-69)/12)
def wavefile(path,data,gain):
    path.parent.mkdir(parents=True,exist_ok=True)
    peak=max(1e-5,np.max(np.abs(data)))
    pcm=np.int16(np.clip(data*(gain/peak),-1,1)*32767)
    with wave.open(str(path),'wb') as writer:
        writer.setnchannels(1 if pcm.ndim==1 else pcm.shape[1])
        writer.setsampwidth(2)
        writer.setframerate(RATE)
        writer.writeframes(pcm.astype('<i2').tobytes())

def note(pitch, length, instrument):
    t=time(length)
    p=TAU*hz(pitch)*t
    n=noise(len(t))
    if instrument=='guitar':
        y=np.sin(p)+.48*np.sin(2*p)*np.exp(-5*t)+.31*np.sin(3*p)*np.exp(-6*t)+.20*np.sin(4*p)*np.exp(-11*t)
        y=(y+.18*n*np.exp(-65*t))*np.exp(-2.7*t)
    elif instrument=='bell':
        y=(np.sin(p)+.36*np.sin(p*2.013)*np.exp(-4*t)+.16*np.sin(p*4.006)*np.exp(-8*t))*np.exp(-2.8*t)
    elif instrument=='flute':
        p+=.26*np.sin(TAU*5.1*t)
        y=(np.sin(p)+.12*np.sin(2*p)+.045*n)*np.minimum(1,t*21)
    elif instrument=='brass':
        y=sum(np.sin(k*p+.12*np.sin(TAU*5.2*t))/k**1.22 for k in range(1,7))*np.minimum(1,t*13)
    elif instrument=='strings':
        y=(np.sin(p)+.31*np.sin(p*1.002)+.25*np.sin(2*p)+.21*np.sin(3*p))*np.minimum(1,t*8)
    elif instrument=='bass':
        y=(np.sin(p)+.34*np.sin(2*p)+.12*np.sin(3*p))*np.exp(-1.4*t)
    else:
        y=(np.sin(p+.31*np.sin(2*p))+.15*np.sin(3*p))*np.exp(-2.2*t)
    return y*np.minimum(1,t*145)*np.minimum(1,np.maximum(0,(length-t)*17))
def drum(kind):
    t=time({'kick':.32,'snare':.27,'hat':.13,'tom':.38}[kind])
    n=noise(len(t))
    if kind=='kick': return (np.sin(TAU*(50*t+53*(1-np.exp(-29*t))/29))+.07*n)*np.exp(-15*t)
    if kind=='tom': return (np.sin(TAU*(75*t+64*(1-np.exp(-23*t))/23))+.10*n)*np.exp(-10*t)
    if kind=='snare': return (n*.77+.23*np.sin(TAU*183*t))*np.exp(-19*t)
    return np.diff(n,prepend=0)*np.exp(-33*t)*.46

# Original recurring motifs. Semitone offsets and pulse are intentionally distinct across worlds.
THEMES=[
 (108,50,[0,3,7,10],[0,-2,3,-5],'guitar','flute','western'),
 (122,48,[0,7,10,3],[0,-4,3,-2],'brass','strings','march'),
 (149,47,[0,7,3,12],[0,-2,-5,3],'guitar','brass','drive'),
 (120,50,[0,2,5,7,10],[0,-5,3,-2],'flute','guitar','taiko'),
 (132,52,[0,1,4,7,8],[0,-2,-4,-5],'guitar','brass','latin'),
 (123,55,[0,4,7,9,12],[0,5,7,5],'flute','strings','jig'),
 (94,57,[0,2,5,7,9],[0,-5,5,-2],'flute','bell','taiko'),
 (126,46,[0,3,5,7,10],[0,-3,2,-5],'synth','brass','funk'),
 (118,53,[0,4,7,11,12],[0,5,2,7],'bell','strings','waltz'),
 (137,49,[0,1,4,7,10],[0,-4,3,-2],'synth','brass','march'),
 (145,44,[0,1,7,8,12],[0,-5,3,1],'brass','synth','drive'),
]
def compose(series,variant):
    tempo,root,tones,changes,lead,pad,feel=THEMES[series]
    beat=60/(tempo+[0,-8,9][variant])
    pulses=3 if feel in ('waltz','jig') else 4
    bars=12
    length=beat*pulses*bars
    out=np.zeros((round(length*RATE),2))
    def add(at,sound,gain,pan):
        start=round(at*RATE)%len(out)
        weights=np.array([1-pan,1+pan])*.71
        for k in (0,):
            visible=min(len(sound),len(out)-start)
            out[start:start+visible]+=sound[:visible,None]*gain*weights
            if visible<len(sound): out[:len(sound)-visible]+=sound[visible:,None]*gain*weights
    patterns=((0,.75,1.5,2,2.75,3.5),(0,.5,1.25,2,3),(0,1,1.5,2.5,3.25))
    for bar in range(bars):
        at=bar*pulses*beat
        tonic=root+changes[(bar+variant)%len(changes)]
        third=4 if feel in ('waltz','jig') else 3
        chord=(0,third,7,12)
        for index,interval in enumerate(chord):
            add(at,note(tonic+interval,beat*pulses*.96,pad),.026+(.008 if index==2 else 0),(-1)**index*.42)
        for step in range(pulses):
            add(at+step*beat,note(tonic-12+(7 if step==pulses-1 else 0),beat*.83,'bass'),.155,0)
            rhythm='tom' if feel=='taiko' else 'kick'
            if step==0 or (step==2 and pulses==4):
                add(at+step*beat,drum(rhythm),.20,0)
            elif feel!='waltz':
                add(at+step*beat,drum('snare' if feel!='taiko' else 'tom'),.096,.14)
            if feel not in ('taiko','waltz'):
                for sub in (0,.5):
                    add(at+(step+sub)*beat,drum('hat'),.043,(-1)**step*.28)
            if feel in ('waltz','jig'):
                add(at+step*beat,note(tonic+12+chord[step%4],beat*.87,'bell'),.078,.31)
        pattern=patterns[(bar//4+variant)%3]
        for j,start in enumerate(v for v in pattern if v<pulses):
            idx=(j*2+bar+((bar//4)*variant))%len(tones)
            pitch=tonic+12+tones[idx]+(12 if bar>=8 and j%4==2 else 0)
            duration=beat*(.38 if feel in ('drive','funk','latin') else .63)
            line=note(pitch,duration,lead)
            add(at+start*beat,line,.11, -.15)
            add(at+start*beat+beat*.47,line,.031,.55)
            if feel in ('western','latin','funk'):
                add(at+(start+.18)*beat,note(tonic+chord[j%4],beat*.32,'guitar'),.069,.47)
    out=np.tanh(out*1.3)
    wavefile(ROOT/'Music'/f'{series:02d}_{variant}.wav',out,.62)
for series in range(11):
    for variant in range(1 if series==10 else 3):
        compose(series,variant)

def sweep(t,start,end):
    return np.sin(TAU*(start*t+(end-start)*t*t/(2*max(t[-1],.001))))
def fx(name,length,builder):
    t=time(length)
    y=builder(t)
    y=y*np.minimum(1,t*240)*np.minimum(1,(length-t)*32)
    wavefile(ROOT/'Fx'/(name+'.wav'),y,.64)

fx('hover',.095,lambda t:sweep(t,630,920)*np.exp(-29*t))
fx('confirm',.23,lambda t:(sweep(t,450,1050)+.46*sweep(t,870,1440))*np.exp(-15*t))
fx('draw',.25,lambda t:noise(len(t))*np.exp(-13*t)+.13*sweep(t,360,740)*np.exp(-11*t))
fx('set',.23,lambda t:.56*noise(len(t))*np.exp(-21*t)+sweep(t,173,81)*np.exp(-16*t))
fx('summon',.81,lambda t:(sweep(t,130,390)+.37*sweep(t,330,785)+noise(len(t))*.2)*np.exp(-4*t))
fx('use',.69,lambda t:(sweep(t,284,655)+.55*sweep(t,430,1060))*np.exp(-5*t))
fx('sacrifice',.91,lambda t:(sweep(t,124,62)+.53*sweep(t,580,210)+.24*noise(len(t)))*np.exp(-3.8*t))
fx('theater',1.08,lambda t:(sweep(t,119,625)+.46*sweep(t,292,930)+.21*noise(len(t)))*np.exp(-3*t))
fx('slash',.36,lambda t:(.61*noise(len(t))+.36*sweep(t,1260,510))*np.exp(-10*t))
fx('shot',.28,lambda t:(noise(len(t))+.51*sweep(t,261,70))*np.exp(-25*t))
fx('beam',.62,lambda t:(sweep(t,267,62)+.47*sweep(t,660,155)+.38*noise(len(t)))*np.exp(-7*t))
fx('charge',.51,lambda t:(sweep(t,111,481)+.36*sweep(t,183,647))*np.exp(-4*t))
fx('hit',.4,lambda t:(noise(len(t))*.77+sweep(t,149,40))*np.exp(-11*t))
fx('ward',.44,lambda t:(sweep(t,1350,510)+.63*sweep(t,603,275))*np.exp(-9*t))
fx('defeat',.75,lambda t:(noise(len(t))*.43+sweep(t,293,39)+.32*sweep(t,610,81))*np.exp(-5*t))
fx('neck',.34,lambda t:noise(len(t))*((np.exp(-95*t))+(.55*np.exp(-105*np.maximum(0,t-.14)))*(t>=.14)))
fx('phase',.36,lambda t:(sweep(t,286,570)+.43*sweep(t,430,830))*np.exp(-8*t))
fx('loot',.61,lambda t:(sweep(t,430,742)+.65*sweep(t,704,1150)+.42*sweep(t,918,1440))*np.exp(-5*t))
fx('taunt',.35,lambda t:(sweep(t,205,119)+.28*noise(len(t)))*np.exp(-8*t))
fx('win',.92,lambda t:(sweep(t,380,620)+.45*sweep(t,630,950))*np.exp(-3.3*t))
fx('lose',.78,lambda t:(sweep(t,330,165)+.45*sweep(t,280,131))*np.exp(-4*t))
print('31 original battlefield loops and 20 effects ready.')
