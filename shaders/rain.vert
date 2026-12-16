#version 450
layout(location = 0) in vec4 a_clip;
layout(location = 1) in vec4 a_endpoints;
layout(location = 0) flat out vec4 endpoints;

void main() {
    gl_Position = a_clip;
    gl_Position.z = (a_clip.z / a_clip.w * 0.5 + 0.5) * a_clip.w;
    endpoints = a_endpoints;
}
