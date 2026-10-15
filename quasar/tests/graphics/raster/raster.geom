#version 450
#extension GL_ARB_shader_viewport_layer_array : require
#ifdef PASS_THROUGH
#extension GL_NV_geometry_shader_passthrough : require
#endif
#ifdef MASK
#extension GL_NV_viewport_array2 : require
#endif
layout(triangles) in;
layout(push_constant) uniform PC { vec4 color; vec4 b; vec4 c; vec4 d; } pc;
#ifdef PASS_THROUGH
layout(passthrough) in gl_PerVertex { vec4 gl_Position; } gl_in[];
layout(location=0,passthrough) in vec4 payload[];
#else
layout(triangle_strip,max_vertices=3) out;
layout(location=0) in vec4 payload[];
layout(location=0) out vec4 result_payload;
#endif
void main() {
#ifdef MASK
   gl_ViewportMask[0]=1<<int(pc.d.y);
#else
   gl_ViewportIndex=int(pc.d.y);
#endif
#ifndef PASS_THROUGH
   for(int i=0;i<3;i++){
      vec4 position=gl_in[i].gl_Position;
#ifdef REFERENCE
      if(pc.d.z>0 && pc.d.y>0)position.xy=vec2(position.y,-position.x);
#endif
      gl_Position=position;
      result_payload=payload[i];
      EmitVertex();
   }
   EndPrimitive();
#endif
}
