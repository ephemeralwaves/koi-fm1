/* SPDX-License-Identifier: GPL-3.0-only */
/* LOON over a loudspeaker: loon_rooms PART OF [ROOMS]. It must answer you, and not itself. */
#define main test_main
#include "engine_test.c"
#undef main
/* a real-ish loudspeaker room: uneven resonances, delay, a tail, clipping. One phrase, then 14 s of silence from you. */
#define DN 16384
static float dl[DN],cb[4][4096];static int dw;
typedef struct{double b0,a1,a2,x1,x2,y1,y2,g;}rs_t;
static double R(void){return rand()/(double)RAND_MAX;}
int main(int ac,char**av){au_mem_t m={LN,SH,RG,EC,SR_,LO};au_init(&m);int part=atoi(av[1]),parts=atoi(av[2]),rooms=ac>3?atoi(av[3]):120;int tot=0,loop=0,many=0,none=0,pr=0,by[5]={0},bi[IN_N]={0};
for(int q=0;q<rooms;q++){srand(q*77+5);if(q%parts!=part)continue;rs_t r[6];double g=pow(2,-(q%5));int D=600+R()*9000;double tail=.3+.5*R();
for(int i=0;i<6;i++){double f=150*pow(2,R()*4.5),w=2*M_PI*f/AU_SR,qq=2+R()*10,al=sin(w)/(2*qq),a0=1+al;r[i]=(rs_t){al/a0,-2*cos(w)/a0,(1-al)/a0,0,0,0,0,pow(10,(R()*24-6)/20)};}
memset(dl,0,sizeof dl);memset(cb,0,sizeof cb);au_ctl_t c=base(V_LOON);c.ev_w=ev_r;c.instr=q%IN_N;c.chord=q%3?AC_MAJ:AC_OFF;c.drops=.7;c.depth=.2+.5*R();c.ripples=q%2?.5:0;c.gain_db=R()*18;c.answer=.3+.6*R();c.key=2;c.voice=.85;
int calls=0,p=lo.state,pre=0;double late=0,nz=.0006*pow(10,R());static int32_t in[512],out[512];int B0=172*6,B1=B0+172*1.5;
for(int b=0;b<B1+172*14;b++){double n=57+q%6+(b>B0+86?4:0)-(b>B0+172?2:0);for(int i=0;i<256;i++){double x=singer(n,b>=B0&&b<B1?(q&8?.2:.08):0,.1),e=dl[(dw-D)&(DN-1)],y=e*.3;
for(int k=0;k<6;k++){rs_t*z=&r[k];double o=z->b0*(e-z->x2)-z->a1*z->y1-z->a2*z->y2;z->x2=z->x1;z->x1=e;z->y2=z->y1;z->y1=o;y+=o*z->g;}
static const int CL[4]={1499,2111,2689,3331};double t=0;for(int k=0;k<4;k++){int w=(dw+k*7)%CL[k];float o=cb[k][w];cb[k][w]=y+o*tail;t+=o;}y=(y+t*.2)*g*.5;
x+=y+nz*(2*R()-1);x=fmax(-1,fmin(1,x));in[2*i]=in[2*i+1]=x*8388607;dl[dw]=0;dw=(dw+1)&(DN-1);}
if(q&4&&b>=172&&b<172*3&&b%60==0)key(&c,60+b/60*2,1);if(q&4&&b>=172&&b<172*4&&b%60==40)key(&c,60+b/60*2,0);int w0=dw-256;au_process(&c,in,out,256);for(int i=0;i<256;i++)dl[(w0+i)&(DN-1)]=(out[2*i]+out[2*i+1])/16777216.;
if(lo.state==LO_CALL&&p!=LO_CALL&&!lo.again){if(b<B1)pre++;else calls++;late=(b-B1)*256/AU_SR;}p=lo.state;}
tot++;pr+=pre>0;none+=!calls;loop+=calls>1;many+=calls>3;by[q%5]+=calls>1;bi[q%IN_N]+=calls>1;if(calls>1)printf("q%d g%.2f instr %d chord %d calls %d last %.1f\n",q,g,c.instr>0?(int)c.instr:0,(int)c.chord,calls,late);}
printf("%d rooms: again %d, on and on %d, never %d, answered keys %d; by echo",tot,loop,many,none,pr);for(int i=0;i<5;i++)printf(" %d",by[i]);printf("; by instrument");for(int i=0;i<IN_N;i++)printf(" %d",bi[i]);puts("");
{const int ok=loop*40<=tot&&!many&&none*5<=tot;printf("%s loon in %d uneven rooms with a loudspeaker: it does not answer itself\n",ok?"ok  ":"FAIL",tot);return !ok;}}
