#version 450
// People: up to eight bones.
layout(location = 0) in vec4 a_position;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_normal;
layout(location = 4) in vec4 a_wa;     // of 255, where the PSP has 128 for one
layout(location = 5) in vec4 a_wb;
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
	vec4 b0x;
	vec4 b0y;
	vec4 b0z;
	vec4 b1x;
	vec4 b1y;
	vec4 b1z;
	vec4 b2x;
	vec4 b2y;
	vec4 b2z;
	vec4 b3x;
	vec4 b3y;
	vec4 b3z;
	vec4 b4x;
	vec4 b4y;
	vec4 b4z;
	vec4 b5x;
	vec4 b5y;
	vec4 b5z;
	vec4 b6x;
	vec4 b6y;
	vec4 b6z;
	vec4 b7x;
	vec4 b7y;
	vec4 b7z;
} pc;

void main()
{
	vec4 q = vec4(a_position.xyz * pc.pixel.w, 1.0);
	vec4 rx = a_wa.x * pc.b0x + a_wa.y * pc.b1x + a_wa.z * pc.b2x + a_wa.w * pc.b3x + a_wb.x * pc.b4x + a_wb.y * pc.b5x + a_wb.z * pc.b6x + a_wb.w * pc.b7x;
	vec4 ry = a_wa.x * pc.b0y + a_wa.y * pc.b1y + a_wa.z * pc.b2y + a_wa.w * pc.b3y + a_wb.x * pc.b4y + a_wb.y * pc.b5y + a_wb.z * pc.b6y + a_wb.w * pc.b7y;
	vec4 rz = a_wa.x * pc.b0z + a_wa.y * pc.b1z + a_wa.z * pc.b2z + a_wa.w * pc.b3z + a_wb.x * pc.b4z + a_wb.y * pc.b5z + a_wb.z * pc.b6z + a_wb.w * pc.b7z;
	vec4 p = vec4(dot(rx, q) * 1.9921875, dot(ry, q) * 1.9921875, dot(rz, q) * 1.9921875, 1.0);
	vec3 n = vec3(dot(rx.xyz, a_normal.xyz), dot(ry.xyz, a_normal.xyz), dot(rz.xyz, a_normal.xyz));
	float w = dot(pc.cw, p);
	vec3 o = normalize(vec3(dot(pc.wx.xyz, n), dot(pc.wy.xyz, n), dot(pc.wz.xyz, n)) + vec3(0.0, 0.0, 0.00001));
	vec4 d = max(o.x * pc.lx + o.y * pc.ly + o.z * pc.lz, 0.0);
	v_color = clamp(pc.base + vec4(dot(d, pc.cr), dot(d, pc.cg), dot(d, pc.cb), 0.0), 0.0, 1.0);
	v_uv = vec4(a_uv * pc.uv.xy + pc.uv.zw, clamp(dot(pc.fog, p), 0.0, 1.0), 0.0);
	float z = dot(pc.cz, p);
	z = mix(z, clamp(z, 0.0, max(w, 0.0)), pc.pixel.z);
	gl_Position = vec4(dot(pc.cx, p) + pc.pixel.x * w, dot(pc.cy, p) + pc.pixel.y * w, z, w);
}
