/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Oracle: feeds a bare stream of TRC frames (in.bin) to vDecode() of Panasonic's trc.dll and
 * writes 160 samples of s16le PCM per frame to out.pcm. Freestanding Win32 program, run under Wine.
 * Frames are as long as their type says (top two bits of the first byte); with "fixed24" on the
 * command line every frame occupies 24 bytes, as in the VM1 container in HQ mode.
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
void entry(void){
  u32 n=0,w,i=0; int fixed=0; char *c=GetCommandLineA();
  for(;*c;c++) if(c[0]=='f'&&c[1]=='i'&&c[2]=='x'&&c[3]=='e'&&c[4]=='d') fixed=1;
  H d=LoadLibraryA("trc.dll"); if(!d) ExitProcess(2);
  void (W *init)(void)=GetProcAddress(d,"vInitDecoder");
  int (W *dec)(short*,unsigned char*)=GetProcAddress(d,"vDecode");
  if(!init||!dec) ExitProcess(3);
  H f=CreateFileA("in.bin",0x80000000,1,0,3,0,0); if(f==(H)-1) ExitProcess(4);
  ReadFile(f,in,sizeof in-64,&n,0); CloseHandle(f);
  H o=CreateFileA("out.pcm",0x40000000,1,0,2,0,0); if(o==(H)-1) ExitProcess(5);
  init();
  while(i<n){
    u32 t=in[i]>>6; if(t==3&&(in[i]&0x20)) t=4;
    u32 len=fixed?24:L[t];
    if(i+len>n) break;
    dec(pcm,in+i); WriteFile(o,pcm,320,&w,0); i+=len;
  }
  CloseHandle(o); ExitProcess(0);
}
