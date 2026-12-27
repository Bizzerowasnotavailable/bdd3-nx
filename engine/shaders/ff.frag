// Fixed-function texture environment for two units, plus EXP2 fog.
layout (binding = 0) uniform sampler2D Tex0;
layout (binding = 1) uniform sampler2D Tex1;
layout (location = 0) in vec4 v_color;
layout (location = 1) in vec2 v_tc0;
layout (location = 2) in vec2 v_tc1;
layout (location = 3) in float v_fog;
layout (location = 0) out vec4 o_color;

vec4 texEnv (ivec4 e, vec4 t, vec4 prev)
{
	float a = e.y != 0 ? t.a : 1.0;
	if (e.x == 1)		// GL_REPLACE
		return vec4 (t.rgb, e.y != 0 ? t.a : prev.a);
	if (e.x == 2)		// GL_MODULATE
		return vec4 (t.rgb * prev.rgb, a * prev.a);
	if (e.x == 3)		// GL_ADD
		return vec4 (min (t.rgb + prev.rgb, 1.0), a * prev.a);
	if (e.x == 4)		// GL_DECAL
		return vec4 (mix (prev.rgb, t.rgb, a), prev.a);
	// GL_COMBINE, modulate
	vec3 c = e.z != 0 ? v_color.rgb : prev.rgb;
	return vec4 (min (t.rgb * c * float (e.w), 1.0), a * prev.a);
}

void main ()
{
	vec4 c = v_color;
	if (env[0].x != 0)
		c = texEnv (env[0], texture (Tex0, v_tc0), c);
	if (env[1].x != 0)
		c = texEnv (env[1], texture (Tex1, v_tc1), c);
	if (fogParm.y != 0.0)
		c.rgb = mix (fogColor.rgb, c.rgb, fogFactor (v_fog));
	o_color = c;
}
