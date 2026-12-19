#ifndef QXNDELLE_GAME_WATCH_H
#define QXNDELLE_GAME_WATCH_H
#include <windows.h>
#define WM_GAME_WATCH (WM_APP+10)
/* Positive observation = matching process, zero = no match, negative =
 * failed scan. Generation tokens reject queued messages from old workers. */
int gameWatchStart(HWND notify);
void gameWatchStop(void);
ULONG_PTR gameWatchGeneration(void);
BOOL gameWatchEdit(HWND owner);
#endif
