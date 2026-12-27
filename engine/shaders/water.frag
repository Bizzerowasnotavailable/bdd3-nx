// Port of the liquid shader in GLWater_CreateShaders (r_world.c).
layout (binding = 0) uniform sampler2D Tex;
#ifdef LIT
layout (binding = 1) uniform sampler2D LMTex;
#endif
layout (location = 0) in vec2 tc_tex;
layout (location = 1) in vec2 tc_lm;
layout (location = 2) in float FogFragCoord;
layout (location = 0) out vec4 o_color;

#define M_PI 3.14159
#define TIMEBIAS (((WarpTime * 20.0) * M_PI * 2.0) / 128.0)

void main ()
{
	vec2 ntc = tc_tex + 0.125 + sin (tc_tex.ts * M_PI + TIMEBIAS) * 0.125;
	vec4 result = texture (Tex, ntc);
#ifdef LIT
	result *= texture (LMTex, tc_lm);
	result.rgb *= LightScale;
#endif
	result.a *= Alpha;
	result = clamp (result, 0.0, 1.0);
	result.rgb = mix (fogColor.rgb, result.rgb, fogFactor (FogFragCoord));
	o_color = result;
}
