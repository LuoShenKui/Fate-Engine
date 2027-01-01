// Dedicated compact varying contract: seven distinct TEXCOORD registers.
vec3 a_position : POSITION;
vec4 a_normal : NORMAL;
vec3 a_texcoord0 : TEXCOORD0;
vec3 v_normal : TEXCOORD0;
vec2 v_static_uv : TEXCOORD1;
vec4 v_scene_shadow : TEXCOORD2;
vec4 v_actor_shadow : TEXCOORD3;
vec4 v_peer_shadow : TEXCOORD4;
vec4 v_third_shadow : TEXCOORD5;
vec4 v_fourth_shadow : TEXCOORD6;
