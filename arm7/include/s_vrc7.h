#ifndef S_VRC7_H__
#define S_VRC7_H__

#include "nestypes.h"

#ifdef __cplusplus
extern "C" {
#endif

void VRC7SoundInstall(void);
void VRC7SyncFromIPC(void);
void VRC7SoundReset(void);
Int32 VRC7SoundRender(void);
int VRC7IsActive(void);

#ifdef __cplusplus
}
#endif

#endif /* S_VRC7_H__ */
