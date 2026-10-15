#version 450
#extension GL_ARB_shader_viewport_layer_array : require
#ifdef MASK
#extension GL_NV_viewport_array2 : require
#endif
layout(push_constant) uniform PC { vec4 color; vec4 b; vec4 c; vec4 d; } pc;
layout(location=0) out vec4 payload;
void main() {
   vec2 vertices[3]=vec2[](vec2(-0.75,-0.5),vec2(0.5,-0.5),vec2(-0.75,0.75));
   vec4 position=vec4(vertices[gl_VertexIndex],0.5,1);
#ifdef REFERENCE
   if(pc.d.z>0 && pc.d.y>0)position.xy=vec2(position.y,-position.x);
#endif
   gl_Position=position;
   payload=pc.color;
#ifndef NO_VIEWPORT
#ifdef MASK
   gl_ViewportMask[0]=1<<int(pc.d.y);
#else
   gl_ViewportIndex=0;
   if(pc.d.w>0)gl_ViewportIndex=int(pc.d.y);
   else gl_ViewportIndex=1-int(pc.d.y);
#endif
#endif
}
