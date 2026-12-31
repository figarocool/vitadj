#ifndef VITADJ_PLATTER_H
#define VITADJ_PLATTER_H
typedef struct {float cx,cy,x,y,angle;int linear;} PlatterDrag;
typedef struct {float cx,cy,x,y,angle,scale_x,scale_y;int linear;} PlatterDragScaled;
int platter_hit(int deck,float x,float y);
int platter_hit_radius(int deck,float x,float y,float radius);
int platter_hit_ellipse(float x,float y,float cx,float cy,float radius_x,float radius_y);
void platter_drag_begin(PlatterDrag *drag,int deck,float x,float y);
void platter_drag_begin_scaled(PlatterDragScaled *drag,float x,float y,float cx,float cy,float radius_x,float radius_y);
/* Return signed radians: positive is clockwise/forward, negative is reverse. */
float platter_drag_move(PlatterDrag *drag,float x,float y);
float platter_drag_move_scaled(PlatterDragScaled *drag,float x,float y);
#endif
