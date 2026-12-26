// What all three passes need. SMAA.hlsl is the authors' file as it is.
#define SMAA_GLSL_3
#define SMAA_RT_METRICS vec4(1.0 / pictureSize, pictureSize)
#define SMAA_THRESHOLD edge_strength
#define SMAA_MAX_SEARCH_STEPS 32
#define SMAA_MAX_SEARCH_STEPS_DIAG 16
#define SMAA_CORNER_ROUNDING 25
#include "SMAA.hlsl"
