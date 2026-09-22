#version 450

/* Positions from gl_VertexIndex, so the draw needs no vertex buffer and no
 * vertex fetch: isolates "the fetch brings garbage" from "the primitive is
 * dropped after a correct export". */
void main()
{
    vec2 p[3] = vec2[3](vec2(-0.75, -0.75), vec2(0.75, -0.75), vec2(0.0, 0.75));
    gl_Position = vec4(p[gl_VertexIndex], 0.0, 1.0);
}
