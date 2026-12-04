#include <nds.h>
#include "c_defs.h"
#include "nestypes.h"
#include "audiosys.h"
#include "handler.h"
#include "s_mmc5.h"

#define NES_BASECYCLES (21477270U)
#define CPS_BITS 16

static const Uint8 mmc5_duty_table[4] = { 2, 4, 8, 12 };

static const Uint8 mmc5_length_table[32] = {
	0x0A, 0xFE, 0x14, 0x02, 0x28, 0x04, 0x50, 0x06,
	0xA0, 0x08, 0x3C, 0x0A, 0x0E, 0x0C, 0x1A, 0x0E,
	0x0C, 0x10, 0x18, 0x12, 0x30, 0x14, 0x60, 0x16,
	0xC0, 0x18, 0x48, 0x1A, 0x10, 0x1C, 0x20, 0x1E,
};

typedef struct {
	Uint32 lc_counter;
	Uint8  lc_disable;
	Uint8  ed_disable;
	Uint8  ed_counter;
	Uint8  ed_rate;
	Uint8  ed_timer;
	Uint8  ed_loop;
	Uint8  ed_volume;
	Uint8  ed_start;
	Uint32 cps;
	Uint32 cpf;
	Uint32 fc;
	Uint32 wl;
	Uint32 pt;
	Uint8  st;
	Uint8  fp;
	Uint8  duty;
	Uint8  key;
} MMC5_PULSE;

typedef struct {
	MMC5_PULSE pulse[2];
	Uint8  regs[0x16];
	Uint8  last_trig03;
	Uint8  last_trig07;
	Uint8  last_trig15;
	Uint8  pcm_mode;
	Uint8  pcm_out;
} MMC5SOUND;

static MMC5SOUND mmc5;

static Uint32 MMC5DivFix(Uint32 p1, Uint32 p2, Uint32 fix)
{
	Uint32 ret = p1 / p2;
	p1 = p1 % p2;
	while (fix--) {
		p1 += p1;
		ret += ret;
		if (p1 >= p2) {
			p1 -= p2;
			ret++;
		}
	}
	return ret;
}

static void MMC5WriteReg(Uint8 addr, Uint8 val)
{
	mmc5.regs[addr] = val;
	switch (addr) {
		case 0x00:
		case 0x04: {
			int ch = (addr >= 0x04) ? 1 : 0;
			mmc5.pulse[ch].ed_disable = (val & 0x10) ? 1 : 0;
			mmc5.pulse[ch].ed_volume  = val & 0x0F;
			mmc5.pulse[ch].ed_rate    = val & 0x0F;
			mmc5.pulse[ch].lc_disable = (val & 0x20) ? 1 : 0;
			mmc5.pulse[ch].ed_loop    = (val & 0x20) ? 1 : 0;
			mmc5.pulse[ch].duty       = mmc5_duty_table[(val >> 6) & 0x03];
			break;
		}
		case 0x02:
		case 0x06: {
			int ch = (addr >= 0x04) ? 1 : 0;
			mmc5.pulse[ch].wl = (mmc5.pulse[ch].wl & 0x700U) | (Uint32)val;
			break;
		}
		case 0x03:
		case 0x07: {
			int ch = (addr >= 0x04) ? 1 : 0;
			mmc5.pulse[ch].wl = (mmc5.pulse[ch].wl & 0x0FFU) | (((Uint32)val & 0x07U) << 8);
			mmc5.pulse[ch].st = 0;
			mmc5.pulse[ch].ed_start = 1;
			if (mmc5.pulse[ch].key) {
				mmc5.pulse[ch].lc_counter = mmc5_length_table[(val >> 3) & 0x1F];
			}
			break;
		}
		case 0x10:
			mmc5.pcm_mode = val & 0x01;
			break;
		case 0x11:
			if (!mmc5.pcm_mode && val != 0) {
				mmc5.pcm_out = val;
			}
			break;
		case 0x15:
			mmc5.pulse[0].key = (val & 0x01) ? 1 : 0;
			if (!mmc5.pulse[0].key)
				mmc5.pulse[0].lc_counter = 0;
			mmc5.pulse[1].key = (val & 0x02) ? 1 : 0;
			if (!mmc5.pulse[1].key)
				mmc5.pulse[1].lc_counter = 0;
			break;
	}
}

