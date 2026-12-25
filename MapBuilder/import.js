// The Map Builder's picture import: shrink a picture, then give it the map's 16 colors (PALETTE in art.js). The shrinking is the Sprite
// Squeezer's (workspace, sources/color-art/squeezer). No page in here: the window is in index.html (importWindow). Check: node tools/importtest.js
const labOf = (r, g, b) => {   // OKLab: distances in it are close to what the eye sees
  [r, g, b] = [r, g, b].map(v => (v /= 255) <= .04045 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4);
  const l = Math.cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b), m = Math.cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b), s = Math.cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
  return [.2104542553 * l + .793617785 * m - .0040720468 * s, 1.9779984951 * l - 2.428592205 * m + .4505937099 * s, .0259040371 * l + .7827717662 * m - .808675766 * s];
};
const LAB = PALETTE.map(c => labOf(...c)), GRAYS = [0, 1, 8, 9];   // black, light gray, dark gray, white: a gray pixel takes one of these, no green or brown
const isGray = (r, g, b) => { const p = labOf(r, g, b); return Math.hypot(p[1], p[2]) < .01; };
const MATCH = { near: [1, 1], light: [4, .25], hue: [.35, 3] };   // how much a difference in brightness and in color counts
function matcher(how, off) {   // (r, g, b, gray) to the number of the best map color. off: a Set of colors left out
  const [wl, wc] = MATCH[how], use = PALETTE.map((_, i) => i).filter(i => !off.has(i)), grays = use.filter(i => GRAYS.includes(i)), seen = new Map();
  return (r, g, b, gray = isGray(r, g, b)) => {
    r = Math.round(r); g = Math.round(g); b = Math.round(b);
    const id = (r << 16 | g << 8 | b) * 2 + (gray ? 1 : 0); let q = seen.get(id);
    if (q === undefined) {
      const p = labOf(r, g, b), far = c => wl * (c[0] - p[0]) ** 2 + wc * ((c[1] - p[1]) ** 2 + (c[2] - p[2]) ** 2);
      q = (gray && grays.length ? grays : use).reduce((n, i) => far(LAB[i]) < far(LAB[n]) ? i : n); seen.set(id, q);
    }
    return q;
  };
}
const SPREAD = { smooth: [[1, 0, 7 / 16], [-1, 1, 3 / 16], [0, 1, 5 / 16], [1, 1, 1 / 16]],   // Floyd and Steinberg
  light: [[1, 0, 1 / 8], [2, 0, 1 / 8], [-1, 1, 1 / 8], [0, 1, 1 / 8], [1, 1, 1 / 8], [0, 2, 1 / 8]] };   // Atkinson
const BAYER = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
function colorize({ w, h, has, col, pick }, nearest, dither, strength) {   // small colors to map colors: the bytes of a w x h picture
  const out = new Uint8ClampedArray(w * h * 4), a = Float32Array.from(col), clip = v => Math.max(0, Math.min(255, v)), spread = SPREAD[dither];
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const c = y * w + x, i = c * 3; if (!has[c]) continue;
    const o = dither === 'pattern' ? ((BAYER[(y & 3) * 4 + (x & 3)] + .5) / 16 - .5) * strength * 112 : dither === 'checker' ? ((x + y) & 1 ? 36 : -36) * strength : 0;
    const v = [clip(a[i] + o), clip(a[i + 1] + o), clip(a[i + 2] + o)];
    const q = PALETTE[!dither && pick ? pick[c] : nearest(...v, isGray(col[i], col[i + 1], col[i + 2]))];
    out.set([...q, 255], c * 4);
    if (spread) for (const [dx, dy, f] of spread) {
      const X = x + dx, Y = y + dy; if (X < 0 || X >= w || Y >= h) continue;
      for (let j = 0; j < 3; j++) a[(Y * w + X) * 3 + j] += (v[j] - q[j]) * f * Math.min(1, strength * 1.6);
    }
  }
  return out;
}
function adjust(d, bright, contrast, sat) {   // each -50 to 50 and more, 0: as it is
  if (!bright && !contrast && !sat) return;
  const b = bright * 2.55, k = 1 + contrast / 100, s = 1 + sat / 100;
  for (let i = 0; i < d.length; i += 4) { const g = .299 * d[i] + .587 * d[i + 1] + .114 * d[i + 2]; for (let j = 0; j < 3; j++) d[i + j] = (g + (d[i + j] - g) * s - 128) * k + 128 + b; }
}

