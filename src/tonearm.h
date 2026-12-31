#ifndef VITADJ_TONEARM_H
#define VITADJ_TONEARM_H
typedef struct {float x,y;} ArmPoint;
typedef struct {ArmPoint pivot,control1,control2,cartridge,needle;} Tonearm;
Tonearm tonearm_geometry(int deck,float parked,float progress);
#endif
