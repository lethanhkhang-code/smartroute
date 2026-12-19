"""Oracle chi dung trong test, khong goi Planner de tinh dap an."""
import random,itertools,copy,math,sys,subprocess,json
from pathlib import Path
exe=Path(sys.argv[1]).resolve()
def run(data,*options):
 r=subprocess.run([exe,"plan","--provider=matrix",*options],input=json.dumps(data).encode(),capture_output=True,timeout=10)
 return json.loads(r.stdout)
a=json.load(open('tests/fixtures/plan_ok_input.json',encoding='utf8'))
a['request'].update(party_size=1,required_interests=['food'],meal_windows=[],min_stops=3,max_stops=3,budget=500000,policy="COST")
p=a['places'][0];a['places']=[]
for i,v in zip('ABCDEF',[0,0,300000,80000,80000,80000]):
 b=copy.deepcopy(p);b.update(id=i,name=i,visit_minutes=10);b['price'].update(min=v,max=v,expected=v);a['places'].append(b)
a['travel_minutes']=[]
for i,j in itertools.product(['START',*'ABCDEF'],'ABCDEF'):
 if i==j:continue
 e={'from':i,'to':j,'status':'NO_ROUTE'}
 if (i,j) in [('START','A'),('A','B'),('B','C'),('START','D'),('D','E'),('E','F')]:e.update(status='OK',minutes=5)
 a['travel_minutes'].append(e)

assert run(a)["budget_used"]==240000
a["places"].reverse()
assert run(a)["budget_used"]==240000
print("PASS COST 240000")
assert run(a,"--max-nodes=1").get("code")=="SEARCH_INTERRUPTED"
for code,reason in [("MISSING","TRAVEL_MISSING"),("NO_ROUTE","NO_ROUTE"),("SNAP_FAILED","SNAP_FAILED")]:
 d=json.loads(Path('tests/fixtures/plan_ok_input.json').read_bytes())
 first=copy.deepcopy(d)
 for edge in first['travel_minutes']:
  if edge['from']=='START':
   edge.update(status=code)
   edge.pop('minutes')
 assert run(first).get('reason')==reason,run(first)
 for edge in d["travel_minutes"]:
  if edge["from"]!="START":
   edge.update(status=code)
   edge.pop("minutes")
 assert run(d).get("reason")==reason,run(d)
print("PASS middle legs and node limit")
# Du lieu dong hang, kiem tie-break va chan doan tung rang buoc.
def equal_case(n):
 data=copy.deepcopy(a)
 names="ABCDEFGHIJKLMNOP"[:n]
 data["places"]=[dict(p,id=i,name=i,windows=[[0,1400]],visit_minutes=10,
                      price=dict(p["price"],min=0,max=0,expected=0)) for i in names]
 data["travel_minutes"]=[{"from":i,"to":j,"minutes":1,"status":"OK"}
                         for i in ["START",*names] for j in names if i!=j]
 return data
tie=equal_case(5)
for policy in ("COST","BALANCED","RATING"):
 tie["request"]["policy"]=policy
 tie["places"].reverse()
 result=run(tie)
 assert [s["id"] for s in result["stops"]]==list("ABC"),result
for windows,expected in [([[700,1000]],"WAIT_TOO_LONG"),([[60,80]],"CLOSED")]:
 for place in tie["places"]:
  place.update(windows=windows)
 result=run(tie)
 assert result.get("reason")==expected,result
for reason in ["HOURS_UNKNOWN","PRICE_UNKNOWN","PRICE_UNVERIFIED","TIME_TOO_SHORT",
               "OVER_BUDGET","NO_FEASIBLE_PLAN","MEAL_WINDOW_MISSED","REQUIRED_MISSING"]:
 data=equal_case(3)
 req=data["request"]
 if reason=="PRICE_UNVERIFIED":req["budget_mode"]="STRICT"
 if reason=="REQUIRED_MISSING":req["required_interests"]=["checkin"]
 if reason=="MEAL_WINDOW_MISSED":
  req["meal_windows"]=[dict(tag="food",meal="LUNCH",start=660,end=665)]
 for place in data["places"]:
  if reason=="HOURS_UNKNOWN":place.update(hours_source="UNKNOWN",windows=None)
  if reason=="PRICE_UNKNOWN":place["price"]=None
  if reason=="PRICE_UNVERIFIED":
   place["price"].update(min=100,max=100,expected=100,source="USER_ESTIMATE",checked_on="")
  if reason in ("TIME_TOO_SHORT","NO_FEASIBLE_PLAN"):place["visit_minutes"]=70
  if reason in ("OVER_BUDGET","NO_FEASIBLE_PLAN"):
   place["price"].update(min=200000,max=200000,expected=200000)
 result=run(data)
 assert result.get("reason")==reason,(reason,result)
