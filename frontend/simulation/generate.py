"""Create the DUPLEX fixture with Python 3.10+ (standard library only).
Usage: python3 generate.py new_directory
Never writes into an existing directory. Keep labels outside the text folders.
"""
from collections import Counter
from pathlib import Path
from functools import lru_cache
from hashlib import sha256
import csv, random, re, sys, zipfile

SEED = 21212026
POOL = 23537
# Count of groups of size 2, 3, 4 and 5. Each count INCLUDES the base document.
PLAN = {
    'A_500': (500, (8,2,1,2), (1,1,1,1)),
    'B_1000': (1000, (15,6,3,2), (4,3,2,1)),
    'C_2000': (2000, (20,15,5,3), (8,6,4,2)),
    'D_4000': (4000, (75,20,10,6), (16,12,8,4)),
}
ALT = 'C_2000_10pct'
MASK = (1 << 64) - 1
@lru_cache(maxsize=65536)
def word(s):
    h=14695981039346656037
    for c in s.encode('ascii'):
        h=((h^c)*1099511628211)&MASK
    return h

def mix(x):
    x &= MASK
    x=((x^(x>>30))*0xbf58476d1ce4e5b9)&MASK
    x=((x^(x>>27))*0x94d049bb133111eb)&MASK
    return x^(x>>31)

@lru_cache(maxsize=131072)
def pair(a,b):
    return mix(mix(word(a))+word(b))

def simhash(s):
    # As in DUPLEX simhash.cpp for these multi-word ASCII files.
    terms=re.findall('[a-z0-9]+',s.lower())
    hs=[pair(a,b) for a,b in zip(terms,terms[1:])]
    return sum(1<<i for i in range(64) if sum((h>>i)&1 for h in hs)*2>len(hs))

# The corpus is fictional. Each field report has a place, date, and observations.
def choices(s):
    return s.split()
