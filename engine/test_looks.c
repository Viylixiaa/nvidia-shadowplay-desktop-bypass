#include "Looks.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 int a[6]={0};Grade g=makeGrade(0,a,0);
 assert(sizeof(g)==32&&g.contrast==1&&g.sat==1&&!g.hdr);
 for(unsigned i=0;i<3;i++)assert(widths[i]*9==heights[i]*16);
 for(unsigned i=0;i<LOOK_COUNT;i++)for(int j=-5;j<=5;j++){
  for(int k=0;k<6;k++)a[k]=j;
  g=makeGrade(i,a,1);assert(g.contrast>0&&g.sat>=0&&g.hdr==1);
 }
 puts("Preset ranges, buffer size and output aspect ratios passed");
}
