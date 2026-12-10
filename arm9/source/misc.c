#include <time.h>
#include <nds.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include "c_defs.h"
#include "menu.h"
#include "NesMachine.h"

int save_slots = 0;
int slots_num = 0;
bool use_saves_dir = false;

// a bad idea...
void reg4015interrupt(u32 msg, void *none)
{
	if (msg & 0xFF00) {
		IPC_APUIRQ = 1;								// This value is cleared when read.
	}
	IPC_REG4015 = msg&0xFF;							// Indicates that apu status is changed.
}

/*****************************
* name:			writeAPU
* function:		write a val | addr to soundbuff.
* argument:		val: no known
			addr: no known
* description:		none
******************************/
void writeAPU(u32 val,u32 addr) 
{
	if (addr >= 0x4000 && addr <= 0x4017) {
		extern u8 exsound_state_ram[];
		exsound_state_ram[0xD0 + (addr - 0x4000)] = (u8)(val & 0xFF);
	}
	if (addr != 0x4011 &&
			((addr > 0x8000 && (globals.mapperNr == 24 || globals.mapperNr == 26)) ||
			(addr < 0x4018 || globals.mapperNr == 20))) {
		u32 msg = (addr << 8) | (val & 0xFF);
		int retries = 4;
		while (!fifoSendValue32(FIFO_USER_07, msg) && --retries > 0) {
		}
		IPC_APUW++;
	}
	if (addr == 0x4011) {
		unsigned char *out = IPC_PCMDATA;
		out[__scanline] = val | 0x80;
		*(IPC_APUWRITE + (addr & 0xFF)) = 0x100 | val;
		{
			extern volatile int raw_pcm_dirty;
			raw_pcm_dirty = 1;
		}
	}
}

volatile int raw_pcm_dirty = 0;
volatile int save_io_error = 0;

void flush_raw_pcm_cache(void)
{
	if (raw_pcm_dirty) {
		raw_pcm_dirty = 0;
		DC_FlushRange(IPC_PCMDATA, 512);
	}
}

/*****************************
* name:			Sound_reset
* function:		tell ARM7 to reset sound.
* argument:		none
* description:		none
******************************/
#define SOUND_CONTROL_RETRIES 200000

static int sound_control_and_wait(u32 command)
{
	int retries;

	IPC_APU_STATE = 0;
	for (retries = 0; retries < SOUND_CONTROL_RETRIES; retries++) {
		if (fifoSendValue32(FIFO_USER_08, command))
			break;
		swiDelay(32);
	}
	if (retries == SOUND_CONTROL_RETRIES)
		return 0;

	for (retries = 0; retries < SOUND_CONTROL_RETRIES; retries++) {
		if (IPC_APU_STATE == command)
			return 1;
		swiDelay(32);
	}
	return 0;
}

int Sound_pause(void)
{
	return sound_control_and_wait(FIFO_APU_PAUSE);
}

int Sound_resume(void)
{
	return sound_control_and_wait(FIFO_UNPAUSE);
}

int Sound_reset(void)
{
	return sound_control_and_wait(FIFO_APU_RESET);
}

int last_x, last_y;	// most recently touched coords
int touchstate = 1;	// <2=pen up, 2=first touch, 3=pen down, 4=pen released

/*****************************
* name:			touch_update
* function:		update touchscreen state.
* argument:		none
* description:		used in menu.
******************************/
void touch_update() {
	int ts = touchstate;
	touchPosition touch;
	touchRead(&touch);
	if (IPC_KEYS & KEY_TOUCH) {
		last_x = touch.px;
		IPC_TOUCH_X = touch.px;
		last_y = touch.py;
		IPC_TOUCH_Y = touch.py;
		if (ts < 3)
			ts++;
	}
	else {
		if (ts == 2 || ts == 3)
			ts = 4;
		else
			ts = 1;
	}
	touchstate = ts;
}

