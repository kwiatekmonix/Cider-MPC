import os
import numpy as np, wave
SR = 44100; D = os.environ.get('CIDER_DATA', '.') + '/'  # folder with the captures (not included)
def load(n):
    w = wave.open(D + n + '.wav'); d = np.frombuffer(w.readframes(w.getnframes()), np.uint8).reshape(-1, 3); w.close()
    v = d[:, 0].astype(np.int32) | (d[:, 1].astype(np.int32) << 8) | (d[:, 2].astype(np.int32) << 16)
    v[v >= 1 << 23] -= 1 << 24
    return v / 8388608.0
N = len(load('sygnal_testowy'))
def aligned(n):
    """capture shifted so that its first tone starts at exactly 1.0 s, like the test signal"""
    y = load(n); a = np.abs(y[:3 * SR])
    on = np.argmax(a > 0.3 * a[int(1.2 * SR):int(1.9 * SR)].max())
    y = y[on - SR:]
    return np.pad(y, (0, max(0, N - len(y))))[:N]
FREQS = np.array([40, 60, 82, 110, 160, 220, 320, 450, 640, 900, 1250, 1800, 2500, 3500, 5000, 7000], float)
LEVELS = [-60, -48, -36, -24, -12, -6]
K = np.log(900)
_sw = []
for i in range(6):
    t0 = 2.5 + i * 4.3
    for f in FREQS:
        t = np.log(f / 20) * 4 / K; n = int(SR * max(0.03, min(0.12, 6 / f)))
        a = int((t0 + t) * SR) - n // 2
        tt = a / SR - t0 + np.arange(n) / SR
        ph = 2 * np.pi * 20 * 4 / K * (np.exp(tt / 4 * K) - 1); w = np.hanning(n)
        _sw.append((a, n, w * np.exp(-1j * ph) * 2 / w.sum()))
STEPF = [82.4, 196, 440, 1000, 2500]
_st = []
for i, f in enumerate(STEPF):
    t0 = 28.3 + i * 2.8
    for s in range(10):
        n = int(0.16 * SR); a = int((t0 + s * 0.25 + 0.05) * SR); w = np.hanning(n); t = np.arange(n) / SR
        _st.append((a, n, np.stack([w * np.exp(-2j * np.pi * f * k * t) * 2 / w.sum() for k in (1, 2, 3, 5, 7)])))
def features(y):
    db = lambda v: 20 * np.log10(np.abs(v) + 1e-7)
    sw = db(np.array([np.dot(y[a:a + n], k) for a, n, k in _sw])).reshape(6, len(FREQS))
    h = db(np.array([k @ y[a:a + n] for a, n, k in _st])).reshape(5, 10, 5)
    return sw, h
