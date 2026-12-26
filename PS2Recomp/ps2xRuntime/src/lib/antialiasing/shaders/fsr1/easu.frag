// 2 of 3: makes the picture as big as the window.
#include "fsr1.glsl"
#define FSR_EASU_F 1
AF4 FsrEasuRF(AF2 p) { return textureGather(picture, p, 0); }
AF4 FsrEasuGF(AF2 p) { return textureGather(picture, p, 1); }
AF4 FsrEasuBF(AF2 p) { return textureGather(picture, p, 2); }
#include "ffx_fsr1.h"

void main()
{
    AU4 a, b, c, d;
    FsrEasuCon(a, b, c, d, pictureSize.x, pictureSize.y, pictureSize.x, pictureSize.y, outputSize.x, outputSize.y);
    AF3 made;
    FsrEasuF(made, AU2(uv * outputSize), a, b, c, d);
    color = vec4(made, 1);
}