/*****************************
* name:			touch_update
* function:		print touchable strings. return string number if it's being touched, or -1 if not
* argument:		ts: a pointer to struct. tells position of text showed.
			pushstate: 1 for touched (shows that the string can be touched, 1 bit for 1 char)
				   0 for none
* description:		used in menu.called by every string in one frame.
******************************/
int do_touchstrings(touchstring *ts, int pushstate) {
	const char *str;
	int color, offset, xmin, xmax, ymin, ymax, strnum, strtouched;
	strnum = 0;
	strtouched = -1;
	do {
		str = ts->str;
		offset = ts->offset;
		color = (pushstate & 1) ? 0x2000:0x1000;
		pushstate >>= 1;

		if (touchstate > 1) {
			xmin = ((offset & 0x3f)<<2)-4;
			xmax = xmin+(strlen(str)<<3)+8;
			ymin = ((offset &~ 0x3f)>>3)-4;
			ymax = ymin+16;
//			if (initial_x >= xmin && initial_x < xmax && initial_y >= ymin && initial_y < ymax) {
				if (last_x >= xmin && last_x < xmax && last_y >= ymin && last_y < ymax) {
					strtouched = strnum;
					color = 0x2000;
//					if (touchstate == 3) {
//						strtouched |= 0x80000000;
//					}
				}
//			}
		}
		consoletext(offset,str,color);

		ts++;
		strnum++;
	} while(ts->offset >= 0);
	return strtouched;
}

/*****************************
* name:			enter_save_context
* function:		if using saves dir, cd's to saves/, creating if necessary
*****************************/
void enter_save_context() {
	if (!use_saves_dir) return;
	if (mkdir("saves", 0777)) {
		if (errno != EEXIST) // failure
		{
			use_saves_dir = false;
			return;
		};
	}
	if (chdir("saves") != 0) // failure
		use_saves_dir = false;
}

/*****************************
* name:			leave_save_context
* function:		if using saves dir, cd's ..
*****************************/
void leave_save_context() {
	if (!use_saves_dir) return;
	chdir("..");
}

/*****************************
* name:			load_sram
* function:		load the xxxnes.sav to sram. not realtime saving state.
* argument:		none
* description:		used in emulation.
******************************/
static u8 last_saved_sram[0x2000];
static int sram_cache_valid = 0;

void load_sram() {
	FILE *f;
	char *dot;

	if (!active_interface) return;

	sram_cache_valid = 0;
	enter_save_context();

	dot = strrchr(romfilename, '.');
	if (!dot) { leave_save_context(); return; }
	romfileext = dot + 1;
	romfileext[0] = 's';
	romfileext[1] = 'a';
	romfileext[2] = 'v';
	romfileext[3] = 0;
	f = fopen(romfilename, "rb");
	if (f) {
		if (globals.mapperNr == 20) {
			extern int fds_load_diff_from_file(FILE *file);
			(void)fds_load_diff_from_file(f);
		} else if (fread((u8 *)CART_SRAM, 1, 0x2000, f) == 0x2000) {
			memcpy(last_saved_sram, (u8 *)CART_SRAM, 0x2000);
			sram_cache_valid = 1;
		}
		fclose(f);
	}
	leave_save_context();
}


