/*
 * audio.cpp
 *
 * Uscita audio PWM (vedi audio.h). Due canali DMA a ping-pong come la VGA: ognuno suona un blocco
 * e passa il turno all'altro; l'interrupt (core 0, DMA_IRQ_1) segna libero il blocco appena finito.
 * Se il core 0 non lo riempie in tempo, il canale ripete il blocco vecchio (si sente un difetto,
 * conteggiato in audio_buchi).
 */

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "audio.h"
#include "pwm_audio.h"

static const uint32_t CHIP_HZ = 49716;		// 3 579 545 / 72: il ritmo del YM3812

static uint32_t uscita[2][AUDIO_BLOCCO * AUDIO_RIPETI];
static int16_t campioni[AUDIO_BLOCCO];
static volatile uint8_t libero[2];			// 1 = il DMA l'ha finito, da riempire
static volatile uint32_t buchi;
static int dma_c[2];
static uint32_t livelli;
static int spostamento;
static SigmaDelta sd;
static int prossimo;						// prossimo blocco da riempire

static void __not_in_flash_func(fine_blocco)()
{
	for (int i = 0; i < 2; i++)
		if (dma_hw->ints1 & (1u << dma_c[i]))
		{
			dma_hw->ints1 = 1u << dma_c[i];
			if (libero[i])
				buchi++;			// era gia' libero: e' stato suonato di nuovo, vecchio
			libero[i] = 1;
			dma_channel_set_read_addr(dma_c[i], uscita[i], false);
		}
}

uint32_t audio_avvia(uint32_t sys_hz)
{
	livelli = (sys_hz + CHIP_HZ * AUDIO_RIPETI / 2) / (CHIP_HZ * AUDIO_RIPETI);	// TOP + 1
	gpio_set_function(AUDIO_PIN, GPIO_FUNC_PWM);
	uint slice = pwm_gpio_to_slice_num(AUDIO_PIN);
	spostamento = pwm_gpio_to_channel(AUDIO_PIN) == PWM_CHAN_B ? 16 : 0;
	pwm_config c = pwm_get_default_config();
	pwm_config_set_clkdiv_int(&c, 1);
	pwm_config_set_wrap(&c, livelli - 1);
	pwm_init(slice, &c, false);
	pwm_set_gpio_level(AUDIO_PIN, livelli / 2);

	// silenzio (meta' scala) in entrambi i blocchi
	for (int i = 0; i < AUDIO_BLOCCO; i++)
		campioni[i] = 0;
	for (int b = 0; b < 2; b++)
		sd.converti(campioni, AUDIO_BLOCCO, uscita[b], livelli, spostamento);

	for (int i = 0; i < 2; i++)
		dma_c[i] = dma_claim_unused_channel(true);
	for (int i = 0; i < 2; i++)
	{
		dma_channel_config d = dma_channel_get_default_config(dma_c[i]);
		channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
		channel_config_set_read_increment(&d, true);
		channel_config_set_write_increment(&d, false);
		channel_config_set_dreq(&d, pwm_get_dreq(slice));
		channel_config_set_chain_to(&d, dma_c[i ^ 1]);
		dma_channel_configure(dma_c[i], &d, &pwm_hw->slice[slice].cc, uscita[i],
			AUDIO_BLOCCO * AUDIO_RIPETI, false);
		dma_channel_set_irq1_enabled(dma_c[i], true);
	}
	irq_set_exclusive_handler(DMA_IRQ_1, fine_blocco);
	irq_set_enabled(DMA_IRQ_1, true);

	libero[0] = 0;
	libero[1] = 0;
	prossimo = 0;
	pwm_set_enabled(slice, true);
	dma_channel_start(dma_c[0]);
	return sys_hz / (livelli * AUDIO_RIPETI);
}

int16_t *audio_libero()
{
	return libero[prossimo] ? campioni : 0;
}

void audio_pronto()
{
	sd.converti(campioni, AUDIO_BLOCCO, uscita[prossimo], livelli, spostamento);
	libero[prossimo] = 0;
	prossimo ^= 1;
}

uint32_t audio_buchi() { return buchi; }
