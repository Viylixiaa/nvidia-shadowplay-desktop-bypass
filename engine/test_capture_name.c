#include <assert.h>
#include <stdio.h>
#include "CaptureName.h"
int main(void) {
    assert(captureKind(L"Desktop 2026.12.18 - 16.01.11.09.mp4")==CAPTURE_VIDEO);
    assert(captureKind(L"Roblox\\qxndelle recording.exe 2026.12.18 - 16.01.11.09.MP4")==CAPTURE_VIDEO);
    assert(captureKind(L"Downloads Screenshot 2026.12.18 - 16.55.21.75.png")==CAPTURE_IMAGE);
    assert(captureKind(L"Desktop Screenshot 2026.12.18 - 16.55.21.75.webp")==CAPTURE_IMAGE);
    assert(captureKind(L"Desktop 2026.12.18 - 16.01.11.09.DVR.mp4")==CAPTURE_VIDEO);
    assert(captureKind(L"family video.mp4")==CAPTURE_NONE);
    assert(captureKind(L"picture.jpg")==CAPTURE_NONE);
    assert(captureKind(L"Desktop 2026.12.18 - 16.01.11.09.tmp")==CAPTURE_NONE);
    assert(captureKind(L"2026.12.18 - 16.01.11.mp4")==CAPTURE_VIDEO);
    assert(captureKind(L"Desktop 2026.12.18 - 16.01.1.mp4")==CAPTURE_NONE);
    puts("10 capture name tests passed");
}
