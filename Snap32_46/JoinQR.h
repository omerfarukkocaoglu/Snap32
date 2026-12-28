#pragma once
#include <stdint.h>
#include <string.h>
// Version 3-L, single RS block, byte mode, mask 0. Four modules of quiet zone.
struct JoinQR {
 uint8_t m[37][37]={},reserved[29][29]={},cw[70]={};
 int bit=0;
 void set(int x,int y,int v){
   if(x<0||x>=29||y<0||y>=29)return;
   reserved[y][x]=1;m[y+4][x+4]=v;
 }
 void add(int n,int v){while(n--){cw[bit/8]|=((v>>n)&1)<<(7-bit%8);bit++;}}
 static int mul(int a,int b){
   int r=0;while(b){if(b&1)r^=a;b>>=1;a<<=1;if(a&256)a^=285;}return r;
 }
 void box(int x,int y,int r){
   for(int i=-r;i<=r;i++)for(int j=-r;j<=r;j++){
     int a=i<0?-i:i,b=j<0?-j:j,d=a>b?a:b;
     set(x+i,y+j,r==4?(d!=4&&d!=2):d!=1);
   }
 }
 bool encode(const char *s){
   int n=strlen(s);if(n>53)return false;
   add(4,4);add(8,n);for(int i=0;i<n;i++)add(8,(uint8_t)s[i]);add(4,0);
   for(int i=0;bit<440;i++)add(8,i%2?17:236);
   int gen[16]={1},root=1;
   for(int i=1;i<=15;i++){for(int j=i;j;j--)gen[j]^=mul(gen[j-1],root);root=mul(root,2);}
   for(int i=0;i<55;i++){
     int f=cw[i]^cw[55];
     for(int j=0;j<15;j++)cw[55+j]=(j==14?0:cw[56+j])^mul(f,gen[j+1]);
   }
   for(int i=0;i<29;i++){set(6,i,!(i%2));set(i,6,!(i%2));}
   box(3,3,4);box(25,3,4);box(3,25,4);box(22,22,2);
   for(int i=0;i<15;i++){
     int v=(0x77c4>>i)&1;
     if(i<8){set(8,i<6?i:i+1,v);set(28-i,8,v);}
     else {set(i==8?7:14-i,8,v);set(8,14+i,v);}
   }
   set(8,21,1);int k=0;bool up=true;
   for(int col=28;col>0;col-=2){
     if(col==6)col--;
     for(int i=0;i<29;i++)for(int j=0;j<2;j++){
       int x=col-j,y=up?28-i:i;
       if(!reserved[y][x]){
         int v=k<560?(cw[k/8]>>(7-k%8))&1:0;
         set(x,y,v^((x+y)%2==0));k++;
       }
     }
     up=!up;
   }
   return k==567;
 }
};
