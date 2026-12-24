import json, sys, numpy as np
from data import *
from fit import *
P = json.load(open(sys.argv[1]))['P']
for k,(n,g,t) in enumerate(SETS):
    sw,h = features(np.pad(run(XU,P,g,t),(0,N-CUT))); Tsw,Th = TG[k]
    m = Tsw[:, :15] > -75
    d = (sw - Tsw)[:, :15]
    print(n, ' sweep: mediana błędu %.1f dB, 90%% < %.1f dB' % (np.median(np.abs(d[m])), np.percentile(np.abs(d[m]),90)))
    for j,name in ((0,'poziom'),(2,'3h'),(3,'5h')):
        a = h[:,:,j] - (h[:,:,0] if j else 0); b = Th[:,:,j] - (Th[:,:,0] if j else 0)
        m = (Th[:,:,0] > -70) & ((b > -35) if j else True)
        if m.any(): print('     %-6s mediana %.1f dB, 90%% < %.1f dB' % (name, np.median(np.abs(a-b)[m]), np.percentile(np.abs(a-b)[m],90)))
