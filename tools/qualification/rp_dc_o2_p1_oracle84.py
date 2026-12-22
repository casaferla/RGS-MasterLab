import struct,random,subprocess,math,json,hashlib,itertools
from fractions import Fraction as F
from pathlib import Path
p=Path(__file__).parent
rng=random.Random(50202)
P=F(1,128);M=P*P;R=F(1,2**20)
def b(x):return struct.pack('>d',x).hex()
def f(x):return F.from_float(x)
def s(x):return (x>0)-(x<0)
def oracle(xs,ys,off,gate,l,u,g):
 if not all(map(math.isfinite,xs+ys)):return 'INVALID'
 if not xs:return '0 0 0 0 0 0 0 0 1 0'
 ds=[f(y)-f(x) for x,y in zip(xs,ys)]
 changed=sum(d!=0 for d in ds)
 impact=1 if max(map(abs,ds))<=P and sum(d*d for d in ds)<=len(ds)*M else 2
 ev=rg=rr=available=lower=upper=0
 if gate==1 and (not math.isfinite(l) or not math.isfinite(u)):return 'INVALID'
 if gate not in (0,1,2) or gate==2 or (gate==1 and l>u):ev=2
 elif not changed:ev=rg=rr=available=1
 elif gate==1:
  ev=available=1
  # independent direct SSE differences per actual sample, not the C++ accumulator formula
  z=[[ (f(y)-(f(x)-f(t)))**2-f(t)**2 for x,y in zip(xs,ys)] for t in (l,u)]
  low=min(map(sum,z)); high=max(map(sum,z)); local=max(max(a) for a in z)
  lower,upper=s(low),s(high)
  if low>0 or local>R:rg=2;rr=3
  else:rg=1;rr=1 if local<=0 else 2
 monitor=math.isfinite(g) and 0<g<=1 and f(g)*max(map(abs,map(f,xs+ys)))<=F(1,2)
 law=math.isfinite(off) and abs(off)<=.25 and all(b(y)==b(x if off==0 else x-off) for x,y in zip(xs,ys))
 return ' '.join(map(str,[impact,ev,rg,rr,available,lower,upper,int(monitor),int(law),changed]))
rows=[];ex=[];counts={};labels=[]
def add(xs,off,gate,l,u,g,ys=None,kind='random'):
 xs=list(map(float,xs));off,l,u,g=map(float,(off,l,u,g));ys=[x if off==0 else x-off for x in xs] if ys is None else list(map(float,ys));name=str(len(rows));
 rows.append(' '.join([name,str(gate),b(l),b(u),b(g),b(off),str(len(xs))]+[v for x,y in zip(xs,ys) for v in (b(x),b(y))]));ex.append(name+' '+oracle(xs,ys,off,gate,l,u,g));labels.append(kind)
# exact equality, just below/above, zero-compatible, proven harm, missing/inconsistent, underflow, signed zero, nonfinite
for off in [0.,-0.,2**-10,2**-7,math.nextafter(2**-7,math.inf),-2**-7,.25,math.nextafter(.25,math.inf),2**-1074]:
 for l,u in [(0,0),(.003,.004),(-.004,-.003),(-.001,.001),(off/2,off/2),(off,off),(.01,-.01)]:
  for gate in range(3):add([0.,-0.,.5,-.5,.125,-.125],off,gate,l,u,.5,kind='boundary')
for g in [0,-1,1,math.nextafter(1,math.inf),.5,math.nextafter(.5,math.inf),math.nextafter(.5,0),float('nan')]:
 add([1.,-1.],0,1,0,0,g,kind='gain')
add([0],.001,1,0,0,.5,ys=[0],kind='badlaw')
add([-0.],0,1,0,0,.5,ys=[0.],kind='signedzero')
add([0.,float('nan')],0,0,0,0,.5,kind='invalid')
add([0.],.001,1,float('inf'),float('inf'),.5,kind='invalid')
add([],0,1,0,0,.5,kind='empty')
for i in range(2500):
 n=rng.randrange(1,25);off=rng.choice([rng.uniform(-.02,.02),rng.randint(-10,10)/1024,2**-1074,0]);
 xs=[rng.choice([rng.uniform(-1,1),rng.randint(-2048,2048)/2048,math.ldexp(rng.uniform(-1,1),-rng.randrange(1,1074)),0.,-0.]) for _ in range(n)]
 l,u=sorted((rng.uniform(-.015,.015),rng.uniform(-.015,.015)));gate=rng.choices([0,1,2],[1,8,1])[0];g=rng.choice([.25,.5,1,rng.random()]);add(xs,off,gate,l,u,g)
# Direct exact limit cases on a single sample (no rounding cancellation).
for off in [math.nextafter(2**-10,0),2**-10,math.nextafter(2**-10,math.inf)]:
 add([0.],off,1,0.,off,.5,kind='risk_limit')
for off in [math.nextafter(2**-7,0),2**-7,math.nextafter(2**-7,math.inf)]:
 add([0.],off,1,off,off,.5,kind='impact_limit')
add([0.],.001,99,0,0,.5,kind='invalid_enum')
# six rates represented as metadata test labels; lengths differ by native fs, 1 ms + truncated tail, stereo via separate channels.
for fs in [44100,48000,88200,96000,176400,192000]:
 for ch in range(2):
  off=(1 if ch==0 else -1)/256;xs=[(i%29-14)/128+off for i in range(fs//1000+3)];add(xs,off,1,off-1/4096,off+1/4096,.5,kind=f'geometry_{fs}')
input_text='\n'.join(rows)+'\n';expected='\n'.join(ex)+'\n';
actual=subprocess.run([str(p/'check_o2')],input=input_text,text=True,capture_output=True,check=True).stdout
if actual!=expected:
 for a,e in itertools.zip_longest(actual.splitlines(),ex):
  if a!=e:raise AssertionError((a,e,rows[int(e.split()[0])]))
for kind in labels:counts[kind]=counts.get(kind,0)+1
result={'cases':len(rows),'groups':counts,'exact_output_sha256':hashlib.sha256(actual.encode()).hexdigest(),'input_sha256':hashlib.sha256(input_text.encode()).hexdigest(),'assertion_groups':len(rows),'fields_compared':sum(len(x.split())-1 for x in ex),'oracle':'direct Fraction SSE at interval endpoints, actual represented sample values','note':'synthetic native pairs; rate-labelled short lengths only; no real source provider, device, listening or Windows tests'}
print(json.dumps(result,sort_keys=True,indent=2))
