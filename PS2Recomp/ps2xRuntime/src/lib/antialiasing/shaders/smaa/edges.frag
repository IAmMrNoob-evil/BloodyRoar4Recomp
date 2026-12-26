// 1 of 3: where are edges?
#include "smaa.glsl"

void main()
{
    vec4 offset[3];
    SMAAEdgeDetectionVS(uv, offset);
    color = vec4(SMAAColorEdgeDetectionPS(uv, offset, picture), 0, 0);
}