void MMC5SyncFromIPC(void)
{
	volatile const Uint8 *shared = (volatile const Uint8 *)(IPC + 4608);
	int idx;
	Uint8 t03, t07, t15;

	for (idx = 0; idx <= 0x15; idx++) {
		Uint8 val = shared[idx];
		if (idx == 0x03 || idx == 0x07 || idx == 0x15)
			continue;
		if (mmc5.regs[idx] != val) {
			MMC5WriteReg((Uint8)idx, val);
		}
	}

	t15 = shared[0x18];
	if (t15 != mmc5.last_trig15) {
		mmc5.last_trig15 = t15;
		MMC5WriteReg(0x15, shared[0x15]);
	}

	t03 = shared[0x16];
	if (t03 != mmc5.last_trig03) {
		mmc5.last_trig03 = t03;
		MMC5WriteReg(0x03, shared[0x03]);
	}

	t07 = shared[0x17];
	if (t07 != mmc5.last_trig07) {
		mmc5.last_trig07 = t07;
		MMC5WriteReg(0x07, shared[0x07]);
	}
}

static Int32 MMC5PulseRender(MMC5_PULSE *ch)
{
	Int32 vol;

	if (!ch->key || ch->lc_counter == 0) {
		return 0;
	}

	ch->fc += ch->cps;
	while (ch->fc >= ch->cpf) {
		ch->fc -= ch->cpf;
		/* 240Hz frame counter */
		if ((ch->fp & 1) == 0) {
			/* 120Hz length counter */
			if (ch->lc_counter && !ch->lc_disable) {
				ch->lc_counter--;
			}
		}
		if (ch->ed_start) {
			ch->ed_start = 0;
			ch->ed_counter = 0x0F;
			ch->ed_timer = ch->ed_rate;
		} else if (ch->ed_timer == 0) {
			ch->ed_timer = ch->ed_rate;
			if (ch->ed_counter > 0) {
				ch->ed_counter--;
			} else if (ch->ed_loop) {
				ch->ed_counter = 0x0F;
			}
		} else {
			ch->ed_timer--;
		}
		ch->fp = (ch->fp + 1) & 3;
	}

	/* MMC5 has no sweep unit and allows lower frequencies than 2A03 */
	if (ch->wl < 8) {
		return 0;
	}

	ch->pt += ch->cps;
	while (ch->pt >= (ch->wl << CPS_BITS)) {
		ch->pt -= (ch->wl << CPS_BITS);
		ch->st = (ch->st + 1) & 0x0F;
	}

	vol = ch->ed_disable ? (Int32)ch->ed_volume : (Int32)ch->ed_counter;
	return (ch->st < ch->duty) ? vol : -vol;
}

Int32 MMC5SoundRender(void)
{
	Int32 p1 = MMC5PulseRender(&mmc5.pulse[0]);
	Int32 p2 = MMC5PulseRender(&mmc5.pulse[1]);
	Int32 pcm = (mmc5.pcm_out > 0) ? ((Int32)mmc5.pcm_out - 128) : 0;
	/* Pulse range: -30..+30 (scaled * 384 -> -11520..+11520), PCM range: -128..+127 (* 48 -> -6144..+6096) */
	return ((p1 + p2) * 384) + (pcm * 48);
}

static void __fastcall MMC5SoundReset(void)
{
	Uint32 freq = NESAudioFrequencyGet();
	Uint32 cps, cpf;
	int i;
	if (freq == 0) freq = 24064U;
	cps = MMC5DivFix(NES_BASECYCLES, 12U * freq, CPS_BITS);
	cpf = MMC5DivFix(NES_BASECYCLES, 12U * 240U, CPS_BITS);

	XMEMSET(&mmc5, 0, sizeof(mmc5));
	for (i = 0; i < 2; i++) {
		mmc5.pulse[i].cps = cps;
		mmc5.pulse[i].cpf = cpf;
		mmc5.pulse[i].duty = 2;
	}
}

static NES_RESET_HANDLER s_mmc5_reset_handler[] = {
	{ NES_RESET_SYS_NOMAL, MMC5SoundReset, },
	{ 0,                   0, },
};

void MMC5SoundInstall(void)
{
	NESResetHandlerInstall(s_mmc5_reset_handler);
}
