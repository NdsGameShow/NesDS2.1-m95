#include <nds.h>
#include <string.h>
#include "c_defs.h"
#include "audiosys.h"
#include "s_vrc7.h"

/*
 * Konami VRC7 (YM2413 derivative) 6-channel 2-operator FM synthesizer
 * Ultra-fast integer LUT implementation tuned for Nintendo DS ARM7 (33.51MHz, no cache)
 */

static const Uint8 vrc7_rom_patches[15][8] = {
	{ 0x03, 0x21, 0x05, 0x06, 0xE8, 0x81, 0x42, 0x27 }, /* 01: Buzzy Bell */
	{ 0x13, 0x41, 0x14, 0x0D, 0xD8, 0xF6, 0x23, 0x12 }, /* 02: Guitar */
	{ 0x11, 0x11, 0x08, 0x08, 0xFA, 0xB2, 0x20, 0x12 }, /* 03: Wurly */
	{ 0x31, 0x61, 0x0C, 0x07, 0xA8, 0x64, 0x61, 0x27 }, /* 04: Flute */
	{ 0x32, 0x21, 0x1E, 0x06, 0xE1, 0x76, 0x01, 0x28 }, /* 05: Clarinet */
	{ 0x02, 0x01, 0x06, 0x00, 0xA3, 0xE2, 0xF4, 0xF4 }, /* 06: Synth */
	{ 0x21, 0x61, 0x1D, 0x07, 0x82, 0x81, 0x11, 0x07 }, /* 07: Trumpet */
	{ 0x23, 0x21, 0x22, 0x17, 0xA2, 0x72, 0x01, 0x17 }, /* 08: Organ */
	{ 0x35, 0x11, 0x25, 0x00, 0x40, 0x73, 0x72, 0x01 }, /* 09: Bells */
	{ 0xB5, 0x01, 0x0F, 0x0F, 0xA8, 0xA5, 0x51, 0x02 }, /* 0A: Vibes */
	{ 0x17, 0xC1, 0x24, 0x07, 0xF8, 0xF8, 0x22, 0x12 }, /* 0B: Vibraphone */
	{ 0x71, 0x23, 0x11, 0x06, 0x65, 0x74, 0x18, 0x16 }, /* 0C: Tutti */
	{ 0x01, 0x02, 0xD3, 0x05, 0xC9, 0x95, 0x03, 0x02 }, /* 0D: Fretless */
	{ 0x61, 0x63, 0x0C, 0x00, 0x94, 0xC0, 0x33, 0xF6 }, /* 0E: Synth Bass */
	{ 0x21, 0x72, 0x0D, 0x00, 0xC1, 0xD5, 0x56, 0x06 }  /* 0F: Sweep */
};

static const Uint8 ml_table[16] = {
	1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30
};

/* Signed 512-entry sine table (-1024 .. +1024) */
static Int16 sin512[512];

/* Exponential gain table (0..127 -> 0..256) */
static const Uint16 gain128[128] = {
	  0,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,
	  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  3,  3,  3,  3,
	  3,  3,  3,  3,  4,  4,  4,  4,  4,  4,  5,  5,  5,  5,  5,  6,
	  6,  6,  6,  7,  7,  7,  7,  8,  8,  8,  9,  9,  9, 10, 10, 11,
	 11, 12, 12, 13, 13, 14, 14, 15, 16, 16, 17, 18, 19, 19, 20, 21,
	 22, 23, 24, 25, 27, 28, 29, 31, 32, 34, 35, 37, 39, 41, 43, 45,
	 47, 50, 52, 55, 58, 61, 64, 67, 71, 74, 78, 82, 87, 91, 96,101,
	106,112,118,124,130,137,144,152,160,168,177,187,197,207,218,256
};

/* Attack/Decay step per 128-sample block (~188Hz) */
static const Int16 eg_block_step[16] = {
	0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 160, 2048
};

enum {
	EG_OFF = 0,
	EG_ATTACK = 1,
	EG_DECAY = 2,
	EG_SUSTAIN = 3,
	EG_RELEASE = 4
};

typedef struct {
	Uint32 phase;
	Uint32 dphase;
	Int32  eg_val;       /* 0 (silent) .. 2048 (max) */
	Int32  gain;         /* target linear gain (0..256) */
	Int32  cur_gain;     /* smoothed linear gain (0..256) */
	Uint8  eg_mode;
	Uint8  eg_type;
	Uint8  ml;
	Uint8  tl;
	Uint8  wave;
	Uint8  fb;
	Uint8  ar;
	Uint8  dr;
	Uint8  sl;
	Uint8  rr;
	Int32  fb_prev;
} FAST_SLOT;

