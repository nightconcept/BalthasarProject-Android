import os,sys,re
i=int(sys.argv[1]); S=os.path.dirname(os.path.abspath(__file__)); R='/home/user/BelthasarProject'
os.environ['PT_FIELD']='/tmp/claude-0/s/869335298526/scratchpad/o5b/L.exe'; os.environ['PT_TMP']=S+'/pt%d'%i; os.makedirs(S+'/pt%d'%i,exist_ok=True)
sys.path.insert(0,R+'/tools'); os.chdir(R); import playthrough as P
L=P.route(); leg=L[i]; name=leg['name'] if isinstance(leg,dict) else leg[0]; pad=leg['pad'] if isinstance(leg,dict) else leg[1]
cap=int(sys.argv[2]); q=[];n=0
for b,k in pad:
    k=min(k,cap-n); 
    if k<=0: break
    q.append((b,k)); n+=k
P.port_timeline(P.start_of(L,i),q)
c=[l for l in P.PORT_STDOUT.splitlines() if l.startswith('o5list')]; d=[l for l in P.PORT_STDERR.splitlines() if l.startswith('o5diff')]

print(name,n,c[-1] if c else 'NOFIGHT',d[:3],flush=True)
import shutil; shutil.rmtree(S+'/pt%d'%i)