/*****************************
* name:			save_sram
* function:		write SRAM to device. not realtime saving state.
* argument:		none
* description:		used in emulation.
******************************/
void save_sram() {
	extern int Sound_pause(void);
	extern int Sound_resume(void);
	FILE *f;
	char *dot;
	int was_paused = (IPC_APU_STATE == FIFO_APU_PAUSE);

	if (!active_interface) return;
	if (globals.mapperNr == 20) {
		extern int fds_has_dirty_writes(void);
		if (!fds_has_dirty_writes())
			return;
	} else if (sram_cache_valid && memcmp(last_saved_sram, (u8 *)CART_SRAM, 0x2000) == 0) {
		return;
	}

	if (!was_paused) (void)Sound_pause();
	enter_save_context();

	dot = strrchr(romfilename, '.');
	if (!dot) { leave_save_context(); if (!was_paused) (void)Sound_resume(); return; }
	romfileext = dot + 1;
	romfileext[0] = 's';
	romfileext[1] = 'a';
	romfileext[2] = 'v';
	romfileext[3] = 0;
	f = fopen(romfilename, "wb");
	if (f) {
		int ok = 1;
		if (globals.mapperNr == 20) {
			extern int fds_save_diff_to_file(FILE *file);
			if (fds_save_diff_to_file(f) < 0) ok = 0;
		} else {
			ok = (fwrite((u8 *)CART_SRAM, 1, 0x2000, f) == 0x2000);
		}
		if (fflush(f) != 0) ok = 0;
		if (fclose(f) != 0) ok = 0;
		if (ok) {
			if (globals.mapperNr != 20) {
				memcpy(last_saved_sram, (u8 *)CART_SRAM, 0x2000);
				sram_cache_valid = 1;
			}
		} else {
			save_io_error = 1;
		}
	} else {
		save_io_error = 1;
	}
	leave_save_context();
	if (!was_paused) (void)Sound_resume();
}

#define SAVESTATE_MAGIC "M95_SS04"
#define SAVESTATE_MAGIC_LEN 8
#define SAVESTATE_TS_LEN 16

static char savestate_slot_labels[10][SAVESTATE_TS_LEN];
static u8 savestate_slot_valid[10];
static int savestate_cache_valid = 0;

static void format_savestate_timestamp(char out[SAVESTATE_TS_LEN]) {
	time_t now = time(NULL);
	struct tm *tm_info = localtime(&now);
	if (tm_info) {
		snprintf(out, SAVESTATE_TS_LEN, "%04d%02d%02d-%02d%02d%02d",
		         tm_info->tm_year + 1900,
		         tm_info->tm_mon + 1,
		         tm_info->tm_mday,
		         tm_info->tm_hour,
		         tm_info->tm_min,
		         tm_info->tm_sec);
	} else {
		memcpy(out, "00000000-000000", SAVESTATE_TS_LEN);
	}
}

static int is_valid_timestamp_str(const char ts[SAVESTATE_TS_LEN]) {
	int idx;
	if (ts[SAVESTATE_TS_LEN - 1] != '\0' || ts[8] != '-')
		return 0;
	for (idx = 0; idx < SAVESTATE_TS_LEN - 1; idx++) {
		if (idx == 8) continue;
		if (ts[idx] < '0' || ts[idx] > '9')
			return 0;
	}
	return 1;
}

void refresh_savestate_slot_cache(void) {
	extern int Sound_pause(void);
	extern int Sound_resume(void);
	FILE *f;
	char magic[SAVESTATE_MAGIC_LEN];
	char ts[SAVESTATE_TS_LEN];
	int slot;
	char *dot;

	for (slot = 0; slot < 10; slot++) {
		memcpy(savestate_slot_labels[slot], "empty          ", SAVESTATE_TS_LEN);
		savestate_slot_valid[slot] = 0;
	}
	savestate_cache_valid = 1;

	if (!active_interface)
		return;

	dot = strrchr(romfilename, '.');
	if (!dot)
		return;

	(void)Sound_pause();
	enter_save_context();

	romfileext = dot + 1;
	for (slot = 0; slot < 10; slot++) {
		romfileext[0] = 's';
		romfileext[1] = 's';
		romfileext[2] = '0' + slot;
		romfileext[3] = 0;

		f = fopen(romfilename, "rb");
		if (f) {
			memcpy(savestate_slot_labels[slot], "invalid        ", SAVESTATE_TS_LEN);
			if (fseek(f, SAVESTATESIZE, SEEK_SET) == 0 &&
			    fread(magic, 1, SAVESTATE_MAGIC_LEN, f) == SAVESTATE_MAGIC_LEN &&
			    memcmp(magic, SAVESTATE_MAGIC, SAVESTATE_MAGIC_LEN) == 0 &&
			    fread(ts, 1, SAVESTATE_TS_LEN, f) == SAVESTATE_TS_LEN &&
			    is_valid_timestamp_str(ts) &&
			    fgetc(f) == EOF) {
				memcpy(savestate_slot_labels[slot], ts, SAVESTATE_TS_LEN);
				savestate_slot_valid[slot] = 1;
			}
			fclose(f);
		}
	}

	leave_save_context();
	(void)Sound_resume();
}

