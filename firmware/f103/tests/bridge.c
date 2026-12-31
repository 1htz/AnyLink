#define main unit_tests
#include "host.c"
#undef main
#include <fcntl.h>
#include <io.h>
int main(void){
  _setmode(_fileno(stdin),_O_BINARY);
  _setmode(_fileno(stdout),_O_BINARY);
  memset(flash,0x5a,sizeof flash);chip=0x03560671;running=true;
  uint8_t in[64];
  while(fread(in,1,64,stdin)==64){
    handle(in,out);
    if(in[4]==FINISH){
      assert(programs==26&&running&&erases==26&&!active);
      FILE *f=fopen("build/web-target.bin","wb");
      fwrite(flash,1,63488,f);fclose(f);
    }
    fwrite(out,1,64,stdout);fflush(stdout);
  }
  return 0;
}
