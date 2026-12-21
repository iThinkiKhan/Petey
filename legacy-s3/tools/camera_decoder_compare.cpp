// Camera decoder check: the camera-only TJpgDec copy (fast huffman, RGB565 out)
// must produce the same picture as LVGL's TJpgDec (RGB888 -> RGB565) on a real
// camera JPEG, and report relative speed. Both decoders link into one binary.
#include "core/CameraJpeg.h"
#include <src/extra/libs/sjpg/tjpgd.h>
#include <chrono>
#include <cstdio>
#include <vector>
#include <cstdlib>
#include <array>
struct Old{const uint8_t *d;size_t n,pos=0;uint16_t *px;};
static size_t oin(JDEC *jd,uint8_t *out,size_t n){auto &o=*static_cast<Old*>(jd->device);n=std::min(n,o.n-o.pos);if(out)memcpy(out,o.d+o.pos,n);o.pos+=n;return n;}
static int oout(JDEC *jd,void *bm,JRECT *r){auto &o=*static_cast<Old*>(jd->device);auto *rgb=static_cast<uint8_t*>(bm);
 for(unsigned y=r->top;y<=r->bottom;++y)for(unsigned x=r->left;x<=r->right;++x){const uint16_t v=((rgb[0]&248)<<8)|((rgb[1]&252)<<3)|(rgb[2]>>3);rgb+=3;if(x<320&&y<240)o.px[y*320+x]=uint16_t((v>>8)|(v<<8));}return 1;}
static bool oldDecode(const std::vector<uint8_t> &j,std::vector<uint8_t> &work,uint16_t *px){Old o{j.data(),j.size(),0,px};JDEC jd{};
 if(jd_prepare(&jd,oin,work.data(),work.size(),&o)!=JDR_OK)return false;return jd_decomp(&jd,oout,0)==JDR_OK;}
int main(int argc,char **argv){const char *path=argc>1?argv[1]:"tools/fixtures/camera-test.jpg";
 std::vector<uint8_t> j;FILE *f=fopen(path,"rb");if(!f){puts("no fixture");return 2;}int c;while((c=fgetc(f))!=EOF)j.push_back(uint8_t(c));fclose(f);
 std::vector<uint8_t> work(32768);std::vector<uint16_t> a(320*240),b(320*240);
 if(!oldDecode(j,work,a.data())){puts("FAIL old decoder rejected fixture");return 1;}
 if(!petey::decodeCameraJpeg(j.data(),j.size(),work.data(),work.size(),b.data())){puts("FAIL new decoder rejected fixture");return 1;}
 int worst=0,differ=0;for(size_t i=0;i<a.size();++i){if(a[i]==b[i])continue;++differ;
  auto u=[](uint16_t v){v=uint16_t((v>>8)|(v<<8));return std::array<int,3>{v>>11,(v>>5)&63,v&31};};auto x=u(a[i]),y=u(b[i]);
  for(int k=0;k<3;++k)worst=std::max(worst,std::abs(x[k]-y[k]));}
 auto time=[&](auto fn){auto t=std::chrono::steady_clock::now();for(int i=0;i<200;++i)fn();return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count()/200;};
 const double to=time([&]{oldDecode(j,work,a.data());}),tn=time([&]{petey::decodeCameraJpeg(j.data(),j.size(),work.data(),work.size(),b.data());});
 printf("pixels differing: %d of %zu, worst channel step: %d\nhost decode ms: LVGL %.3f, camera copy %.3f (%.2fx)\n",differ,a.size(),worst,to,tn,to/tn);
 if(worst>1){puts("FAIL decoders disagree");return 1;}puts("PASS camera decoder matches LVGL TJpgDec");return 0;}
