// Reads RTL-SDR unsigned IQ and writes 20 ms frames: 64 spectrum bins,
// followed by 320 signed little-endian mono PCM samples at 16 kHz.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <vector>

namespace {
using IQ=std::complex<float>;
constexpr float pi=3.14159265358979323846f;
constexpr int iqRate=1024000,audioRate=16000,fftSize=128,bins=64,frameSamples=320;

template<class Sample> class Decimator {
public:
    Decimator(int taps,int factor,float cutoff,int rate):kernel_(taps),history_(2*taps),factor_(factor) {
        const int center=taps/2;
        const float normalized=2*cutoff/rate;
        float sum=0;
        for(int i=0;i<taps;++i) {
            const float distance=float(i-center);
            const float ideal=i==center?normalized:std::sin(pi*normalized*distance)/(pi*distance);
            const float window=.42f-.5f*std::cos(2*pi*i/(taps-1))+.08f*std::cos(4*pi*i/(taps-1));
            kernel_[i]=ideal*window;sum+=kernel_[i];
        }
        for(auto &tap:kernel_) tap/=sum;
    }
    bool push(Sample value,Sample &filtered) {
        const unsigned length=kernel_.size();
        history_[at_]=history_[at_+length]=value;
        if(++at_==length) at_=0;
        if(++clock_!=factor_) return false;
        clock_=0;filtered={};
        for(unsigned i=0;i<length;++i) filtered+=history_[at_+i]*kernel_[i];
        return true;
    }
private:
    std::vector<float> kernel_;
    std::vector<Sample> history_;
    unsigned at_=0;
    int factor_,clock_=0;
};

class Spectrum {
public:
    Spectrum() {
        for(int i=0;i<fftSize;++i) window_[i]=.5f-.5f*std::cos(2*pi*i/(fftSize-1));
    }
    void push(IQ point) {history_[at_++]=point;at_%=fftSize;}
    void write(uint8_t *output) const {
        std::array<IQ,fftSize> transform{};
        for(unsigned i=0,reverse=0;i<fftSize;++i) {
            transform[reverse]=history_[(at_+i)%fftSize]*window_[i];
            for(unsigned bit=fftSize/2;bit;bit/=2) {
                reverse^=bit;
                if(reverse&bit) break;
            }
        }
        for(int step=2;step<=fftSize;step*=2) {
            const IQ rotate=std::polar(1.f,-2*pi/step);
            for(int offset=0;offset<fftSize;offset+=step) {
                IQ phase{1};
                for(int i=0;i<step/2;++i) {
                    const auto even=transform[offset+i];
                    const auto odd=transform[offset+i+step/2]*phase;
                    transform[offset+i]=even+odd;
                    transform[offset+i+step/2]=even-odd;
                    phase*=rotate;
                }
            }
        }
        for(int i=0;i<bins;++i) {
            const float amplitude=2*std::abs(transform[(i+fftSize-bins/2)%fftSize])/fftSize;
            const float db=20*std::log10(std::max(0.00001f,amplitude));
            output[i]=uint8_t(std::clamp((db+75)*4,0.f,255.f));
        }
    }
private:
    std::array<IQ,fftSize> history_{};
    std::array<float,fftSize> window_{};
    unsigned at_=0;
};

class Receiver {
public:
    explicit Receiver(std::string_view mode):am_(mode=="am"),wide_(mode=="wfm"),
        intermediate_(wide_?256000:32000),channel_(wide_?97:385,iqRate/intermediate_,wide_?97000:am_?5500:8500,iqRate),
        audio_(wide_?257:49,intermediate_/audioRate,wide_?6500:3400,intermediate_) {}

    bool push(uint8_t i,uint8_t q) {
        // The tuner LO is 256 kHz above the requested channel, away from its DC spike.
        static constexpr IQ shift[]={{1,0},{0,1},{-1,0},{0,-1}};
        const auto point=IQ{(float(i)-127.5f)/128,(float(q)-127.5f)/128}*shift[phase_++%4];
        spectrum_.push(point);
        IQ filtered;
        if(!channel_.push(point,filtered)) return true;
        float demodulated=0;
        if(am_) {
            const float envelope=std::abs(filtered);
            dc_+=(envelope-dc_)*.001f;
            demodulated=(envelope-dc_)*4;
        } else {
            const auto difference=filtered*std::conj(previous_);previous_=filtered;
            const float deviation=wide_?75000:5000;
            demodulated=std::atan2(difference.imag(),difference.real())*intermediate_/(2*pi*deviation);
        }
        float sample=0;
        if(!audio_.push(demodulated,sample)) return true;
        if(!am_) {
            const float timeConstant=wide_?.000075f:.00030f;
            const float coefficient=1-std::exp(-1.f/(audioRate*timeConstant));
            deemphasis_+=(sample-deemphasis_)*coefficient;
            sample=deemphasis_;
        }
        const auto value=uint16_t(int16_t(std::clamp(sample,-1.f,1.f)*25000));
        const auto at=bins+2*frames_++;
        frame_[at]=uint8_t(value);frame_[at+1]=uint8_t(value>>8);
        if(frames_!=frameSamples) return true;
        frames_=0;spectrum_.write(frame_.data());
        return std::fwrite(frame_.data(),1,frame_.size(),stdout)==frame_.size() && std::fflush(stdout)==0;
    }
private:
    bool am_,wide_;
    int intermediate_;
    Decimator<IQ> channel_;
    Decimator<float> audio_;
    Spectrum spectrum_;
    IQ previous_{};
    float dc_=0,deemphasis_=0;
    uint32_t phase_=0,frames_=0;
    std::array<uint8_t,bins+2*frameSamples> frame_{};
};
}

int main(int argc,char **argv) {
    if(argc!=2) return 2;
    const std::string_view mode=argv[1];
    if(mode!="wfm" && mode!="nfm" && mode!="am") return 2;
    Receiver receiver(mode);
    std::array<uint8_t,8192> buffer{};
    while(const auto bytes=std::fread(buffer.data(),1,buffer.size(),stdin)) {
        for(size_t i=0;i+1<bytes;i+=2) if(!receiver.push(buffer[i],buffer[i+1])) return 1;
        if(bytes%2) return 1;
    }
    return std::ferror(stdin)?1:0;
}
