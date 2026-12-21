// JPEGDEC fast path vs the TJpgDec path on a real camera JPEG. The two use
// different IDCTs, so tiny per-pixel differences are expected; the picture
// must match (>=99% of pixels within 2 steps per channel, mean error < 0.5).
#include "core/CameraJpeg.h"
#include "core/CameraJpegFast.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <array>
#include <memory>
int main(int argc,char **argv){const char *path=argc>1?argv[1]:"tools/fixtures/camera-test.jpg";
 std::vector<uint8_t> j;FILE *f=fopen(path,"rb");if(!f){puts("no fixture");return 2;}int c;while((c=fgetc(f))!=EOF)j.push_back(uint8_t(c));fclose(f);
 std::vector<uint8_t> work(16384);std::vector<uint16_t> a(320*240,0x1234),b(320*240,0x1234);auto dec=std::make_unique<JPEGDEC>();
 if(!petey::decodeCameraJpeg(j.data(),j.size(),work.data(),work.size(),a.data())){puts("FAIL TJpgDec rejected fixture");return 1;}
 if(!petey::decodeCameraJpegFast(*dec,j.data(),j.size(),b.data())){printf("FAIL JPEGDEC rejected fixture (error %d)\n",dec->getLastError());return 1;}
 auto u=[](uint16_t v){v=uint16_t((v>>8)|(v<<8));return std::array<int,3>{v>>11,(v>>5)&63,v&31};};
 long close=0;double sum=0;int worst=0;for(size_t i=0;i<a.size();++i){auto x=u(a[i]),y=u(b[i]);int m=0;for(int k=0;k<3;++k){int d=std::abs(x[k]-y[k]);m=std::max(m,d);sum+=d;}worst=std::max(worst,m);if(m<=2)++close;}
 const double within=100.0*close/a.size(),mean=sum/(3.0*a.size());
 if(!petey::decodeCameraJpegFast(*dec,reinterpret_cast<const uint8_t*>("broken"),6,b.data())){} else {puts("FAIL JPEGDEC accepted garbage");return 1;}
 auto time=[&](auto fn){auto t=std::chrono::steady_clock::now();for(int i=0;i<200;++i)fn();return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count()/200;};
 const double ta=time([&]{petey::decodeCameraJpeg(j.data(),j.size(),work.data(),work.size(),a.data());}),tb=time([&]{petey::decodeCameraJpegFast(*dec,j.data(),j.size(),b.data());});
 printf("sizeof(JPEGDEC)=%zu  within 2 steps: %.2f%%  mean step %.3f  worst %d\nhost decode ms: TJpgDec %.3f, JPEGDEC %.3f (%.2fx)\n",sizeof(JPEGDEC),within,mean,worst,ta,tb,ta/tb);
 if(within<99.0||mean>=0.5){puts("FAIL decoders disagree");return 1;}
 if(!petey::cameraFramesAgree(a.data(),b.data())){puts("FAIL device self-check would reject a matching frame");return 1;}
 std::vector<uint16_t> wrong(b);for(auto &v:wrong)v=uint16_t(~v);if(petey::cameraFramesAgree(a.data(),wrong.data())){puts("FAIL self-check accepts a wrong picture");return 1;}puts("PASS JPEGDEC matches TJpgDec picture; garbage rejected");return 0;}
