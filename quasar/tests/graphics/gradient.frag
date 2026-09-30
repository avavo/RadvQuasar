#version 450
layout(location = 0) out vec4 color;
/* P6.9d shading-rate probe: a distinct value per pixel column (red) and row (green).
 * Per-pixel shading gives four different pixels in every 2x2 quad; coarse (2x2) shading
 * would give four identical ones. Compare against the stock driver byte for byte. */
void main()
{
    color = vec4(gl_FragCoord.x / 64.0, gl_FragCoord.y / 64.0, 0.25, 1.0);
}
