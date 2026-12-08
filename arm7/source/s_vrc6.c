#include <string.h>
#include "nestypes.h"
#include "audiosys.h"
#include "handler.h"
#include "nsf6502.h"
#include "nsdout.h"
#include "s_vrc6.h"

#define NES_BASECYCLES (21477270)
#define CPS_SHIFT 18

typedef struct {
	Uint32 cps;
	Int32 cycles;

	Uint32 spd;
	Uint32 inv_period;

	Uint8 regs[3];
	Uint8 update;
	Uint8 adr;
	Uint8 mute;
} VRC6_SQUARE;

typedef struct {
	Uint32 cps;
	Int32 cycles;

	Uint32 spd;
	Uint32 inv_period;
	Uint32 output;

	Uint8 regs[3];
	Uint8 update;
	Uint8 adr;
	Uint8 mute;
} VRC6_SAW;

typedef struct {
	VRC6_SQUARE square[2];
	VRC6_SAW saw;
	Uint32 mastervolume;
} VRC6SOUND;

/* ------------ */
/*  VRC6 SOUND  */
/* ------------ */

static VRC6SOUND vrc6s;

static inline Uint32 vrc6_calc_advance(Int32 *cycles, Uint32 spd, Uint32 inv_period)
{
	Uint32 debt = (Uint32)(-(*cycles));
	Uint32 ticks = debt >> CPS_SHIFT;
	Uint32 adv = (ticks * inv_period) >> 24;
	*cycles += (Int32)(adv * spd);
	while (*cycles < 0)
	{
		*cycles += (Int32)spd;
		adv++;
	}
	return adv;
}

static Int32 VRC6SoundSquareRender(VRC6_SQUARE *ch)
{
	Uint32 output;
	if (ch->update)
	{
		if (ch->update & (2 | 4))
		{
			Uint32 period = ((ch->regs[2] & 0x0F) << 8) + ch->regs[1];
			ch->spd = period << CPS_SHIFT;
			ch->inv_period = period ? (0x1000000U / period) : 0U;
		}
		ch->update = 0;
	}

	if (!ch->spd) return 0;

	ch->cycles -= ch->cps;
	if (ch->cycles < 0)
	{
		ch->adr = (Uint8)((ch->adr + vrc6_calc_advance(&ch->cycles, ch->spd, ch->inv_period)) & 0x0F);
	}

	if (ch->mute || !(ch->regs[2] & 0x80)) return 0;

	//output = LinearToLog(ch->regs[0] & 0x0F) + vrc6s.mastervolume;
	output = ch->regs[0] & 0x0F;
	if (!(ch->regs[0] & 0x80) && (ch->adr < ((ch->regs[0] >> 4) + 1)))
	{
#if 1
		return 0;	/* and array gate */
#else
		output++;	/* negative gate */
#endif
	}
	//return LogToLinear(output, LOG_LIN_BITS - LIN_BITS - 16 - 1);
	return output;
}

static Int32 VRC6SoundSawRender(VRC6_SAW *ch)
{
	if (ch->update)
	{
		if (ch->update & (2 | 4))
		{
			Uint32 period = ((ch->regs[2] & 0x0F) << 8) + ch->regs[1];
			ch->spd = period << CPS_SHIFT;
			ch->inv_period = period ? (0x1000000U / period) : 0U;
		}
		ch->update = 0;
	}

	if (!ch->spd) return 0;

	ch->cycles -= ch->cps;
	if (ch->cycles < 0)
	{
		Uint32 adv = vrc6_calc_advance(&ch->cycles, ch->spd, ch->inv_period);
		Uint32 step = ch->regs[0] & 0x3F;
		if (adv >= 7)
		{
			Uint32 q = (adv * 0x2492493ULL) >> 32;
			adv -= q * 7U;
			while (adv >= 7U) adv -= 7U;
		}
		while (adv--)
		{
			ch->output += step;
			if (7 == ++ch->adr)
			{
				ch->adr = 0;
				ch->output = 0;
			}
		}
	}

	if (ch->mute || !(ch->regs[2] & 0x80)) return 0;

	//output = LinearToLog((ch->output >> 3) & 0x1F) + vrc6s.mastervolume;
	//return LogToLinear(output, LOG_LIN_BITS - LIN_BITS - 16 - 1);
	return (ch->output >> 3) & 0x1f;
}

