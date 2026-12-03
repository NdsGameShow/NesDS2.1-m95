#ifndef S_N163_H__
#define S_N163_H__

#include "nestypes.h"

#ifdef __cplusplus
extern "C" {
#endif

void N163SoundInstall(void);
void N163SoundWrite(Uint address, Uint value);
void N163SyncFromIPC(void);
Int32 N163SoundRender(void);

#ifdef __cplusplus
}
#endif

#endif /* S_N163_H__ */
