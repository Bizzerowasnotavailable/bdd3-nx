// Port of the fragment shader in GLWorld_CreateShaders (r_world.c).
layout (binding = 0) uniform sampler2D Tex;
layout (binding = 1) uniform sampler2D LMTex;
layout (binding = 2) uniform sampler2D FullbrightTex;
layout (binding = 3) uniform sampler2D CausticsTex;
layout (location = 0) in vec2 tc_tex;
layout (location = 1) in vec2 tc_lm;
layout (location = 2) in float FogFragCoord;
layout (location = 0) out vec4 o_color;

void main ()
{
	vec4 result = texture (Tex, tc_tex);
	vec4 lightmapColor = texture (LMTex, tc_lm);
	if (UseAlphaTest != 0 && result.a < 0.666)
		discard;

	result *= lightmapColor;
	if (UseOverbright != 0)
		result.rgb *= 2.0;
	if (UseFullbrightTex != 0)
		result += texture (FullbrightTex, tc_tex);

	if (UseCausticsTex != 0)
	{
		float lightBrightness = (lightmapColor.r + lightmapColor.g + lightmapColor.b) / 3.0;
		float lightFactor = clamp (lightBrightness * 1.5, 0.0, 1.0);
		const float aberrationAmount = 0.0015;
		const float causticsSpeed = 0.5;
		vec2 causticsCoord = vec2 (
			(tc_tex.x + sin (0.465 * (causticsSpeed * ClTime + tc_tex.y))) * -0.1234375,
			(tc_tex.y + sin (0.465 * (causticsSpeed * ClTime + tc_tex.x))) * -0.1234375);
		vec3 caustics;
		caustics.r = texture (CausticsTex, causticsCoord + vec2 (aberrationAmount, 0.0)).r;
		caustics.g = texture (CausticsTex, causticsCoord).g;
		caustics.b = texture (CausticsTex, causticsCoord - vec2 (aberrationAmount, 0.0)).b;
		vec2 causticsCoord2 = vec2 (
			(tc_tex.x + sin (0.395 * (causticsSpeed * ClTime - tc_tex.y))) * -0.093,
			(tc_tex.y + sin (0.475 * (causticsSpeed * ClTime - tc_tex.x))) * -0.093);
		caustics = max (caustics, texture (CausticsTex, causticsCoord2).rgb);
		result.rgb = mix (result.rgb, caustics * result.rgb * 2.0, CausticsOpacity * lightFactor);
	}

	result = clamp (result, 0.0, 1.0);
	result.rgb = mix (fogColor.rgb, result.rgb, fogFactor (FogFragCoord));
	o_color = vec4 (result.rgb, Alpha);
}
