#pragma once
#include "core/Storage.h"
#include <sys/stat.h>
#include <dirent.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
namespace petey {
// Dedicated, flat directory. No recursive deletion, formatting, arbitrary paths,
// image decompression, or writes outside this directory.
class FileCache {
    char root[192]="";
    bool path(const char *name,char (&out)[256]) const {
        if(!root[0] || !name || strlen(name)>48 || strchr(name,'/') || strchr(name,'\\') || strstr(name,"..")) return false;
        return snprintf(out,sizeof(out),"%s/%s",root,name)<int(sizeof(out));
    }
    static bool scan(void *ctx,CacheEntry *entries,unsigned capacity,unsigned &count) {
        auto &self=*static_cast<FileCache*>(ctx);DIR *dir=opendir(self.root);if(!dir) return false;count=0;bool ok=true;
        while(auto *entry=readdir(dir)) {
            if(!strcmp(entry->d_name,".") || !strcmp(entry->d_name,"..")) continue;
            char file[256];struct stat info{};
            if(count>=capacity || !self.path(entry->d_name,file) || stat(file,&info) || !S_ISREG(info.st_mode)) {ok=false;break;}
#if !defined(_WIN32) && !defined(ESP_PLATFORM)
            struct stat linkInfo{};if(lstat(file,&linkInfo) || S_ISLNK(linkInfo.st_mode)) {ok=false;break;}
#elif defined(_WIN32)
            const DWORD attrs=GetFileAttributesA(file);if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_REPARSE_POINT)) {ok=false;break;}
#endif
            auto &e=entries[count++];snprintf(e.name,sizeof(e.name),"%s",entry->d_name);e.bytes=uint64_t(info.st_size);e.touched=uint64_t(info.st_mtime);e.owned=StorageManager::validKey(e.name);
        }
        closedir(dir);return ok;
    }
    static bool write(void *ctx,const char *key,const uint8_t *data,size_t size) {
        auto &self=*static_cast<FileCache*>(ctx);char target[256],stage[256];
        if(!self.path(key,target) || !self.path("petey-stage.tmp",stage)) return false;
        // An abandoned or user-supplied staging file is preserved for inspection.
        struct stat st{};if(!stat(stage,&st)) return false;
        FILE *f=fopen(stage,"wb");if(!f) return false;bool ok=fwrite(data,1,size,f)==size;
        if(fflush(f)) ok=false;if(fclose(f)) ok=false;if(!ok) return false;
#ifdef _WIN32
        return MoveFileExA(stage,target,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
        return rename(stage,target)==0;
#endif
    }
    static size_t read(void *ctx,const char *key,uint8_t *data,size_t size) {
        auto &self=*static_cast<FileCache*>(ctx);char target[256];if(!self.path(key,target)) return 0;
        FILE *f=fopen(target,"rb");if(!f) return 0;size_t got=fread(data,1,size,f);bool ok=!ferror(f);fclose(f);return ok?got:0;
    }
    static bool remove(void *ctx,const char *key) {
        auto &self=*static_cast<FileCache*>(ctx);char target[256];return StorageManager::validKey(key) && self.path(key,target) && std::remove(target)==0;
    }
public:
    bool directory(const char *path) {
        if(!path || strlen(path)>=sizeof(root)) return false;
        struct stat info{};if(stat(path,&info) || !S_ISDIR(info.st_mode)) return false;
#ifdef _WIN32
        const DWORD attrs=GetFileAttributesA(path);if(attrs==INVALID_FILE_ATTRIBUTES || (attrs&FILE_ATTRIBUTE_REPARSE_POINT)) return false;
#elif !defined(ESP_PLATFORM)
        struct stat linkInfo{};if(lstat(path,&linkInfo) || S_ISLNK(linkInfo.st_mode)) return false;
#endif
        snprintf(root,sizeof(root),"%s",path);return true;
    }
    StorageBackend backend() {return {this,scan,write,read,remove};}
};
}
