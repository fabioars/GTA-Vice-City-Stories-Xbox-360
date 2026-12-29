#version 450
// A drop of water on the glass: which part of the picture behind it shows through each of its corners.
layout(location = 0) in vec3 a_position;      // across and down the picture, 0 to 1
layout(location = 1) in vec4 a_color;         // half its width and height, eighths of the picture; its shape; how solid
layout(location = 2) in vec2 a_uv;
layout(location = 0) out vec4 v_color;
layout(location = 1) out vec4 v_uv;
layout(push_constant) uniform Push {
	vec4 pixel;     // half a pixel; z: how much it turns the picture round
} pc;

void main()
{
	vec2 p = a_uv * 2.0 - 1.0;
	v_color = a_color;
	v_uv = vec4(p, a_position.xy - p * a_color.xy * (0.125 * pc.pixel.z));
	gl_Position = vec4(a_position.x * 2.0 - 1.0 + pc.pixel.x, 1.0 - a_position.y * 2.0 + pc.pixel.y, 0.0, 1.0);
}
