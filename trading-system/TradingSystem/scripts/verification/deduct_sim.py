from fractions import Fraction as F
def rnd(x):
    x=F(x)*10000; n,d=x.numerator,x.denominator; q,r=divmod(abs(n),d)
    if 2*r>=d: q+=1
    return F(q if n>=0 else -q,10000)
def run(targets, weights, mutant=False, maxit=100000):
    ct=list(targets); absorb=[True]*len(ct); it=0
    while True:
        it+=1
        if it>maxit: return 'NO-TERMINATE', ct
        ex=F(0)
        for i,v in enumerate(ct):
            if v<0: ex+=-v; ct[i]=F(0); absorb[i]= mutant  # mutant: still absorbs
        if ex==0: return it, ct
        pool=[i for i in range(len(ct)) if absorb[i] and weights[i]>0]
        pw=sum(weights[i] for i in pool)
        if pw==0: return 'UNREACHABLE', ct
        for i in pool: ct[i]-=rnd(ex*weights[i]/pw)
# B 类目标 30,000：X 20%（非 Core 15,000）、Y 40%（非 Core 13,000）、Z 40%（非 Core 0）
T=30000; w=[F(20,100),F(40,100),F(40,100)]; nc=[15000,13000,0]
targets=[rnd(T*wi)-n for wi,n in zip(w,nc)]
print('core_target_raw', [str(x) for x in targets])
print('原实现', run(targets,w))
print('变异PF10-10', run(targets,w,True))
