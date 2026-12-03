#include <nds.h>
#include "c_defs.h"
#include "nestypes.h"
#include "audiosys.h"
#include "handler.h"
#include "s_s5b.h"

/* Sunsoft 5B (AY-3-8910) 4-bit logarithmic DAC table (0..255 scale) */
static const Uint8 s5b_vol_tbl[16] = {
	0, 2, 3, 4, 6, 8, 11, 16, 23, 32, 45, 64, 90, 128, 180, 255
};

typedef struct {
	Uint8  regs[16];
	Uint8  last_env_trig;
	Uint8  last_env_shape;
	Uint32 tone_phase[3];
	Uint32 tone_step[3];
	Uint8  tone_out[3];
	Uint32 noise_phase;
	Uint32 noise_step;
	Uint32 noise_lfsr;
	Uint8  noise_out;
	Uint32 env_phase;
	Uint32 env_step;
	Int8   env_vol;
	Int8   env_dir;
	Uint8  env_hold;
	Uint8  env_alt;
	Uint8  env_holding;
	Uint32 audio_freq;
	Uint32 base_tone_step;
	Uint32 base_noise_step;
} S5BSOUND;

static S5BSOUND s5b;

static void S5BTriggerEnvelope(Uint8 shape)
{
	if (shape == s5b.last_env_shape && (shape & 0x09) == 0x08 && !s5b.env_holding) {
		return;
	}
	s5b.last_env_shape = shape;
	s5b.env_phase = 0;
	s5b.env_holding = 0;
	s5b.env_hold = (shape & 0x01) ? 1 : 0;
	s5b.env_alt  = (shape & 0x02) ? 1 : 0;

	if (shape & 0x04) {
		s5b.env_vol = 0;
		s5b.env_dir = 1;
	} else {
		s5b.env_vol = 15;
		s5b.env_dir = -1;
	}
	if ((shape & 0x08) == 0) {
		s5b.env_hold = 1;
		s5b.env_alt  = (shape & 0x04) ? 1 : 0;
	}
}

static void S5BUpdateParams(void)
{
	int ch;
	Uint32 nper;
	Uint32 eper;

	for (ch = 0; ch < 3; ch++) {
		Uint32 period = (Uint32)s5b.regs[ch * 2] | (((Uint32)s5b.regs[ch * 2 + 1] & 0x0F) << 8);
		if (period == 0)
			period = 1;
		s5b.tone_step[ch] = s5b.base_tone_step / period;
	}

	nper = s5b.regs[6] & 0x1F;
	if (nper == 0)
		nper = 1;
	s5b.noise_step = s5b.base_noise_step / nper;

	eper = (Uint32)s5b.regs[11] | ((Uint32)s5b.regs[12] << 8);
	if (eper == 0)
		eper = 1;
	s5b.env_step = (s5b.base_tone_step >> 4) / eper;
}

void S5BSyncFromIPC(void)
{
	volatile const Uint8 *shared = (volatile const Uint8 *)(IPC + 4608);
	int idx;
	int changed = 0;
	Uint8 trig;

	for (idx = 0; idx < 16; idx++) {
		Uint8 val = shared[idx];
		if (s5b.regs[idx] != val) {
			s5b.regs[idx] = val;
			changed = 1;
		}
	}

	trig = shared[16];
	if (trig != s5b.last_env_trig) {
		s5b.last_env_trig = trig;
		S5BTriggerEnvelope(s5b.regs[13] & 0x0F);
		changed = 1;
	}

	if (changed) {
		S5BUpdateParams();
	}
}