const char *get_savestate_slot_label(int num) {
	if (num < 0 || num > 9)
		return "empty          ";
	if (!savestate_cache_valid)
		refresh_savestate_slot_cache();
	return savestate_slot_labels[num];
}

int is_savestate_slot_valid(int num) {
	if (num < 0 || num > 9)
		return 0;
	if (!savestate_cache_valid)
		refresh_savestate_slot_cache();
	return savestate_slot_valid[num] != 0;
}

/*****************************
* name:			write_savestate
* function:		write realtime saving to xxxnes.ss.
* argument:		num-> slots number
* description:		none
******************************/
void write_savestate(int num) {
	extern int Sound_pause(void);
	extern int Sound_resume(void);
	FILE *f;
	u8 *p = (u8*)freemem_start;

	if (!active_interface) return;

	if (num > 9 || num < 0)
		return;

	(void)Sound_pause();
	enter_save_context();

	romfileext = strrchr(romfilename,'.')+1;
	romfileext[0] = 's';
	romfileext[1] = 's';
	romfileext[2] = '0' + num;
	romfileext[3] = 0;
	if (globals.mapperNr == 5) {
		extern u8 CART_SRAM[];
		extern u8 NES_XRAM[];
		extern u8 exchr_ram[];
		extern u8 mmc5_exram_mode;
		extern u8 exsound_state_ram[IPC_EXSOUND_SIZE];
		memcpy(exchr_ram, CART_SRAM, 0x7000);
		memcpy(exchr_ram + 0x7000, NES_XRAM + 0x1C00, 0x400);
		exsound_state_ram[0xF0] = mmc5_exram_mode;
	}
	savestate((u32)p);
	f = fopen(romfilename,"wb");
	if (f) {
		char ts[SAVESTATE_TS_LEN];
		int ok = 1;
		format_savestate_timestamp(ts);
		if (fwrite(p, 1, SAVESTATESIZE, f) != SAVESTATESIZE) ok = 0;
		if (ok && fwrite(SAVESTATE_MAGIC, 1, SAVESTATE_MAGIC_LEN, f) != SAVESTATE_MAGIC_LEN) ok = 0;
		if (ok && fwrite(ts, 1, SAVESTATE_TS_LEN, f) != SAVESTATE_TS_LEN) ok = 0;
		if (fflush(f) != 0) ok = 0;
		if (fclose(f) != 0) ok = 0;
		if (ok) {
			memcpy(savestate_slot_labels[num], ts, SAVESTATE_TS_LEN);
			savestate_slot_valid[num] = 1;
			savestate_cache_valid = 1;
			recorder_reset();
		} else {
			memcpy(savestate_slot_labels[num], "invalid        ", SAVESTATE_TS_LEN);
			savestate_slot_valid[num] = 0;
			save_io_error = 1;
		}
	} else {
		save_io_error = 1;
	}
	leave_save_context();
	(void)Sound_resume();
}

