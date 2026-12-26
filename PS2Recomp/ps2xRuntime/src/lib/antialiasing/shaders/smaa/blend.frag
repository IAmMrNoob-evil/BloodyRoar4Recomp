// 3 of 3: mixes the game's picture (original) with those amounts (picture).
#include "smaa.glsl"

void main()
{
    vec4 offset;
    SMAANeighborhoodBlendingVS(uv, offset);
    color = vec4(SMAANeighborhoodBlendingPS(uv, offset, original, picture).rgb, 1);
}
