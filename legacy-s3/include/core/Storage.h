#pragma once
#include "ExperienceTypes.h"
#include <cstdio>
#include <cstring>
#include <cstdint>
namespace petey {
// Backends may only enumerate regular files in their dedicated cache directory.
// Entries not owned by Petey still consume quota and are never evicted.
struct CacheEntry {char name[49]="";uint64_t bytes=0,touched=0;bool owned=false;};
struct StorageBackend {
    void *context=nullptr;
    bool (*scan)(void*,CacheEntry*,unsigned,unsigned&)=nullptr;
    bool (*write)(void*,const char*,const uint8_t*,size_t)=nullptr;
    size_t (*read)(void*,const char*,uint8_t*,size_t)=nullptr;
    bool (*remove)(void*,const char*)=nullptr;
};
class StorageManager {
    StorageBackend backend;
    CacheEntry entries[64];unsigned count=0;uint64_t sequence=0;
    bool usable=false;
    void error(const char *s) {state.health=StorageHealth::Error;snprintf(state.message,sizeof(state.message),"%s",s);}
public:
    StorageState state;
    static bool validKey(const char *key) {
        if(!key || strncmp(key,"c-",2) || strlen(key)<7 || strlen(key)>48 || strcmp(key+strlen(key)-4,".bin")) return false;
        for(const char *p=key;*p;++p) if(!((*p>='a'&&*p<='z')||(*p>='0'&&*p<='9')||*p=='-'||*p=='.')) return false;
        return !strstr(key,"..");
    }
    bool mount(StorageBackend b,uint64_t quota=100ull*1024*1024) {
        backend=b;state={};state.quota=quota;usable=false;count=0;sequence=0;
        if(!b.scan || !b.read || !b.write || !b.remove || !b.scan(b.context,entries,64,count) || count>64) {error("Cache inspection failed; writes disabled");return false;}
        for(unsigned i=0;i<count;++i) {
            if(entries[i].bytes>UINT64_MAX-state.used) {error("Invalid cache size");return false;}
            state.used+=entries[i].bytes;entries[i].owned=entries[i].owned && validKey(entries[i].name);
            if(entries[i].touched>sequence) sequence=entries[i].touched;
        }
        state.files=count;usable=true;state.health=state.used>=quota?StorageHealth::Full:StorageHealth::Ready;
        snprintf(state.message,sizeof(state.message),"SD ready / cache inspected");return true;
    }
    void missing() {usable=false;state.health=StorageHealth::Missing;snprintf(state.message,sizeof(state.message),"SD missing - built-in tools ready");}
    bool put(const char *key,const uint8_t *data,size_t bytes) {
        if(!usable || !validKey(key) || !data || !bytes || bytes>256044 || bytes>state.quota) return false;
        int existing=-1;
        for(unsigned i=0;i<count;++i) if(!strcmp(entries[i].name,key)) existing=int(i);
        // Reserve the entire replacement as well as the old file for atomic staging.
        while(state.used>state.quota-bytes || (existing<0 && count==64)) {
            int oldest=-1;
            for(unsigned i=0;i<count;++i) if(int(i)!=existing && entries[i].owned && (oldest<0 || entries[i].touched<entries[oldest].touched)) oldest=int(i);
            if(oldest<0) {state.health=StorageHealth::Full;snprintf(state.message,sizeof(state.message),"Cache full; protected files retained");return false;}
            if(!backend.remove(backend.context,entries[oldest].name)) {error("SD eviction failed");usable=false;return false;}
            state.used-=entries[oldest].bytes;
            for(unsigned i=unsigned(oldest);i+1<count;++i) entries[i]=entries[i+1];--count;
            if(existing>oldest) --existing;++state.evictions;state.files=count;
        }
        if(!backend.write(backend.context,key,data,bytes)) {error("SD write failed; inspect before retry");usable=false;return false;}
        if(existing<0) existing=int(count++);else state.used-=entries[existing].bytes;
        auto &e=entries[existing];snprintf(e.name,sizeof(e.name),"%s",key);e.bytes=bytes;e.touched=++sequence;e.owned=true;
        state.used+=bytes;state.files=count;state.health=StorageHealth::Ready;snprintf(state.message,sizeof(state.message),"SD ready / cache bounded");return true;
    }
    size_t get(const char *key,uint8_t *out,size_t capacity) {
        if(!usable || !validKey(key) || !out) return 0;
        for(unsigned i=0;i<count;++i) if(!strcmp(entries[i].name,key)) {
            if(entries[i].bytes>capacity) return 0;
            const size_t n=backend.read(backend.context,key,out,capacity);
            if(n!=entries[i].bytes) {error("SD read failed");usable=false;return 0;}
            entries[i].touched=++sequence;return n;
        }
        return 0;
    }
};
// Tiny RGB565 artwork: a fixed 32x32 pixel tile, not arbitrary image decoders.
// Petey owns the fallback if a file is missing, truncated or malformed.
struct AssetTile {
    uint16_t pixels[32*32]={};bool valid=false;
    bool load(const uint8_t *bytes,size_t size) {
        valid=false;if(!bytes || size!=2056 || memcmp(bytes,"PTY1\x20\x00\x20\x00",8)) return false;
        for(unsigned i=0;i<1024;++i) pixels[i]=uint16_t(bytes[8+i*2])|(uint16_t(bytes[9+i*2])<<8);
        valid=true;return true;
    }
};
}
