#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec4 inColor;

layout(location = 0) out vec4 outColor;

layout(push_constant) uniform PushConstants {
    vec2 scale;
} pc;

void main() {
    gl_Position = vec4(inPosition.xy * pc.scale, inPosition.z, 1.0);
    outColor = inColor;
}
