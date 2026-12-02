#include <string.h>
#include "nestypes.h"
#include "audiosys.h"
#include "handler.h"
#include "nsf6502.h"
#include "nsdout.h"
#include "s_n163.h"

#define NES_BASECYCLES (21477270ULL)

typedef struct {
	Uint8  ram[0x80];          /* 128-byte internal wave/register RAM */
	Int8   wave[0x100];        /* Unpacked 256 4-bit samples (-8..+7) */
	Uint32 phase[8];           /* Fixed-point 16.16 sample position within waveform */
	Uint32 step[8];            /* Precomputed 16.16 phase step per output sample */
	Uint16 wave_len[8];        /* Waveform length (4..256) */
	Uint8  wave_addr[8];       /* Start nibble offset (0..255) */
	Uint8  vol[8];             /* Channel volume (0..15) */
	Uint32 audio_freq;         /* Output sample rate (e.g. 24064 Hz) */
	Uint8  addr;               /* Current internal RAM address (0..0x7F) */
	Uint8  auto_inc;           /* Auto-increment flag (bit 7 of $F800) */
	Uint8  num_ch;             /* Active channels (1..8) */
	Uint8  sound_disable;      /* Bit 6 of $E000 (1 = muted) */
} N163SOUND;

static N163SOUND n163s;

static void N163UpdateChannels(void)
{
	int i;
	Uint32 nch = ((n163s.ram[0x7F] >> 4) & 0x07) + 1;
	unsigned long long denom = 180ULL * (unsigned long long)nch * (unsigned long long)n163s.audio_freq;

	n163s.num_ch = (Uint8)nch;

	for (i = 0; i < 8; i++) {
		int base = 0x40 + i * 8;
		Uint32 freq = (Uint32)n163s.ram[base + 0]
		            | ((Uint32)n163s.ram[base + 2] << 8)
		            | (((Uint32)n163s.ram[base + 4] & 0x03) << 16);
		Uint16 len = (Uint16)(256 - (n163s.ram[base + 4] & 0xFC));
		n163s.wave_len[i]  = len;
		n163s.wave_addr[i] = n163s.ram[base + 6];
		n163s.vol[i]       = n163s.ram[base + 7] & 0x0F;

		/* Exact 16.16 phase step per output sample:
		 * step = (NES_BASECYCLES * freq) / (12 * 15 * nch * audio_freq) */
		n163s.step[i] = (Uint32)((NES_BASECYCLES * (unsigned long long)freq) / denom);
	}
}

void N163SoundWrite(Uint address, Uint value)
{
	Uint masked = address & 0xF800;

	if (masked == 0xF800) {
		n163s.addr     = value & 0x7F;
		n163s.auto_inc = (value & 0x80) ? 1 : 0;
	} else if (masked == 0x4800) {
		Uint8 idx = n163s.addr;
		n163s.ram[idx] = (Uint8)value;
		n163s.wave[(idx << 1) + 0] = (Int8)((value & 0x0F) - 8);
		n163s.wave[(idx << 1) + 1] = (Int8)(((value >> 4) & 0x0F) - 8);

		if (idx >= 0x40) {
			int ch = (idx - 0x40) >> 3;
			int reg = idx & 0x07;
			/* Writing to phase registers (reg 1, 3, 5) resets/updates phase */
			if (reg == 1 || reg == 3 || reg == 5) {
				int base = 0x40 + ch * 8;
				Uint32 raw_phase = (Uint32)n163s.ram[base + 1]
				                 | ((Uint32)n163s.ram[base + 3] << 8)
				                 | ((Uint32)n163s.ram[base + 5] << 16);
				n163s.phase[ch] = raw_phase;
			}
			N163UpdateChannels();
		}
		if (n163s.auto_inc) {
			n163s.addr = (idx + 1) & 0x7F;
		}
	} else if (masked == 0xE000) {
		n163s.sound_disable = (value & 0x40) ? 1 : 0;
	}
}

Int32 N163SoundRender(void)
{
	int i, start;
	Int32 accum = 0;

	if (n163s.sound_disable)
		return 0;

	start = 8 - n163s.num_ch;
	for (i = start; i < 8; i++) {
		Uint32 len = n163s.wave_len[i];
		Uint32 pos;
		Int8 sample;

		if (len == 0 || n163s.step[i] == 0)
			continue;

		n163s.phase[i] += n163s.step[i];
		pos = n163s.phase[i] >> 16;
		if (pos >= len) {
			pos %= len;
			n163s.phase[i] = (pos << 16) | (n163s.phase[i] & 0xFFFF);
		}

		sample = n163s.wave[(Uint8)(n163s.wave_addr[i] + pos)];
		accum += (Int32)sample * (Int32)n163s.vol[i];
	}

	/* Scale consistently regardless of active channel count */
	if (n163s.num_ch > 1)
		accum = (accum * 2) / n163s.num_ch;

	return accum;
}

static void __fastcall N163SoundReset(void)
{
	Uint32 freq = NESAudioFrequencyGet();
	if (freq == 0) freq = 24064;
	memset(&n163s, 0, sizeof(N163SOUND));
	n163s.audio_freq = freq;
	n163s.num_ch = 1;
}

static NES_RESET_HANDLER s_n163_reset_handler[] = {
	{ NES_RESET_SYS_NOMAL, N163SoundReset, },
	{ 0,                   0, },
};

void N163SoundInstall(void)
{
	NESResetHandlerInstall(s_n163_reset_handler);
}
