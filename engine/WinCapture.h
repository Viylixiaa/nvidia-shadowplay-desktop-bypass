#ifndef QXNDELLE_WIN_CAPTURE_H
#define QXNDELLE_WIN_CAPTURE_H
#include <windows.h>
#include <d3d11.h>
/* Optional Windows Graphics Capture backend. All calls on the renderer UI
 * thread; the frame pool internally uses its own worker. */
HRESULT winCaptureStart(HMONITOR monitor,ID3D11Device *device,ID3D11DeviceContext *context,
                        UINT width,UINT height,BOOL cursor,UINT fps,DXGI_FORMAT format);
BOOL winCaptureActive(void);
HRESULT winCapturePoll(ID3D11Texture2D *destination);
void winCaptureStop(void);
void borderLoad(BOOL enabled);
BOOL borderPending(void);
BOOL borderRequested(void);
BOOL borderAccepted(void);
int borderConsentStatus(void);
HRESULT borderBegin(void);
HRESULT borderPoll(void);
HRESULT borderRestore(void);
#endif
