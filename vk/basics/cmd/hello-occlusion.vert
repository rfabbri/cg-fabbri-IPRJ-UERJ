#version 450
layout(location = 0) in vec3 position;
layout(location = 1) in vec4 color;
layout(location = 0) out vec4 vertexColor;
layout(push_constant) uniform ViewMode {
    int mode;
    float angleX;
    float angleY;
    float zoom;
    float panX;
    float panY;
} viewMode;
void main() {
    vec3 p = position;
    vec2 xy;
    float depth;
    if (viewMode.mode == 4) {
        xy = p.xy;
        depth = p.z;
    } else {
        float cx = cos(viewMode.angleX), sx = sin(viewMode.angleX);
        float cy = cos(viewMode.angleY), sy = sin(viewMode.angleY);
        float y1 = p.y * cx - p.z * sx;
        float z1 = p.y * sx + p.z * cx;
        float x2 = p.x * cy + z1 * sy;
        float z2 = -p.x * sy + z1 * cy;
        p = vec3(x2, y1, z2);
        if (viewMode.mode == 0) {
            float perspective = 2.0 / (2.0 + p.z);
            xy = vec2(p.x * perspective, p.y * perspective);
            depth = 0.5 + p.z * 0.2;
        } else if (viewMode.mode == 1) {
            xy = vec2(p.x, p.z * 2.0);
            depth = 0.5 + p.y * 0.2;
        } else if (viewMode.mode == 2) {
            xy = vec2(p.z * 2.0, p.y);
            depth = 0.5 + p.x * 0.2;
        } else {
            xy = p.xy;
            depth = 0.5 + p.z * 0.2;
        }
    }
    if (viewMode.mode != 4)
        xy = xy * viewMode.zoom + vec2(viewMode.panX, viewMode.panY);
    gl_Position = vec4(xy, depth, 1.0);
    vertexColor = color;
}
