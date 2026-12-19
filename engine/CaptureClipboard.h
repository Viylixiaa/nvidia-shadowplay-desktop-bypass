#ifndef QXNDELLE_CAPTURE_CLIPBOARD_H
#define QXNDELLE_CAPTURE_CLIPBOARD_H
#include <windows.h>
#define WM_CAPTURE_CLIPBOARD (WM_APP+2)
enum CaptureClipboardNotice { COPY_VIDEO=1,COPY_IMAGE=2,COPY_IMAGE_FILE=3,COPY_WATCH_ERROR=4,COPY_CLIPBOARD_ERROR=5 };
BOOL captureClipboardEnabled(void);
BOOL captureClipboardPreference(void);
BOOL captureClipboardSavePreference(BOOL enabled);
BOOL captureClipboardStart(HWND notifyWindow);
void captureClipboardStop(void);
void captureClipboardOpenVideos(HWND owner);
#endif
