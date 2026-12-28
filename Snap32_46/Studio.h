#pragma once
#include "Ekran.h"
#include "KameraDepo.h"
#include "JoinQR.h"
#include "Web.h"

namespace studio {
KameraDepo disk;
Preferences prefs;
char pass[13]={},key[17]={};
KameraOTA updater(server,key);
bool wifi=false,grid=false,flash=false,review=true,remote=false;
uint8_t sizeIdx=2,pace=1,timer=0,item=0;
const char* sizes[]={"640x480","800x600","1024x768","1280x1024","1600x1200"};
const framesize_t modes[]={FRAMESIZE_VGA,FRAMESIZE_SVGA,FRAMESIZE_XGA,FRAMESIZE_SXGA,FRAMESIZE_UXGA};
const int waits[]={380,175,85},seconds[]={0,3,10};
const char* rates[]={"Sakin","Dengeli","Akici"};
enum Screen {Live,Menu,QR,Keys,Review,Countdown,Message};
Screen screen=Live;
uint32_t lastDraw=0,deadline=0,lastId=0;
uint8_t* memory=nullptr;
size_t bytes=0;
bool held=false;
void clearPanel(){rect(0,0,240,240,BLACK);}
void notice(String text){
 clearPanel();label(8,95,text,GOLD);push();deadline=millis()+1800;screen=Message;
}
void go(){screen=Live;lastDraw=millis()-1000;}
void paintMenu(){
 screen=Menu;clearPanel();label(5,2,"SNAP32  4.6     KISA: ILERI",GREEN);
 String rows[]={String("Boyut   ")+sizes[sizeIdx],String("Vizor   ")+rates[pace],
 String("Wi-Fi   ")+(wifi?"Kapat":"Ac"),"Baglanti QR","Son kare",
 String("Izgara  ")+(grid?"Acik":"Kapali"),String("Flas    ")+(flash?"Acik":"Kapali"),
 String("Sayac   ")+seconds[timer]+" sn",String("Incele  ")+(review?"Acik":"Kapali"),"Wi-Fi / OTA anahtari","Geri"};
 for(int i=0;i<11;i++){
   int y=19+18*i;
   if(item==i)rect(2,y,236,17,GREEN);
   label(8,y+2,rows[i],item==i?BLACK:WHITE);
 }
 label(4,220,"1 sn: SEC   2.5 sn: GERI",GOLD);push();
}
void secret(char* dst,int n,const char* name){
 String v=prefs.getString(name,"");
 if(v.length()==n){v.toCharArray(dst,n+1);return;}
 const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
 for(int i=0;i<n;i++)dst[i]=alphabet[esp_random()&31];
 prefs.putString(name,dst);
}
void radio(bool on){
 if(on&&!wifi){
   WiFi.mode(WIFI_AP);
   if(!pass[0]){secret(pass,12,"network");secret(key,16,"update");}
   if(!WiFi.softAP("Snap32",pass,6,false,2)){WiFi.mode(WIFI_OFF);notice("Wi-Fi hatasi");return;}
   server.begin();wifi=true;
 }
 if(!on){server.stop();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);wifi=false;notice("Wi-Fi kapali");return;}
 JoinQR q;
 String payload=String("WIFI:T:WPA;S:Snap32;P:")+pass+";;";
 if(q.encode(payload.c_str())){screen=QR;showQR(q.m,"192.168.4.1  BAS: VIZOR");}
 else notice("QR hatasi");
}
bool render(const uint8_t* d,size_t n,bool live,String caption){
 Raster r;
 if(!lcd||!d||!r.decode(d,n,live?JPG_SCALE_2X:JPG_SCALE_4X))return false;
 r.display(100,live&&grid);
 label(4,7,caption,WHITE);
 label(4,216,live?(wifi?"Wi-Fi ON  192.168.4.1":"1sn MENU    4sn Wi-Fi"):"Kisa bas: vizor",GREEN);
 push();return true;
}
void showLast(){
 if(!bytes){notice("Fotograf yok");return;}
 if(!render(memory,bytes,false,lastId?String("SD  #")+lastId:"YALNIZ RAM / SD YOK-HATA")){notice("JPEG: Webden kontrol et");return;}
 screen=Review;deadline=millis()+2600;
}
void discard(){
 auto f=esp_camera_fb_get();if(f)esp_camera_fb_return(f);
}
void shoot(){
 if(!camera){notice("Kamera hatasi");return;}
 clearPanel();label(56,99,"CEKIM...",GREEN,2);push();
 bool ok=camera->set_framesize(camera,modes[sizeIdx])==0;
 if(ok&&flash)setFlash(true);
 if(ok){delay(flash?160:70);discard();discard();}
 auto frame=ok?esp_camera_fb_get():nullptr;
 setFlash(false);
 uint8_t* copy=nullptr;size_t n=0;
 if(frame){
   n=frame->len;
   if(n>4&&frame->buf[0]==255&&frame->buf[1]==216&&frame->buf[n-2]==255&&frame->buf[n-1]==217){
     copy=(uint8_t*)ps_malloc(n);
     if(copy)memcpy(copy,frame->buf,n);
   }
   esp_camera_fb_return(frame);
 }
 int status=camera->set_framesize(camera,FRAMESIZE_QVGA);
 if(!status)discard();
 if(!copy){notice("Cekim hatasi");return;}
 free(memory);memory=copy;bytes=n;
 lastId=disk.append(memory,n);
 if(review||!lastId)showLast();else go();
 if(status)notice("Vizor hatasi: yeniden ac");
}
void startShot(){
 if(timer){screen=Countdown;deadline=millis()+1000*seconds[timer];lastDraw=millis()-1000;}
 else shoot();
}
void selectItem(){
 switch(item){
 case 0:sizeIdx=(sizeIdx+1)%5;prefs.putUChar("size",sizeIdx);break;
 case 1:pace=(pace+1)%3;prefs.putUChar("pace",pace);break;
 case 2:radio(!wifi);return;
 case 3:radio(true);return;
 case 4:showLast();if(screen==Review)deadline=0;return;
 case 5:grid=!grid;prefs.putBool("grid",grid);break;
 case 6:flash=!flash;break;
 case 7:timer=(timer+1)%3;break;
 case 8:review=!review;prefs.putBool("review",review);break;
 case 9:
   if(!wifi){notice("Once Wi-Fi ac");return;}
   screen=Keys;clearPanel();label(10,20,"Snap32 / 192.168.4.1",GREEN);
   label(10,60,"Wi-Fi");label(10,80,pass,GOLD,2);
   label(10,131,"OTA");label(10,154,key,GOLD);label(10,216,"Kisa bas: vizor");push();return;
 default:go();return;
 }
 paintMenu();
}
void button(){
 static bool raw=false;static uint32_t edge=0,start=0;
 bool input=digitalRead(13)==LOW;uint32_t now=millis();
 if(input!=raw){raw=input;edge=now;}
 if(now-edge<26||raw==held)return;
 held=raw;
 if(held){start=edge;return;}
 uint32_t ms=edge-start;
 if(screen==QR||screen==Keys||screen==Countdown){go();return;}
 if(ms>=4000){radio(!wifi);return;}
 if(screen==Menu){
   if(ms>=2500)go();
   else if(ms>=750)selectItem();
   else {item=(item+1)%11;paintMenu();}
 } else if(ms>=750){item=0;paintMenu();}
 else if(screen!=Live)go();
 else startShot();
}
void routes(){
 server.on("/",HTTP_GET,[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html; charset=utf-8",WEB);});
 server.on("/gallery",HTTP_GET,[]{
   uint32_t ids[9];size_t n=disk.page(server.arg("before").toInt(),ids,9);
   String j=String("{\"sd\":")+int(disk.ready())+",\"last\":"+int(bytes>0)+",\"id\":"+lastId+",\"size\":\""+sizes[sizeIdx]+"\",\"more\":"+int(n>8)+",\"ids\":[";
   for(size_t i=0;i<n&&i<8;i++){if(i)j+=',';j+=ids[i];}
   server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",j+"]}");
 });
 server.on("/photo",HTTP_GET,[]{
   String id=server.arg("id");server.sendHeader("Cache-Control","no-store");
   if(id=="0"&&bytes){server.send_P(200,"image/jpeg",(const char*)memory,bytes);return;}
   File f=disk.photo(id.toInt());
   if(!f){server.send(404,"text/plain","JPEG yok");return;}
   server.streamFile(f,"image/jpeg");f.close();
 });
 server.on("/shot",HTTP_POST,[]{
   if(server.header("X-Mobil")!="46"||held||screen==Countdown||!camera){server.send(409,"text/plain","Busy");return;}
   remote=true;server.send(202,"text/plain","OK");
 });
 updater.registerRoute();
}
void boot(){
 esp_log_level_set("*",ESP_LOG_NONE);
 rtc_gpio_deinit(GPIO_NUM_13);pinMode(13,INPUT_PULLUP);
 pinMode(4,OUTPUT);digitalWrite(4,LOW);
 WiFi.mode(WIFI_OFF);
 prefs.begin("snap46",false);
 sizeIdx=prefs.getUChar("size",2);if(sizeIdx>4)sizeIdx=2;
 pace=prefs.getUChar("pace",1);if(pace>2)pace=1;
 grid=prefs.getBool("grid",false);review=prefs.getBool("review",true);
 delay(160);
 if(digitalRead(13))disk.mount();
 pinMode(13,INPUT_PULLUP);
 if(psramFound())initCamera(FRAMESIZE_UXGA);
 if(camera)camera->set_framesize(camera,FRAMESIZE_QVGA);
 initFlashLed();initLCD();routes();
 if(camera)notice(disk.ready()?"Snap32 4.6 / microSD":"Snap32 4.6 / RAM");
 else notice("Kamera / PSRAM hatasi");
}
void run(){
 updater.tick();if(updater.restarting()){delay(5);return;}
 button();
 if(wifi&&!held)server.handleClient();
 if(updater.restarting())return;
 if(remote){remote=false;shoot();}
 uint32_t now=millis();
 if(!held){
   if((screen==Message||screen==Review)&&deadline&&int32_t(now-deadline)>=0)go();
   if(screen==Countdown){
     if(int32_t(now-deadline)>=0)shoot();
     else if(now-lastDraw>180){clearPanel();label(92,85,String((deadline-now+999)/1000),GOLD,5);push();lastDraw=now;}
   }else if(screen==Live&&camera&&lcd&&now-lastDraw>uint32_t(waits[pace])){
     auto f=esp_camera_fb_get();
     if(f){render(f->buf,f->len,true,String(sizes[sizeIdx])+(flash?" F":"")+(disk.ready()?" SD":" RAM"));esp_camera_fb_return(f);}
     lastDraw=millis();
   }
 }
 delay(2);
}
}
void setup(){studio::boot();}
void loop(){studio::run();}
