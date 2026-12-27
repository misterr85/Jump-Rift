from pathlib import Path
import wave
import numpy as np

root = Path(__file__).resolve().parent.parent
audio = root / "outputs/JumpRift/Content/Duel/Audio/Fx"
rate = 24000
rng = np.random.default_rng(54093)

def write(name, samples):
    with wave.open(str(audio / (name + ".wav")), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(rate)
        out.writeframes((np.clip(samples, -1, 1) * 32760).astype("<i2").tobytes())

def time(seconds):
    return np.arange(int(seconds * rate)) / rate

def tone(t, hz, decay):
    return np.sin(2*np.pi*hz*t) * np.exp(-decay*t)

for i in range(3):
    t=time(.19)
    noise=np.convolve(rng.uniform(-1,1,len(t)), np.ones(8)/8, "same")
    write("step"+str(i), .31*noise*np.exp(-24*t)+.14*tone(t,107+14*i,40))
t=time(.43)
noise=np.convolve(rng.uniform(-1,1,len(t)), np.ones(18)/18, "same")
write("dock", .44*noise*np.sin(np.pi*t/.43)**1.4+.19*tone(t,158,11)+.10*tone(t,295,17))
t=time(.39)
write("door", .32*tone(t,139,13)+.13*tone(t,243,25)+.09*tone(t,508,9))
t=time(.8)
write("teleport", .28*tone(t,263,6)+.19*tone(t,394,5)+.12*tone(t,526,4)+.07*tone(t,786,4))
t=time(1.3)
startup=np.zeros_like(t)
for j,hz in enumerate([261.63,329.63,392,523.25]):
    q=np.maximum(0,t-j*.105)
    startup+=(t>=j*.105)*(.15*tone(q,hz,5)+.06*tone(q,hz*2,8))
write("gamecast",startup)
