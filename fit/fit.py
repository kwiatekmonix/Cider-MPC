import numpy as np, json, sys, time
from multiprocessing import Pool
from scipy.optimize import least_squares
from data import *
from model import *
SETS = [('v5_t6_g0_gate0', 'G0', 'T6'), ('v5_t6_g5_gate0', 'G5', 'T6'), ('v5_t6_g92_gate35', 'G9', 'T6'),
        ('v5_t0_g5_gate0', 'G5', 'T0'), ('v5_t10_g5_gate0', 'G5', 'T10')]
CUT = int(42.3 * SR)
XU = upsample(aligned('ref_petla')[:CUT])
TG = [features(aligned(n)) for n, _, _ in SETS]
def unpack(v):
    return {n: (np.exp(v[i]) if SPEC[n][3] else v[i]) for i, n in enumerate(NAMES)}
def pack(P): return np.array([np.log(P[n]) if SPEC[n][3] else P[n] for n in NAMES])
def resid(args):
    v, k = args
    P = unpack(v); n, g, t = SETS[k]
    sw, h = features(np.pad(run(XU, P, g, t), (0, N - CUT)))
    Tsw, Th = TG[k]
    fl = -88
    r = [((np.maximum(sw, fl) - np.maximum(Tsw, fl)) / 3.0).ravel()]
    r.append(((np.maximum(h[:, :, 0], fl) - np.maximum(Th[:, :, 0], fl)) / 2.0).ravel())
    for j, floor, sc in ((1, -55, 5.0), (2, -45, 3.0), (3, -45, 5.0), (4, -45, 8.0)):
        a = np.maximum(h[:, :, j] - h[:, :, 0], floor); b = np.maximum(Th[:, :, j] - Th[:, :, 0], floor)
        a = np.where(Th[:, :, 0] < -70, b, a)          # harmonics under the noise floor are ignored
        r.append(((a - b) / sc).ravel())
    return np.concatenate(r)
if __name__ == '__main__':
    pool = Pool(16)
    lo = pack({n: SPEC[n][1] for n in NAMES}) if False else np.array([np.log(SPEC[n][1]) if SPEC[n][3] else SPEC[n][1] for n in NAMES])
    hi = np.array([np.log(SPEC[n][2]) if SPEC[n][3] else SPEC[n][2] for n in NAMES])
    def total(v): return np.concatenate(pool.map(resid, [(v, k) for k in range(len(SETS))]))
    def jac(v):
        base = total(v); steps = []
        for i in range(len(v)):
            h = 0.03 if SPEC[NAMES[i]][3] else (0.4 if NAMES[i] != 'bias' and NAMES[i] != 'b2' else 0.02)
            if v[i] + h > hi[i]: h = -h
            steps.append(h)
        jobs = []
        for i, h in enumerate(steps):
            w = v.copy(); w[i] += h; jobs += [(w, k) for k in range(len(SETS))]
        out = pool.map(resid, jobs)
        return np.stack([(np.concatenate(out[i*len(SETS):(i+1)*len(SETS)]) - base) / h for i, h in enumerate(steps)], 1)
    start = pack({n: SPEC[n][0] for n in NAMES})
    if len(sys.argv) > 3: start = np.clip(pack({**{n: SPEC[n][0] for n in NAMES}, **json.load(open(sys.argv[3]))['P']}), lo, hi)
    if len(sys.argv) > 4: start[NAMES.index('b2')] = float(sys.argv[4])
    rng = np.random.default_rng(int(sys.argv[1]))
    if int(sys.argv[1]): start = np.clip(start + rng.normal(0, 1, len(start)) * np.where([SPEC[n][3] for n in NAMES], 0.6, 4) * np.where(np.isin(NAMES, ['bias', 'b2']), 0.03, 1), lo, hi)
    t = time.time()
    sol = least_squares(total, start, jac=jac, bounds=(lo, hi), loss='soft_l1', max_nfev=int(sys.argv[2]), ftol=1e-4, x_scale=np.where([SPEC[n][3] for n in NAMES], 0.3, 3.0))
    r = total(sol.x)
    json.dump(dict(P={k: float(v) for k, v in unpack(sol.x).items()}, rms=float(np.sqrt(np.mean(r**2))), cost=float(sol.cost)), open('fit_%s.json' % sys.argv[1], 'w'), indent=1)
    print(sys.argv[1], 'rms', np.sqrt(np.mean(r**2)), 'cost', sol.cost, 'czas', time.time() - t)
