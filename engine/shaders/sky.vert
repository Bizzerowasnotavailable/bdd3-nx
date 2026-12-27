layout (location = 0) in vec3 Vert;
layout (location = 0) out vec3 SkyDir;

void main ()
{
	SkyDir = Vert - EyePos;
	gl_Position = mvp * vec4 (Vert, 1.0);
}