/*****************************
* name:			read_savestate
* function:		read realtime saving from xxxnes.ss.
* argument:		num-> slots number
* description:		none
******************************/
void read_savestate(int num) {
	extern int Sound_pause(void);
	extern int Sound_resume(void);
	extern int Sound_reset(void);
	extern void EMU_Run(void);
	FILE *f;
	int i;
	char magic[SAVESTATE_MAGIC_LEN];
	u8 *p = (u8*)freemem_start;
	u16 saved_bright;

	if (!active_interface) return;

	if (num > 9 || num < 0)
		return;

	saved_bright = REG_MASTER_BRIGHT;
	REG_MASTER_BRIGHT = (2 << 14) | 16;	// Temporarily blank screen during state load to hide partial frame rendering

	(void)Sound_pause();
	enter_save_context();

	romfileext = strrchr(romfilename,'.')+1;//make sure everything is ok...
	romfileext[0] = 's';
	romfileext[1] = 's';
	romfileext[2] = '0' + num;
	romfileext[3] = 0;

	f = fopen(romfilename,"rb");
	if (f) {
		char ts[SAVESTATE_TS_LEN];
		i = fread(p, 1, SAVESTATESIZE, f);
		if (i == SAVESTATESIZE &&
		    fread(magic, 1, SAVESTATE_MAGIC_LEN, f) == SAVESTATE_MAGIC_LEN &&
		    memcmp(magic, SAVESTATE_MAGIC, SAVESTATE_MAGIC_LEN) == 0 &&
		    fread(ts, 1, SAVESTATE_TS_LEN, f) == SAVESTATE_TS_LEN &&
		    is_valid_timestamp_str(ts) &&
		    fgetc(f) == EOF) {
			fclose(f);
			loadstate((u32)p);
			if (globals.mapperNr == 5) {
				extern u8 CART_SRAM[];
				extern u8 NES_XRAM[];
				extern u8 exchr_ram[];
				extern u8 mmc5_exram_mode;
				extern u8 exsound_state_ram[IPC_EXSOUND_SIZE];
				memcpy(CART_SRAM, exchr_ram, 0x7000);
				memcpy(NES_XRAM + 0x1C00, exchr_ram + 0x7000, 0x400);
				mmc5_exram_mode = exsound_state_ram[0xF0];
			}
			{
				extern u8 exsound_state_ram[IPC_EXSOUND_SIZE];
				memcpy(IPC_EXSOUND, exsound_state_ram, IPC_EXSOUND_SIZE);
				DC_FlushRange(IPC_EXSOUND, IPC_EXSOUND_SIZE);
			}
			recorder_reset();
			EMU_Run();			// Run one frame of the loaded state to sync palette, tiles, and OAM
			swiWaitForVBlank();
		} else {
			fclose(f);
		}
	}
	leave_save_context();
	(void)Sound_reset();
	(void)Sound_resume();
	{
		extern u8 exsound_state_ram[IPC_EXSOUND_SIZE];
		exsound_state_ram[0xEF]++;
		memcpy(IPC_EXSOUND, exsound_state_ram, IPC_EXSOUND_SIZE);
		DC_FlushRange(IPC_EXSOUND, IPC_EXSOUND_SIZE);
	}
	REG_MASTER_BRIGHT = saved_bright;
}

/*****************************
* name:			do_shortcuts
* function:		use buttons instead of 'touch' to do some works.
* argument:		none
* description:		none
******************************/
extern int ad_scale, ad_ypos;
extern int subscreen_stat;
int screen_swap = 0;
int shortcuts_tbl[MAX_SC];
char gestures_tbl[MAX_SC][32];
int time_tbl[32] = {120, 120, 0, 120, 120, 0, 0, 0, 0, 120, 120, 120, 120, 120, 120, 120, 60, 0, 0};
int container_tbl[32] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1};

int do_gesture_type = -1;

void reset_shortcuts(void)
{
	memset(shortcuts_tbl, 0, sizeof(shortcuts_tbl));
	shortcuts_tbl[11] = KEY_R | KEY_UP;
	shortcuts_tbl[12] = KEY_R | KEY_LEFT;
	shortcuts_tbl[13] = KEY_R | KEY_DOWN;
	shortcuts_tbl[14] = KEY_R | KEY_RIGHT;
	shortcuts_tbl[16] = KEY_L | KEY_R;
	container_tbl[16] = 1;
	memset(gestures_tbl, 0, sizeof(gestures_tbl));
}

