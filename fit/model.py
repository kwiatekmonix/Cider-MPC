import numpy as np
from scipy.signal import lfilter, resample_poly
FS = 176400
def lp1(f):
    k = np.tan(np.pi * min(f, 0.45 * FS) / FS); return [k / (1 + k), k / (1 + k)], [1, (k - 1) / (k + 1)]
def hp1(f):
    k = np.tan(np.pi * min(f, 0.45 * FS) / FS); return [1 / (1 + k), -1 / (1 + k)], [1, (k - 1) / (k + 1)]
def peak(f, q, gdb):
    A = 10 ** (gdb / 40); w = 2 * np.pi * min(f, 0.45 * FS) / FS; al = np.sin(w) / (2 * q); c = np.cos(w)
    a0 = 1 + al / A
    return np.array([1 + al * A, -2 * c, 1 - al * A]) / a0, np.array([a0, -2 * c, 1 - al / A]) / a0
def lp2(f, q):
    w = 2 * np.pi * min(f, 0.45 * FS) / FS; al = np.sin(w) / (2 * q); c = np.cos(w); a0 = 1 + al
    return np.array([(1 - c) / 2, 1 - c, (1 - c) / 2]) / a0, np.array([a0, -2 * c, 1 - al]) / a0
def shelf(f, gdb):                       # first order high shelf
    G = 10 ** (gdb / 20); k = np.tan(np.pi * min(f, 0.45 * FS) / FS); s = np.sqrt(G)
    return [(G + k * s) / (1 + k * s), (k * s - G) / (1 + k * s)], [1, (k * s - 1) / (1 + k * s)]
def sat(u, n):
    return u / (1 + np.abs(u) ** n) ** (1 / n)
def F(x, c): return lfilter(c[0], c[1], x)
# name: (start, low, high, is_log)
SPEC = dict(
    cp=(0.6, 0.05, 4, 1), cn=(0.6, 0.05, 4, 1),
    h1=(150, 10, 3000, 1), h2=(300, 10, 5000, 1), l1=(3000, 300, 30000, 1),
    mf=(800, 100, 5000, 1), mq=(0.7, 0.2, 4, 1), mg=(3, -18, 18, 0),
    G0=(0, -30, 30, 0), G5=(34, 0, 70, 0), G9=(52, 20, 90, 0),
    n1=(2.0, 0.8, 8, 1), bias=(0.05, -0.6, 0.6, 0),
    lm=(8000, 500, 60000, 1), g2=(6, -12, 36, 0), n2=(2.5, 0.8, 8, 1),
    hp=(30, 5, 600, 1), lf=(3000, 300, 15000, 1), lq=(0.7, 0.3, 4, 1),
    pf=(400, 60, 6000, 1), pq=(0.7, 0.2, 4, 1), pg=(0, -18, 18, 0),
    sf=(1500, 200, 8000, 1), T0=(-10, -30, 20, 0), T6=(0, -20, 20, 0), T10=(6, -20, 30, 0),
    lvl=(-24, -60, 10, 0),
    b2=(0.02, -0.8, 0.8, 0), a2=(1.0, 0.4, 2.5, 1))
NAMES = list(SPEC)
def upsample(x): return resample_poly(x, 4, 1)
def run(xu, P, gain, tone):
    """xu: input at 4x rate; gain in G0/G5/G9; tone in T0/T6/T10"""
    u = np.where(xu >= 0, P['cp'] * sat(xu / P['cp'], 4), P['cn'] * sat(xu / P['cn'], 4))
    u = F(F(F(F(u, hp1(P['h1'])), hp1(P['h2'])), lp1(P['l1'])), peak(P['mf'], P['mq'], P['mg']))
    b = P['bias']
    u = sat(u * 10 ** (P[gain] / 20) + b, P['n1']) - sat(b, P['n1'])
    u = F(u, lp1(P['lm']))
    b2 = P['b2']; a2 = P['a2']
    c2 = lambda v: np.where(v >= 0, sat(v, P['n2']), a2 * sat(v / a2, P['n2']))
    u = c2(u * 10 ** (P['g2'] / 20) + b2) - c2(np.float64(b2))
    u = F(F(F(F(u, hp1(P['hp'])), lp2(P['lf'], P['lq'])), peak(P['pf'], P['pq'], P['pg'])), shelf(P['sf'], P[tone]))
    return resample_poly(u * 10 ** (P['lvl'] / 20), 1, 4)
