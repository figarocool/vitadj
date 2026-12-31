#include "tonearm.h"
static float clamp(float x){return x<0?0:x>1?1:x;}
Tonearm tonearm_geometry(int deck,float parked,float progress){
 float dx=deck*661.f;parked=clamp(parked);progress=clamp(progress);
 /* The stylus follows grooves from radius 91 to radius 47, inside the 97 px record. */
 ArmPoint groove={194.f-28.f*progress+dx,292.f-34.f*progress};
 Tonearm a;a.pivot=(ArmPoint){237+dx,176};
 a.needle=(ArmPoint){groove.x+(270+dx-groove.x)*parked,groove.y+(316-groove.y)*parked};
 a.cartridge=(ArmPoint){a.needle.x+8,a.needle.y-13};
 a.control1=(ArmPoint){a.pivot.x-14,a.pivot.y+60};
 a.control2=(ArmPoint){a.cartridge.x+29,a.cartridge.y-44};return a;
}
