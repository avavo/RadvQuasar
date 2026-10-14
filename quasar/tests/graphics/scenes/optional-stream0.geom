#version 450
#extension GL_ARB_gpu_shader5 : require
layout(triangles) in;
layout(triangle_strip,max_vertices=3) out;
void main() {
    for(int i=0;i<3;++i) {
        gl_Position=gl_in[i].gl_Position;
        gl_Position.xy=gl_Position.xy*vec2(0.35)+vec2(-0.3,-0.1);
        EmitStreamVertex(0);
    }
    EndStreamPrimitive(0);
}
