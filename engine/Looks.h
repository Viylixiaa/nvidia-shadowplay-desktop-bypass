#ifndef QX_LOOKS
#define QX_LOOKS
#include <wchar.h>
typedef struct {float contrast,sat,brightness,warmth,shadows,highlights,hdr,pad;} Grade;
typedef struct {const wchar_t *name;Grade g;} Look;
static const Look looks[]={
 {L"Original SDR",{1,1,0,0,0,0,0,0}},
 {L"Balanced",{1.06f,1.08f,0,0,.045f,.035f,0,0}},
 {L"Vivid gameplay",{1.10f,1.24f,.01f,0,.06f,.06f,0,0}},
 {L"Competitive - brighter shadows",{1.04f,1.07f,.015f,-.015f,.14f,.06f,0,0}},
 {L"High contrast",{1.21f,1.04f,0,0,.035f,.04f,0,0}},
 {L"HDR look (SDR)",{1.18f,1.16f,0,.005f,.135f,.14f,0,0}},
 {L"Warm cinematic",{1.09f,.91f,0,.068f,.075f,.09f,0,0}},
 {L"Cool tones",{1.05f,1.05f,0,-.055f,.04f,.04f,0,0}},
 {L"Soft pastel",{.91f,.86f,.04f,.018f,.04f,.025f,0,0}},
 {L"Black and white",{1.12f,0,0,0,.04f,.04f,0,0}}};
#define LOOK_COUNT (sizeof(looks)/sizeof(looks[0]))
static const int widths[]={1920,2560,3840},heights[]={1080,1440,2160};
static inline Grade makeGrade(unsigned look,const int *adjust,int hdr){
 Grade g=looks[look<LOOK_COUNT?look:0].g;
 g.contrast+=adjust[0]*.05f;g.sat+=adjust[1]*.05f;if(g.sat<0)g.sat=0;
 g.brightness+=adjust[2]*.01f;g.warmth+=adjust[3]*.01f;
 g.shadows+=adjust[4]*.02f;g.highlights+=adjust[5]*.02f;
 g.hdr=hdr?1.f:0.f;return g;
}
#endif