Int32 S5BSoundRender(void)
{
	int ch;
	Uint8 mixer = s5b.regs[7];
	Int32 accum = 0;

	/* Advance noise LFSR */
	s5b.noise_phase += s5b.noise_step;
	while (s5b.noise_phase >= 0x10000U) {
		Uint32 bit;
		s5b.noise_phase -= 0x10000U;
		bit = ((s5b.noise_lfsr >> 0) ^ (s5b.noise_lfsr >> 3)) & 1U;
		s5b.noise_lfsr = (s5b.noise_lfsr >> 1) | (bit << 16);
		s5b.noise_out = (Uint8)(s5b.noise_lfsr & 1U);
	}

	/* Advance hardware envelope */
	if (!s5b.env_holding) {
		s5b.env_phase += s5b.env_step;
		while (s5b.env_phase >= 0x10000U) {
			s5b.env_phase -= 0x10000U;
			s5b.env_vol += s5b.env_dir;
			if (s5b.env_vol > 15 || s5b.env_vol < 0) {
				if (s5b.env_hold) {
					if (s5b.env_alt) {
						s5b.env_vol = (s5b.env_dir > 0) ? 0 : 15;
					} else {
						s5b.env_vol = (s5b.env_dir > 0) ? 15 : 0;
					}
					s5b.env_holding = 1;
					break;
				} else {
					if (s5b.env_alt) {
						s5b.env_dir = -s5b.env_dir;
						s5b.env_vol = (s5b.env_dir > 0) ? 0 : 15;
					} else {
						s5b.env_vol = (s5b.env_dir > 0) ? 0 : 15;
					}
				}
			}
		}
	}

	/* Mix 3 channels */
	for (ch = 0; ch < 3; ch++) {
		Uint8 tone_en  = ((mixer >> ch) & 1U) == 0;
		Uint8 noise_en = ((mixer >> (ch + 3)) & 1U) == 0;
		Uint8 vreg = s5b.regs[8 + ch];
		Uint8 use_env = (vreg & 0x10) != 0;
		Uint8 vidx = use_env ? (Uint8)s5b.env_vol : (vreg & 0x0F);
		Int32 amp = (Int32)s5b_vol_tbl[vidx & 0x0F];

		if (s5b.tone_step[ch] >= 0x10000U) {
			s5b.tone_out[ch] = 0;
		} else {
			s5b.tone_phase[ch] += s5b.tone_step[ch];
			while (s5b.tone_phase[ch] >= 0x10000U) {
				s5b.tone_phase[ch] -= 0x10000U;
				s5b.tone_out[ch] ^= 1U;
			}
		}

		if (!tone_en && !noise_en) {
			accum += use_env ? ((amp << 1) - 255) : 0;
		} else if (noise_en && !s5b.noise_out) {
			accum -= amp;
		} else if (!tone_en) {
			accum += amp;
		} else {
			accum += s5b.tone_out[ch] ? amp : -amp;
		}
	}

	return accum;
}

static void __fastcall S5BSoundReset(void)
{
	Uint32 freq = NESAudioFrequencyGet();
	int i;
	if (freq == 0) freq = 24064U;
	for (i = 0; i < 16; i++) s5b.regs[i] = 0;
	s5b.regs[7] = 0x3F;
	s5b.last_env_trig = 0;
	s5b.last_env_shape = 0xFF;
	for (i = 0; i < 3; i++) {
		s5b.tone_phase[i] = 0;
		s5b.tone_step[i] = 0;
		s5b.tone_out[i] = 0;
	}
	s5b.noise_phase = 0;
	s5b.noise_step = 0;
	s5b.noise_lfsr = 1;
	s5b.noise_out = 0;
	s5b.env_phase = 0;
	s5b.env_step = 0;
	s5b.env_vol = 0;
	s5b.env_dir = 0;
	s5b.env_hold = 0;
	s5b.env_alt = 0;
	s5b.env_holding = 1;
	s5b.audio_freq = freq;
	s5b.base_tone_step  = (Uint32)(7330906112ULL / (unsigned long long)freq);
	s5b.base_noise_step = (Uint32)(3665453056ULL / (unsigned long long)freq);
}

static NES_RESET_HANDLER s_s5b_reset_handler[] = {
	{ NES_RESET_SYS_NOMAL, S5BSoundReset, },
	{ 0,                   0, },
};

void S5BSoundInstall(void)
{
	NESResetHandlerInstall(s_s5b_reset_handler);
}
