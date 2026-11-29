attribute vec2 a_Position;
attribute vec2 a_TexCoord;
varying vec2 vUv;
void main() {
    vUv = a_TexCoord;
    gl_Position = vec4(a_Position, 0.0, 1.0);
}
