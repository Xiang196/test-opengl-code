#version 330 core

uniform float u_time;
uniform vec2 u_resolution;

in vec2 v_uv;
out vec4 frag_color;

void main() {
    vec2 uv = v_uv * 2.0 - 1.0;
    uv.x *= u_resolution.x / max(u_resolution.y, 1.0);

    float t = u_time;
    float v = 0.0;
    v += sin(uv.x * 3.0 + t * 1.1);
    v += sin(uv.y * 3.5 - t * 1.3);
    v += sin((uv.x + uv.y) * 2.5 + t * 0.7);
    v += sin(length(uv * 2.0) * 4.0 - t * 2.0);
    v *= 0.25;

    vec3 color = 0.5 + 0.5 * cos(vec3(0.0, 2.1, 4.2) + v * 6.2831853 + t * 0.2);
    color *= 0.9 + 0.1 * sin(t * 2.0);
    frag_color = vec4(color, 1.0);
}
