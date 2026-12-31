import json,csv
L={r[0]['LCSC Part #']:r[1] for r in json.load(open('/tmp/z/live.json'))}
new={'C5203985':(.6701,'expand'),'C17477':(.0040,'base'),'C277924':(.078,'expand')}
import sys
def price(c,n):
    if c in new: return new[c][0] if not(c=='C5203985' and n>=10) else .544
    P=L[c]['componentPrices']
    for p in P:
        if p['startNumber']<=n and (n<=p['endNumber'] or p['endNumber']<0): return p['productPrice']
    return P[0]['productPrice']
rows=list(csv.DictReader(open('bom.csv')))
for q in (2,4,5):
    parts=0;ext=[];
    for r in rows:
        c=r['LCSC Part #'];n=len(r['Designator'].split(','))*q
        parts+=price(c,n)*n
        d=L.get(c,{});t=new[c][1] if c in new else d['componentLibraryType']
        if t!='base' and not d.get('preferredComponentFlag'):ext.append(r['Comment'])
    print(q,'parts',round(parts,2),'ext',len(ext),ext if q==2 else '')
print({k:v for k,v in list(L.values())[0].items() if k!='componentPrices'} )
print([r['LCSC Part #'] for r in rows if r['LCSC Part #'] not in L and r['LCSC Part #'] not in new])
