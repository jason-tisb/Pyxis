/* Host-only independent FFT adapter. Not linked into STM32 firmware.
 * Provides the CMSIS API subset used by the production vibration analyzer.
 * Double precision radix-2 FFT, inverse normalized by 1/N. */
#include "arm_math.h"
#include <math.h>
#include <assert.h>
#define HOST_N 4096U
#define HOST_PI 3.1415926535897932384626433832795
const arm_cfft_instance_f32 arm_cfft_sR_f32_len4096 = { HOST_N };
void arm_cfft_f32(const arm_cfft_instance_f32 *s, float *p, uint8_t inverse, uint8_t bitreverse)
{
    assert(s->fftLen == HOST_N && bitreverse == 1U);
    double re[HOST_N], im[HOST_N];
    unsigned n=s->fftLen;
    for (unsigned i=0;i<n;i++){re[i]=p[2*i];im[i]=p[2*i+1];}
    for (unsigned i=1,j=0;i<n;i++){
        unsigned bit=n>>1;
        for (;j&bit;bit>>=1) j^=bit;
        j^=bit;
        if(i<j){double a=re[i],b=im[i];re[i]=re[j];im[i]=im[j];re[j]=a;im[j]=b;}
    }
    for(unsigned len=2;len<=n;len<<=1){
        double angle=(inverse?2.0:-2.0)*HOST_PI/len;
        for(unsigned k=0;k<len/2;k++){
            double wr=cos(angle*k),wi=sin(angle*k);
            for(unsigned j=k;j<n;j+=len){
                unsigned q=j+len/2;
                double tr=wr*re[q]-wi*im[q],ti=wr*im[q]+wi*re[q];
                re[q]=re[j]-tr;im[q]=im[j]-ti;re[j]+=tr;im[j]+=ti;
            }
        }
    }
    for(unsigned i=0;i<n;i++){p[2*i]=(float)(re[i]/(inverse?n:1U));p[2*i+1]=(float)(im[i]/(inverse?n:1U));}
}
void arm_cmplx_mag_f32(const float *p,float *out,uint32_t n){for(uint32_t i=0;i<n;i++)out[i]=hypotf(p[2*i],p[2*i+1]);}
void arm_mean_f32(const float *p,uint32_t n,float *out){double sum=0;for(uint32_t i=0;i<n;i++)sum+=p[i];*out=(float)(sum/n);}
void arm_std_f32(const float *p,uint32_t n,float *out){float mean;double sum=0;arm_mean_f32(p,n,&mean);for(uint32_t i=0;i<n;i++){double d=(double)p[i]-mean;sum+=d*d;}*out=n>1?sqrtf((float)(sum/(n-1))):0.0f;}
