"""Extract the revised PDF's actual drawing paths and text for native import."""
import json
import sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[3]
PROJECT=ROOT/'teensy-obd-can-logger'
CACHE=PROJECT/'build/flowchart-edit-dec02'
sys.path.insert(0,str(CACHE/'python-deps'))
import pymupdf as fitz

def point(p):return [float(p.x),float(p.y)]

def main():
    doc=fitz.open(PROJECT/'output/pdf/SkiDrive_Flowcharts_Clear_Wording.pdf')
    pages=[]
    for page in doc:
        assert not page.get_images(), 'Do not flatten source images into a page'
        shapes=[]
        drawings=page.get_drawings()
        skipped=set()
        for index,d in enumerate(drawings):
            if index in skipped:continue
            if d['type']=='f' and d.get('fill_opacity')==0:continue
            if d['type']=='s' and d.get('stroke_opacity')==0:continue
            original=d
            # Canva's PDF paints several node fills as a bounding rectangle
            # clipped by the node outline. Recover that exact outline from
            # the adjacent stroke instead of losing the clip on import.
            if d['type']=='f' and index+1<len(drawings):
                outline=drawings[index+1]
                if outline['type']=='s' and max(abs(a-b) for a,b in zip(d['rect'],outline['rect']))<0.2:
                    first=outline['items'][0][0]
                    geometry='diamond' if first=='qu' else 'roundRect' if first=='c' else 'rect' if first=='re' else None
                    if geometry:
                        shapes.append(dict(preset=geometry,rect=list(outline['rect']),
                                           fill=d['fill'],color=outline['color'],width=outline['width']))
                        skipped.add(index+1)
                        continue
                    d={**d,'items':outline['items'],'closePath':True}
            items=[]
            for item in d['items']:
                op=item[0]
                if op in ('l','c'):items.append([op]+[point(p) for p in item[1:]])
                elif op=='re':
                    r=item[1];points=[point(r.tl),point(r.tr),point(r.br),point(r.bl)]
                    if item[2]<0:points.reverse()
                    items.append(['polygon',points])
                elif op=='qu':
                    q=item[1];items.append(['polygon',[point(p) for p in [q.ul,q.ur,q.lr,q.ll]]])
                else:raise ValueError(op)
            chunks=[items]
            # Canva rasterizes some long open freeforms. Divide only those
            # paths into short editable pieces at their existing endpoints;
            # no point, bend or arrowhead is moved or synthesized.
            if d['type']=='s' and not d.get('closePath'):
                chunks=[];part=[];cost=0
                for item in items:
                    weight=8 if item[0]=='c' else 1
                    if part and cost+weight>9:
                        chunks.append(part);part=[];cost=0
                    part.append(item);cost+=weight
                if part:chunks.append(part)
            for chunk in chunks:
                rect=list(d['rect'])
                if len(chunks)>1:
                    points=[p for item in chunk for p in item[1:]]
                    rect=[min(p[0] for p in points),min(p[1] for p in points),
                          max(p[0] for p in points),max(p[1] for p in points)]
                shapes.append(dict(items=chunk,rect=rect,type=d['type'],
                                   color=d.get('color'),fill=d.get('fill'),width=d.get('width'),
                                   close=d.get('closePath'),seqno=d['seqno']))
        text=[]
        for block in page.get_text('dict')['blocks']:
            if block['type']!=0:continue
            for line in block['lines']:
                for s in line['spans']:
                    if not s['text'].strip():continue
                    text.append(dict(text=s['text'],bbox=list(s['bbox']),origin=list(s['origin']),
                                     size=s['size'],font=s['font'],color=s['color'],flags=s['flags']))
        pages.append(dict(width=page.rect.width,height=page.rect.height,shapes=shapes,text=text))
    (CACHE/'native-vectors.json').write_text(json.dumps(pages,ensure_ascii=False),encoding='utf-8')
    print(json.dumps(dict(pages=len(pages),paths=sum(len(p['shapes']) for p in pages),
                          text_spans=sum(len(p['text']) for p in pages))))

if __name__=='__main__':main()
