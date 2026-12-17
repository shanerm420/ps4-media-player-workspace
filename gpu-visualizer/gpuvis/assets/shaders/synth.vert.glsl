#version 450
#extension GL_ARB_separate_shader_objects : enable

layout(location = 0) out vec2 vUV;

out gl_PerVertex {
    vec4 gl_Position;
};

void main() {
    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    vUV = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