// ---- From the Sprite Squeezer ----
const Detail = .7, clamp = (v, a, b) => Math.min(b, Math.max(a, v));
const mk = (w, h) => { const c = document.createElement('canvas'); c.width = Math.max(1, w); c.height = Math.max(1, h); return c; };
const cx = c => c.getContext('2d', { willReadFrequently: true });
function removeBg(src,tol){
  const W=src.width,H=src.height,c=cx(src),img=c.getImageData(0,0,W,H),d=img.data;
  const corners=[0,W-1,(H-1)*W,H*W-1].map(p=>[d[p*4],d[p*4+1],d[p*4+2]]);
  let bg=corners[0]; const avg=[0,1,2].map(k=>corners.reduce((s,q)=>s+q[k],0)/4);
  if(corners.every(q=>Math.hypot(q[0]-avg[0],q[1]-avg[1],q[2]-avg[2])<40)) bg=avg;
  const thr=tol*tol; const seen=new Uint8Array(W*H); const stack=new Int32Array(W*H); let sp=0;
  const match=p=>{const i=p*4,a=d[i]-bg[0],b=d[i+1]-bg[1],e=d[i+2]-bg[2];return a*a+b*b+e*e<=thr;};
  const push=p=>{if(!seen[p]&&match(p)){seen[p]=1;stack[sp++]=p;}};
  for(let x=0;x<W;x++){push(x);push((H-1)*W+x);}
  for(let y=0;y<H;y++){push(y*W);push(y*W+W-1);}
  while(sp){const p=stack[--sp];d[p*4+3]=0;const x=p%W;
    if(x>0)push(p-1); if(x<W-1)push(p+1); if(p>=W)push(p-W); if(p<W*H-W)push(p+W);}
  const out=mk(W,H); cx(out).putImageData(img,0,0); return out;
}
function bboxOf(cv){
  const W=cv.width,H=cv.height,d=cx(cv).getImageData(0,0,W,H).data;
  let x0=W,y0=H,x1=-1,y1=-1;
  for(let y=0;y<H;y++)for(let x=0;x<W;x++){ if(d[(y*W+x)*4+3]>16){ if(x<x0)x0=x; if(x>x1)x1=x; if(y<y0)y0=y; if(y>y1)y1=y; } }
  if(x1<0) return {x:0,y:0,w:W,h:H,empty:true};
  return {x:x0,y:y0,w:x1-x0+1,h:y1-y0+1};
}
function resizeTo(src,sx,sy,sw,sh,dw,dh){
  let cur=mk(sw,sh); let c=cx(cur); c.drawImage(src,sx,sy,sw,sh,0,0,sw,sh);
  let cw=sw,ch=sh;
  while(cw>=dw*2||ch>=dh*2){
    const nw=cw>=dw*2?Math.max(dw,Math.ceil(cw/2)):cw, nh=ch>=dh*2?Math.max(dh,Math.ceil(ch/2)):ch;
    const nx=mk(nw,nh); const n=cx(nx); n.imageSmoothingEnabled=true; n.imageSmoothingQuality='high'; n.drawImage(cur,0,0,cw,ch,0,0,nw,nh);
    cur=nx;cw=nw;ch=nh;
  }
  if(cw!==dw||ch!==dh){const nx=mk(dw,dh);const n=cx(nx);n.imageSmoothingEnabled=true;n.imageSmoothingQuality='high';n.drawImage(cur,0,0,cw,ch,0,0,dw,dh);cur=nx;}
  return cur;
}

