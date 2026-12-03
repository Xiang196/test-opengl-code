#version 330 core

layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_color;

uniform float u_time;
uniform vec2 u_resolution;

out vec3 v_color;

void main() {
    float angle = u_time * 0.9;
    float s = sin(angle);
    float c = cos(angle);

    vec3 position = a_position;
    position.xy = mat2(c, -s, s, c) * position.xy;

    float aspect = u_resolution.x / max(u_resolution.y, 1.0);
    if (aspect > 1.0) {
        position.x /= aspect;
    } else {
        position.y *= aspect;
    }
    position.xy *= 0.8;

    gl_Position = vec4(position, 1.0);
    v_color = a_color;
}
