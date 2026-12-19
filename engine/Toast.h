#ifndef QXNDELLE_TOAST_H
#define QXNDELLE_TOAST_H
#include <windows.h>
void toastLoadDisplay(const wchar_t *key);
void toastDisplayMenu(HMENU parent);
BOOL toastSelectDisplay(UINT command,const wchar_t *key,HWND owner);
BOOL toastShow(HICON icon,const wchar_t *title);
void toastClose(void);
DWORD toastLastError(void);
#endif