function cellColors(wk,how,nearest){
  const {ow,oh,S:Sx,Wc,d,m}=wk, n=ow*oh, area=Sx*Sx, has=new Uint8Array(n), box=new Float32Array(n*3), sq=new Float32Array(n*3);
  const each=(c,fn)=>{const ox=c%ow,oy=(c-ox)/ow;for(let sy=0;sy<Sx;sy++){let p=(oy*Sx+sy)*Wc+ox*Sx;for(let sx=0;sx<Sx;sx++,p++) if(m[p]) fn(p*4,p);}};
  for(let c=0;c<n;c++){let k=0;each(c,i=>{k++;for(let j=0;j<3;j++){box[c*3+j]+=d[i+j];sq[c*3+j]+=d[i+j]*d[i+j];}});
    if(k&&k>=area/2){has[c]=1;for(let j=0;j<3;j++){box[c*3+j]/=k;sq[c*3+j]/=k;}}}
  const near=(c,fn)=>{const x=c%ow,y=(c-x)/ow;let k=0;for(let b=-1;b<2;b++)for(let a=-1;a<2;a++){const X=x+a,Y=y+b;if(X>=0&&Y>=0&&X<ow&&Y<oh&&has[Y*ow+X]){fn(Y*ow+X);k++;}}return k;};
  let out=box, pick=null;
  if(how==='sharp'){                              // the map color most of the samples are nearest to, one that stands out weighs more. Its samples' average, and the color itself in pick
    out=new Float32Array(n*3); pick=new Int8Array(n).fill(-1);
    for(let c=0;c<n;c++) if(has[c]){
      const g=new Map(), mean=[0,0,0]; let k=0;
      each(c,i=>{const q=nearest(d[i],d[i+1],d[i+2]); let e=g.get(q); if(!e) g.set(q,e=[0,0,0,0]); e[0]+=d[i];e[1]+=d[i+1];e[2]+=d[i+2];e[3]++;});
      for(const [q,e] of g){k+=e[3]; for(let j=0;j<3;j++) mean[j]+=LAB[q][j]*e[3];}
      let bw=-1; for(const [q,e] of g){const w=e[3]*(1+Detail*Math.min(1.5,Math.hypot(...LAB[q].map((v,j)=>v-mean[j]/k))*2.5)); if(w>bw){bw=w;pick[c]=q;for(let j=0;j<3;j++) out[c*3+j]=e[j]/e[3];}}
    }
  } else if(how==='dpid'){                               // Weber et al. 2016: samples unlike their surroundings weigh more
    out=new Float32Array(n*3);
    for(let c=0;c<n;c++) if(has[c]){
      const r=[0,0,0], k=near(c,q=>{for(let j=0;j<3;j++) r[j]+=box[q*3+j];}); let t=0; r.forEach((v,j)=>r[j]=v/k);
      each(c,i=>{const w=Math.pow(Math.hypot(d[i]-r[0],d[i+1]-r[1],d[i+2]-r[2])/442,Detail)+1e-6;t+=w;for(let j=0;j<3;j++) out[c*3+j]+=d[i+j]*w;});
      for(let j=0;j<3;j++) out[c*3+j]/=t;
    }
  } else if(how==='ssim'){                        // Oeztireli and Gross 2015: keeps the local contrast the average loses
    const M=new Float32Array(n*3), K=new Float32Array(n*3); out=new Float32Array(n*3);
    for(let c=0;c<n;c++) if(has[c]) for(let j=0;j<3;j++){
      let a=0,e=0,lo=0; const k=near(c,q=>{a+=box[q*3+j];e+=sq[q*3+j];}); a/=k;e/=k; near(c,q=>{lo+=(box[q*3+j]-a)**2;}); lo/=k;
      M[c*3+j]=a; K[c*3+j]=lo>1?Math.min(4,Math.sqrt(Math.max(0,e-a*a)/lo)):0;
    }
    for(let c=0;c<n;c++) if(has[c]) for(let j=0;j<3;j++){
      let v=0; const k=near(c,q=>{v+=M[q*3+j]+K[q*3+j]*(box[c*3+j]-M[q*3+j]);}); out[c*3+j]=clamp(box[c*3+j]+(v/k-box[c*3+j])*1,0,255);
    }
  } else if(how==='kcent'){                       // the biggest of 3 color groups inside the pixel
    out=new Float32Array(n*3);
    for(let c=0;c<n;c++) if(has[c]){
      const P=[]; each(c,i=>P.push([d[i],d[i+1],d[i+2]])); P.sort((a,b)=>(a[0]*3+a[1]*6+a[2])-(b[0]*3+b[1]*6+b[2]));
      let C=[1,3,5].map(i=>P[Math.floor(i*P.length/6)].slice()), N;
      for(let it=0;it<5;it++){const s=C.map(()=>[0,0,0,0]);
        for(const p of P){let b=0,bd=1e12;C.forEach((q,i)=>{const e=(p[0]-q[0])**2+(p[1]-q[1])**2+(p[2]-q[2])**2;if(e<bd){bd=e;b=i;}});const z=s[b];z[0]+=p[0];z[1]+=p[1];z[2]+=p[2];z[3]++;}
        C=C.map((q,i)=>s[i][3]?s[i].slice(0,3).map(v=>v/s[i][3]):q); N=s.map(z=>z[3]);}
      out.set(C[N.indexOf(Math.max(...N))],c*3);
    }
  } else if(how==='slic'){                        // Gerstner et al. 2012: the pixels bend to the shapes
    const C=new Float32Array(n*5), f=(30/Sx)**2;
    for(let c=0;c<n;c++){C.set(box.subarray(c*3,c*3+3),c*5);C[c*5+3]=(c%ow+.5)*Sx;C[c*5+4]=(Math.floor(c/ow)+.5)*Sx;}
    for(let it=0;it<6;it++){
      const s=new Float64Array(n*6);
      for(let c=0;c<n;c++) each(c,(i,p)=>{const X=p%Wc,Y=(p-X)/Wc;let b=-1,bd=1e12;
        near(c,q=>{const o=q*5,e=(d[i]-C[o])**2+(d[i+1]-C[o+1])**2+(d[i+2]-C[o+2])**2+((X-C[o+3])**2+(Y-C[o+4])**2)*f;if(e<bd){bd=e;b=q;}});
        if(b>=0){const o=b*6;s[o]+=d[i];s[o+1]+=d[i+1];s[o+2]+=d[i+2];s[o+3]+=X;s[o+4]+=Y;s[o+5]++;}});
      for(let c=0;c<n;c++) if(s[c*6+5]) for(let j=0;j<5;j++) C[c*5+j]=s[c*6+j]/s[c*6+5];
      const Q=C.slice();                           // keep the grid regular
      for(let c=0;c<n;c++){const x=c%ow; if(!has[c]||x<1||x>ow-2||c<ow||c>=n-ow) continue; const q=[c-1,c+1,c-ow,c+ow]; if(q.every(v=>has[v])) for(let j=3;j<5;j++) C[c*5+j]=.6*Q[c*5+j]+.1*q.reduce((a,v)=>a+Q[v*5+j],0);}
    }
    out=new Float32Array(n*3); for(let c=0;c<n;c++) for(let j=0;j<3;j++) out[c*3+j]=C[c*5+j];
  } else if(how==='edge'){                        // PixelOE: the pixel takes its darkest or lightest part where that carries the shape
    out=new Float32Array(n*3);
    for(let c=0;c<n;c++) if(has[c]){
      const P=[]; each(c,i=>P.push([0.299*d[i]+0.587*d[i+1]+0.114*d[i+2],d[i],d[i+1],d[i+2]])); P.sort((a,b)=>a[0]-b[0]);
      const k=P.length, med=P[k>>1][0], mean=P.reduce((s,p)=>s+p[0],0)/k, lo=P[0][0], hi=P[k-1][0];
      const e=Math.max(1,Math.round(k*.15)), S0=med>mean&&hi-med<med-lo?P.slice(0,e):med<mean&&hi-med>med-lo?P.slice(-e):P.slice(Math.floor(k*.35),Math.ceil(k*.65)+1);
      for(let j=0;j<3;j++) out[c*3+j]=S0.reduce((s,p)=>s+p[j+1],0)/S0.length;
    }
  }
  return {w:ow,h:oh,has,col:out,pick};
}

