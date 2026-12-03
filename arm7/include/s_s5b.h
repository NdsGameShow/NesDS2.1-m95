#ifndef S_S5B_H__
#define S_S5B_H__

#include "nestypes.h"

#ifdef __cplusplus
extern "C" {
#endif

void S5BSoundInstall(void);
void S5BSyncFromIPC(void);
Int32 S5BSoundRender(void);

#ifdef __cplusplus
}
#endif

#endif /* S_S5B_H__ */
