// 3 of 3: sharpens it.
#include "fsr1.glsl"
#define FSR_RCAS_F 1
AF4 FsrRcasLoadF(ASU2 p) { return texelFetch(picture, clamp(p, ASU2(0), textureSize(picture, 0) - 1), 0); }
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}
#include "ffx_fsr1.h"

void main()
{
    AU4 con;
    FsrRcasCon(con, 2.0 - 2.0 * sharpness); // AMD counts the other way: 0 is the sharpest
    AF3 made;
    FsrRcasF(made.r, made.g, made.b, AU2(uv * outputSize), con);
    color = vec4(mix(texelFetch(picture, ivec2(uv * outputSize), 0).rgb, made, min(sharpness * 10.0, 1.0)), 1);
}
