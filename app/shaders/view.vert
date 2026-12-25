#version 440
layout(location = 0) out vec2 uv;
layout(std140, binding = 0) uniform U { mat4 ndc; vec4 rect; vec4 m0, m1, m2, wb, tone, col; vec4 opt; vec4 d0, d1, d2; vec4 dbStrength, dbSlot, dbOpt; vec4 fs, fsScale; };
void main() {
    vec2 q = vec2((gl_VertexIndex & 1), (gl_VertexIndex >> 1));
    uv = q;
    gl_Position = ndc * vec4(mix(rect.xy, rect.zw, q), 0.0, 1.0);
}
