#version 460
layout(location=0) flat in uint draw_id;
layout(location=1) flat in uvec3 grid;
layout(location=0) out vec4 color;
void main()
{
   color=vec4(float(draw_id%3+1)/4.0,float(grid.x)/4.0,float(grid.y+grid.z)/8.0,1);
}
