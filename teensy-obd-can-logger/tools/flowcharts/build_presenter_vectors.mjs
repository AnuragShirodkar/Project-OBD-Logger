// Reproduce the user's PDF geometry as individually editable native objects.
import fs from 'node:fs/promises';
import path from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)),'../..');
const modules=process.argv[2];
const {Presentation,PresentationFile,registerPdfFontFace}=await import(pathToFileURL(path.join(modules,'@oai/artifact-tool/dist/artifact_tool.mjs')));
for(const [weight,file] of [[400,'arial.ttf'],[700,'arialbd.ttf']])registerPdfFontFace({family:'Arial',weight,style:'normal',source:new Uint8Array(await fs.readFile('C:/Windows/Fonts/'+file))});
const cache=path.join(root,'build/flowchart-edit-dec02');
const pages=JSON.parse(await fs.readFile(path.join(cache,'native-vectors.json'),'utf8'));
const audit=JSON.parse(await fs.readFile(path.join(root,'docs/flowcharts/presenter-revision-2026-12-02/wording-changes.json'),'utf8'));
const scale=4/3;
const deck=Presentation.create({slideSize:{width:1024,height:768}});
const rgb=c=>!c?'none':'#'+c.map(x=>Math.round(x*255).toString(16).padStart(2,'0')).join('');
function strokeOutlines(d){
  const paths=[];let current=[];
  for(const item of d.items){
    if(!['l','c'].includes(item[0]))return null;
    const start=item[1];
    if(!current.length||Math.hypot(current.at(-1)[0]-start[0],current.at(-1)[1]-start[1])>0.02){
      if(current.length>1)paths.push(current);current=[start];
    }
    if(item[0]==='l')current.push(item[2]);
    else for(let n=1;n<=8;n++){
      const t=n/8,u=1-t;
      current.push([0,1].map(k=>u*u*u*item[1][k]+3*u*u*t*item[2][k]+3*u*t*t*item[3][k]+t*t*t*item[4][k]));
    }
  }
  if(current.length>1)paths.push(current);
  const half=(d.width||0.75)/2;
  return paths.map(points=>{
    const ns=points.slice(1).map((q,i)=>{const p=points[i],dx=q[0]-p[0],dy=q[1]-p[1],l=Math.hypot(dx,dy)||1;return[-dy/l,dx/l];});
    const left=[],right=[];
    for(let i=0;i<points.length;i++){
      let n=ns[Math.min(i,ns.length-1)],amount=half;
      if(i>0&&i<points.length-1){const before=ns[i-1],after=ns[i],sum=[before[0]+after[0],before[1]+after[1]],l=Math.hypot(...sum);
        if(l>0.00001){n=sum.map(x=>x/l);amount=Math.min(half/Math.max(0.1,n[0]*after[0]+n[1]*after[1]),half*10);}}
      left.push([points[i][0]+n[0]*amount,points[i][1]+n[1]*amount]);
      right.push([points[i][0]-n[0]*amount,points[i][1]-n[1]*amount]);
    }
    return left.concat(right.reverse());
  });
}
for(const [i,page] of pages.entries()){
  const slide=deck.slides.add();slide.background.fill='#ffffff';
  for(const [j,d] of page.shapes.entries()){
    // Canva drops strokes on some imported open custom paths. Represent their
    // visible stroke area as a native filled outline instead. Cubics are
    // sampled at 8 steps per segment for Canva's native path complexity limit.
    if(!d.preset&&d.type==='s'){
      const outlines=strokeOutlines(d);
      if(outlines){
        for(const [part,pts] of outlines.entries()){
          const minx=Math.min(...pts.map(p=>p[0])),miny=Math.min(...pts.map(p=>p[1]));
          const width=Math.max(0.02,(Math.max(...pts.map(p=>p[0]))-minx)*scale);
          const height=Math.max(0.02,(Math.max(...pts.map(p=>p[1]))-miny)*scale);
          const pp=pts.map(([x,y])=>({x:(x-minx)*scale,y:(y-miny)*scale}));
          const commands=[{moveTo:pp[0]},...pp.slice(1).map(p=>({lineTo:p})),{close:{}}];
          slide.shapes.add({name:`Arrow-outline-${i+1}-${j+1}-${part}`,geometry:'custom',
            position:{left:minx*scale,top:miny*scale,width,height},fill:rgb(d.color),
            line:{style:'solid',fill:'none',width:0},customPaths:[{width,height,commands}]});
        }
        continue;
      }
    }
    const [x0,y0,x1,y1]=d.rect;
    const width=Math.max(0.02,(x1-x0)*scale),height=Math.max(0.02,(y1-y0)*scale);
    if(d.preset){
      slide.shapes.add({name:`PDF-node-${i+1}-${j+1}`,geometry:d.preset,
        position:{left:x0*scale,top:y0*scale,width,height},fill:rgb(d.fill),
        line:{style:'solid',fill:rgb(d.color),width:(d.width||0)*scale}});
      continue;
    }
    const p=([x,y])=>({x:(x-x0)*scale,y:(y-y0)*scale});
    const commands=[];let end=null;
    const move=q=>{if(!end||Math.hypot(end[0]-q[0],end[1]-q[1])>0.02)commands.push({moveTo:p(q)});};
    for(const item of d.items){
      if(item[0]==='polygon'){
        commands.push({moveTo:p(item[1][0])});
        for(const q of item[1].slice(1))commands.push({lineTo:p(q)});
        commands.push({close:{}});end=null;
      }else if(item[0]==='l'){
        move(item[1]);commands.push({lineTo:p(item[2])});end=item[2];
      }else if(item[0]==='c'){
        move(item[1]);const a=p(item[2]),b=p(item[3]),c=p(item[4]);
        commands.push({cubicBezTo:{x1:a.x,y1:a.y,x2:b.x,y2:b.y,x:c.x,y:c.y}});end=item[4];
      }
    }
    if(d.close&&end)commands.push({close:{}});
    slide.shapes.add({name:`PDF-path-${i+1}-${j+1}`,geometry:'custom',
      position:{left:x0*scale,top:y0*scale,width,height},
      fill:d.type.includes('f')?rgb(d.fill):'none',
      line:{style:'solid',fill:d.type.includes('s')?rgb(d.color):'none',width:(d.width||0)*scale},
      customPaths:[{width,height,commands}]});
  }
  for(const [j,t] of page.text.entries()){
    const [x0,y0,x1,y1]=t.bbox;
    const isHeading=(t.flags&16)!==0&&t.size>12;
    const sh=slide.shapes.add({name:isHeading?'Title':`PDF-text-${i+1}-${j+1}`,geometry:'textbox',
      position:{left:x0*scale,top:y0*scale,width:(x1-x0)*scale*1.15+4,height:(y1-y0)*scale+3},
      fill:'none',line:{style:'solid',fill:'none',width:0}});
    sh.text=t.text;
    sh.text.style={fontSize:`${Math.round(t.size*2)/2}pt`,typeface:'Arial',color:'#'+t.color.toString(16).padStart(6,'0'),
      bold:(t.flags&16)!==0,alignment:'left',verticalAlignment:'top',wrap:'none',autoFit:'none',insets:0,lineSpacing:1};
  }
  const changes=audit.labels.filter(x=>x.page===i+1);
  slide.speakerNotes.text='Original implementation labels retained for reference:\n\n'+changes.map(x=>x.old.replaceAll('\n',' ')).join('\n');
  console.log(`Page ${i+1}: ${page.shapes.length} native paths; ${page.text.length} editable text spans`);
}
await (await PresentationFile.exportPptx(deck)).save(path.join(cache,'presenter-native-draft.pptx'));
// A PDF mirror lets us compare the geometry of the editable import source.
const pdf=await deck.export({format:'pdf'});
await fs.writeFile(path.join(cache,'presenter-native-preview.pdf'),new Uint8Array(await pdf.arrayBuffer()));
for(const index of [5,6,34]){
  const png=await deck.export({slide:deck.slides.items[index],format:'png',scale:1.2});
  await fs.writeFile(path.join(cache,`native-preview-${index+1}.png`),new Uint8Array(await png.arrayBuffer()));
}
console.log('Native vector import file and previews exported');
