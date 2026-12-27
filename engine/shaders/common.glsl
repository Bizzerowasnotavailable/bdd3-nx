// Prepended to every shader by xtask. Must match nx_dk.c (common_t, prog_uniforms).
layout (std140, binding = 0) uniform Common
{
	mat4  mvp;
	vec4  fogColor;
	vec4  fogParm;		// x = density, y = GL_FOG enabled
	vec4  curColor;		// glColor for draws without a colour array
	ivec4 ffFlags;		// x = colour array present
	ivec4 env[2];		// x = mode, y = texture has alpha, z = operand is primary colour, w = rgb scale
};

layout (std140, binding = 1) uniform Prog
{
	vec4  LightColor;
	vec3  ShadeVector;
	float Blend;
	vec4  shellWaveParams;
	vec4  ColourTint[3];
	vec4  outlineColor;
	vec3  ShellColor;
	float ShellAlpha;
	float ClTime;
	float shellTime;
	float outlineWidth;
	float Alpha;
	int   shellMode;
	int   isOutlinePass;
	int   UseShellTex;
	int   UseFullbrightTex;
	int   UseOverbright;
	int   UseAlphaTest;
	int   UseCausticsTex;
	float CausticsOpacity;
	float WarpTime;
	float LightScale;
	float FogAlpha;
	float GammaValue;
	vec3  EyePos;
	float ContrastValue;
	vec4  SkyColour;
	vec4  BoneTable[192];
};

float fogFactor (float coord)
{
	return clamp (exp (-fogParm.x * fogParm.x * coord * coord), 0.0, 1.0);
}
