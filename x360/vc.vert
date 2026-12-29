#version 450
// The PSP's vertices once unpacked: to the screen, with the distance for the fog.
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in vec2 a_uv;
layout(location = 0) out vec4 v_color;
layout(location = 1) out vec4 v_uv;      // z: how much of the colour is left by the fog
layout(push_constant) uniform Push {
	vec4 cx;
	vec4 cy;
	vec4 cz;
	vec4 cw;
	vec4 fog;       // the row that gives it
	vec4 pixel;     // half a pixel; z: depth is held within the range instead of cut
} pc;

void main()
{
	vec4 p = vec4(a_position, 1.0);
	float w = dot(pc.cw, p);
	v_color = a_color;
	v_uv = vec4(a_uv, clamp(dot(pc.fog, p), 0.0, 1.0), 0.0);
	float z = dot(pc.cz, p);
	z = mix(z, clamp(z, 0.0, max(w, 0.0)), pc.pixel.z);
	gl_Position = vec4(dot(pc.cx, p) + pc.pixel.x * w, dot(pc.cy, p) + pc.pixel.y * w, z, w);
}