LOC=choices("Alder Ash Aspen Basin Beacon Bear Bell Birch Black Blue Boulder Brook Cedar Cherry Clear Copper Cottonwood Crane Crow Crystal Cypress Dawn Deer Eagle East Elm Fern Finch Fox Frost Gold Granite Green Grey Hawk Hazel Heather Hemlock Heron Hickory Hidden Juniper King Lake Laurel Linden Little Long Maple Mill Mist Moss North Oak Otter Pearl Pine Poplar Quartz Raven Red Reed River Rock Sage Sand Silver South Spruce Stone Summit Sunset Timber Trout Valley Walnut West White Wild Willow Wind Wolf Yellow")
SITE=choices("Bay Beach Bend Bluff Bridge Brook Camp Canyon Channel Cove Creek Crossing Delta Falls Farm Fen Flats Forest Fork Gardens Glen Grove Harbor Hill Inlet Island Lake Landing Lookout Marsh Meadow Mill Park Pass Peak Point Pond Port Quarry Reach Reserve Ridge River Rock Shore Sound Spring Station Valley Village Wetlands Wharf Woods")
TEAM=choices("Amara Andre Anya Aria Avery Bao Beau Ben Blake Camila Carmen Casey Clara Cleo Cole Daniel Dana Drew Eden Elise Ella Ellis Emery Emma Evan Finn Freya Gabriel Grace Hannah Harper Hazel Henry Hugo Ida Iris Isaac Jack Jade James Jasper Javier Jay Jordan Joseph Jules Kai Karim Kat Ken Lena Leo Liam Lily Lina Logan Luca Luis Mae Maya Mateo Mei Mia Mina Mira Nadia Noah Nora Olivia Omar Owen Pablo Parker Quinn Ravi Remy Riley Rosa Ruby Sam Sara Sasha Sofia Taylor Theo Uma Vera Will Yara Zoe")
PLANTS=choices("alders asters birches blackberries bluebells brambles buttercups cattails cedars clovers conifers daisies dogwoods ferns foxgloves grasses hawthorns hazels hemlocks irises laurels lilies lupines maples marigolds nettles oaks orchids pines poplars reeds roses rushes sedges spruces sunflowers thistles violets willows wildflowers")
BIRDS=choices("blackbirds bluebirds cardinals chickadees cormorants cranes crows doves ducks eagles falcons finches geese gulls hawks herons jays kestrels kingfishers larks magpies mallards osprey owls pigeons plovers ravens robins sandpipers sparrows starlings swallows swifts thrushes warblers woodpeckers wrens")
PLACES=choices("bank barn boardwalk boathouse boundary bridge cabin camp canal clearing creek culvert dam dock fence footbridge gate hill inlet jetty junction lake marsh meadow mill orchard overlook path pier pond quarry ravine ridge river road shoreline slope spring station stream trail tunnel turn wetland")
POS=choices("upper lower northern eastern southern western inner outer central shaded sunny narrow open far distant nearby sheltered exposed quiet rocky muddy grassy wooded sandy old new")
COL=choices("amber black blue brown crimson gold gray green indigo ivory orange pink purple red silver violet white yellow")
ITEM=choices("backpack battery blanket bottle box bucket cable compass container cooler crate flag folder jacket lantern marker net notebook paddle pouch radio rope sample sensor stake tarp tent timer tripod vest")
EVENT=choices("dawn sunrise breakfast daybreak lunch noon midday sunset dusk nightfall")
OBS=choices("fresh footprints|fallen branches|animal tracks|loose gravel|a broken sign|a patch of moss|a shallow pool|an empty nest|a line of stones|a fallen tree|a muddy trail|a new burrow|a small landslide|a broken railing|an old campsite|a damaged marker|a cluster of mushrooms|a blocked drain|a steep drop|an unmarked path".replace(' ','_').replace('|',' '))
OBS=[s.replace('_',' ') for s in OBS]
VERBS=choices("checked cleaned collected covered examined found inspected labeled measured moved packed photographed recovered replaced secured stored tested unpacked")
TEMPLATES=[
    "{name} {verb} the {color} {item} beside the {place}.",
    "About {count} {bird} flew over the {pos} {place} just before {time}.",
    "We recorded {count} {plant} along a stretch of {length} meters.",
    "A line of {plant} marked the way from the {place} to the {other}.",
    "Near the {place}, {name} noticed {obs} and took {count} photographs.",
    "Our route followed the {pos} side of the {place} for {length} meters.",
    "By {time}, the temperature at the {place} had reached {temp} degrees Celsius.",
    "A group of {bird} settled near the {other} while {name} checked the {item}.",
    "At the {pos} {place}, we stopped for {count} minutes to watch the {bird}.",
    "{name} sketched {obs} between the {place} and the {other}.",
    "Beyond the {other}, the ground was thick with {plant} and {plant2}.",
    "The walk back from the {pos} {place} took {length} minutes.",
    "Someone had left a {color} {item} among the {plant} near the {place}.",
    "From the {place} we could see {obs} on the {pos} side of the {other}.",
    "We counted {count} {bird} near the {place} and another {small} by the {other}.",
    "The {color} flags now mark a strip of {plant} about {length} meters long.",
    "{name} used a {color} pencil to mark the {place} on our map.",
    "Between {time} and the next survey, we moved the {item} closer to the {place}.",
    "Our team spent {count} minutes clearing branches from the {pos} {place}.",
    "A narrow path led us past {obs} and into a patch of {plant}.",
    "In the distance, {name} spotted {bird} circling the {pos} {place}.",
    "We packed the {color} {item} and set off toward the {other}.",
    "A stand of {plant} hid the {pos} edge of the {place} from view.",
    "On the way to the {place}, {name} photographed {obs} beside the {other}.",
    "We measured a gap of {small} meters between two {color} posts by the {place}.",
    "Our second stop was the {pos} {place}, about {length} meters beyond the {other}.",
    "At {time} we could hear {bird} calling from behind the {place}.",
    "Beside the {other}, {name} installed a camera facing the {pos} {place}.",
    "The first {small} pictures show {obs} in the shadow of the {place}.",
    "Close to the {place}, we found {plant} growing among the {plant2}.",
    "We will return to the {pos} {place} in {small} days to count the {bird} again.",
    "{name} noted that the path through the {plant} was {small} meters wide.",
]
def source(i):
    r=random.Random(SEED+i*10009)
    c=r.choice
    team=r.sample(TEAM,4)
    header=f"{c(LOC)} {c(SITE)} field notes, {c('January February March April May June July August September October November December'.split())} {r.randint(1,28)}, {r.randint(2018,2025)}"
    lines=[]
    for template in r.sample(TEMPLATES,r.randint(10,18)):
        place,other=r.sample(PLACES,2)
        plant,plant2=r.sample(PLANTS,2)
        lines.append(template.format(name=c(team),verb=c(VERBS),time=c(EVENT),bird=c(BIRDS),
            color=c(COL),item=c(ITEM),place=place,other=other,plant=plant,plant2=plant2,pos=c(POS),
            obs=c(OBS),count=r.randint(5,42),length=r.randint(45,180),small=r.randint(2,6),temp=r.randint(6,34)))
    return header+'\n\n'+'\n\n'.join(' '.join(lines[j:j+4]) for j in range(0,len(lines),4))+'\n'

