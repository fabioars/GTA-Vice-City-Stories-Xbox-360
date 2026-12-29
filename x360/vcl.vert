#version 450
// Cars and things: with normals and up to four lights.
layout(location = 0) in vec4 a_position;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_normal;
layout(location = 0) out vec4 v_color;
layout(location = 1) out vec4 v_uv;
layout(push_constant) uniform Push {
	vec4 cx;
	vec4 cy;
	vec4 cz;
	vec4 cw;
	vec4 fog;
	vec4 pixel;     // half a pixel; z: depth is held within the range; w: what one of the place is
	vec4 uv;
	vec4 wx;        // the normal, to the world
	vec4 wy;
	vec4 wz;
	vec4 base;      // the light that comes from everywhere
	vec4 lx;        // four lights at a time: where each is
	vec4 ly;
	vec4 lz;
	vec4 cr;        // and its colour
	vec4 cg;
	vec4 cb;
} pc;

void main()
{
	vec4 p = vec4(a_position.xyz * pc.pixel.w, 1.0);
	vec3 n = a_normal.xyz;
	float w = dot(pc.cw, p);
	vec3 o = normalize(vec3(dot(pc.wx.xyz, n), dot(pc.wy.xyz, n), dot(pc.wz.xyz, n)) + vec3(0.0, 0.0, 0.00001));
	vec4 d = max(o.x * pc.lx + o.y * pc.ly + o.z * pc.lz, 0.0);
	v_color = clamp(pc.base + vec4(dot(d, pc.cr), dot(d, pc.cg), dot(d, pc.cb), 0.0), 0.0, 1.0);
	v_uv = vec4(a_uv * pc.uv.xy + pc.uv.zw, clamp(dot(pc.fog, p), 0.0, 1.0), 0.0);
	float z = dot(pc.cz, p);
	z = mix(z, clamp(z, 0.0, max(w, 0.0)), pc.pixel.z);
	gl_Position = vec4(dot(pc.cx, p) + pc.pixel.x * w, dot(pc.cy, p) + pc.pixel.y * w, z, w);
}
