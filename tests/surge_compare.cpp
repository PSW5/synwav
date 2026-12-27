#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdint>
#include <algorithm>
#include <array>
#include "sst/basic-blocks/simd/setup.h"
#include "sst/waveshapers.h"
#include "sst/filters/CytomicSVF.h"
#define SX_TEST
extern "C" { 
#include "fastmath.h"
#define static static __attribute__((unused))
#include "../surge.c"
#undef static
}
using namespace sst;
int main(){ sx_init();
 // fold
 waveshapers::QuadWaveshaperState st{}; float R[waveshapers::n_waveshaper_registers]; waveshapers::initializeWaveshaperRegister(waveshapers::WaveshaperType::wst_westfold,R);
 for(int i=0;i<waveshapers::n_waveshaper_registers;i++) st.R[i]=_mm_set1_ps(R[i]); st.init=_mm_cmpeq_ps(_mm_setzero_ps(),_mm_setzero_ps());
 auto op=waveshapers::GetQuadWaveshaper(waveshapers::WaveshaperType::wst_westfold);
 struct sx_fold f={0,0,6}; double e=0,p=0;
 for(int i=0;i<44100;i++){ float x=3.f*sinf(i*0.031f)*sinf(i*0.0007f); float a=_mm_cvtss_f32(op(&st,_mm_set1_ps(x),_mm_set1_ps(1.f))), b=sx_fold(&f,x); if(i>2){e+=(a-b)*(a-b);p+=a*a;} }
 printf("fold err %.1f dB\n",10*log10(e/p));
 filters::CytomicSVF s; s.setCoeff(filters::CytomicSVF::Mode::Bandpass,900,0.9f,1/44100.f); struct sx_svf v={}; sx_svf_set(&v,900,0.2f); e=p=0;
 for(int i=0;i<44100;i++){ float x=sinf(i*i*1e-5f); float L=x,RR=x; filters::CytomicSVF::step(s,L,RR); float a=L,b=sx_svf_run(&v,x,0); e+=(a-b)*(a-b);p+=a*a;}
 printf("svf err %.1f dB\n",10*log10(e/p));
}