typedef struct {
	FAST_SLOT mod;
	FAST_SLOT car;
	Uint16 fnum;
	Uint8  block;
	Uint8  key_on;
	Uint8  sus;
	Uint8  inst;
	Uint8  vol;
} FAST_CH;

typedef struct {
	FAST_CH ch[6];
	Uint8   regs[64];
	Uint32  freq_scale;
	Uint8   last_trig;
	Uint8   last_key_trig[6];
} FAST_VRC7;

static FAST_VRC7 vrc7;

static inline Int32 interp_gain(Int32 eg_val, Int32 offset)
{
	Int32 fine = eg_val + (offset << 4);
	Int32 idx, frac, g0, g1;
	if (fine <= 0) return 0;
	idx = fine >> 4;
	if (idx >= 127) return gain128[127];
	frac = fine & 15;
	g0 = gain128[idx];
	g1 = gain128[idx + 1];
	return g0 + (((g1 - g0) * frac) >> 4);
}

static void update_slot_gain(int c)
{
	FAST_CH *ch = &vrc7.ch[c];
	Int32 m_off = -(ch->mod.tl << 1);
	Int32 c_off = -(ch->vol * 5) + ((ch->block <= 2) ? 14 : 0);

	if (ch->mod.eg_mode == EG_OFF) ch->mod.gain = 0;
	else ch->mod.gain = interp_gain(ch->mod.eg_val, m_off);

	if (ch->car.eg_mode == EG_OFF || ch->vol >= 15) ch->car.gain = 0;
	else ch->car.gain = interp_gain(ch->car.eg_val, c_off);
}

static void update_ch_params(int c)
{
	FAST_CH *ch = &vrc7.ch[c];
	const Uint8 *p = (ch->inst == 0) ? &vrc7.regs[0] : vrc7_rom_patches[ch->inst - 1];
	Uint32 base_dp;

	ch->mod.eg_type = (p[0] >> 5) & 1;
	ch->mod.ml      = p[0] & 0x0F;

	ch->car.eg_type = (p[1] >> 5) & 1;
	ch->car.ml      = p[1] & 0x0F;

	ch->mod.tl      = p[2] & 0x3F;

	ch->car.wave    = (p[3] >> 4) & 1;
	ch->mod.wave    = (p[3] >> 3) & 1;
	ch->mod.fb      = p[3] & 0x07;

	ch->mod.ar      = (p[4] >> 4) & 0x0F;
	ch->mod.dr      = p[4] & 0x0F;
	ch->car.ar      = (p[5] >> 4) & 0x0F;
	ch->car.dr      = p[5] & 0x0F;

	ch->mod.sl      = (p[6] >> 4) & 0x0F;
	ch->mod.rr      = p[6] & 0x0F;
	ch->car.sl      = (p[7] >> 4) & 0x0F;
	ch->car.rr      = p[7] & 0x0F;

	/* 18-bit phase increment (bits 17..9 = 0..511) */
	base_dp = ((Uint32)ch->fnum << ch->block) >> 1;
	base_dp = (Uint32)(((u64)base_dp * vrc7.freq_scale) >> 16);
	ch->mod.dphase = (base_dp * ml_table[ch->mod.ml]) >> 1;
	ch->car.dphase = (base_dp * ml_table[ch->car.ml]) >> 1;

	update_slot_gain(c);
}

static void key_on_ch(int c)
{
	FAST_CH *ch = &vrc7.ch[c];
	ch->mod.phase = 0;
	ch->car.phase = 0;
	ch->mod.fb_prev = 0;
	ch->mod.eg_val = 0;
	ch->car.eg_val = 0;
	ch->mod.eg_mode = EG_ATTACK;
	ch->car.eg_mode = EG_ATTACK;
	update_ch_params(c);
}

static void key_off_ch(int c)
{
	FAST_CH *ch = &vrc7.ch[c];
	if (ch->mod.eg_mode != EG_OFF) ch->mod.eg_mode = EG_RELEASE;
	if (ch->car.eg_mode != EG_OFF) ch->car.eg_mode = EG_RELEASE;
	update_slot_gain(c);
}

