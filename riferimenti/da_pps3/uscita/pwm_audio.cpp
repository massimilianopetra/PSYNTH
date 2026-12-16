/*
 * pwm_audio.cpp
 *
 * Sigma-delta per il PWM audio (vedi pwm_audio.h). Solo interi.
 */

#include "pwm_audio.h"

void SigmaDelta::converti(const int16_t *in, int n, uint32_t *out, uint32_t livelli, int shift)
{
	int32_t r = resto;
	for (int i = 0; i < n; i++)
	{
		// livello voluto in 1/65536 di livello: dal 10% (campione -32768) al 90% (+32767) dei livelli
		int32_t voluto = (int32_t)(livelli * 6554u + (uint32_t)(in[i] + 32768) * livelli * 4u / 5u);
		for (int k = 0; k < AUDIO_RIPETI; k++)
		{
			int32_t acc = voluto + r;
			int32_t q = acc >> 16;
			if (q < 0) q = 0;
			if (q > (int32_t)livelli) q = (int32_t)livelli;
			r = acc - (q << 16);
			*out++ = (uint32_t)q << shift;
		}
	}
	resto = r;
}
