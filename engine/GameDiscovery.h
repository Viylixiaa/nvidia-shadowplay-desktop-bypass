#ifndef QXNDELLE_GAME_DISCOVERY_H
#define QXNDELLE_GAME_DISCOVERY_H
#include <windows.h>
typedef BOOL (*GameExcluded)(const wchar_t *name);
int discoveryScan(GameExcluded excluded);
void discoveryReset(void);
#endif
