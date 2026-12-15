import numpy as np,json,os
from pathlib import Path
root=Path(__file__).resolve().parents[1]
os.chdir(root/'Intermediate/Voices')
Path('cache').mkdir(exist_ok=True)
vocab=json.load(open("config.json",encoding="utf8"))["vocab"]
styles=dict(np.load('voices-v1.0.bin'))
def line(key,text,v='am_puck',speed=1.04):
    ids=[0]+[vocab[c] for c in text]+[0]
    vec=styles[v][len(text)].ravel() if type(v)==str else sum(styles[voice][len(text)].ravel()*frac for voice,frac in v.items())
    print(key,speed,len(ids),*ids,*vec,file=out)
import csv,hashlib,struct,sys
league=root/'Content/League'
rows=list(csv.reader((league/'roster.tsv').open(encoding='utf-8-sig'),delimiter='\t'))
# Broad US broadcast pronunciations. Keys follow the school and published cap.
pronunciations="""
UCLA tˈaʊʃɚ kɑɹsəlˈɑd mˈɛɹəl sˈAʧi ʃˈɜɹlɑk lˈɑɹsən hˈinən
CAL klˈænsən pɛɹˈOni bɹˈaʊn ˌænʤəlˈɑpələs ˌinoʊˈeɪ ʃɑfɹˈɪɹ wˈɪljəmsən
STAN hˈɜɹzɚ ˈOl kɹɪlˈɑnəvɪʧ mɑθiˈɑpələs wˈu ˈɜɹləmɑnz ɹəzˈOlɪs-hˈɪl
USC hˈæɹəs kˈOnənt hˈænə ʤɔɹɡˈɑɹəs kˈOʧɚ jˈɛɹkəvɪʧ lˈOpɛz-duˈɑɹt
PRIN kˈOvɑʧ ˈæpəldɔɹn mˈɑɹsɪn koʊʒəkˈɑɹju stˈOθɑɹt fɹɑnˈuləvɪʧ ləsˈɪɹ
FORD mˈɑɡoʊni θˈɔɹsən tˈOt ʃtɹˈæsɚ kˈOjɪʧ tˈɑməs dˈɪk
LMU də-sˈuzə ˈælən smˈɪθ lˈʌŋ oʊbˈɑndoʊ bˈɑɹɪʧ bOnˈɑviə
LBSU wˈɪtstOn mˈʊɹ dəsˈɑ stˈænli fɹɪɡˈOlə-nəvˈɑɹO kɹˈupɪtsɚ ʃˈudɑɹ
UCD ʧˈɛlsəm pəlˈɑvɹə fˈIn kwˈɪk kəɹˈɛɹə ɹuˈɑnO ʤɪnˈOti
UCSD hˈɛɡəmən ˈAkɚstɹɑm bˌætəʧˈɑɹjə hˈæməndz buʤˈɛli ɹˈIt mˈɑɹtsɑlf
UCSB piəɹˈɛti ɹˈɔs bɹˈaʊn dæmbɹˈOʒə ʤˈɑnsən ObɹˈIən kənˈɛpə
CBU kˈɑɹsən bˈʌɡbi pˈɔɹtɪʃ ɪmbɹiˈOlO hˈɑfmən məkˈɔɹmɪk nˈutsO
UCI əsˈɑliən lˈOpɛz ɹˈɑzmən dˈAl fɹænsˈɪskO məɡˈæn bˈOmən
SCU ləbɹˈɔs ˌɑliˈɛti ˈɛŋz wˈɛltən bɹˈaʊn kəzˈɪnski hˈAzən
PAC kˈɪʃ tˈOməzi wˈɛnt kˌOməbˈɛjə pˈɑpəvɪʧ bˈidɚmən fɚnˈændɛz
SJSU ʤˈɑpjɑʃ kˈOhɑɹi mˈɑɹkɛz hˈɛɡədʊʃ kˈiθli doʊdˈʌnski ʦˈɛtkəvɪʧ
""".replace('-','~').replace('ʦ','ts')
lead={'am_michael':.55,'am_fenrir':.35,'am_puck':.1}
energy={'am_fenrir':.56,'am_puck':.28,'am_michael':.16}
analyst={'af_heart':.83,'af_kore':.17}
roster=[]
for row in pronunciations.strip().splitlines():
    school,*sounds=row.split()
    candidates=[x for x in rows if x[0]==school and x[1].isdigit()]
    assert len(sounds)==7
    for i,sound in enumerate(sounds):
        rec=next((x for x in candidates if int(x[1])==i+1),None) or next(x for x in candidates if int(x[1])>7)
        candidates.remove(rec)
        roster.append((school,str(i),rec[1],rec[2],sound.replace('~',' ')))
