#ifndef QXNDELLE_CAPTURE_NAME_H
#define QXNDELLE_CAPTURE_NAME_H
#include <wchar.h>
/* Recognize NVIDIA's dated capture names without reading other media.
 * Examples: Desktop 2026.12.18 - 16.01.11.09.mp4,
 * Desktop Screenshot 2026.12.18 - 16.55.21.75.png. */
enum CaptureKind { CAPTURE_NONE, CAPTURE_VIDEO, CAPTURE_IMAGE };
static int asciiLower(int c) { return c>='A'&&c<='Z'?c+('a'-'A'):c; }
static int extensionEquals(const wchar_t *a,const wchar_t *b) {
    while(*a && *b && asciiLower(*a)==asciiLower(*b)) {++a;++b;}
    return !*a && !*b;
}
static enum CaptureKind captureKind(const wchar_t *path) {
    const wchar_t *name=path;
    for(const wchar_t *p=path;*p;++p)
        if(*p==L'\\' || *p==L'/')name=p+1;
    const wchar_t *ext=wcsrchr(name,L'.');
    if(!ext)return CAPTURE_NONE;
    enum CaptureKind kind=CAPTURE_NONE;
    if(extensionEquals(ext,L".mp4")||extensionEquals(ext,L".mkv"))
        kind=CAPTURE_VIDEO;
    else if(extensionEquals(ext,L".png")||extensionEquals(ext,L".jpg")||
       extensionEquals(ext,L".jpeg")||extensionEquals(ext,L".bmp")||extensionEquals(ext,L".webp"))
        kind=CAPTURE_IMAGE;
    if(kind==CAPTURE_NONE)return kind;
    /* Require the full recognizable date and time in the final component. */
    const wchar_t pattern[]=L"dddd.dd.dd - dd.dd.dd";
    const size_t patternLength=(sizeof(pattern)/sizeof(pattern[0]))-1;
    for(const wchar_t *p=name;p<ext;++p) {
        if(p>name && p[-1]!=L' ')continue;
        if((size_t)(ext-p)<patternLength)break;
        int valid=1;
        for(size_t i=0;i<patternLength;++i) {
            if(pattern[i]==L'd') {if(p[i]<L'0'||p[i]>L'9'){valid=0;break;}}
            else if(p[i]!=pattern[i]) {valid=0;break;}
        }
        if(valid && (*p==L'2'||*p==L'1'))return kind;
    }
    return CAPTURE_NONE;
}
#endif