SYN={v:opts for opts in [BIRDS,TEAM,PLANTS,ITEM,POS,COL,VERBS,EVENT] for v in opts}
def variants(base,n,r):
    """Use meaningful word replacements, accepting only complete 1..5 bit groups."""
    orig=simhash(base)
    slots=[m for m in re.finditer('[A-Za-z]+',base) if m[0] in SYN]
    for trial in range(8):
        group=[(base,orig)]
        for attempt in range(350):
            text=base
            for m in sorted(r.sample(slots,r.choice((1,1,2,2,3))),key=lambda q:-q.start()):
                to=r.choice(SYN[m[0]])
                text=text[:m.start()]+to+text[m.end():]
            fp=simhash(text)
            if all(1<=(fp^other).bit_count()<=5 for _,other in group):
                group.append((text,fp))
                if len(group)==n: return group
    raise ValueError('Could not form a calibrated near group')

def write_csv(path,rows):
    with path.open('w',encoding='utf8',newline='') as f:
        out=csv.DictWriter(f,fieldnames=rows[0].keys())
        out.writeheader(); out.writerows(rows)

def digest(b):
    return sha256(b).hexdigest()

def export(root,label,rows):
    d=root/label
    d.mkdir()
    rows.sort(key=lambda r:r['file'])
    truth=[]
    for row in rows:
        data=row['text'].encode('ascii')
        (d/row['file']).write_bytes(data)
        truth.append(dict(dataset=label,**{k:v for k,v in row.items() if k!='text'},
                          size_bytes=len(data),sha256=digest(data)))
    write_csv(root/(label+'.csv'),truth)
    print(label,dict(Counter(x['kind'] for x in rows)),flush=True)

def main(root, write_pool=True):
    root.mkdir(parents=True,exist_ok=False)
    r=random.Random(SEED)
    if write_pool:
        seen=set()
        with zipfile.ZipFile(root/'DUPLEX_23537_sources.zip','w',compression=zipfile.ZIP_DEFLATED) as z:
            for i in range(1,POOL+1):
                data=source(i).encode('ascii')
                h=digest(data)
                if h in seen: raise ValueError('Repeated source')
                seen.add(h)
                z.writestr(f'Sources_23537/source_{i:05}.txt',data)
    sources=iter(r.sample(range(1,POOL+1),POOL))
    for label,(total,exact,near) in PLAN.items():
        k=label[0]
        names=iter(r.sample([f'{k}_{i:04}.txt' for i in range(1,total+1)],total))
        records=[]
        def add(kind,gid,n):
            i=next(sources)
            base=source(i)
            entries=variants(base,n,r) if kind=='near' else [(base,0)]*n
            ref=next(names)
            for j,(text,fp) in enumerate(entries):
                records.append(dict(file=next(names) if j else ref,kind=kind,group=gid,group_size=n,
                    reference_file=ref,source_file=f'source_{i:05}.txt',
                    edits_from_reference=sum(x!=y for x,y in zip(re.findall(r'\w+',base),re.findall(r'\w+',text))),
                    bits_from_reference=(entries[0][1]^fp).bit_count(),text=text))
        for kind,counts in [('exact',exact),('near',near)]:
            index=0
            for n,c in enumerate(counts,2):
                for _ in range(c):
                    index+=1
                    add(kind,f'{k}-{kind[0].upper()}{index:03}',n)
        for _ in range(total-len(records)): add('single','',1)
        assert len(records)==total
        export(root,label,records)
        if label=='C_2000':
            alt=[dict(row) for row in records]
            singles=r.sample([row for row in alt if row['kind']=='single'],20)
            for j,(a,b) in enumerate(zip(singles[::2],singles[1::2]),44):
                a.update(kind='exact',group=f'C-E{j:03}',group_size=2)
                name=b['file']
                b.update(a); b['file']=name
            export(root,ALT,alt)
if __name__=='__main__':
    main(Path(sys.argv[1]))