assert len(roster)==112
jobs=[]
def cue(key,ipa,voice=lead,rate=1.075):
    jobs.append((key,ipa,voice,rate))
for j,(school,slot,cap,name,s) in enumerate(roster):
    k=school+cap
    cue('name-'+k,s+'.')
    cue('score-'+k,[s+' skˈɔɹz!', 'ɡˈOl! '+s+'!',s+'! ˌɪts ˈɪn!',s+' pˌʊts ɪɾ ɪn!'][j%4],energy,.99)
    cue('take-'+k,[s+' tˌAks ðə bˈɔl.',s+' wɪð ɪt.',s+' ɪn pəzˈɛʃən.',s+' kəlˈɛkts.'][j%4])
    cue('pass-'+k,s+' pˈæsɪz tu',lead,1.11)
    cue('foul-'+k,s+' ɪz fˈaʊld bI',lead,1.11)
    cue('miss-'+k,[s+' ʃˈuts ɔf tˈɑɹɡət.',s+' mˈɪsɪz.',s+' ɔf tˈɑɹɡət.'][j%3])

# Standalone colour analysis, transitions and emphatic goal calls.
variants={
'roar':['wˌʌɾ ə fˈɪnɪʃ!','ˌʌnbəlˈivəbəl!','ɪts ˈɪn!','hˌi skˈɔɹz!','ˌæn ɪts ðˈɛɹ!','ˈO! wˌʌɾ ə ʃˈɑt!'],
'lead':['ðˌæt pʊts ðəm ɪn fɹˈʌnt.','ðˌA tAk ðə lˈid!','ðˌAɹ ə ɡˈOl əhˈɛd naʊ.'],
'tie':['wɪɹ ˌɔl skwˈɛɹ əɡˈɛn!','ænd wɪɹ tˈId!','bˈæk tu ˈivən.'],
'trail':['ðˌAɹ klˈOzɪŋ ðə ɡˈæp.','ðˌA ɡɛt wˈʌn bæk.','ðˌæt wəz ə bˈɪɡ ɡOl fɚ ðɛm.'],
'extend':['ðˌA stɹˈɛʧ ðə lˈid!','ənˈʌðɚ wʌn!','ðˌAɹ pˈʊlɪŋ əwˈA naʊ.'],
'extra':['ðˌA hˈæv ə plˈAɚ ədvˈæntɪʤ naʊ.','sˈɪks ɑn fˈIv.','ə ʧˈæns wɪð ði ˈɛkstɹə plˈAɚ.'],
'penalty':['ə fˈIv mˌiɾɚ pˈɛnəlti!','pˈɛnəlti θɹO!','ðˌAɹ ɡˈOɪŋ tu ðə fˈIv mˌiɾɚ lIn.'],
'steal':['stˈOlən bI','tˈAkən əwˈA bI','tˈɜɹnOvɚ!'],
'save':['sˈAvd bI','bˈɪɡ sˈAv!','dɪnˈId bI'],
'block':['blˈɑkt bI','ɡˈɹAt blˈɑk!','kˈɛpt aʊt bI'],
'post':['ɔf ðə fɹˈAm!','hˌi hɪts ðə wˈʊdwɜɹk!','sˌO klˈOs!'],
'restart':['bˌæk tʊ hˈæfwˌA.','ɹistˈɑɹt fɚ','bˌæk ɪn plˈA wɪð'],
'collect':['kəmz əwˈA wɪð ɪt.','hæz ðə bˈɔl.','tAks kəntɹˈOl.'],
'link':['fˈIndz','ɡˌɪvz ɪt tu','ˌOvɚ tu'],
'whistle':['fˈaʊld bI','dɹˌɔz ə fˈaʊl fɹəm','stˈɑpt ɪlˈiɡəli bI'],
'wide':['ʃˈuts ɔf tˈɑɹɡət.','mˌɪsɪz ðə mˈɑɹk.','kˌænt fˈInd ðə nˈɛt.'],
'finish':['bˌɛɹiz ɪt!','bˌits ðə kˈipɚ!','fˌIndz ðə nˈɛt!'],
}
for kind,lines in variants.items():
    for i,text in enumerate(lines):
        emphatic=kind in ('roar','finish','save','post','block')
        colour=kind in ('lead','tie','trail','extend','extra','penalty')
        cue(('shout' if kind=='roar' else kind)+str(i),text,analyst if colour else energy if emphatic else lead,.93 if emphatic else 1.035 if colour else 1.12)

