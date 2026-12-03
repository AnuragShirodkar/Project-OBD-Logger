"""Check all guide blocks against the PDF and render every page for review."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PROJECT = ROOT / 'teensy-obd-can-logger'
sys.path.insert(0, str(PROJECT / 'build/flowchart-edit-dec02/python-deps'))
import pymupdf as fitz
from PIL import Image, ImageDraw
from docx import Document

DEST = PROJECT / 'docs/flowcharts/presenter-guide-2026-12-03'
CACHE = PROJECT / 'build/presenter-guide-dec03'
CACHE.mkdir(parents=True, exist_ok=True)
manifest = json.loads((DEST / 'block-coverage.json').read_text(encoding='utf-8'))
pdf = fitz.open(DEST / 'SkiDrive_All_41_Slides_Presenter_Guide.pdf')
word = Document(DEST / 'SkiDrive_All_41_Slides_Presenter_Guide.docx')
text = '\n'.join(p.get_text() for p in pdf)
word_text = '\n'.join(p.text for p in word.paragraphs)
missing = []
for block in manifest['coverage']:
    code = f"{block['slide']:02d}.{block['block']:02d}"
    if code not in text or block['label'] not in word_text or block['explanation'] not in word_text:
        missing.append(code)
assert not missing, missing
assert manifest['slide_count'] == 41 and manifest['labelled_block_count'] == 484
assert all(re.search(rf'Slide {n:02d}\b', text) for n in range(1, 42))
assert not any(s in word_text for s in ['TODO', 'TBD', 'INSERT HERE'])
out_of_bounds = []
short_pages = []
font_names = set()
for i, page in enumerate(pdf, 1):
    if len(page.get_text().split()) < 70:
        short_pages.append(i)
    for b in page.get_text('dict')['blocks']:
        if b['type'] != 0:
            continue
        for line in b['lines']:
            for span in line['spans']:
                font_names.add(span['font'])
                x0, y0, x1, y1 = span['bbox']
                if x0 < 35 or y0 < 20 or x1 > page.rect.width - 35 or y1 > page.rect.height - 20:
                    out_of_bounds.append({'page': i, 'text': span['text'], 'bbox': span['bbox']})
    page.get_pixmap(matrix=fitz.Matrix(1, 1), alpha=False).save(CACHE / f'page-{i:02d}.png')
assert not out_of_bounds, out_of_bounds
assert not short_pages, short_pages
# Pair native 72-dpi pages without scaling them, preserving 100% render pixels.
for i in range(1, len(pdf) + 1, 2):
    canvas = Image.new('RGB', (1224, 824), '#cccccc')
    draw = ImageDraw.Draw(canvas)
    for j in range(i, min(i + 2, len(pdf) + 1)):
        im = Image.open(CACHE / f'page-{j:02d}.png').convert('RGB')
        canvas.paste(im, ((j-i)*612, 25))
        draw.text(((j-i)*612+10, 6), f'Guide page {j}', fill='black')
    canvas.save(CACHE / f'review-{(i+1)//2:02d}.png')
report = {
    'pages': len(pdf), 'slides': 41, 'explained_blocks': 484,
    'missing_blocks': missing, 'out_of_page_text': out_of_bounds,
    'pages_below_70_words': short_pages, 'fonts': sorted(font_names),
    'render_method': 'Microsoft Word native PDF export; every page rasterized at 72 dpi',
    'visual_review': 'Pending every-page review',
    'firmware_or_diagram_changes': False,
}
(DEST / 'verification.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print(json.dumps(report))
