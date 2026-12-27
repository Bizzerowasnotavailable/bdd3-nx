// Fixed-function vertex stage.
layout (location = 0) in vec3 a_pos;
layout (location = 1) in vec4 a_color;
layout (location = 2) in vec2 a_tc0;
layout (location = 3) in vec2 a_tc1;
layout (location = 0) out vec4 v_color;
layout (location = 1) out vec2 v_tc0;
layout (location = 2) out vec2 v_tc1;
layout (location = 3) out float v_fog;

void main ()
{
	gl_Position = mvp * vec4 (a_pos, 1.0);
	v_color = clamp (ffFlags.x != 0 ? a_color : curColor, 0.0, 1.0);
	v_tc0 = a_tc0;
	v_tc1 = a_tc1;
	v_fog = gl_Position.w;
}
