#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>
#include <cstdlib>
namespace petey {
// Input is HTTP-decoded multipart data, never TCP/chunk headers. Memory is fixed.
class Mjpeg {
public:
 using Frame=void(*)(void*,const uint8_t*,size_t);
 Mjpeg(uint8_t *buffer,size_t capacity,Frame frame,void *context):buffer(buffer),capacity(capacity),frame(frame),context(context){}
 void reset(){remaining=used=length=lineUsed=0;overflow=bad=false;}
 void feed(const uint8_t *data,size_t count){for(size_t i=0;i<count;++i){const uint8_t c=data[i];
  if(remaining){if(length<=capacity)buffer[used++]=c;if(!--remaining){if(length<=capacity&&used>=4&&buffer[0]==255&&buffer[1]==216&&buffer[used-2]==255&&buffer[used-1]==217)frame(context,buffer,used);else ++errors;used=length=0;}continue;}
  if(c=='\n'){line[lineUsed]=0;if(!overflow){if(!lineUsed||!strcmp(line,"\r")){if(length&&!bad){remaining=length;used=0;}}else if(!strncmp(line,"--",2)){length=0;bad=false;}else if(lineUsed>=15){bool match=true;const char *key="content-length:";for(unsigned j=0;j<15;++j){char ch=line[j];if(ch>='A'&&ch<='Z')ch+=32;if(ch!=key[j])match=false;}if(match){char *end=nullptr;unsigned long n=strtoul(line+15,&end,10);while(end&&(*end==' '||*end=='\r'))++end;if(!end||*end||!n||n>1024*1024){bad=true;++errors;}else length=n;}}}lineUsed=0;overflow=false;}
  else if(lineUsed<sizeof(line)-1)line[lineUsed++]=char(c);else overflow=true;
 }}
 uint32_t errors=0;
private:
 uint8_t *buffer;size_t capacity;Frame frame;void *context;size_t remaining=0,used=0,length=0,lineUsed=0;bool overflow=false,bad=false;char line[192]={};
};
}
