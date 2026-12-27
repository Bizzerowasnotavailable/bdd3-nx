// Port of the fragment shader in GLAlias_CreateShaders (r_alias.c).
layout (binding = 0) uniform sampler2D Tex;
layout (binding = 1) uniform sampler2D FullbrightTex;
layout (binding = 2) uniform sampler2D LowerTex;
layout (binding = 3) uniform sampler2D UpperTex;	// also the shell texture, as in the engine
layout (location = 0) in vec4 v_color;
layout (location = 1) in vec2 v_tc;
layout (location = 2) in vec2 ShellCoord;
layout (location = 3) in vec2 ShellCoord2;
layout (location = 4) in float FogFragCoord;
layout (location = 0) out vec4 o_color;

vec4 shellLayer (vec2 tc)
{
	vec4 s = texture (UpperTex, tc);
	float b = s.r;
	return vec4 (s.rgb * mix (vec3 (1.0), ShellColor, b), b * ShellAlpha);
}

vec4 modelColour ()
{
	vec4 result = texture (Tex, v_tc);
	if (UseShellTex != 0)
	{
		vec4 shell = mix (shellLayer (ShellCoord), shellLayer (ShellCoord2), 0.5);
		result = mix (result, shell * result + result * shell, shell.a);
	}
	if (ColourTint[0].a != 0.0)
		result.rgb += texture (LowerTex, v_tc).rgb * ColourTint[0].rgb;
	if (ColourTint[1].a != 0.0)
		result.rgb += texture (UpperTex, v_tc).rgb * ColourTint[1].rgb;
	if (UseAlphaTest != 0 && result.a < 0.666)
		discard;
	result *= v_color;
	if (UseOverbright != 0)
		result.rgb *= 2.0;
	if (UseFullbrightTex != 0)
		result += texture (FullbrightTex, v_tc) * ColourTint[2];
	result = clamp (result, 0.0, 1.0);
	result.rgb = mix (fogColor.rgb, result.rgb, fogFactor (FogFragCoord) * fogColor.a);
	result.a *= v_color.a;
	return result;
}

// The original returns early for outlines. That compiles to PRET, which makes the
// Eden emulator close, so the cases are branches here (xtask checks for it).
void main ()
{
	if (isOutlinePass == 1)
		o_color = outlineColor;
	else if (isOutlinePass == 2)
	{
		float pattern = sin (v_tc.x * 10.0 + shellTime) * sin (v_tc.y * 10.0 + shellTime) * 0.25 + 0.75;
		o_color = vec4 (outlineColor.rgb * pattern, outlineColor.a);
	}
	else
		o_color = modelColour ();
}
