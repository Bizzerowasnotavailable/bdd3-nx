// Port of the vertex shader in GLAlias_CreateShaders (r_alias.c).
layout (location = 0) in vec4 Pose1Vert;
layout (location = 1) in vec3 Pose1Normal;
#ifdef SKELETAL
layout (location = 2) in vec4 BoneWeight;
layout (location = 3) in vec4 BoneIndex;
layout (location = 5) in vec4 VertColours;
#else
layout (location = 2) in vec4 Pose2Vert;
layout (location = 3) in vec3 Pose2Normal;
#endif
layout (location = 4) in vec2 TexCoords;
layout (location = 0) out vec4 v_color;
layout (location = 1) out vec2 v_tc;
layout (location = 2) out vec2 ShellCoord;
layout (location = 3) out vec2 ShellCoord2;
layout (location = 4) out float FogFragCoord;

float r_avertexnormal_dot (vec3 n)
{
	float d = dot (n, ShadeVector);
	return d < 0.0 ? 1.0 + d * (13.0 / 44.0) : 1.0 + d;
}

void main ()
{
	v_tc = TexCoords;

	const float shellScale = -140.0 * (0.5 / 64.0);
	ShellCoord = vec2 (TexCoords.x + sin (0.4 * (ClTime + TexCoords.y)),
		TexCoords.y + sin (0.4 * (ClTime + TexCoords.x))) * shellScale;
	ShellCoord2 = vec2 (TexCoords.x + sin (0.4 * (-ClTime + TexCoords.y)),
		TexCoords.y + sin (0.4 * (-ClTime + TexCoords.x))) * shellScale;

	vec3 pos, normal;
	float dot1;
#ifdef SKELETAL
	ivec4 b = ivec4 (BoneIndex + 0.5) * 3;
	vec4 w = BoneWeight;
	vec4 m0 = BoneTable[b.x + 0] * w.x + BoneTable[b.y + 0] * w.y + BoneTable[b.z + 0] * w.z + BoneTable[b.w + 0] * w.w;
	vec4 m1 = BoneTable[b.x + 1] * w.x + BoneTable[b.y + 1] * w.y + BoneTable[b.z + 1] * w.z + BoneTable[b.w + 1] * w.w;
	vec4 m2 = BoneTable[b.x + 2] * w.x + BoneTable[b.y + 2] * w.y + BoneTable[b.z + 2] * w.z + BoneTable[b.w + 2] * w.w;
	vec4 p = vec4 (Pose1Vert.xyz, 1.0);
	pos = vec3 (dot (p, m0), dot (p, m1), dot (p, m2));
	normal = normalize (vec3 (dot (Pose1Normal, m0.xyz), dot (Pose1Normal, m1.xyz), dot (Pose1Normal, m2.xyz)));
	dot1 = r_avertexnormal_dot (normal);
#else
	pos = mix (Pose1Vert.xyz, Pose2Vert.xyz, Blend);
	normal = normalize (mix (Pose1Normal, Pose2Normal, Blend));
	dot1 = mix (r_avertexnormal_dot (Pose1Normal), r_avertexnormal_dot (Pose2Normal), Blend);
#endif
	if (isOutlinePass == 1 && outlineWidth > 0.0)
		pos += normal * outlineWidth;
	if (shellMode == 2)
	{
		float wave = sin (shellTime * shellWaveParams.y + dot (pos, vec3 (0.1)));
		pos += normal * outlineWidth;
		pos += normal * wave * shellWaveParams.x;
	}

	gl_Position = mvp * vec4 (pos, 1.0);
	FogFragCoord = gl_Position.w;
	v_color = LightColor * vec4 (vec3 (dot1), 1.0);
#ifdef SKELETAL
	v_color *= VertColours;
#endif
	v_color = clamp (v_color, 0.0, 1.0);	// GL clamps gl_FrontColor
}