def export():
    global out
    (league/'lineup.tsv').write_text(''.join('\t'.join(x[:4])+'\n' for x in roster),encoding='utf8')
    for worker in range(3):
        with open(str(worker)+'.txt','w') as out:
            for item in jobs[worker::3]:line(*item)
    with open('extras.txt','w') as out:
        for item in jobs[672:]:line(*item)
    with open('goals.txt','w') as out:
        for item in jobs:
            if item[0].startswith(('score-','shout')):line(*item)
    with open('reactions.txt','w') as out:
        for key,ipa,v,speed in jobs:
            if key in ('shout0','shout1','shout5'):line('new'+key,ipa,v,speed)
    print(len(jobs),'planned calls')
    if 'pack' in sys.argv:
        encode()

def encode():
    # Trim inference padding and match levels, retaining consonants at the joins.
    # Goal calls rise into the stressed syllable, with a quiet pool-deck reflection.
    target=league/'Audio/Booth.bin'
    with open('broadcast.tmp','wb') as bank:
        for key,ipa,voice,rate in jobs:
            raw=np.fromfile('cache/'+key+'.f32','<f4')
            if key in ('shout0','shout1','shout5'):
                raw=np.fromfile('cache/new'+key+'.f32','<f4')
            assert np.isfinite(raw).all(),key
            active=np.where(np.abs(raw)>.004)[0]
            a,b=active[0],active[-1]
            shout=key.startswith(('shout','score-','finish'))
            gap=.15 if key.startswith('score-') else .027
            x=raw[max(0,a-375):min(len(raw),b+int(24000*gap))].astype('float64')
            if shout:
                # Speed contour and dynamic emphasis vary over the delivery.
                t=np.linspace(0,1,len(x))
                bend=np.exp(-((t-(.67 if key.startswith('score') else .38))/.225)**2)
                speed=1.025+.158*bend+.028*np.sin(7.4*t)
                ix=np.cumsum(1./speed)
                x=np.interp(np.arange(ix[-1]),ix,x*(.91+.44*bend))
                for delay,level in [(867,.081),(1750,.042),(2950,.026)]:
                    x[delay:]+=x[:-delay]*level
            v=np.sqrt(np.mean(x*x))
            assert .10<len(x)/24000<4. and v>.001,key
            x=.88*np.tanh(x*(.259 if shout else .191)/v)
            x[:96]*=np.linspace(0,1,96)
            x[-225:]*=np.linspace(1,0,225)
            encoded=(x*32767).astype('<i2').tobytes()
            bank.write(struct.pack('<i',len(key))+key.encode('ascii')+struct.pack('<i',len(encoded))+encoded)
    import shutil
    shutil.copyfile('broadcast.tmp',target)
    print(target.stat().st_size,'bytes assembled')
export()
