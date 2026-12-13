// SPDX-License-Identifier: Apache-2.0
#include "Scene.h"
#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include <new>

namespace nature {
constexpr int W=240,H=135;
constexpr float tau=6.283185307f;
static int sat(int n) { return n<0?0:n>255?255:n; }
static uint16_t rgb(int r,int g,int b) {
    return uint16_t((sat(r)>>3)<<11 | (sat(g)>>2)<<5 | (sat(b)>>3));
}
static uint32_t hash(uint32_t n) {
    n^=n>>16; n*=0x7feb352du; n^=n>>15; n*=0x846ca68bu; return n^(n>>16);
}
bool Scene::begin(int w,int h) {
    if (w< W/2 || w>2*W || h<H/2 || h>2*H) return false;
    pixels_.reset(new(std::nothrow) uint16_t[W*H]);
    if (!pixels_) return false;
    w_=w; h_=h; clock_=0; theme_=config::InitialTheme%3; paused_=false;
    mode_=config::InitialMode%3;
    update(0);
    return true;
}
void Scene::update(uint32_t dt) {
    if (!paused_) {
        clock_=(clock_+dt%240000)%240000;
    }
    draw(clock_*.001f,mode_);
}
void Scene::add(int x,int y,int r,int g,int b) {
    if (unsigned(x)>=W || unsigned(y)>=H) return;
    auto& c=pixels_[y*W+x];
    c=rgb((c>>11)*8+r,((c>>5)&63)*4+g,(c&31)*8+b);
}
void Scene::glow(int x,int y,int radius,int r,int g,int b) {
    int rr=radius*radius;
    for (int j=-radius;j<=radius;j++) for (int i=-radius;i<=radius;i++) {
        int f=rr-i*i-j*j;
        if (f<=0) continue;
        int a=f*256/rr;
        a=a*a/256;
        add(x+i,y+j,r*a/256,g*a/256,b*a/256);
    }
}
void Scene::composeRows(int y,int count,uint16_t* out,bool swap) const {
    if (!out || y<0 || y>=h_ || count<1 || count>h_-y) return;
    for (int j=y;j<y+count;j++) {
        const auto* row=pixels_.get()+(j*H/h_)*W;
        for (int i=0;i<w_;i++) {
            uint16_t c=row[i*W/w_];
            *out++=swap?uint16_t((c<<8)|(c>>8)):c;
        }
    }
}

// Small panel lettering adapted from ESP32-EnterpriseD.
static void label(uint16_t* pixels,int x,int y,const char* s,uint16_t c) {
    static const uint16_t letters[]={
        027575,065656,074447,065556,074647,074644,074557,055755,072227,011157,
        055655,044447,057755,057775,075557,075744,075573,075765,074717,072222,
        055557,055552,055775,055255,055222,071247
    };
    for (;*s;s++,x+=4) if (*s>='A' && *s<='Z')
        for (int j=0;j<5;j++) for (int i=0;i<3;i++)
            if (letters[*s-'A'] & (1<<(14-3*j-i))) pixels[(y+j)*W+x+i]=c;
}

void Scene::draw(float t,int mode) {
    const int red=theme_==0?49:theme_==1?255:37;
    const int green=theme_==1?166:theme_==0?255:192;
    const int blue=theme_==0?136:theme_==1?32:255;
    auto phosphor=[&](int v){return rgb(red*v/255,green*v/255,blue*v/255);};
    auto box=[&](int x,int y,int w,int h,uint16_t c) {
        for (int j=y;j<y+h;j++) std::fill_n(pixels_.get()+j*W+x,w,c);
    };
    auto disc=[&](int x,int y,int r,uint16_t c) {
        for (int j=-r;j<=r;j++) for (int i=-r;i<=r;i++)
            if (i*i+j*j<=r*r) pixels_[(y+j)*W+x+i]=c;
    };
    uint16_t ink=rgb(30,38,44);
    // Moulded bezel, enamel panel and curved glass.
    for (int j=0;j<H;j++) for (int i=0;i<W;i++) {
        int x=abs(i-88),y=abs(j-67);
        int dx=std::max(0,x-62),dy=std::max(0,y-43);
        int d=dx*dx+dy*dy;
        int n=int(hash(i+j*W)%10);
        uint16_t c=rgb(60+n,67+n,69+n);
        if (i>=176) c=rgb(205+n-j/6,204+n-j/6,181+n-j/6);
        if (i==175 || i==177 || j<2 || j>131 || i<2 || i>237) c=ink;
        if (d<440) c=rgb(18,23,26);
        if (d<340) c=rgb(8,12,16);
        if (d<225) {
            int v=22-(x*x+y*y)/500;
            if ((x%14==0 || y%14==0) && x<=70 && y<=56) v+=27;
            if (x==0 || y==0 || (x%3==0 && y<3) || (y%3==0 && x<3)) v+=39;
            c=phosphor(v);
        }
        pixels_[j*W+i]=c;
    }
    // A circular time window gives a moving bright tip and fading trace.
    float sweep=t*1.25f;
    float phase=t*tau/8;
    int lastX=0,lastY=0;
    for (int j=640;j>=0;j--) {
        float u=sweep-j/640.f;
        u-=floorf(u);
        int x=17+int(u*142),y=67;
        float a=u*tau*(2.5f+.28f*sinf(phase*2))+phase;
        if (mode==0) y+=int(32*sinf(a)+6*sinf(2*a+phase));
        if (mode==1) y+=int(29*tanhf(14*sinf(a))+1.2f*sinf(a*13));
        if (mode==2) {
            x=88+int(60*sinf(u*tau*3+phase));
            y+=int(44*sinf(u*tau*2));
        }
        int v=31+(640-j)*72/640;
        glow(x,y,2,red*v/255,green*v/255,blue*v/255);
        if (j<640 && abs(x-lastX)<5) {
            int steps=std::max(abs(x-lastX),abs(y-lastY));
            for (int k=1;k<steps;k++)
                add(lastX+(x-lastX)*k/steps,lastY+(y-lastY)*k/steps,
                    red*v/170,green*v/170,blue*v/170);
        }
        lastX=x; lastY=y;
        if (j%3==0) glow(x,y,6,red*v/1400,green*v/1400,blue*v/1400);
        if (j<18) add(x,y,106,112,96);
    }
    label(pixels_.get(),22,17,mode==0?"SINE":mode==1?"SQUARE":"XY",phosphor(188));
    label(pixels_.get(),139,17,"SIM",phosphor(163));
    // Two graduated rotary switches, power indicator and input jack.
    box(181,6,52,10,ink);
    label(pixels_.get(),184,9,"OSCILLOSCOPE",rgb(239,231,201));
    for (int k=0;k<2;k++) {
        int y=43+k*45;
        label(pixels_.get(),198,y-23,k?"TIME":"VOLTS",ink);
        for (int i=0;i<=16;i++) {
            float a=2.35f+i*.295f;
            for (int r=15;r<=17;r++)
                pixels_[(y+int(r*sinf(a)))*W+207+int(r*cosf(a))]=ink;
        }
        disc(208,y+2,13,rgb(100,96,79));
        disc(207,y,13,ink);
        disc(207,y,11,rgb(87,92,93));
        disc(207,y,9,rgb(44,52,60));
        float a=3.8f+mode*.65f+k*.5f;
        for (int i=4;i<12;i++)
            disc(207+int(i*cosf(a)),y+int(i*sinf(a)),1,rgb(255,239,181));
    }
    box(181,107,52,1,ink);
    label(pixels_.get(),185,112,"ON",ink);
    disc(188,123,4,ink); disc(188,123,3,rgb(230,61,23));
    glow(187,122,3,118,92,40);
    label(pixels_.get(),200,120,"IN",ink);
    disc(221,120,9,ink); disc(221,120,7,rgb(242,235,219));
    disc(221,120,5,ink); disc(221,120,2,rgb(206,156,71));
}
}  // namespace nature