void do_shortcuts()
{
	static int count = 0;
	int i;
	int keys = IPC_KEYS;
	if (keys != 0) {
		for (i = 0; i < MAX_SC; i++) {
			if (! container_tbl[i]) {
				if ((keys == shortcuts_tbl[i] && count > time_tbl[i]) || do_gesture_type == i) {
					do_quickf(i);
					do_gesture_type = -1;
					count = 0;
				}
			}
			else {
				if (shortcuts_tbl[i] && (! ((~keys) & shortcuts_tbl[i])) && count > time_tbl[i]) {
					do_quickf(i);
					count = 0;
				}
			}
		}
	}
	count++;
	if (count > 1000)
		count = 1000;
}

void do_quickf(int func)
{
	switch(func) {
	case 0:
		read_savestate(slots_num);
		break;
	case 1:
		write_savestate(slots_num);
		break;
	case 2:
		setLightGun(false);
		do_rommenu();
		break;
	case 3:
		joyflags ^= B_A_SWAP;
		break;
	case 4:
		__emuflags ^= AUTOSRAM;
		menu_stat = 1;
		menu_draw = 0;
		save_sram();
		break;
	case 5:
		ad_scale += 0x100;
		rescale(ad_scale,ad_ypos);
		break;
	case 6:
		ad_scale -= 0x100;
		rescale(ad_scale,ad_ypos);
		break;
	case 7:
		ad_ypos += 0x10000;
		rescale(ad_scale,ad_ypos);
		break;
	case 8:
		ad_ypos -= 0x10000;
		rescale(ad_scale,ad_ypos);
		break;
	case 9:
		{
			int type = (((__emuflags >> 6) & 3) + 1) % 3;
			__emuflags = (__emuflags & ~(3 << 6)) | (type << 6);
			apply_display_settings();
		}
		menu_stat = 1;
		menu_draw = 0;
		break;
	case 10:
		{
			int blend = __emuflags & 3;
			if (blend == 0)
				blend = 1;
			else if (blend == 1)
				blend = 3;
			else
				blend = 0;
			__emuflags = (__emuflags & ~3) | blend;
			apply_display_settings();
			menu_stat = 1;
			menu_draw = 0;
		}
		break;
	case 11:
		if (globals.mapperNr == 20) {
			fdscmdwrite(0);
		}
		break;
	case 12:
		if (globals.mapperNr == 20) {
			fdscmdwrite(1);
		}
		break;
	case 13:
		if (globals.mapperNr == 20) {
			fdscmdwrite(2);
		}
		break;
	case 14:
		if (globals.mapperNr == 20) {
			fdscmdwrite(3);
		}
		break;
	case 15:
		if (!(__emuflags & LIGHTGUN))
			__emuflags ^= SCREENSWAP;
		break;
	case 16:
		setLightGun(false);
		__emuflags &= ~SCREENSWAP;
		lcdMainOnTop();
		showconsole();
		menu_stat = 1;
		menu_draw = 0;
		lastbutton = NULL;
		break;
	case 17:
		__emuflags |= FASTFORWARD;
		break;
	case 18:
		__emuflags |= REWIND;
		break;
	default:
		break;
	}
}


const char *ishortcuts[] = {
"sc_loadstate",
"sc_savestate",
"sc_loadrom",
"sc_swapab",
"sc_autosramsave",
"sc_scaleleft",
"sc_scaleright",
"sc_scaleup",
"sc_scaledown",
"sc_swaprender",
"sc_swapblend",
"sc_diska",
"sc_diskb",
"sc_diskc",
"sc_diskd",
"sc_swapscreen",
"sc_lightgunoff",
"sc_fastforward",
"sc_rewind",
};

