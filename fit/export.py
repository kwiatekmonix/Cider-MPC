import json, sys
j = json.load(open(sys.argv[1])); P = dict(j['P'], gate0=-71.0, gateStep=2.5)
with open(sys.argv[2], 'w') as f:
    f.write('// Fitted to the pedal measurements (fit/fit.py). Do not edit by hand.\n#pragma once\nnamespace model {\n')
    for k, v in P.items(): f.write('constexpr float %s = %.6ff;\n' % (k, v))
    f.write('}\n')
