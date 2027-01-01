// Vertex inputs used by the Native Room shader smoke test.
vec3 a_position : POSITION;
vec4 a_normal   : NORMAL;

// Inter-stage normal passed from the vertex shader to the fragment shader.
vec3 v_normal   : TEXCOORD0;

vec2 v_smear : TEXCOORD1;

vec3 a_texcoord0 : TEXCOORD0;
vec3 v_ribbon : TEXCOORD2;

vec2 v_static_uv : TEXCOORD3;
vec4 v_scene_shadow : TEXCOORD4;
vec4 v_actor_shadow : TEXCOORD5;
vec4 v_peer_shadow : TEXCOORD6;
vec4 v_third_shadow : TEXCOORD7;
