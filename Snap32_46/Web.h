const char WEB[] PROGMEM=R"SNAP(<!DOCTYPE html><html lang="tr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Snap32 · 4.6</title>
<style>
*{box-sizing:border-box}body{margin:auto;padding:16px;max-width:840px;background:#f5f4ee;color:#152829;font:15px/1.5 system-ui}header,nav{display:flex;gap:8px;flex-wrap:wrap;align-items:center}header{justify-content:space-between}h1,h2{letter-spacing:-.05em;margin:6px 0}h1 i{color:#00816a}small{color:#476461}button,input,select,a{font:inherit;border:1px solid #cccfc9;border-radius:12px;background:white;color:inherit;padding:10px;max-width:100%;cursor:pointer;text-decoration:none}button:disabled{opacity:.45}.main{background:#104c42;color:white;border-color:transparent}#album{display:grid;grid-template-columns:repeat(4,1fr);gap:7px;margin:12px 0}#album button{position:relative;overflow:hidden;padding:0;border:0;aspect-ratio:1;background:#dae1dc}img{width:100%;height:100%;object-fit:cover;display:block}b{position:absolute;bottom:4px;left:4px;color:white;background:#132421c9;padding:2px 5px;border-radius:5px;font-size:12px}button[aria-pressed=true]{outline:3px solid #00816a}button[aria-pressed=true] b{background:#007463}canvas{display:block;max-width:100%;max-height:58vh;margin:12px auto;box-shadow:0 8px 24px #142b2915}section,details{padding:16px;background:#fff;border-radius:20px;margin:16px 0}p{margin:9px 0}summary{cursor:pointer;font-weight:bold}#msg{color:#933a20}select,input{min-width:0}nav>*{flex:auto;text-align:center}label{display:block;margin:10px 0}#edit{scroll-margin-top:12px}footer{font-size:13px;color:#526564}
</style>
<header><h1>Snap<i>32</i></h1><small id="state">4.6 • Yerel bağlantı</small></header>
<nav><button id="refresh">↻ Yenile</button><button id="shoot" class="main">● Fotoğraf çek</button></nav>
<p id="msg" role="status"></p>
<h2>Galeri</h2>
<small id="hint">En fazla dört kare seç. Seçim sırası kolaj sırasıdır.</small>
<div id="album"></div>
<nav><button id="prev">← Yeni</button><button id="next">Eski →</button><button id="clear">Seçimi sil</button></nav>
<section id="edit" hidden>
<header><h2 id="title">Stüdyo</h2><a id="original">Orijinal ↓</a></header>
<canvas id="pic"></canvas>
<nav><select id="filter" aria-label="Filtre"><option value="none">Orijinal renk</option><option value="gray">Siyah beyaz</option><option value="warm">Gün batımı</option><option value="cold">Serin</option><option value="sepia">Sepya</option><option value="film">Film</option><option value="pop">Canlı</option></select>
<select id="layout" aria-label="Düzen"><option value="grid">Izgara</option><option value="strip">Fotoğraf şeridi</option><option value="row">Yan yana</option></select>
<button id="turn">90° ↻</button></nav>
<label><input type="checkbox" id="stamp"> Tarih ekle <input type="date" id="date"></label>
<small>Tarihi sen seçersin. İlk değer telefonun bugünkü tarihidir.</small>
<label><input type="checkbox" id="border"> Beyaz çerçeve</label>
<nav><button id="save" class="main">JPEG kopyasını indir ↓</button><button id="reset">Sıfırla</button></nav>
</section>
<details><summary>Telefondaki fotoğrafları düzenle</summary><p>1–4 JPEG veya PNG seç. Dosyalar telefonda kalır.</p><input id="local" type="file" multiple accept="image/jpeg,image/png"></details>
<details><summary>Yazılım güncellemesi · OTA</summary>
<p>Kamerada Menü → Wi-Fi / OTA anahtarı. Yalnızca uyumlu .ino.bin kullan. Yüklerken gücü kesme.</p>
<input id="key" type="password" placeholder="OTA anahtarı" autocomplete="off"><input type="file" id="file" accept=".bin"><button id="update">Yükle</button><p id="result"></p></details>
<footer>Snap32 4.6 · Düzenlemeler tarayıcıda yapılır. SD karttaki orijinaller korunur. İşin bittiğinde Wi-Fi’yi kapat.</footer>
<script>
const $=id=>document.getElementById(id),say=t=>$('msg').textContent=t;
let picks=[],pages=[0],more=0,generation=0,rotation=0,busy=false;
const wait=ms=>new Promise(r=>setTimeout(r,ms));
let now=new Date();$('date').value=new Date(now-now.getTimezoneOffset()*60000).toISOString().slice(0,10);
function sync(){
 document.querySelectorAll('#album button').forEach(b=>{
 let i=picks.findIndex(x=>x.src===b.dataset.src);b.setAttribute('aria-pressed',i>=0);b.lastChild.textContent=i>=0?'✓ '+(i+1):b.dataset.name});
 $('edit').hidden=!picks.length;
 if(!picks.length)return;
 $('title').textContent=picks.length===1?'Stüdyo':'Kolaj · '+picks.length;
 $('layout').disabled=picks.length<2;
 $('original').href=picks[0].src;$('original').download='Snap32-'+picks[0].name+'.jpg';$('original').hidden=picks.length>1||picks[0].src.startsWith('blob:');draw()
}
function clearAll(){for(let p of picks)if(p.src.startsWith('blob:'))URL.revokeObjectURL(p.src);picks=[];rotation=0;sync()}
function toggle(p){
 const i=picks.findIndex(x=>x.src===p.src);
 if(i>=0)picks.splice(i,1);else if(picks.length<4)picks.push(p);else return say('Kolaj için en fazla 4 kare seçebilirsin.');
 say('');sync()
}
async function gallery(){
 const g=++generation;$('album').replaceChildren();$('next').disabled=true;$('prev').disabled=pages.length===1;say('Galeri okunuyor…');
 try{
 let res=await fetch('/gallery?before='+pages.at(-1));if(!res.ok)throw 0;
 let d=await res.json();if(g!==generation)return;
 $('state').textContent=d.size+' · '+(d.sd?'microSD':'RAM');
 let ids=d.ids.slice();more=d.more?ids.at(-1):0;$('next').disabled=!more;
 if(!d.id&&d.last&&pages.length===1)ids.unshift(0);
 say(ids.length?'':d.sd?'Henüz fotoğraf yok.':'SD kart yok. Son kare geçici bellekte tutulur.');
 for(let id of ids){
  if(g!==generation)return;
  let src='/photo?id='+id,name=id?'#'+id:'RAM',img=new Image(),b=document.createElement('button');
  b.disabled=true;b.dataset.src=src;b.dataset.name=name;b.append(img,document.createElement('b'));b.lastChild.textContent=name;img.alt=name;$('album').append(b);
  img.src=src;try{await img.decode()}catch{b.lastChild.textContent='Hata';continue}
  b.disabled=false;b.onclick=()=>toggle({img,src,name});
  let i=picks.findIndex(p=>p.src===src);b.setAttribute('aria-pressed',i>=0);if(i>=0)b.lastChild.textContent='✓ '+(i+1);
 }
 }catch{if(g===generation)say('Kameraya erişilemedi. Snap32 ağına bağlanıp Yenile’ye dokun.')}
}
function draw(){
 if(!picks.length)return;
 const c=$('pic'),n=picks.length,v=$('layout').value,cols=v==='row'?n:v==='strip'?1:Math.min(n,2),rows=Math.ceil(n/cols);
 const a=picks[0].img,w=n===1?a.naturalWidth:(cols>2||rows>2?720:960),h=n===1?a.naturalHeight:w*.75,g=n>1?14:0,pad=$('border').checked?Math.round(w*.045):g;
 let W=cols*w+(cols-1)*g+2*pad,H=rows*h+(rows-1)*g+2*pad;
 const scale=Math.min(1,3600/Math.max(W,H));c.width=(rotation%2?H:W)*scale;c.height=(rotation%2?W:H)*scale;
 let ctx=c.getContext('2d');ctx.fillStyle='white';ctx.fillRect(0,0,c.width,c.height);
 ctx.save();ctx.translate(c.width/2,c.height/2);ctx.scale(scale,scale);ctx.rotate(rotation*Math.PI/2);ctx.translate(-W/2,-H/2);
 picks.forEach(({img},i)=>{
 let dw=(n===3&&cols===2&&i===2)?2*w+g:w;
 let r=Math.min(dw/img.naturalWidth,h/img.naturalHeight),x=pad+i%cols*(w+g),y=pad+Math.floor(i/cols)*(h+g);
 let iw=img.naturalWidth*r,ih=img.naturalHeight*r;ctx.drawImage(img,x+(dw-iw)/2,y+(h-ih)/2,iw,ih)
 });ctx.restore();
 let f=$('filter').value;
 if(f!=='none'){
 let z=ctx.getImageData(0,0,c.width,c.height),d=z.data;
 for(let i=0;i<d.length;i+=4){
 let r=d[i],g=d[i+1],b=d[i+2],l=.299*r+.587*g+.114*b;if(l>254.9)continue;
 switch(f){
 case 'gray':d[i]=d[i+1]=d[i+2]=l;break;
 case 'warm':d[i]=r*1.09+6;d[i+2]=b*.86;break;
 case 'cold':d[i]=r*.88;d[i+2]=b*1.09+5;break;
 case 'sepia':d[i]=l*1.16;d[i+1]=l*1.01;d[i+2]=l*.79;break;
 case 'film':d[i]=r*.92+18;d[i+1]=g*.88+16;d[i+2]=b*.8+21;break;
 case 'pop':for(let j=0;j<3;j++)d[i+j]=l+1.35*(d[i+j]-l);break;
 }}ctx.putImageData(z,0,0)}
 if($('stamp').checked&&$('date').value){
 let fs=Math.max(12,Math.round(Math.min(c.width,c.height)/23));ctx.font='bold '+fs+'px monospace';ctx.textAlign='right';ctx.shadowBlur=fs/6;ctx.shadowColor='#000';ctx.fillStyle='#ffac59';ctx.fillText($('date').value.split('-').reverse().join('.'),c.width-fs*.6,c.height-fs*.6)}
}
$('turn').onclick=()=>{rotation=(rotation+1)%4;draw()};
for(let id of ['filter','layout','stamp','date','border'])$(id).onchange=draw;
$('reset').onclick=()=>{rotation=0;$('filter').selectedIndex=$('layout').selectedIndex=0;$('stamp').checked=$('border').checked=false;draw()};
$('save').onclick=()=>$('pic').toBlob(b=>{if(!b)return say('Dışa aktarılamadı.');let a=document.createElement('a');a.href=URL.createObjectURL(b);a.download='Snap32-'+Date.now()+'.jpg';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000)},'image/jpeg',.94);
$('clear').onclick=clearAll;
$('local').onchange=async e=>{clearAll();for(let f of [...e.target.files].slice(0,4)){let src=URL.createObjectURL(f),img=new Image();img.src=src;try{await img.decode();toggle({src,img,name:f.name})}catch{URL.revokeObjectURL(src);say('Görsel okunamadı.')}}e.target.value='';if(picks.length)$('edit').scrollIntoView()};
$('next').onclick=()=>{if(more){pages.push(more);gallery()}};
$('prev').onclick=()=>{if(pages.length>1){pages.pop();gallery()}};
$('refresh').onclick=()=>{pages=[0];if(picks.some(p=>p.name==='RAM'))clearAll();gallery()};
$('shoot').onclick=async()=>{if(busy)return;busy=true;$('shoot').disabled=true;generation++;say('Çekim bekleniyor…');try{let r=await fetch('/shot',{method:'POST',headers:{'X-Mobil':'46'}});if(!r.ok)throw 0;await wait(500);$('refresh').click()}catch{say('Çekim onaylanamadı. Galeriyi yenile.')}finally{busy=false;$('shoot').disabled=false}};
$('update').onclick=async()=>{
 let f=$('file').files[0],out=$('result');
 if(!f||!f.name.endsWith('.ino.bin')||!$('key').value)return out.textContent='Anahtar ve .ino.bin gerekli.';
 if(!confirm('Yazılım yüklensin mi? Kamera yeniden başlayacak.'))return;
 generation++;$('update').disabled=true;out.textContent='Yükleniyor…';
 let body=new FormData();body.append('firmware',f);
 try{let r=await fetch('/api/update',{method:'POST',headers:{'X-Kamera-Key':$('key').value,'X-Firmware-Size':String(f.size)},body});out.textContent=await r.text()}catch{out.textContent='Bağlantı kesildi. Cihazı kontrol et.'}finally{$('update').disabled=false;$('key').value=''}
};
if(location.protocol==='file:'){$('state').textContent='Çevrimdışı stüdyo';for(let id of ['refresh','shoot','prev','next'])$(id).disabled=true;document.querySelector('details').open=true;document.querySelectorAll('details')[1].hidden=true;say('Aşağıdan telefondaki fotoğrafları seç.')}else gallery();
</script></html>
)SNAP";
