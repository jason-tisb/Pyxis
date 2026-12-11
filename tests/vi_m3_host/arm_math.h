#pragma once
#include <stdint.h>
typedef float float32_t;
typedef struct {uint16_t fftLen;} arm_cfft_instance_f32;
void arm_cfft_f32(const arm_cfft_instance_f32 *,float *,uint8_t,uint8_t);
void arm_cmplx_mag_f32(const float *,float *,uint32_t);
void arm_mean_f32(const float *,uint32_t,float *);
void arm_std_f32(const float *,uint32_t,float *);
