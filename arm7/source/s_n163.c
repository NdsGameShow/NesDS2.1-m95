#include <nds.h>
#include "c_defs.h"
#include "nestypes.h"
#include "audiosys.h"
#include "handler.h"
#include "nsf6502.h"
#include "nsdout.h"
#include "s_n163.h"

typedef struct {
	Uint8  ram[0x80];          /* 128-byte internal wave/register RAM */
	Int8   wave[0x100];        /* Unpacked 256 4-bit samples (-8..+7) */
	Uint32 phase[8];           /* Fixed-point 16.16 sample position within waveform */
	Uint32 step[8];            /* Precomputed 16.16 phase step per output sample */
	Uint32 inv_len[8];         /* Precomputed 24-bit reciprocal for fast modulo */
	Uint16 wave_len[8];        /* Waveform length (4..256) */
	Uint8  wave_addr[8];       /* Start nibble offset (0..255) */
	Uint8  vol[8];             /* Channel volume (0..15) */
	Uint32 audio_freq;         /* Output sample rate (e.g. 24064 Hz) */
	Int32  mix_scale;          /* Precomputed 8.8 output gain scale */
	Uint8  addr;               /* Current internal RAM address (0..0x7F) */
	Uint8  auto_inc;           /* Auto-increment flag (bit 7 of $F800) */
	Uint8  num_ch;             /* Active channels (1..8) */
} N163SOUND;

static N163SOUND n163s;

static void N163UpdateChannels(void)
{
	int i;
	Uint32 nch = ((n163s.ram[0x7F] >> 4) & 0x07) + 1;
	Uint32 afreq = n163s.audio_freq ? n163s.audio_freq : 24064U;
	Uint32 denom = nch * afreq;

	n163s.num_ch = (Uint8)nch;
	n163s.mix_scale = (nch > 1) ? (Int32)((7U * 256U) / (nch + 2U)) : 256;

	for (i = 0; i < 8; i++) {
		int base = 0x40 + i * 8;
		Uint32 freq = (Uint32)n163s.ram[base + 0]
		            | ((Uint32)n163s.ram[base + 2] << 8)
		            | (((Uint32)n163s.ram[base + 4] & 0x03) << 16);
		Uint16 len = (Uint16)(256 - (n163s.ram[base + 4] & 0xFC));

		n163s.wave_len[i]  = len;
		n163s.inv_len[i]   = len ? (0x1000000U / (Uint32)len) : 0U;
		n163s.wave_addr[i] = n163s.ram[base + 6];
		n163s.vol[i]       = n163s.ram[base + 7] & 0x0F;

		n163s.step[i] = (Uint32)((119318ULL * (unsigned long long)freq) / (unsigned long long)denom);
	}
}

void N163SyncFromIPC(void)
{
	volatile const Uint8 *shared = (volatile const Uint8 *)(IPC + 4608);
	int idx;
	int changed = 0;

	for (idx = 0; idx < 0x80; idx++) {
		Uint8 val = shared[idx];
		if (n163s.ram[idx] != val) {
			n163s.ram[idx] = val;
			n163s.wave[(idx << 1) + 0] = (Int8)((val & 0x0F) - 8);
			n163s.wave[(idx << 1) + 1] = (Int8)(((val >> 4) & 0x0F) - 8);
			changed = 1;
		}
	}
	if (changed) {
		N163UpdateChannels();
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
			N163UpdateChannels();
		}
		if (n163s.auto_inc) {
			n163s.addr = (idx + 1) & 0x7F;
		}
	}
}

Int32 N163SoundRender(void)
{
	int i, start;
	Int32 accum = 0;

	start = 8 - n163s.num_ch;
	for (i = 7; i >= start; i--) {
		Uint32 len = n163s.wave_len[i];
		Uint32 pos;
		Int8 sample;

		if (len == 0 || n163s.step[i] == 0 || n163s.vol[i] == 0)
			continue;

		n163s.phase[i] += n163s.step[i];
		pos = n163s.phase[i] >> 16;
		if (pos >= len) {
			Uint32 q = (pos * n163s.inv_len[i]) >> 24;
			pos -= q * len;
			while (pos >= len) pos -= len;
			n163s.phase[i] = (pos << 16) | (n163s.phase[i] & 0xFFFF);
		}

		sample = n163s.wave[(Uint8)(n163s.wave_addr[i] + pos)];
		accum += (Int32)sample * (Int32)n163s.vol[i];
	}

	if (n163s.num_ch > 1)
		accum = (accum * n163s.mix_scale) >> 8;

	return accum;
}

static void __fastcall N163SoundReset(void)
{
	Uint32 freq = NESAudioFrequencyGet();
	int i;
	if (freq == 0) freq = 24064U;
	for (i = 0; i < 0x80; i++) n163s.ram[i] = 0;
	for (i = 0; i < 0x100; i++) n163s.wave[i] = 0;
	for (i = 0; i < 8; i++) {
		n163s.phase[i] = 0;
		n163s.step[i] = 0;
		n163s.inv_len[i] = 0;
		n163s.wave_len[i] = 0;
		n163s.wave_addr[i] = 0;
		n163s.vol[i] = 0;
	}
	n163s.audio_freq = freq;
	n163s.mix_scale = 256;
	n163s.addr = 0;
	n163s.auto_inc = 0;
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
