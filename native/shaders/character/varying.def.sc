vec3 a_position : POSITION;
vec4 a_normal : NORMAL;
vec2 a_texcoord0 : TEXCOORD0;
float a_texcoord1 : TEXCOORD1;
float a_texcoord2 : TEXCOORD2;
vec3 v_normal : TEXCOORD0 = vec3(0.0, 1.0, 0.0);
vec2 v_uv : TEXCOORD1 = vec2(0.0, 0.0);
vec3 v_world : TEXCOORD2 = vec3(0.0, 0.0, 0.0);
float v_shadow_bias : TEXCOORD3 = 0.0;
