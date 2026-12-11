/* VI-M3.1..4: production analyzer and register map with independent host FFT.
 * Physical sensor and STM32 CMSIS execution are deliberately outside this test. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "vibration_algorithm.h"
#include "vibration_measurement_diagnostics.h"
#include "modbus_map.h"

#define D_PI 3.1415926535897932384626433832795
static float samples[FFT_LENGTH];
static USHORT wire[RESULT_DATA_PER_AXIS];
float32_t g_bpfo=0, g_bpfi=0, g_bsf=0, g_ftf=0;
static VibConfig_t config={.filter_high_pass_hz=10,.filter_low_pass_hz=13333,.alarm_threshold_g=8.0f};
static VibrationAnalysisResult_t result;
static VibrationAnalysisContext_t ctx={.config=&config,.shaft_freq_hz_override=50.0f};

static void near_value(const char *label,double actual,double expected,double tol)
{
    if (!isfinite(actual) || fabs(actual-expected)>tol){
        fprintf(stderr,"%s: got %.9g expected %.9g +/- %.9g\n",label,actual,expected,tol);
        exit(1);
    }
}
static void analyze(void){assert(VibrationAnalyzer_Analyze(samples,'x',&ctx,&result,wire,sizeof(wire)));}
static void tone(double hz,double a,double dc,double phase){
    for(unsigned i=0;i<FFT_LENGTH;i++)samples[i]=(float)(dc+a*sin(2*D_PI*hz*i/FS+phase));
}
static double bin_hz(unsigned bin){return (double)FS*bin/FFT_LENGTH;}
static void test_dc(void)
{
    for(int sign=-1;sign<=1;sign+=2){
        tone(bin_hz(2),0,sign*1.15,0);analyze();
        near_value("signed mean",result.acc_mean_g,sign*1.15,0.0001);
        near_value("raw rms",result.acc_rms_g,1.15,0.0001);
        near_value("dynamic rms",result.dynamic_acc_rms_g,0,0.0001);
        near_value("dynamic peak",result.dynamic_acc_peak_g,0,0.0001);
        near_value("DC velocity",result.vel_rms,0,0.00001);
        near_value("DC displacement",result.disp_p2p,0,0.00001);
        assert(wire[4]==0 && wire[5]==0 && wire[6]==0);
    }
    assert(PyxisVibration_EncodeSignedMg(-1.15f)==(uint16_t)(int16_t)-1150);
    assert(PyxisVibration_EncodeSignedMg(1.15f)==1150U);
}
static void test_tone(unsigned bin)
{
    double f=bin_hz(bin), amplitude=.1, vp=9806.65*amplitude/(2*D_PI*f), vr=vp/sqrt(2.0);
    double dp=2*vp/(2*D_PI*f);
    tone(f,amplitude,1.15,0);analyze();
    near_value("DC mean",result.acc_mean_g,1.15,0.0001);
    near_value("AC rms",result.dynamic_acc_rms_g,amplitude/sqrt(2.0),0.0001);
    near_value("AC peak",result.dynamic_acc_peak_g,amplitude,0.0001);
    near_value("AC crest",result.dynamic_crest_factor,sqrt(2.0),0.002);
    near_value("velocity RMS",result.vel_rms,vr,vr*.002+1e-5);
    near_value("velocity peak",result.vel_peak,vp,vp*.002+1e-5);
    near_value("displacement P-P",result.disp_p2p,dp,dp*.003+1e-6);
    near_value("velocity register",wire[4]*.01,vr,.0051+vr*.002);
    near_value("displacement register",wire[6]*.001,dp,.00051+dp*.003);
    if(bin<QUANTITY_USED_FFT_SAMPLE){
        assert(wire[10]==(uint16_t)f);
        near_value("FFT peak register",wire[30]*.01,vp,.0051+vp*.002);
    }
    uint16_t d[PYXIS_MEASUREMENT_DIAG_COUNT];
    PyxisVibration_WriteMeasurementDiagnostics(d,0x12345678U,8U,8U,&result,&result,&result);
    assert(d[0]==1 && d[1]==0x5678 && d[2]==0x1234 && d[3]==8 && d[4]==8);
    assert(d[5]==1150 && d[6]==71 && d[7]==100 && d[8]==1414 && d[9]==1050 && d[10]==1250);
    for(unsigned i=0;i<6;i++)assert(d[5+i]==d[11+i] && d[5+i]==d[17+i]);
    printf("bin %u %.4f Hz: RMS %.6f mm/s; peak %.6f mm/s; displacement %.9f mm\n",bin,f,result.vel_rms,result.vel_peak,result.disp_p2p);
}
static void test_filters(void)
{
    tone(bin_hz(1),.1,1.15,0);analyze();
    near_value("HP stop bin",result.vel_rms,0,0.0001);
    config.filter_low_pass_hz=100;
    tone(bin_hz(20),.1,1.15,0);analyze();
    near_value("LP stop bin",result.vel_rms,0,0.0001);
    config.filter_low_pass_hz=13333;
}
static void test_multitone(void)
{
    const double f1=bin_hz(2),f2=bin_hz(8),a1=.08,a2=.05;
    const double v1=9806.65*a1/(2*D_PI*f1),v2=9806.65*a2/(2*D_PI*f2);
    double min=1e9,max=-1e9,peak=0;
    for(unsigned i=0;i<FFT_LENGTH;i++){
        double t=i/(double)FS;
        samples[i]=(float)(1.15+a1*sin(2*D_PI*f1*t)+a2*cos(2*D_PI*f2*t));
        double d=-v1/(2*D_PI*f1)*sin(2*D_PI*f1*t)-v2/(2*D_PI*f2)*cos(2*D_PI*f2*t);
        double v=-v1*cos(2*D_PI*f1*t)+v2*sin(2*D_PI*f2*t);
        if(d<min)min=d;
        if(d>max)max=d;
        if(fabs(v)>peak)peak=fabs(v);
    }
    analyze();near_value("mixed RMS",result.vel_rms,sqrt((v1*v1+v2*v2)/2),.002);
    near_value("mixed peak",result.vel_peak,peak,.003);
    near_value("mixed displacement",result.disp_p2p,max-min,.0001);
}
static void characterize_off_bin(void)
{
    const double f[]={10,12,13,15,20,25,30,50,60,100,500,1000,2000,6000};
    puts("Off-bin characterization (not pass criteria): frequency, min/max relative RMS, peak, P-P");
    for(unsigned j=0;j<sizeof(f)/sizeof(f[0]);j++){
        double vp=.1*9806.65/(2*D_PI*f[j]),dp=2*vp/(2*D_PI*f[j]);
        double lo[3]={1e9,1e9,1e9},hi[3]={0,0,0};
        for(unsigned k=0;k<12;k++){
            tone(f[j],.1,0,2*D_PI*k/12);analyze();
            double ratios[]={result.vel_rms/(vp/sqrt(2.0)),result.vel_peak/vp,result.disp_p2p/dp};
            for(unsigned p=0;p<3;p++){
                assert(isfinite(ratios[p]));
                if(ratios[p]<lo[p])lo[p]=ratios[p];
                if(ratios[p]>hi[p])hi[p]=ratios[p];
            }
        }
        printf("%.1f Hz RMS %.4f..%.4f peak %.4f..%.4f P-P %.4f..%.4f\n",f[j],lo[0],hi[0],lo[1],hi[1],lo[2],hi[2]);
    }
}
int main(void)
{
    assert(ModbusMap_ValidateIntegrity());
    assert(ModbusMap_Find(MODBUS_MAP_REGISTER_INPUT,2958U)==NULL);
    const modbus_map_entry_t *d=ModbusMap_Find(MODBUS_MAP_REGISTER_INPUT,2990U);
    assert(d && d->count==23U && d->access==MODBUS_MAP_ACCESS_READ_ONLY);
    assert(ModbusMap_Find(MODBUS_MAP_REGISTER_INPUT,3012U)==d);
    assert(ModbusMap_Find(MODBUS_MAP_REGISTER_INPUT,3013U)==NULL);
    test_dc();test_tone(2);test_tone(8);test_tone(154);test_tone(308);
    test_filters();test_multitone();characterize_off_bin();
    puts("VI-M3 coherent-signal, DC, filter, mixed-tone and diagnostic encoding checks passed.");
    return 0;
}