void VRC7WriteReg(Uint8 addr, Uint8 val)
{
	addr &= 0x3F;
	vrc7.regs[addr] = val;

	if (addr <= 0x07) {
		int c;
		for (c = 0; c < 6; c++) {
			if (vrc7.ch[c].inst == 0) update_ch_params(c);
		}
		return;
	}
	if (addr >= 0x10 && addr <= 0x15) {
		int c = addr - 0x10;
		vrc7.ch[c].fnum = (vrc7.ch[c].fnum & 0x100) | val;
		update_ch_params(c);
		return;
	}
	if (addr >= 0x20 && addr <= 0x25) {
		int c = addr - 0x20;
		Uint8 new_key = (val >> 4) & 1;
		Uint8 old_key = vrc7.ch[c].key_on;
		vrc7.ch[c].fnum   = (vrc7.ch[c].fnum & 0x0FF) | ((Uint16)(val & 0x01) << 8);
		vrc7.ch[c].block  = (val >> 1) & 0x07;
		vrc7.ch[c].sus    = (val >> 5) & 1;
		vrc7.ch[c].key_on = new_key;

		if (new_key && !old_key) key_on_ch(c);
		else if (!new_key && old_key) key_off_ch(c);
		else update_ch_params(c);
		return;
	}
	if (addr >= 0x30 && addr <= 0x35) {
		int c = addr - 0x30;
		vrc7.ch[c].inst = (val >> 4) & 0x0F;
		vrc7.ch[c].vol  = val & 0x0F;
		update_ch_params(c);
		return;
	}
}

static void step_slot_block(FAST_SLOT *s, Uint8 sus, Uint8 key_on)
{
	Int32 sl_target = 2048 - ((Int32)s->sl << 7);
	switch (s->eg_mode) {
	case EG_ATTACK:
		if (s->ar == 0) break;
		s->eg_val += (Int32)eg_block_step[s->ar] << 2;
		if (s->eg_val >= 2048) {
			s->eg_val = 2048;
			s->eg_mode = EG_DECAY;
		}
		break;
	case EG_DECAY:
		if (s->dr > 0) s->eg_val -= (Int32)eg_block_step[s->dr];
		if (s->eg_val <= sl_target) {
			s->eg_val = sl_target;
			s->eg_mode = EG_SUSTAIN;
		}
		break;
	case EG_SUSTAIN:
		if (!s->eg_type) {
			Uint8 r = s->rr ? s->rr : 1;
			s->eg_val -= (Int32)eg_block_step[r];
			if (s->eg_val <= 0) {
				s->eg_val = 0;
				s->eg_mode = EG_OFF;
			}
		}
		break;
	case EG_RELEASE: {
		Uint8 r = sus ? 5 : (s->rr ? s->rr : 7);
		if (!key_on && !s->eg_type && r < s->rr) r = s->rr;
		s->eg_val -= (Int32)eg_block_step[r];
		if (s->eg_val <= 0) {
			s->eg_val = 0;
			s->eg_mode = EG_OFF;
		}
		break;
	}
	default:
		break;
	}
}

static int vrc7_active = 0;

int VRC7IsActive(void)
{
	return vrc7_active;
}

void VRC7SyncFromIPC(void)
{
	static Uint8 last_load_trig = 0;
	volatile const Uint8 *shared = (volatile const Uint8 *)(IPC + 4608);
	Uint8 trig = shared[0x40];
	int i, c;

	if (shared[0xEF] != last_load_trig) {
		last_load_trig = shared[0xEF];
		vrc7.last_trig = (Uint8)(trig ^ 0xFF);
	}

	if (trig != vrc7.last_trig) {
		vrc7.last_trig = trig;
		for (i = 0x00; i <= 0x07; i++) {
			Uint8 v = shared[i];
			if (v != vrc7.regs[i]) VRC7WriteReg((Uint8)i, v);
		}
		for (i = 0x30; i <= 0x35; i++) {
			Uint8 v = shared[i];
			if (v != vrc7.regs[i]) VRC7WriteReg((Uint8)i, v);
		}
		for (i = 0x10; i <= 0x15; i++) {
			Uint8 v = shared[i];
			if (v != vrc7.regs[i]) VRC7WriteReg((Uint8)i, v);
		}
		for (i = 0x20; i <= 0x25; i++) {
			Uint8 v = shared[i];
			if (v & 0x10) vrc7_active = 1;
			if (v != vrc7.regs[i]) VRC7WriteReg((Uint8)i, v);
		}
		for (c = 0; c < 6; c++) {
			Uint8 kt = shared[0x41 + c];
			if (kt != vrc7.last_key_trig[c]) {
				vrc7.last_key_trig[c] = kt;
				vrc7_active = 1;
				if (vrc7.ch[c].key_on) key_on_ch(c);
			}
		}
	}

	for (c = 0; c < 6; c++) {
		if (vrc7.ch[c].car.eg_mode != EG_OFF) {
			step_slot_block(&vrc7.ch[c].mod, vrc7.ch[c].sus, vrc7.ch[c].key_on);
			step_slot_block(&vrc7.ch[c].car, vrc7.ch[c].sus, vrc7.ch[c].key_on);
			update_slot_gain(c);
		}
	}
}

