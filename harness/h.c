/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Oracle: feeds a bare stream of TRC frames (in.bin) to vDecode() of Panasonic's trc.dll and
 * writes 160 samples of s16le PCM per frame to out.pcm. Freestanding Win32 program, run under Wine.
 * Frames are as long as their type says (top two bits of the first byte); with "fixed24" on the
 * command line every frame occupies 24 bytes, as in the VM1 container in HQ mode.
 * With "encRV" (R = rate 0..2, V = silence detection 0/1) it does the reverse with vEncode():
 * in.bin is s16le PCM, out.pcm gets the frames.
 */
typedef unsigned int u32; typedef void* H;
#define W __attribute__((stdcall))
H W LoadLibraryA(const char*);
void* W GetProcAddress(H,const char*);
H W CreateFileA(const char*,u32,u32,void*,u32,u32,H);
int W ReadFile(H,void*,u32,u32*,void*);
int W WriteFile(H,const void*,u32,u32*,void*);
int W CloseHandle(H);
char* W GetCommandLineA(void);
void W ExitProcess(u32);
static unsigned char in[64000000+64];
static short pcm[160];
static const int L[5]={11,18,24,4,2};
static u32 frame_type(const unsigned char *p){ u32 t=p[0]>>6; return t==3&&(p[0]&0x20)?4:t; }
void entry(void){
  u32 n=0,w,i=0; int fixed=0,enc=0,rate=0,vad=0; char *c=GetCommandLineA();
  for(;*c;c++){
    if(c[0]=='f'&&c[1]=='i'&&c[2]=='x'&&c[3]=='e'&&c[4]=='d') fixed=1;
    if(c[0]=='e'&&c[1]=='n'&&c[2]=='c'&&c[3]&&c[4]){ enc=1; rate=c[3]-'0'; vad=c[4]-'0'; }
  }
  H d=LoadLibraryA("trc.dll"); if(!d) ExitProcess(2);
  void (W *init)(void)=GetProcAddress(d,"vInitDecoder");
  int (W *dec)(short*,unsigned char*)=GetProcAddress(d,"vDecode");
  if(!init||!dec) ExitProcess(3);
  H f=CreateFileA("in.bin",0x80000000,1,0,3,0,0); if(f==(H)-1) ExitProcess(4);
  ReadFile(f,in,sizeof in-64,&n,0); CloseHandle(f);
  H o=CreateFileA("out.pcm",0x40000000,1,0,2,0,0); if(o==(H)-1) ExitProcess(5);
  if(enc){
    void (W *einit)(void)=GetProcAddress(d,"vInitEncoder");
    void (W *encode)(short*,unsigned char*,int,int)=GetProcAddress(d,"vEncode");
    unsigned char fr[32];
    if(!einit||!encode) ExitProcess(3);
    einit();
    for(;i+320<=n;i+=320){ encode((short*)(in+i),fr,rate,vad); WriteFile(o,fr,L[frame_type(fr)],&w,0); }
    CloseHandle(o); ExitProcess(0);
  }
  init();
  while(i<n){
    u32 len=fixed?24:L[frame_type(in+i)];
    if(i+len>n) break;
    dec(pcm,in+i); WriteFile(o,pcm,320,&w,0); i+=len;
  }
  CloseHandle(o); ExitProcess(0);
}