const char *igestures[] = {
"ge_loadstate",
"ge_savestate",
"ge_loadrom",
"ge_swapab",
"ge_autosramsave",
"ge_scaleleft",
"ge_scaleright",
"ge_scaleup",
"ge_scaledown",
"ge_swaprender",
"ge_swapblend",
"ge_diska",
"ge_diskb",
"ge_diskc",
"ge_diskd",
"ge_swapscreen",
"ge_lightgunoff",
"ge_fastforward",
"ge_rewind",
};

const char *hshortcuts[] = {
"Load from a state",
"Save to a state",
"Show the rom menu",
"Swap the functions of A/B",
"Auto save SRAM",
"Scale left",
"Scale right",
"Scale up",
"Scale down",
"Switch rendering method",
"Switch blend type",
"FDS: Switch to DISK A",
"FDS: Switch to DISK B",
"FDS: Switch to DISK C",
"FDS: Switch to DISK D",
"Swap the top/sub screens",
"Disable LightGun to use menu.",
"Fast forward.",
"Rewind.",
};

const char *keystrs[] = {
"KEY_A",
"KEY_B",
"KEY_SELECT",
"KEY_START",
"KEY_RIGHT",
"KEY_LEFT",
"KEY_UP",
"KEY_DOWN",
"KEY_RBUTTON",
"KEY_LBUTTON",
"KEY_X",
"KEY_Y"
};

void rescale(int a, int b)
{
	if (a < MIN_SCREEN_SCALE)
		a = MIN_SCREEN_SCALE;
	else if (a > MAX_SCREEN_SCALE)
		a = MAX_SCREEN_SCALE;
	if (b < -MAX_SCREEN_OFFSET)
		b = -MAX_SCREEN_OFFSET;
	else if (b > MAX_SCREEN_OFFSET)
		b = MAX_SCREEN_OFFSET;
	ad_scale = a;
	ad_ypos = b;

	if (b >= 0)
		REG_BG3Y = -(b >> 8);
	else
		REG_BG3Y = ((-b) >> 8);
	if (__emuflags & ALLPIXEL) {
		int pos = b / (1 << 16);

		if (pos < -(240 - 192)/2) {
			__emuflags |= SCREENSWAP;
			all_pix_start = 0;
			all_pix_end = 1 - pos;
			lcdMainOnBottom();
			REG_BG3Y_SUB = (-(192 + pos)) << 8;
		}
		else {
			__emuflags &= ~SCREENSWAP;
			all_pix_start = 192 - pos;
			if (all_pix_start > 239)
				all_pix_start = 239;
			all_pix_end = 240;
			lcdMainOnTop();
			REG_BG3Y_SUB = 0;
		}

		ad_scale = 0x10000;
		a = ad_scale;
		REG_BG3PD = 256;
		REG_BG3Y = (-pos) << 8;

		REG_BG3PA_SUB = 256;
		REG_BG3PD_SUB = 256;
	}
	rescale_nr(a, b);
}

void debugwrite_c(int val, int addr)
{
	char buf[64];
	sprintf(buf, "addr:%04X, val:%02X\n", addr, val);
	nocashMessage(buf);
}

void format_lightgun_exit_hint(char *buf, size_t buf_size)
{
	static const char *short_names[12] = {
		"A", "B", "SEL", "STA", "RIGHT", "LEFT",
		"UP", "DOWN", "R", "L", "X", "Y"
	};
	int mask = shortcuts_tbl[16];
	char keys[32];
	int pos = 0;
	int i;

	keys[0] = '\0';
	for (i = 0; i < 12; i++) {
		if (mask & (1 << i)) {
			int len = strlen(short_names[i]);
			if (pos > 0 && pos + 1 < (int)sizeof(keys))
				keys[pos++] = '+';
			if (pos + len < (int)sizeof(keys)) {
				memcpy(keys + pos, short_names[i], len);
				pos += len;
				keys[pos] = '\0';
			}
		}
	}
	if (keys[0] == '\0')
		strcpy(keys, "None");
	snprintf(buf, buf_size, "Touch: Fire  %s: Exit", keys);
}