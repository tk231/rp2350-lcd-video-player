#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "JPEGDEC.h"
struct __attribute__((packed)) H { uint32_t magic; uint16_t w,h,fps,res; uint32_t n; };
struct __attribute__((packed)) E { uint32_t off,len; };
static uint16_t fb[480*320]; static JPEGDEC jpeg; static int touched=0;
static int cb(JPEGDRAW*d){ int y0=25;
  for(int r=0;r<d->iHeight;r++) for(int c=0;c<d->iWidthUsed;c++){ uint16_t p=d->pPixels[r*d->iWidth+c]; if(getenv("SW")) p=(p>>8)|(p<<8); fb[(y0+d->y+r)*480+d->x+c]=p; touched++;}
  return 1;}
int main(int argc,char**argv){ FILE*f=fopen(argv[1],"rb"); fseek(f,0,SEEK_END); long sz=ftell(f); rewind(f);
 std::vector<uint8_t> b(sz); fread(b.data(),1,sz,f); H*h=(H*)b.data(); E*e=(E*)(b.data()+16);
 printf("magic ok=%d %ux%u fps=%u n=%u\n",h->magic==0x3156564D,h->w,h->h,h->fps,h->n);
 int fr=atoi(argv[2]); memset(fb,0,sizeof fb);
 if(!jpeg.openFLASH(b.data()+e[fr].off,e[fr].len,cb)){printf("open fail\n");return 1;}
 jpeg.setPixelType(getenv("LE")?RGB565_LITTLE_ENDIAN:RGB565_BIG_ENDIAN); int rc=jpeg.decode(0,0,0); jpeg.close();
 printf("decode rc=%d pixels=%d (expect %d)\n",rc,touched,480*270);
 FILE*o=fopen(argv[3],"wb"); fprintf(o,"P6\n480 320\n255\n");
 for(int i=0;i<480*320;i++){uint16_t p=fb[i]; uint8_t rgb[3]={(uint8_t)((p>>11)<<3),(uint8_t)(((p>>5)&63)<<2),(uint8_t)((p&31)<<3)}; fwrite(rgb,1,3,o);} fclose(o);
}
