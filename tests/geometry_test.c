#include "tonearm.h"
#include "platter.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void){
 for(int deck=0;deck<2;deck++){
 float cx=124+661*deck;
 for(int k=0;k<=100;k++){Tonearm a=tonearm_geometry(deck,0,k/100.f);float r=hypotf(a.needle.x-cx,a.needle.y-234);assert(r<97&&r>34);if(k){Tonearm old=tonearm_geometry(deck,0,(k-1)/100.f);assert(r<hypotf(old.needle.x-cx,old.needle.y-234));}}
 Tonearm parked=tonearm_geometry(deck,1,0);assert(hypotf(parked.needle.x-cx,parked.needle.y-234)>110);
 assert(platter_hit(deck,cx,234)&&!platter_hit(deck,cx+100,234));
 PlatterDrag g;platter_drag_begin(&g,deck,cx,164);assert(platter_drag_move(&g,cx+70,234)>0);assert(platter_drag_move(&g,cx,164)<0);
 platter_drag_begin(&g,deck,cx,234);assert(platter_drag_move(&g,cx-20,234)<0);assert(platter_drag_move(&g,cx,234)>0);
 // Crossing the atan2 branch cut must remain a small continuous movement.
 platter_drag_begin(&g,deck,cx-70,233);float delta=platter_drag_move(&g,cx-70,235);assert(fabsf(delta)<.1f);
 }
 assert(platter_hit_ellipse(152,272,152,272,138,183));
 assert(platter_hit_ellipse(152,454,152,272,138,183));
 assert(!platter_hit_ellipse(152,456,152,272,138,183));
 PlatterDragScaled scaled;platter_drag_begin_scaled(&scaled,152,182,152,272,138,183);
 assert(platter_drag_move_scaled(&scaled,172,182)>0);
 puts("Geometry tests passed: stylus on grooves A/B, parking, forward/reverse/center scratch, angle wrap");return 0;
}
