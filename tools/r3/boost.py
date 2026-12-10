#!/usr/bin/env python3
"""Research round 3 (E-65). boost.py BASE.in A RMAX SEED OUT.in OUT.ord
Random pi*; S on its path ~ U(A, 100), R on its path ~ U(0, RMAX); writes the instance without
constraints (OUT.in) and pi* (OUT.ord). Then plant constraints around pi* with plant.py."""
import random,sys
base,A,RM,seed,oin,oord=sys.argv[1],int(sys.argv[2]),float(sys.argv[3]),int(sys.argv[4]),sys.argv[5],sys.argv[6]
rng=random.Random("boost|%d|%d|%s"%(A,seed,RM)); t=open(base).read().split(); n=int(t[0])
P=list(range(n)); rng.shuffle(P)
i0=3+4*n
for k in range(n-1):
    a,b=P[k],P[k+1]
    t[i0+a*n+b]="%.3f"%rng.uniform(A,100); t[i0+n*n+a*n+b]="%.3f"%rng.uniform(0,RM)
lines=[" ".join(t[0:3])]+[" ".join(t[3+4*i:7+4*i]) for i in range(n)]
lines+=[" ".join(t[i0+r*n:i0+r*n+n]) for r in range(2*n)]+["0"]+["1 %d"%n]*n
open(oin,"w").write("\n".join(lines)+"\n"); open(oord,"w").write(" ".join(str(a+1) for a in P)+"\n")
