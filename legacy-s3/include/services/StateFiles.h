#pragma once
#include "core/PersistentState.h"
#include <cstdio>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
namespace petey {
// Two complete, independently checked records. Writes only touch the older
// slot. A truncated write or corrupt newest slot leaves the previous intact.
// This directory is never handed to the LRU cache manager.
class StateFiles {
    char root[192]="";uint32_t sequence=0;int latest=-1;
    bool unreadable=false;
    static void put32(uint8_t *p,uint32_t n) {for(unsigned i=0;i<4;++i) p[i]=uint8_t(n>>(8*i));}
    static uint32_t get32(const uint8_t *p) {uint32_t n=0;for(unsigned i=0;i<4;++i) n|=uint32_t(p[i])<<(8*i);return n;}
    bool slot(int index,PersistentState &out,uint32_t &seq) {
        char path[224];snprintf(path,sizeof(path),"%s/state-%d.bin",root,index);FILE *f=fopen(path,"rb");if(!f) return false;
        uint8_t header[16],bytes[4096];bool ok=fread(header,1,16,f)==16 && !memcmp(header,"PTY1",4);
        size_t n=ok?get32(header+8):0;ok=ok && n>0 && n<=sizeof(bytes) && fread(bytes,1,n,f)==n && fgetc(f)==EOF && !ferror(f);fclose(f);
        if(!ok || (stateCrc(header,12)^stateCrc(bytes,n))!=get32(header+12) || !decodeState(bytes,n,out)) return false;seq=get32(header+4);return true;
    }
public:
    bool begin(const char *directory) {struct stat st{};if(!directory || strlen(directory)>=sizeof(root) || stat(directory,&st) || !S_ISDIR(st.st_mode)) return false;snprintf(root,sizeof(root),"%s",directory);return true;}
    bool load(PersistentState &out) {
        PersistentState candidate;uint32_t seq;bool found=false;
        unreadable=false;
        for(int i=0;i<2;++i) {
            if(slot(i,candidate,seq)) {if(!found || int32_t(seq-sequence)>0) {out=candidate;sequence=seq;latest=i;found=true;}}
            else {char path[224];struct stat st{};snprintf(path,sizeof(path),"%s/state-%d.bin",root,i);if(!stat(path,&st)) unreadable=true;}
        }
        unreadable=unreadable && !found;
        return found;
    }
    bool damaged() const {return unreadable;}
    bool save(const PersistentState &value) {
        if(!root[0]) return false;uint8_t bytes[4096],header[16];const size_t n=encodeState(value,bytes,sizeof(bytes));if(!n) return false;
        const int index=latest==0?1:0;char path[224];snprintf(path,sizeof(path),"%s/state-%d.bin",root,index);
        memcpy(header,"PTY1",4);put32(header+4,sequence+1);put32(header+8,n);put32(header+12,stateCrc(header,12)^stateCrc(bytes,n));
        FILE *f=fopen(path,"wb");if(!f) return false;bool ok=fwrite(header,1,16,f)==16 && fwrite(bytes,1,n,f)==n;
        if(fflush(f)) ok=false;
#ifdef _WIN32
        if(_commit(_fileno(f))) ok=false;
#else
        if(fsync(fileno(f))) ok=false;
#endif
        if(fclose(f)) ok=false;
        PersistentState verified;uint32_t seq=0;
        if(!ok || !slot(index,verified,seq) || seq!=sequence+1) return false;
        sequence=seq;latest=index;return true;
    }
};
}
