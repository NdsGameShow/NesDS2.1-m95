#ifndef S_MMC5_H__
#define S_MMC5_H__

#include "nestypes.h"

#ifdef __cplusplus
extern "C" {
#endif

void MMC5SoundInstall(void);
void MMC5SyncFromIPC(void);
Int32 MMC5SoundRender(void);

#ifdef __cplusplus
}
#endif

#endif /* S_MMC5_H__ */