print("PASS fallback matrix")
large=equal_case(15)
large["request"].update(min_stops=4,max_stops=4)
result=run(large,"--time-ms=1")
assert result.get("code")=="SEARCH_INTERRUPTED",result
print("PASS ties, waiting, closed and timeout")
r=random.Random(251218);bad=[];ok=0
for case in range(400):
 if case==200:print("original valid",ok,"mismatch",len(bad))
 a=json.loads(Path('tests/fixtures/plan_ok_input.json').read_bytes())
 req=a['request'];pol=['COST','RATING','BALANCED'][case%3];m=case%2
 req.update(policy=pol,min_stops=r.randint(1,3),max_stops=4,min_rating=1,party_size=r.randint(1,3),budget=r.choice([150000,300000,500000]),required_interests=['food'],meal_windows=req['meal_windows'][:m],time_minutes=r.choice([100,200]),max_wait_minutes=r.choice([10,30]))
 if case>=200:
  req['budget_mode']="STRICT" if case%2 else "FLEXIBLE"
  req['meal_windows']=[dict(tag="food",meal="LUNCH",start=660,end=840),
                       dict(tag="food",meal="DINNER",start=690,end=850)]
 ps={};score={}
 for i in 'ABCDE':
  b=copy.deepcopy(a['places'][0]);v=r.choice([0,20000,50000,80000,100000]);b.update(id=i,rating=r.choice([3,4,4.5,5]),visit_minutes=r.choice([15,30,45]),windows=[[r.choice([600,660,700]),r.choice([730,800,900])]])
  b['price'].update(min=v,max=v,expected=v);ps[i]=b
  u=b['rating']/5;w=1/(1+v/50000);score[i]=int(1e6*{'COST':w,'BALANCED':(u+w)/2,'RATING':u}[pol]+0.5)
 if case>=200:
  ps['E']['price']=None
  ps['D']['price'].update(source="USER_ESTIMATE",min=10000,max=80000,expected=50000,checked_on="")
  rating=ps['D']['rating']/5
  score['D']=int(1e6*{'COST':.5,'RATING':rating,'BALANCED':(rating+.5)/2}[pol]+.5)
  ps['A']['price']['max']+=5000
 a['places']=list(ps.values());t={(i,j):r.randint(1,30) for i in ['START',*ps] for j in ps if i!=j};a['travel_minutes']=[{'from':i,'to':j,'status':'OK','minutes':v} for (i,j),v in t.items()]
 best=None
 for k in range(req['min_stops'],5):
  for seq in itertools.permutations(ps,k):
   strict=req['budget_mode']=='STRICT'
   if any(not ps[i]['price'] or (strict and ps[i]['price']['source']!='VERIFIED') for i in seq):continue
   cost=sum(ps[i]['price']['max' if strict else 'expected'] for i in seq)*req['party_size']
   if cost>req['budget']:continue
   q=sum(score[i] for i in seq)
   for positions in itertools.permutations(range(k),len(req['meal_windows'])):
    assigned=dict(zip(positions,req['meal_windows']))
    time=640;prev='START'
    for j,i in enumerate(seq):
     arr=time+t[prev,i];l,h=ps[i]['windows'][0]
     start=max(arr,l,assigned[j]['start'] if j in assigned else 0);time=start+ps[i]['visit_minutes'];prev=i
     if start-arr>req['max_wait_minutes'] or time>min(h,assigned[j]['end'] if j in assigned else 1440,640+req['time_minutes']):break
    else:
     key=((cost,-q,time-640) if pol=='COST' else (-q,time-640,cost))+(seq,tuple(assigned[z]['meal'] if z in assigned else '' for z in range(k)))
     if best==None or key<best:best=key
 out=run(a);ok+=int(best!=None)
 a["places"].reverse()
 rev=run(a)
 assert (out["status"],out.get("stops"))==(rev["status"],rev.get("stops")),case
 if out['status']=='OK':
  c=out['budget_used'];q=out['score'];tm=out['total_min'];actual=((c,-q,tm) if pol=='COST' else (-q,tm,c))+(tuple(s['id'] for s in out['stops']),tuple(s.get('meal') or '' for s in out['stops']))
 else:actual=None if out['status']=='FALLBACK' else out
 if best!=actual:bad.append((case,best,actual))
print('valid',ok,'mismatch',len(bad),bad[:2])

assert not bad
