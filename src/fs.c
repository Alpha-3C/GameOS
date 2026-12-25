#include "fs.h"

typedef struct { char name[16]; unsigned offset,size; } Entry;
typedef struct { unsigned magic,version,count,checksum; Entry entries[4]; } Header;
_Static_assert(sizeof(Header)==112,"GPAK v1");
static const Header *root;

uint32_t digest(const void *data,unsigned n) {
    const uint8_t *b=data;
    uint32_t h=2166136261u;
    while(n--) h=(h^*b++)*16777619u;
    return h;
}
static bool equal(const char *a,const char *b) {
    while(*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
bool mount_pack(const void *p,unsigned n) {
    const Header *h=p;
    if(!p || (uintptr_t)p%4 || n<sizeof(*h) || h->magic!=0x4b415047 ||
       h->version!=1 || h->count!=4) return false;
    unsigned end=sizeof(*h);
    for(unsigned i=0;i<4;i++) {
        const Entry *e=h->entries+i;
        // 先验偏移再用减法检查长度，避免 offset+size 回绕。
        if(!e->name[0] || e->name[15] || e->offset%4 || e->offset<end ||
           e->offset>n || !e->size || e->size>n-e->offset) return false;
        for(unsigned j=0;j<i;j++)
            if(equal(e->name,h->entries[j].name)) return false;
        end=e->offset+e->size;
    }
    if(end!=n || digest((const uint8_t*)p+16,n-16)!=h->checksum) return false;
    root=h; // 全部校验通过后才替换旧挂载。
    return true;
}
File lookup(const char *name) {
    if(root && name) for(unsigned i=0;i<4;i++) {
        const Entry *e=root->entries+i;
        if(equal(e->name,name)) return (File){(const uint8_t*)root+e->offset,e->size};
    }
    return (File){0};
}
bool read_at(File file,unsigned offset,void *out,unsigned n) {
    if(!file.data || !out || offset>file.size || n>file.size-offset) return false;
    for(unsigned i=0;i<n;i++) ((uint8_t*)out)[i]=file.data[offset+i];
    return true;
}
