#version 450
layout(location = 0) in vec4 v_color;
layout(location = 1) in vec4 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_tex;

void main()
{
	vec2 p = v_uv.xy;
	float q = v_color.z - 0.5;
	float r = dot(p, p) * (1.0 + q * p.x * p.y + q * 0.5 * p.y);
	if (r > 1.0)
		discard;
	vec3 c = texture(u_tex, v_uv.zw - p * r * 0.012).xyz;
	c = c * (1.06 - 0.38 * r * r * r) + clamp(-p.y * 0.5 - p.x * 0.3 - 0.25, 0.0, 1.0) * r * 0.35;
	o_color = vec4(c, clamp((1.0 - r) * 3.5, 0.0, 1.0) * v_color.w);
}
