// Only in the standalone preview. No network or hardware access.
(()=>{
 const D=id=>document.getElementById(id);
 const isCard=location.hash!=='#ram',mem={},sdPhotos=new Map(),archive=new Map();
 let state={fw:4,minor:1,boot:1,offer:0,pending:0,creative:0,cardMatch:+isCard,canResume:0,sd:+isCard,free:isCard?29177:0,total:isCard?30240:0,camera:1,firmware:4,ram:0,id:0,version:0,stamp:0,grain:0,film:0,used:0,blind:0,grid:0,zoom:0,size:2,flash:0,timer:1,burst:1,light:2,quality:12,effect:0,interval:0,motion:1,auto:0,signal:2,theme:0,idle:1,panel:0,lcd:0,heap:184222,psram:2665000,roll:null,selected:0,filmFault:0,sync:1,maxSize:5,ota:1966080,error:0,left:0,remain:0,message:'Hazir',awb:1,awbGain:1,aec:1,agc:1,aeLevel:0,aecValue:300,agcGain:0,wbMode:0,mirror:0,flip:0,contrast:0,saturation:0,sharpness:0,denoise:0,lens:1,gamma:1,aecDsp:0,colorbar:0};
 let autoh,tm,seq=0,photoCount=0,extra=0,preset=null,scene=null,lastBlob=null;
 const now=()=>Math.floor(Date.now()/1000)+extra;
 const c=document.createElement('canvas'),ctx=c.getContext('2d');
 function shot(n,live=false){
  let w=live||state.selected&&!state.sd?640:[320,640,800,1024,1600,2048][state.size],h=w*.75;
  c.width=w;c.height=h;let g=ctx;g.save();g.scale(w/800,w/800);
  if(state.mirror){g.translate(800,0);g.scale(-1,1)}
  if(state.flip){g.translate(0,600);g.scale(1,-1)}
  const fx='brightness('+(1+(state.light-2)*.16)+') contrast('+(1+state.contrast*.12)+') saturate('+(1+state.saturation*.2)+') '+(['','invert(1)','grayscale(1)','sepia(.5) hue-rotate(315deg)','hue-rotate(90deg)','hue-rotate(190deg)','sepia(.9)'][state.selected?0:state.effect]||'');
  if(state.colorbar){
   ['white','yellow','cyan','lime','magenta','red','blue','black'].forEach((color,i)=>{g.fillStyle=color;g.fillRect(100*i,0,100,600)})
  }else if(scene){
   let scale=Math.max(800/scene.width,600/scene.height);g.drawImage(scene,(800-scene.width*scale)/2,(600-scene.height*scale)/2,scene.width*scale,scene.height*scale)
  }else{
   let grad=g.createLinearGradient(0,0,0,560);let hour=n%4;
   grad.addColorStop(0,['#546078','#6c98a6','#76486c','#8dbaca'][hour]);grad.addColorStop(.56,['#ffa677','#fed095','#ff8979','#fedabf'][hour]);grad.addColorStop(1,'#ffd297');g.fillStyle=grad;g.fillRect(0,0,800,600);
   function ellipse(x,y,w,h,color){g.fillStyle=color;g.beginPath();g.ellipse(x,y,w,h,0,0,Math.PI*2);g.fill()}
   function box(x,y,w,h,col){g.fillStyle=col;g.fillRect(x,y,w,h)}
   function poly(color,...pts){g.fillStyle=color;g.beginPath();for(let i=0;i<pts.length;i+=2)g.lineTo(pts[i],pts[i+1]);g.closePath();g.fill()}
   let x=548-hour*45,y=228+hour*20;
   ellipse(x,y,88,88,'#fff1b3');ellipse(x,y,118,118,'#fff3a826');
   for(let i=0;i<3;i++){
    let col=['#a66f76','#815964','#513e4c'][i];
    for(let j=0;j<810;j+=9){let t=265+34*i+26*Math.sin((j+90*i)/77)+19*Math.cos(j*.03+i)-8*Math.sin(j*40+i);box(j,t,10,410-t,col);if(i===2&&j%4===0)box(j,t,6,7,'#ffd793')}
   }
   let sea=g.createLinearGradient(0,388,0,600);sea.addColorStop(0,'#6c8991');sea.addColorStop(1,'#203b49');box(0,386,800,220,sea);
   for(let i=0;i<490;i++){let u=(i*433)%821,t=(i*89)%215;box(u,386+t,6+i%24,1+i%3,Math.abs(u-x)<65+50*Math.sin(i)?'#ffcd8d99':i%3?'#b4c9be45':'#28485a66')}
   const ink='#242431',cream='#f4b680';
   box(45,393,298,26,ink);box(94,345,194,50,cream);poly(ink,77,345,118,310,274,310,303,345);
   box(145,223,68,109,ink);box(156,225,38,96,cream);box(136,222,87,9,ink);box(145,187,68,35,ink);
   for(let i=0;i<4;i++)box(151+i*15,193,9,18,cream);
   for(let i=0;i<3;i++)box(166,240+i*27,13,16,ink);
   for(let i=0;i<7;i++)box(105+i*26,354,12,24,ink);
   poly(ink,135,188,171,145,180,99,188,145,225,188);box(178,73,3,62,ink);poly('#c23a42',181,76,237,81,226,92,238,100,181,97);
   g.save();g.translate(358+(live?Math.sin(performance.now()*.00022)*85:n%4*41),434);
   poly(ink,0,0,275,-7,246,34,37,34);box(34,-27,197,24,cream);box(63,-52,131,25,'#ffdfaf');box(111,-74,26,22,ink);box(55,-56,151,5,ink);box(27,-31,211,5,ink);box(86,-89,3,36,ink);
   for(let i=0;i<12;i++)box(39+i*16,-21,11,11,ink);
   for(let i=0;i<8;i++)box(68+i*16,-47,10,11,ink);g.restore();
   for(let i=0;i<5;i++){let u=282+i*69+10*Math.sin(i+n),v=126+46*Math.sin(i*4+n);g.strokeStyle='#34303f';g.lineWidth=4;g.beginPath();g.moveTo(u,v);g.quadraticCurveTo(u+12,v-7,u+20,v+6);g.quadraticCurveTo(u+30,v-11,u+41,v-6);g.stroke()}
   poly(ink,0,570,198,547,320,569,410,600,0,600);box(0,525,296,9,ink);
   for(let j=0;j<6;j++)box(14+j*52,530,5,63,ink)
  }
  g.restore();
  if(state.light!==2||state.contrast||state.saturation||(state.effect&&!state.selected)){
   g.save();g.filter=fx;g.drawImage(c,0,0);g.restore()
  }
  if(!live&&!state.selected&&(state.zoom||state.grain||state.stamp)){
   let m=canvas(1,1);render(m,c,{when:now()},{zoom:[1,1.5,2][state.zoom],look:0,mix:1,grain:state.grain?state.grain+1:0,stamp:state.stamp},800);
   return toJpg(m)
  }
  return new Promise(done=>c.toBlob(done,'image/jpeg',.9))
 }
 const badge=D('demoBadge');badge.hidden=false;
 badge.innerHTML='<button type="button" id="simSet" style="font-size:12px;background:transparent;border:0;padding:0;min-height:24px;color:inherit">ÖNİZLEME　/　'+(isCard?'Sanal microSD':'Kartsız RAM')+'　·　Deneme ayarları ⌄</button><div id="simPanel" hidden style="padding:10px;text-align:left"><p>Bu dosya fiziksel kameraya bağlanmaz. Albümler ve ayarlar sayfa yenilenince sıfırlanır. İndirdiğin dosyalar kalır.</p><div class="actions"><button id="simSD">Kartı '+(isCard?'çıkar':'tak')+'</button><button id="simClock">+2 saat</button><button id="simDay">+1 gün</button></div><div class="actions"><label class="file">Vizöre fotoğraf ekle<input type="file" hidden id="simImport" accept="image/*"></label><button id="simReset">Çizime dön</button><button id="simCam">Sensör hatası</button></div><p>Video ve kolaj tarayıcıda üretilir. Vizör, hareket, zaman ve kamera ayarları temsilidir. OTA kapalıdır.</p></div>';
 const power=document.createElement('button');power.id='simPower';power.innerHTML='<span>⏻</span> Güç kesintisini dene';
 D('simPanel').prepend(power);
 let generation=0;
 power.onclick=async()=>{
   if(busy||rec||flashing||labJob)return toast('Önce işlemi tamamla.');
   if(!isCard&&(state.ram||state.roll?.n)&&!confirm('RAM çekimleri silinecek. Güç kesintisini denemek istiyor musun?'))return;
   clearInterval(autoh);clearInterval(tm);generation++;
   state.pending=state.auto||state.pending;state.auto=state.left=state.remain=state.version=state.ram=0;
   state.offer=1;state.boot++;state.lcd=state.panel;state.message='Hazir';lastBlob=null;
   if(!isCard){state.roll=null;state.selected=0;state.id=0;state.lastTime=0;archive.clear();for(let id in mem)delete mem[id]}
   else{state.id=[...sdPhotos.keys()].pop()||0}
   D('simPanel').hidden=true;
   if(pollRun)await pollRun;await poll()
 };
 const notes=document.createElement('details');
 notes.innerHTML='<summary>Hata veya öneri notu al</summary><p>Şu anki sekme ve mod notuna eklenecek. Fotoğraf ve isim eklenmez. Dosyayı istersen sonra paylaşabilirsin.</p><textarea id="simComment" rows="3" maxlength="1800" placeholder="Ne yaptın, ne olmasını bekliyordun?"></textarea><button id="simSave" class="major">Notu telefona indir</button>';
 D('simPanel').append(notes);
 D('simSave').onclick=()=>{
  let comment=D('simComment').value.trim();if(!comment){D('simComment').focus();return}
  let info=['MobilKamera 4.1 • demo',new Date().toLocaleString('tr-TR'),innerWidth+' × '+innerHeight+' CSS piksel',D('tab'+page).textContent,D('modes').querySelector('.on')?.textContent||'',isCard?'Sanal microSD':'Geçici RAM',s.selected?s.roll.n+' / '+s.roll.max+' poz, '+(s.roll.manual?'elle sarma':'otomatik sarma'):'',page==='lab'?D('lookName').textContent:'','',comment].join('\n');
  save(new Blob(['\ufeff'+info],{type:'text/plain;charset=utf-8'}),'MobilKamera-Not-'+Date.now()+'.txt');toast('Not indirme isteği gönderildi')
 };
 D('simSet').onclick=()=>D('simPanel').hidden=!D('simPanel').hidden;
 D('simSD').onclick=()=>{if(confirm('Demo baştan başlayacak. Geçici kareler silinsin mi?')){location.hash=isCard?'ram':'sd';location.reload()}};
 D('simClock').onclick=()=>{extra+=7200;poll()};D('simDay').onclick=()=>{extra+=86400;poll()};
 D('simImport').onchange=async e=>{
  const file=e.target.files[0];e.target.value='';if(!file)return;
  try{let next=await decode(file);scene?.close?.();scene=next;D('simPanel').hidden=true}
  catch(ex){toast('Görsel açılamadı. JPG veya PNG seç.')}
 };
 D('simReset').onclick=()=>{scene?.close?.();scene=null;D('simPanel').hidden=true};
 D('simCam').onclick=()=>{clearInterval(autoh);clearInterval(tm);state.auto=state.left=state.remain=0;state.camera=1-state.camera;D('simCam').textContent=state.camera?'Sensör hatası':'Sensörü aç';poll()};
 function fail(t){throw Error(t)}
 async function take(){
  const m=state.roll,token=generation;
  if(!state.camera)fail('Kamera hatası.');
  if(!state.selected&&state.film&&state.used>=[0,24,36][state.film])fail('Klasik sayaç doldu.');
  if(state.selected&&(!m.armed||m.n>=m.max))fail('Önce filmi sar veya filmi bitir.');
  const img=await shot(++photoCount);if(token!==generation)return;
  if(state.selected){mem[m.id].push(img);m.dates.push(now());m.n++;m.armed=1-m.manual}
  else{lastBlob=img;state.ram=1;state.lastTime=now();state.version++;if(state.film)state.used++;if(isCard){state.id=photoCount;sdPhotos.set(state.id,img)}}
  state.message=state.sd?'SD KAYIT OK':'YALNIZ RAM'
 }
 function exposed(r){return r.sealed&&(!r.unlock||r.unlock<=now())?1:0}
 function desc(r){return r&&{...r,open:exposed(r)}}
 window.simulation=async(path,opt)=>{
   let u=new URL(path,'http://demo.local'),p=Object.fromEntries(opt.body?new URLSearchParams(opt.body):u.searchParams),v=+p.v,id=+p.id,r=state.roll;
   await new Promise(ok=>setTimeout(ok,25));
   switch(u.pathname){
    case '/state':return {...state,canResume:+!!(state.pending&&state.camera&&isCard&&!state.selected),pendingGap:[5,10,30,60,300][state.interval],roll:desc(state.roll),now:now(),processed:+!!(state.grain||state.stamp||state.zoom)};
    case '/live':await new Promise(ok=>setTimeout(ok,80));return shot(0,true);
    case '/photo':return (id?sdPhotos.get(id):lastBlob)||fail('Fotoğraf yok');
    case '/album':return [...sdPhotos.keys()].reverse().filter(k=>!+p.before||k<+p.before).slice(0,9);
    case '/rolls':{let a=[...archive.values()].reverse().filter(q=>!+p.before||q.id<+p.before).slice(0,6).map(desc);return{items:a,before:a.length===6?a[5].id:0}}
    case '/roll':return desc(archive.get(id))||fail('Film yok');
    case '/frame':return archive.has(id)&&exposed(archive.get(id))&&mem[id][p.i-1]||fail('Film açılmadı');
    case '/film':
     if(state.auto||state.left||state.pending)fail('Önce çekimi durdur.');
     if(p.op==='create'&&(!state.camera||r&&!r.sealed))fail('Filmi ve kamera durumunu kontrol et.');
     state.offer=0;if(p.op!=='wind')state.creative=p.op==='digital'?+p.creative||0:0;
     if(p.op==='create'){
      if(!isCard){archive.clear();delete mem[seq]}
      let k=++seq;mem[k]=[];state.roll={id:k,n:0,max:+p.n,pair:+p.pair,manual:+p.manual,armed:1-p.manual,deck:+p.deck,sealed:0,unlock:0,name:p.name,a:p.a,b:p.b,dates:[]};
      archive.set(k,state.roll);state.colorbar=0;state.selected=1;
     }else if(p.op==='wind')r.armed=1;
     else if(p.op==='digital')state.selected=0;
     else if(p.op==='resume'){state.colorbar=0;state.selected=1}
     else if(p.op==='seal'){r.sealed=1;r.unlock=+p.until;state.selected=0}
     return 'Tamam';
    case '/do':
     if(['continue','dismiss'].includes(p.op)){
      if(+p.boot!==state.boot||v!==state.pending||!state.offer)fail('Durum değişti.');
      if(p.op==='continue'&&state.pending&&!state.camera)fail('Sensör kapalı.');
      state.offer=0;state.pending=0;
      if(p.op==='continue'&&v)p.op='run';else return 'Tamam'
     }
     if(state.pending&&p.op!=='clock')fail('Bekleyen çekimi kontrol et.');
     if(p.op==='set')state[p.key]=v;
     if(p.op==='run'){
      state.offer=0;state.creative=1;state.auto=v;
      autoh=setInterval(()=>take().catch(()=>{clearInterval(autoh);state.auto=0}),v===2?2700:[5,10,30,60,300][state.interval]*1000)
     }
     if(p.op==='stop'){clearInterval(autoh);clearInterval(tm);state.auto=state.left=state.remain=0}
     if(p.op==='shot'){state.offer=0;
      if(v===2){
       state.left=1;state.remain=[3,5,10][state.timer];
       tm=setInterval(async()=>{if(--state.remain<=0){clearInterval(tm);try{await take()}catch(e){toast(e.message)}finally{state.left=0}}poll()},1000)
      }else{let n=v===3?[3,5,10][state.burst]:1;for(let j=0;j<n;j++){if(!state.selected&&state.film&&state.used>=[0,24,36][state.film])break;await take()}}
     }
     if(p.op==='delete'){sdPhotos.delete(v);if(state.id===v){lastBlob=null;state.id=state.ram=0}}
     if(p.op==='preset'&&p.key==='save')preset=Object.fromEntries(Object.keys(fields).map(k=>[k,state[k]]));
     if(p.op==='preset'&&p.key==='recall'&&preset)Object.assign(state,preset);
     if(p.op==='panel')state.panel=state.lcd=v;if(p.op==='theme')state.theme=v;
     if(p.op==='retro')Object.assign(state,{film:1,grain:1,stamp:1,blind:1,effect:6});
     if(p.op==='roll')state.used=0;
     return 'Tamam';
    default:fail('Önizleme işlemi yok')
   }
 };
})();
