#include "platter.h"
#include <math.h>
int platter_hit(int deck,float x,float y){return platter_hit_radius(deck,x,y,97.f);}
int platter_hit_radius(int deck,float x,float y,float radius){float dx=x-(124+661*deck),dy=y-234;return dx*dx+dy*dy<=radius*radius;}
int platter_hit_ellipse(float x,float y,float cx,float cy,float radius_x,float radius_y){if(radius_x<=0||radius_y<=0)return 0;float dx=(x-cx)/radius_x,dy=(y-cy)/radius_y;return dx*dx+dy*dy<=1.f;}
void platter_drag_begin(PlatterDrag *g,int deck,float x,float y){g->cx=124+661*deck;g->cy=234;g->x=x;g->y=y;g->angle=atan2f(y-g->cy,x-g->cx);float dx=x-g->cx,dy=y-g->cy;g->linear=dx*dx+dy*dy<25*25;}
float platter_drag_move(PlatterDrag *g,float x,float y){
 float delta=0,dx=x-g->x,dy=y-g->y;
 if(g->linear)delta=(fabsf(dx)>fabsf(dy)?dx:-dy)/70.f;
 else{float rx=x-g->cx,ry=y-g->cy;if(rx*rx+ry*ry>=15*15){float angle=atan2f(ry,rx);delta=angle-g->angle;if(delta>3.14159265f)delta-=6.283185307f;if(delta< -3.14159265f)delta+=6.283185307f;g->angle=angle;}}
 g->x=x;g->y=y;return fmaxf(-1.570796327f,fminf(1.570796327f,delta));
}
void platter_drag_begin_scaled(PlatterDragScaled *g,float x,float y,float cx,float cy,float radius_x,float radius_y){g->cx=cx;g->cy=cy;g->x=x;g->y=y;g->scale_x=97.f/radius_x;g->scale_y=97.f/radius_y;float dx=(x-cx)*g->scale_x,dy=(y-cy)*g->scale_y;g->angle=atan2f(dy,dx);g->linear=dx*dx+dy*dy<25*25;}
float platter_drag_move_scaled(PlatterDragScaled *g,float x,float y){float dx=(x-g->x)*g->scale_x,dy=(y-g->y)*g->scale_y,delta=0;if(g->linear)delta=(fabsf(dx)>fabsf(dy)?dx:-dy)/70.f;else{float rx=(x-g->cx)*g->scale_x,ry=(y-g->cy)*g->scale_y;if(rx*rx+ry*ry>=15*15){float angle=atan2f(ry,rx);delta=angle-g->angle;if(delta>3.14159265f)delta-=6.283185307f;if(delta< -3.14159265f)delta+=6.283185307f;g->angle=angle;}}g->x=x;g->y=y;return fmaxf(-1.570796327f,fminf(1.570796327f,delta));}
