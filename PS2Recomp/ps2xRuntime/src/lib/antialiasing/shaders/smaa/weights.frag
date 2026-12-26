// 2 of 3: which shape has each edge, and how much of the neighbour belongs into each pixel? picture: the edges.
#include "smaa.glsl"

void main()
{
    vec2 pixel;
    vec4 offset[3];
    SMAABlendingWeightCalculationVS(uv, pixel, offset);
    color = SMAABlendingWeightCalculationPS(uv, pixel, offset, picture, areaTex, searchTex, vec4(0));
}
