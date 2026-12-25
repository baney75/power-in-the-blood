# Checks the packed Bible against the publisher's files without sharing any code with the packer:
#   pack dump > dump.txt && python3 verify.py USFM_DIR dump.txt
# Every chapter must have the same words, punctuation, paragraphs, verse numbers, footnotes and red
# letters. Runs of spaces count as one. Exits 1 on any difference.
import re,sys
U,dump=sys.argv[1:3]
B="GEN EXO LEV NUM DEU JOS JDG RUT 1SA 2SA 1KI 2KI 1CH 2CH EZR NEH EST JOB PSA PRO ECC SNG ISA JER LAM EZK DAN HOS JOL AMO OBA JON MIC NAM HAB ZEP HAG ZEC MAL MAT MRK LUK JHN ACT ROM 1CO 2CO GAL EPH PHP COL 1TH 2TH 1TI 2TI TIT PHM HEB JAS 1PE 2PE 1JN 2JN 3JN JUD REV".split()
ST=dict(zip("p q1 q2 b li1 li2 qr d s1 s2 r lf ms qa pc".split(),range(8,23)))
def src():
    for b in B:
        t=open(f"{U}/{b}.usfm",encoding='utf-8').read()
        for i,c in enumerate(re.split(r'\n\\c \d+ *',t)[1:],1):
            c=re.sub(r'\\add\*|\\add ','',c)
            c=re.sub(r'\\ref ([^|\\]*)(\|[^\\]*)?\\ref\*',r'\1',c)
            c=re.sub(r'\\fr [^\\]*','',c); c=re.sub(r'\\(ft|fqa) ?','',c)
            c=re.sub(r'\\fv (\d+)\\fv\*',r'[\1] ',c)
            c=re.sub(r'\\f \+ ?','{',c); c=re.sub(r' *\\f\*','}',c)
            c=c.replace('\\wj*','>').replace('\\wj ','<')
            c=re.sub(r'\\v (\d+) ?',r'^\1^',c)
            out=[]
            for l in c.split('\n'):
                l=l.strip()
                if not l: continue
                m=re.match(r'\\(\w+) ?',l); body=l[m.end():].strip(); assert '\\' not in body,(b,i,body)
                out.append((ST[m[1]],body))
            yield b,i,out
def dec(line):
    out=[];cur='';v=0;pw=False;st=[];glue=False;k=None
    for m in re.finditer(r'<(\d+)>|([^|]*)\|',line):
        if m[1] is None:
            w=m[2]; isw=w[:1].isalnum()
            if isw:
                if pw and not glue: cur+=' '
                pw=True
            else: pw=False
            glue=False; cur+=w; continue
        c=int(m[1])
        if c==0: glue=True
        elif c==1: st.append(pw);pw=False;cur+='{'
        elif c==2: pw=st.pop();cur+='}'
        elif c==3: cur+='<'
        elif c==4: cur+='>'
        elif c==5: v+=1;cur+=f'^{v}^'
        elif c==6: v+=1
        elif c==7: out.append((k,cur)); break
        else:
            if k is not None: out.append((k,cur))
            k=c;cur='';pw=False
    return out
strip=lambda s: re.sub(r'\{[^}]*\}','',re.sub(r'[<>]|\^\d+\^','',s))
notes=lambda s: re.findall(r'\{([^}]*)\}',re.sub(' +',' ',s))
nov=lambda s: re.sub(r' +([<>{}^])',r'\1',re.sub(r'([<>{}^]) +',r'\1',s))
n=bad=ver=wj=fn=0
for (b,i,a),line in zip(src(),open(dump,encoding='utf-8')):
    d=dec(line)
    n+=1
    if len(a)!=len(d): print('PARA COUNT',b,i,len(a),len(d)); bad+=1; continue
    for (k1,x),(k2,y) in zip(a,d):
        ver+=x.count('^')//2; wj+=x.count('<'); fn+=x.count('{')
        tx=re.sub(r' +',' ',strip(x)); ty=re.sub(r' +',' ',strip(y))
        if k1!=k2 or tx.strip()!=ty.strip() or notes(x)!=notes(y) or re.sub(r' ','',x)!=re.sub(r' ','',y):
            bad+=1
            if bad<12: print('DIFF',b,i,k1,k2,'\n  ',x[:300],'\n  ',y[:300])
print(f'{n} chapters, {ver} verses, {wj} red-letter spans, {fn} footnotes checked; {bad} differences')
sys.exit(bad>0 or n!=1189)
