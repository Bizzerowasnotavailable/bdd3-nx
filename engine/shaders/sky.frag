// Port of the sky shaders in GLWater_CreateShaders (r_world.c).
#ifndef FASTSKY
layout (binding = 0) uniform sampler2D Tex;
layout (binding = 2) uniform sampler2D CloudTex;	// the engine binds the clouds to unit 2
#endif
layout (location = 0) in vec3 SkyDir;
layout (location = 0) out vec4 o_color;

void main ()
{
#ifdef FASTSKY
	vec3 sky = SkyColour.rgb;
#else
	vec3 dir = SkyDir;
	dir.z *= 3.0;
	dir.xy *= 2.953125 / length (dir);
	vec3 sky = texture (Tex, dir.xy + WarpTime * 0.0625).rgb;
	vec4 clouds = texture (CloudTex, dir.xy + WarpTime * 0.125);
	clouds.a *= Alpha;
	sky = sky * (1.0 - clouds.a) + clouds.a * clouds.rgb;
#endif
	if (fogParm.x > 0.0)
		sky = mix (sky, fogColor.rgb, FogAlpha);
	o_color = vec4 (sky, 1.0);
}
