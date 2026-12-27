layout (binding = 0) uniform sampler2D GammaTexture;
layout (location = 0) in vec2 v_tc;
layout (location = 0) out vec4 o_color;

void main ()
{
	vec3 c = texture (GammaTexture, v_tc).rgb * ContrastValue;
	o_color = vec4 (pow (c, vec3 (GammaValue)), 1.0);
}
