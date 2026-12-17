#version 410 core
// Pass 2: presentation (the CRT look is crt-lottes.frag instead).
//
// The default keeps the picture crisp. Each output pixel samples the centre of the source
// pixel it falls inside, so the image stays as sharp as nearest-neighbour, and only the
// thin band that straddles a source-pixel edge is blended. That band is what stops the
// uneven pixel sizes of a non-integer scale from shimmering.
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uScene;      // native-resolution RGB scene
uniform vec2 uSceneSize;       // pixels
uniform vec2 uSrcOrigin;       // the part of the scene this viewport shows, and which way
uniform vec2 uSrcAcross;       // round: at (x, y) of it, from its bottom left, the scene's
uniform vec2 uSrcUp;           // uSrcOrigin + x * uSrcAcross + y * uSrcUp
uniform vec2 uOutputSize;      // screen pixels the whole scene covers at this scale
uniform float uFilter;         // 0 = nearest neighbour, 1 = sharp with antialiased edges
uniform int uDisplayTop;       // the scene's row where the dot display begins (its last rows, or its first); -1 for none
uniform int uDisplayRows;      // and how many rows it has
uniform int uDots;             // 1: the scene is at the frame's resolution, and the dots are drawn here

// The table's dot display (uDisplayRows rows from uDisplayTop down): a dot is one pixel of the
// scene on every other column and every other row, with dark pixels between. Enlarged by a
// factor that is not a whole number, single pixels and single gaps come out one and two screen
// pixels by turns, which shimmers; so each dot is drawn here at the screen's own
// resolution instead, in the colour of its pixel over the colour between them. (As palette.frag does
// when it draws at the screen's resolution.)

vec3 sceneAt(ivec2 p) { return texelFetch(uScene, clamp(p, ivec2(0), ivec2(uSceneSize) - 1), 0).rgb; }

vec2 sharpUv(vec2 uv) {
  vec2 texel = uv * uSceneSize;
  vec2 scale = max(uOutputSize / uSceneSize, vec2(1.0));
  // Distance from the centre of the source pixel, in source pixels.
  vec2 centre = fract(texel) - 0.5;
  // Everything except a one-output-pixel band around the edge samples the exact centre.
  vec2 flat_ = 0.5 - 0.5 / scale;
  vec2 offset = (centre - clamp(centre, -flat_, flat_)) * scale + 0.5;
  return (floor(texel) + offset) / uSceneSize;
}

void main() {
  vec2 at = uSrcOrigin + uSrcAcross * vUv.x + uSrcUp * vUv.y;
  vec2 f = vec2(at.x, 1.0 - at.y) * uSceneSize;    // in the scene's pixels, rows top-down
  vec2 screen = 1.0 / max(fwidth(f), vec2(1e-6));   // screen pixels to a scene pixel
  if (uDots != 0 && uDisplayTop >= 0 && f.y >= float(uDisplayTop) && f.y < float(uDisplayTop + uDisplayRows)) {
    vec2 local = f - vec2(0.0, float(uDisplayTop));
    vec2 cell = floor((local - 0.5) / 2.0 + 0.5);    // the nearest dot
    ivec2 lit = ivec2(cell * 2.0) + ivec2(0, uDisplayTop);
    ivec2 lit0 = ivec2(lit.x, int(uSceneSize.y) - 1 - lit.y);  // (the texture's rows are bottom-up)
    // The dot is its own pixel, square where the frame's pixels are square (240 rows, tall) and
    // as flat as they are where they are not (350 rows, the whole table): how far outside it this
    // point is, in screen pixels, with an edge a screen pixel soft.
    vec2 away = abs(local - (cell * 2.0 + 0.5)) * screen - 0.5 * screen;
    float on = clamp(0.5 - max(away.x, away.y), 0.0, 1.0);
    // (the dark: the pixel beside the dot, in its own row, which is always the display's)
    fragColor = vec4(mix(sceneAt(lit0 + ivec2(1, 0)), sceneAt(lit0), on), 1.0);
    return;
  }
  vec2 uv = uFilter < 0.5 ? (floor(at * uSceneSize) + 0.5) / uSceneSize : sharpUv(at);
  fragColor = vec4(texture(uScene, uv).rgb, 1.0);
}
