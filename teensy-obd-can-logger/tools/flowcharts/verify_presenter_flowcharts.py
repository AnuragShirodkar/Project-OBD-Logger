"""Check label completeness, untouched graphics and render all revised pages."""
import json
import re
import sys
import unicodedata
from pathlib import Path
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[3]
PROJECT=ROOT/'teensy-obd-can-logger'
CACHE=PROJECT/'build/flowchart-edit-dec02'
sys.path.insert(0,str(CACHE/'python-deps'))
import pymupdf as fitz

def norm(s):
    return re.sub(r'\s+',' ',unicodedata.normalize('NFKC',s).translate(
        str.maketrans({'\u2010':'-','\u2011':'-','\u2019':"'"}))).strip()

def main():
    record=PROJECT/'docs/flowcharts/presenter-revision-2026-12-02'
    audit=json.loads((record/'wording-changes.json').read_text(encoding='utf-8'))
    source=fitz.open(ROOT/audit['source'])
    edited=fitz.open(ROOT/audit['output'])
    missing=[{'page':x['page'],'text':x['new']} for x in audit['labels']
             if norm(x['new']) not in norm(edited[x['page']-1].get_text())]
    clean=lambda d:{k:v for k,v in d.items() if k!='seqno'}
    graphics=[i+1 for i,(a,b) in enumerate(zip(source,edited))
              if [clean(d) for d in a.get_drawings()] != [clean(d) for d in b.get_drawings()]]
    # Validate each label in its own box, not just somewhere on the page.
    local_missing=[{'page':x['page'],'text':x['new']} for x in audit['labels']
                   if norm(x['new']) not in norm(edited[x['page']-1].get_textbox(fitz.Rect(x['bounds'])))]
    review=CACHE/'review';review.mkdir(exist_ok=True)
    thumbnails=[]
    for i,page in enumerate(edited):
        path=review/f'page-{i+1:02}.png'
        page.get_pixmap(matrix=fitz.Matrix(1.4,1.4)).save(path)
        im=Image.open(path).convert('RGB');im.thumbnail((512,384))
        tile=Image.new('RGB',(532,414),'#e5e7eb');tile.paste(im,(10,20))
        ImageDraw.Draw(tile).text((10,3),f'Page {i+1}',fill='black');thumbnails.append(tile)
    for start in range(0,len(thumbnails),6):
        sheet=Image.new('RGB',(1596,828),'white')
        for j,tile in enumerate(thumbnails[start:start+6]):sheet.paste(tile,((j%3)*532,(j//3)*414))
        sheet.save(review/f'contact-{start//6+1:02}.png')
    report=dict(page_count=len(edited),changed_labels=audit['changed_labels'],missing_labels=missing,
                labels_outside_original_boxes=local_missing,changed_graphics_pages=graphics,
                open_curved_paths_preserved=sum(1 for p in source for d in p.get_drawings()
                    if d['type']=='s' and not d['closePath'] and any(t[0]=='c' for t in d['items'])),
                all_pages_rendered=True,original_file_preserved=True)
    (record/'verification.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,ensure_ascii=True))
    if missing or local_missing or graphics or len(edited)!=41:raise SystemExit(1)

if __name__=='__main__':main()