// ---- One file of the import. o: { width, how, match, off, dither, strength, bright, contrast, sat, bg }, width and bg null: each file's own ----
const SPRITE_MAX = [1600, 900];   // nothing bigger than the largest map's picture could ever show
function importFile(name, img) {
  const k = Math.min(1, 2048 / Math.max(img.width, img.height)), src = mk(Math.round(img.width * k), Math.round(img.height * k)), x = cx(src);
  x.imageSmoothingQuality = 'high'; x.drawImage(img, 0, 0, src.width, src.height);
  const W = src.width, H = src.height, d = x.getImageData(0, 0, W, H).data; let holes = 0, fits = true;
  const inMap = new Set(PALETTE.map(([r, g, b]) => r << 16 | g << 8 | b));
  for (let i = 0; i < d.length; i += 4) { if (d[i + 3] < 250) holes++; if (fits && d[i + 3] >= 128) fits = inMap.has(d[i] << 16 | d[i + 1] << 8 | d[i + 2]); }
  const corners = [0, W - 1, (H - 1) * W, H * W - 1].map(p => d.slice(p * 4, p * 4 + 3)), big = Math.max(W, H) > 256;
  const plain = !fits && corners.every(q => Math.hypot(q[0] - corners[0][0], q[1] - corners[0][1], q[2] - corners[0][2]) < 24);   // one color in all corners: a background
  return { name, w: img.width, h: img.height, src, alpha: holes > W * H * .002, plain, big, cut: {} };
}
const cutsBg = (f, o) => !f.alpha && (o.bg ?? f.plain);
function importBase(f, o) {   // the picture without its background, and the part of it that counts
  const key = cutsBg(f, o) ? 'bg' : 'all';
  return f.cut[key] ??= (() => { const src = key === 'bg' ? removeBg(f.src, 28) : f.src; return { src, box: key === 'bg' || (f.alpha && f.big) ? bboxOf(src) : { x: 0, y: 0, w: src.width, h: src.height } }; })();
}
function importWidth(f, o) {   // [the width it gets, the most it can have]
  const b = importBase(f, o).box, most = Math.max(1, Math.min(b.w, SPRITE_MAX[0], Math.floor(SPRITE_MAX[1] * b.w / b.h))), long = Math.max(b.w, b.h);
  return [Math.min(most, o.width ?? (long > 256 ? Math.max(1, Math.round(64 * b.w / long)) : b.w)), most];
}
function importPicture(f, o, atMost = Infinity) {   // the picture for the map as a canvas, null when nothing of it is left
  const { src, box: b } = importBase(f, o), ow = Math.min(importWidth(f, o)[0], atMost), same = ow === b.w, oh = same ? b.h : Math.max(1, Math.round(b.h * ow / b.w));
  const S = same ? 1 : clamp(Math.min(Math.ceil(1.5 * b.w / ow), Math.floor(Math.sqrt(1.5e6 / (ow * oh)))), 2, 12), Wc = ow * S, Hc = oh * S;   // S x S samples a pixel
  const d = cx(resizeTo(src, b.x, b.y, b.w, b.h, Wc, Hc)).getImageData(0, 0, Wc, Hc).data, m = new Uint8Array(Wc * Hc);
  adjust(d, o.bright, o.contrast, o.sat);
  for (let p = 0; p < m.length; p++) m[p] = d[p * 4 + 3] >= 128 ? 1 : 0;
  const nearest = matcher(o.match, o.off), cells = cellColors({ ow, oh, S, Wc, d, m }, same ? 'soft' : o.how, nearest);
  if (!cells.has.includes(1)) return null;
  const c = mk(ow, oh); cx(c).putImageData(new ImageData(colorize(cells, nearest, o.dither, o.strength / 100), ow, oh), 0, 0); return c;
}
if (typeof module !== 'undefined') module.exports = { matcher, colorize, cellColors, adjust, isGray };
