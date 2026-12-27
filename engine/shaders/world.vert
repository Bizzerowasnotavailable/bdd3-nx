layout (location = 0) in vec3 Vert;
layout (location = 1) in vec2 TexCoords;
layout (location = 2) in vec2 LMCoords;
layout (location = 0) out vec2 tc_tex;
layout (location = 1) out vec2 tc_lm;
layout (location = 2) out float FogFragCoord;

void main ()
{
	tc_tex = TexCoords;
	tc_lm = LMCoords;
	gl_Position = mvp * vec4 (Vert, 1.0);
	FogFragCoord = gl_Position.w;
}
