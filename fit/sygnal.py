"""Test signal for measuring the pedal: 44.1 kHz, 24 bit, mono. Peak levels are dB below full scale."""
import math, random, wave
SR = 44100
random.seed(1)
out = []
def silence(s): out.extend([0.0] * int(s * SR))
def tone(freqs, db, s):
    a = 10 ** (db / 20) / len(freqs); n = int(s * SR)
    for i in range(n):
        fade = min(1.0, i / 441, (n - i) / 441)
        out.append(a * fade * sum(math.sin(2 * math.pi * f * i / SR) for f in freqs))
def sweep(db, s, f0=20.0, f1=18000.0):
    a = 10 ** (db / 20); n = int(s * SR); k = math.log(f1 / f0)
    for i in range(n):
        t = i / SR
        out.append(a * min(1.0, i / 441, (n - i) / 441) * math.sin(2 * math.pi * f0 * s / k * (math.exp(t / s * k) - 1)))
silence(1.0); tone([1000], -12, 1.0); silence(0.5)                    # sync and level reference
for db in (-60, -48, -36, -24, -12, -6):                              # frequency response at six levels
    sweep(db, 4.0); silence(0.3)
for f in (82.4, 196, 440, 1000, 2500):                                # distortion curve: level steps
    for db in range(-54, 1, 6): tone([f], db, 0.25)
    silence(0.3)
tone([220, 330], -12, 1.0); silence(0.3); tone([1000, 1200], -12, 1.0); silence(0.3)
for i in range(int(4 * SR)):                                          # decaying note: gate behaviour
    out.append(10 ** (-6 / 20) * math.exp(-i / SR / 0.45) * math.sin(2 * math.pi * 196 * i / SR))
silence(0.3); out.extend(random.uniform(-1, 1) * 10 ** (-60 / 20) for _ in range(SR)); silence(1.0)
w = wave.open("sygnal_testowy.wav", "wb"); w.setnchannels(1); w.setsampwidth(3); w.setframerate(SR)
w.writeframes(b"".join(int(max(-1, min(1, x)) * 8388607).to_bytes(3, "little", signed=True) for x in out)); w.close()
print(round(len(out) / SR, 1), "s")
