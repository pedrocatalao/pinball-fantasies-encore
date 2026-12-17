#version 410 core
// The dot board beside a table (src/gfx/DotBoard.h): a texel a dot, each drawn as the
// display's own are, a square half as wide as the room it has, its edge a screen pixel soft.
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uDots;  // top row first
uniform vec2 uSide;       // the side of the window drawn, in screen pixels
uniform vec2 uDot;        // and of them to one dot, across and down
uniform vec2 uOrigin;     // where the board's top left is in it
uniform vec3 uUnlit;      // the dots beyond the board

void main() {
  vec2 f = (vec2(vUv.x, 1.0 - vUv.y) * uSide - uOrigin) / uDot;  // in the board's dots
  vec2 away = (abs(fract(f) - 0.5) - 0.3) * uDot;
  float on = clamp(0.5 - max(away.x, away.y), 0.0, 1.0);
  ivec2 at = ivec2(floor(f));
  bool inside = all(greaterThanEqual(at, ivec2(0))) && all(lessThan(at, textureSize(uDots, 0)));
  fragColor = vec4((inside ? texelFetch(uDots, at, 0).rgb : uUnlit) * on, 1.0);
}
