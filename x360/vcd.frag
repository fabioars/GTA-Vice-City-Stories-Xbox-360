#version 450
layout(location = 0) in vec4 v_color;
layout(location = 1) in vec4 v_uv;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_tex;
layout(push_constant) uniform Push {
	vec4 rgb;       // vertex times picture, vertex, picture; w: twice as bright
	vec4 alpha;     // the same for alpha; w: times
	vec4 fog;       // w: how much of it
	vec4 test;      // alpha times x plus y must not be below nought
} pc;

void main()
{
	vec4 t = texture(u_tex, v_uv.xy);
	vec3 c = clamp((v_color.xyz * t.xyz * pc.rgb.x + v_color.xyz * pc.rgb.y + t.xyz * pc.rgb.z) * pc.rgb.w, 0.0, 1.0);
	float a = v_color.w * t.w * pc.alpha.x + v_color.w * pc.alpha.y + t.w * pc.alpha.z;
	if (a * pc.test.x + pc.test.y < 0.0)
		discard;
	o_color = vec4(mix(c, pc.fog.xyz, (1.0 - v_uv.z) * pc.fog.w), clamp(a * pc.alpha.w, 0.0, 1.0));
}
