layout (location = 0) in vec3 a_pos;
layout (location = 2) in vec2 a_tc0;
layout (location = 0) out vec2 v_tc;

void main ()
{
	gl_Position = vec4 (a_pos.xy, 0.0, 1.0);
	v_tc = a_tc0;
}