//static Int32 __fastcall VRC6SoundRender(void)
//{
//	Int32 accum = 0;
//	accum += VRC6SoundSquareRender(&vrc6s.square[0]);
//	accum += VRC6SoundSquareRender(&vrc6s.square[1]);
//	accum += VRC6SoundSawRender(&vrc6s.saw);
//	return accum;
//}

Int32 VRC6SoundRender1(void)
{
	return VRC6SoundSquareRender(&vrc6s.square[0]);
}
Int32 VRC6SoundRender2(void)
{
	return VRC6SoundSquareRender(&vrc6s.square[1]);
}
Int32 VRC6SoundRender3(void)
{
	return VRC6SoundSawRender(&vrc6s.saw);
}

//static NES_AUDIO_HANDLER s_vrc6_audio_handler[] = {
//	{ 1, VRC6SoundRender, }, 
//	{ 0, 0, }, 
//};

static void __fastcall VRC6SoundVolume(Uint volume)
{
	volume += 64;
	//vrc6s.mastervolume = (volume << (LOG_BITS - 8)) << 1;
}

static NES_VOLUME_HANDLER s_vrc6_volume_handler[] = {
	{ VRC6SoundVolume, },
	{ 0, }, 
};

void VRC6SoundWrite9000(Uint address, Uint value)
{
	vrc6s.square[0].regs[address & 3] = value;
	vrc6s.square[0].update |= 1 << (address & 3); 
}
void VRC6SoundWriteA000(Uint address, Uint value)
{
	vrc6s.square[1].regs[address & 3] = value;
	vrc6s.square[1].update |= 1 << (address & 3); 
}
void VRC6SoundWriteB000(Uint address, Uint value)
{
	vrc6s.saw.regs[address & 3] = value;
	vrc6s.saw.update |= 1 << (address & 3); 
}

//static NES_WRITE_HANDLER s_vrc6_write_handler[] =
//{
//	{ 0x9000, 0x9002, VRC6SoundWrite9000, },
//	{ 0xA000, 0xA002, VRC6SoundWriteA000, },
//	{ 0xB000, 0xB002, VRC6SoundWriteB000, },
//	{ 0,      0,      0, },
//};

static Uint32 DivFix(Uint32 p1, Uint32 p2, Uint32 fix)
{
	Uint32 ret;
	ret = p1 / p2;
	p1  = p1 % p2;/* p1 = p1 - p2 * ret; */
	while (fix--)
	{
		p1 += p1;
		ret += ret;
		if (p1 >= p2)
		{
			p1 -= p2;
			ret++;
		}
	}
	return ret;
}

static void VRC6SoundSquareReset(VRC6_SQUARE *ch)
{
	ch->cps = DivFix(NES_BASECYCLES, 12 * NESAudioFrequencyGet(), CPS_SHIFT);
}

static void VRC6SoundSawReset(VRC6_SAW *ch)
{
	ch->cps = DivFix(NES_BASECYCLES, 24 * NESAudioFrequencyGet(), CPS_SHIFT);
}

static void __fastcall VRC6SoundReset(void)
{
	XMEMSET(&vrc6s, 0, sizeof(VRC6SOUND));
	VRC6SoundSquareReset(&vrc6s.square[0]);
	VRC6SoundSquareReset(&vrc6s.square[1]);
	VRC6SoundSawReset(&vrc6s.saw);
}

static NES_RESET_HANDLER s_vrc6_reset_handler[] = {
	{ NES_RESET_SYS_NOMAL, VRC6SoundReset, }, 
	{ 0,                   0, }, 
};

void VRC6SoundInstall(void)
{
	//NESAudioHandlerInstall(s_vrc6_audio_handler);
	NESVolumeHandlerInstall(s_vrc6_volume_handler);
	NESResetHandlerInstall(s_vrc6_reset_handler);
}