Int32 VRC7SoundRender(void)
{
	Int32 total = 0;
	int c;

	for (c = 0; c < 6; c++) {
		FAST_CH *ch = &vrc7.ch[c];
		Int32 mod_out = 0;
		Int32 c_wave;
		Uint32 c_pg;

		ch->car.cur_gain += (ch->car.gain - ch->car.cur_gain) >> 2;
		if (ch->car.cur_gain <= 1 && ch->car.gain == 0) {
			ch->car.cur_gain = 0;
			ch->mod.cur_gain = 0;
			continue;
		}
		ch->mod.cur_gain += (ch->mod.gain - ch->mod.cur_gain) >> 2;

		if (ch->mod.cur_gain > 0) {
			Int32 fb = ch->mod.fb ? (ch->mod.fb_prev >> (12 - ch->mod.fb)) : 0;
			Uint32 m_pg;
			Int32 m_wave;
			ch->mod.phase += (ch->mod.dphase << 1);
			m_pg = ((ch->mod.phase >> 9) + (Uint32)fb) & 511;
			m_wave = sin512[m_pg];
			if (ch->mod.wave && m_wave < 0) m_wave = 0;
			mod_out = (m_wave * ch->mod.cur_gain) >> 8;
			ch->mod.fb_prev = mod_out;
		}

		ch->car.phase += (ch->car.dphase << 1);
		c_pg = ((ch->car.phase >> 9) + (Uint32)(mod_out >> 5)) & 511;
		c_wave = sin512[c_pg];
		if (ch->car.wave && c_wave < 0) c_wave = 0;

		total += (c_wave * ch->car.cur_gain) >> 4;
	}

	/* Soft-knee compression above +/-16384 to round off FM attack spikes without hard clipping */
	if (total > 16384) total = 16384 + (((total - 16384) * 3) >> 3);
	else if (total < -16384) total = -16384 + (((total + 16384) * 3) >> 3);
	if (total > 26000) total = 26000;
	else if (total < -26000) total = -26000;
	return total;
}

void VRC7SoundReset(void)
{
	vrc7_active = 0;
	static const Uint16 q128[128] = {
		   0,  13,  25,  38,  50,  63,  75,  88, 100, 113, 126, 138, 151, 163, 175, 188,
		 200, 212, 224, 237, 249, 261, 273, 285, 297, 309, 321, 333, 344, 356, 368, 379,
		 391, 402, 414, 425, 436, 447, 458, 469, 480, 491, 502, 512, 523, 533, 544, 554,
		 564, 574, 584, 594, 604, 613, 623, 632, 642, 651, 660, 669, 678, 687, 695, 704,
		 712, 720, 728, 736, 744, 752, 760, 767, 775, 782, 789, 796, 803, 810, 816, 823,
		 829, 835, 841, 847, 853, 858, 864, 869, 875, 880, 885, 890, 894, 899, 903, 908,
		 912, 916, 920, 924, 927, 931, 934, 937, 940, 943, 946, 949, 951, 954, 956, 958,
		 960, 962, 964, 966, 967, 969, 970, 971, 972, 973, 974, 975, 975, 976, 976, 976
	};
	Uint32 sample_rate = NESAudioFrequencyGet();
	int i;

	if (sample_rate == 0) sample_rate = 24064;
	memset(&vrc7, 0, sizeof(vrc7));
	vrc7.freq_scale = (49716UL << 16) / sample_rate;
	vrc7.last_trig = 0xFF;

	for (i = 0; i < 128; i++) {
		Int16 v = (Int16)q128[i];
		sin512[i]       = v;
		sin512[255 - i] = v;
		sin512[256 + i] = -v;
		sin512[511 - i] = -v;
	}
}

void VRC7SoundInstall(void)
{
	VRC7SoundReset();
}
