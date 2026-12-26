// Smooth edges. For each pixel next to an edge: is the edge more flat or more upright, where does the step it belongs to
// begin and end, and how much of this pixel would a smooth line cover? That much of the pixel across the edge is mixed in.

const int STEPS = 16; // how far it looks along an edge, in pixels, to each side

float light(vec2 place) { return dot(texture(picture, place).rgb, vec3(0.299, 0.587, 0.114)); }

void main()
{
    vec2 pixel = 1.0 / pictureSize;
    vec4 here = texture(picture, uv);
    float m = dot(here.rgb, vec3(0.299, 0.587, 0.114));
    float n = light(uv - vec2(0, pixel.y)), s = light(uv + vec2(0, pixel.y));
    float w = light(uv - vec2(pixel.x, 0)), e = light(uv + vec2(pixel.x, 0));
    float least = min(m, min(min(n, s), min(w, e))), most = max(m, max(max(n, s), max(w, e)));
    color = vec4(here.rgb, 1);
    if (most - least < max(threshold * 0.5, most * threshold * 2.0))
        return;

    float nw = light(uv - pixel), se = light(uv + pixel);
    float ne = light(uv + vec2(pixel.x, -pixel.y)), sw = light(uv + vec2(-pixel.x, pixel.y));
    float flatEdge = abs(n + s - 2.0 * m) * 2.0 + abs(nw + sw - 2.0 * w) + abs(ne + se - 2.0 * e);
    float upright = abs(w + e - 2.0 * m) * 2.0 + abs(nw + ne - 2.0 * n) + abs(sw + se - 2.0 * s);
    bool isFlat = flatEdge >= upright;

    // The neighbour across the edge: the one that is more different.
    float one = isFlat ? n : w, two = isFlat ? s : e;
    vec2 across = isFlat ? vec2(0, pixel.y) : vec2(pixel.x, 0);
    vec2 along = isFlat ? vec2(pixel.x, 0) : vec2(0, pixel.y);
    float other = two;
    if (abs(one - m) > abs(two - m))
    {
        across = -across;
        other = one;
    }

    // Walk on the line between the two rows until the light there is no longer the middle of both.
    float middle = (m + other) * 0.5, enough = abs(other - m) * 0.25;
    vec2 start = uv + across * 0.5;
    float back = float(STEPS), forth = float(STEPS), backEnd = 0.0, forthEnd = 0.0;
    for (int i = 1; i <= STEPS; ++i)
    {
        backEnd = light(start - along * float(i)) - middle;
        if (abs(backEnd) >= enough)
        {
            back = float(i);
            break;
        }
    }
    for (int i = 1; i <= STEPS; ++i)
    {
        forthEnd = light(start + along * float(i)) - middle;
        if (abs(forthEnd) >= enough)
        {
            forth = float(i);
            break;
        }
    }

    // At the nearer end the edge moves over to our row or away from it. Only our side of the step is filled.
    float nearer = min(back, forth), nearEnd = back < forth ? backEnd : forthEnd;
    bool ours = (nearEnd < 0.0) != (m < middle);
    float part = ours ? 0.5 - nearer / (back + forth) : 0.0;

    // Single pixels that stick out have no line to follow: mix them a little with what is around them.
    float around = (2.0 * (n + s + w + e) + nw + ne + sw + se) / 12.0;
    float alone = clamp(abs(around - m) / (most - least), 0.0, 1.0);
    part = max(part, alone * alone * 0.5);

    color = vec4(texture(picture, uv + across * clamp(part, 0.0, 0.5) * strength).rgb, 1);
}
