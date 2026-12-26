import random
T=8.343
def run(images,mean,half,slow,sd,late,paint,n=40000,seed=3):
    r=random.Random(seed); b=0; guest=[]; cost=[]; s=0.0
    for i in range(n):
        if r.random()<late: b+=1
        guest.append(b*T+6+r.gauss(0,.5)); b+=1
        s=.998*s+r.gauss(0,slow*(1-.998**2)**.5)
        cost.append(max(2,mean+s+(half if i%2 else -half)+r.gauss(0,sd)))
    flips=[];f=[];gpu=0;done=0;free=0;i=0;drops=0;lat=0
    while i<n:
        st=max(free,guest[i]);m=len(flips)
        if m>=images-1: st=max(st,flips[m-images+1]*T)
        if m>=images: st=max(st,f[m-images])
        j=i
        while j+1<n and guest[j+1]<=st:j+=1
        drops+=j-i
        while done<=j: gpu=max(max(gpu,guest[done]-4)+cost[done],guest[done]);done+=1
        gpu=max(gpu,st)+paint;f.append(gpu)
        x=max(int(gpu/T)+1,flips[-1]+1 if flips else 0);flips.append(x);lat+=x*T-guest[j];free=st+.3;i=j+1
    sec=flips[-1]*T/1000
    rep=sum(b-a>1 for a,b in zip(flips,flips[1:]))
    return [round(v/sec*30) for v in(len(flips),rep,drops)]+[round(lat/len(flips),1)]
print("target: shown ~3170, repeated ~430, dropped ~280 in 30 s (mean of the 4 lines)")
for load in (7.9,7.7,7.5,7.3,7.1,6.9,6.7,6.5,6.3,6.1):
    a=[run(3,load-.3,1.8,.9,.6,.033 if load>7 else .01,.3,seed=s) for s in(1,2,3,4)]
    print(load,[round(sum(x[i] for x in a)/4,1) for i in range(4)])
