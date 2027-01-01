// Included only in the actual decoder translation unit, on explicit audit builds.
namespace {
void V2Need(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
std::string V2Hash(std::string_view b){return picosha2::hash256_hex_string(b.begin(),b.end());}
bool V2Digest(std::string_view s){return s.size()==64&&std::ranges::all_of(s,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
std::string V2Text(const path& p){const auto u=p.generic_u8string();return {u.begin(),u.end()};}
bool V2Portable(std::string_view s)
{
    if(s.empty()||s.size()>1024||s.front()=='/'||s.back()=='/'||s.find("//")!=s.npos)return false;
    if(std::ranges::any_of(s,[](unsigned char c){return c<32||c==127||std::string_view("\\:\"<>|?*").find(c)!=std::string_view::npos;}))return false;
    auto p=std::filesystem::u8path(s);
    return !p.has_root_path()&&std::ranges::none_of(p,[](const path& k){return k.empty()||k=="."||k=="..";});
}
json V2Strict(std::string_view raw)
{
    std::vector<std::set<std::string>> keys;
    return json::parse(raw.begin(),raw.end(),[&](int depth,json::parse_event_t event,json& value){
        V2Need(depth>=0&&depth<=64,"V2 JSON nesting budget exceeded");
        if(event==json::parse_event_t::object_start)keys.emplace_back();
        if(event==json::parse_event_t::key)
            V2Need(!keys.empty()&&keys.back().insert(value.get<std::string>()).second,"V2 duplicate JSON member");
        if(event==json::parse_event_t::object_end)keys.pop_back();
        return true;
    });
}
void V2Keys(const json& j,std::initializer_list<std::string_view> required,
    std::initializer_list<std::string_view> optional={})
{
    V2Need(j.is_object(),"V2 expected object");
    for(auto k:required)V2Need(j.contains(std::string(k)),"V2 missing required member: "+std::string(k));
    for(auto it=j.begin();it!=j.end();++it)
        V2Need(std::ranges::find(required,it.key())!=required.end()||std::ranges::find(optional,it.key())!=optional.end(),
            "V2 unsupported member: "+it.key());
}
void V2Link(const json& j)
{
    V2Keys(j,{"path","sha256"});
    V2Need(j.at("path").is_string()&&V2Portable(j.at("path").get<std::string>())&&
        j.at("sha256").is_string()&&V2Digest(j.at("sha256").get<std::string>()),"V2 invalid signed file reference");
}
std::array<float,3> V2Vector(const json& j)
{
    V2Need(j.is_array()&&j.size()==3&&std::ranges::all_of(j,[](const json& n){return n.is_number();}),"V2 invalid coordinate");
    const auto a=j.get<std::array<float,3>>();
    V2Need(std::ranges::all_of(a,[](float x){return std::isfinite(x)&&std::abs(x)<=100000.F;}),"V2 invalid coordinate");
    return a;
}
void V2Actor(const json& j,bool primary)
{
    V2Keys(j,{"asset_manifest","asset_manifest_sha256","binding","material_profile","position_meters",
             "presentation_pose_hz","locomotion"},{"identity_profile","route_goal_meters"});
    V2Need(j.at("asset_manifest").is_string()&&V2Portable(j.at("asset_manifest").get<std::string>())&&
        j.at("asset_manifest_sha256").is_string()&&V2Digest(j.at("asset_manifest_sha256").get<std::string>()),
        "V2 invalid actor manifest reference");
    V2Need(j.at("binding")== (primary?"player":"scene")&&j.contains("route_goal_meters")==!primary,"V2 actor route/player role mismatch");
    const auto p=V2Vector(j.at("position_meters"));
    if(!primary)V2Need(p!=V2Vector(j.at("route_goal_meters")),"V2 routed start equals goal");
    V2Need(j.at("presentation_pose_hz").is_number_integer()&&
        std::ranges::any_of(CharacterPoseExposure::Rates,[&](int rate){return rate>0&&j.at("presentation_pose_hz")==rate;}),"V2 unsupported pose rate");
    V2Link(j.at("material_profile"));
    if(j.contains("identity_profile"))V2Link(j.at("identity_profile"));
    const auto& l=j.at("locomotion");
    V2Keys(l,{"idle","move","air","move_speed_mps","blend_seconds","walk_cycle_meters","walk_support"});
    for(auto k:{"idle","move","air"})V2Link(l.at(k));
    for(auto k:{"move_speed_mps","blend_seconds","walk_cycle_meters"})
        V2Need(l.at(k).is_number()&&std::isfinite(l.at(k).get<double>()),"V2 invalid locomotion scalar");
    // Strict initial profile: existing humanoid three-joint support chains,
    // no advanced pivot/refinement/secondary physics accepted by this audit.
    const auto& support=l.at("walk_support");V2Keys(support,{"left","right"});
    for(const auto& side:{"left","right"}){
        const auto& s=support.at(side);
        V2Keys(s,{"nodes","phase","max_correction_m"},{"max_planted_slip_mps","max_support_edge_slip_mps"});
        V2Need(s.at("nodes").is_array()&&s.at("nodes").size()==3&&std::ranges::all_of(s.at("nodes"),[](const json& x){return x.is_string();}),"V2 requires explicit three-node humanoid chain");
        (void)V2Vector(s.at("phase"));
        for(auto k:{"max_correction_m","max_planted_slip_mps","max_support_edge_slip_mps"})
            if(s.contains(k))V2Need(s.at(k).is_number()&&std::isfinite(s.at(k).get<double>()),"V2 invalid support scalar");
    }
}
void V2HumanoidSchema(const json& j)
{
    V2Keys(j,{"version","profile","recipe","brick_lockfile","asset_manifest","character","additional_actors","dependency_sha256"},
        {"anime_ramp_profile"});
    V2Need(j.at("version").is_number_integer()&&j.at("version")==2&&j.at("profile")=="humanoid-routed","Unsupported Project v2 profile");
    for(auto k:{"recipe","brick_lockfile","asset_manifest","anime_ramp_profile"})
        if(j.contains(k))V2Need(j.at(k).is_string()&&V2Portable(j.at(k).get<std::string>()),"V2 invalid Project reference");
    V2Actor(j.at("character"),true);
    const auto& a=j.at("additional_actors");
    V2Need(a.is_array()&&a.size()==2,"V2 requires exactly two routed peers");
    std::set<std::string> ids{"primary"};
    std::set<std::array<float,3>> starts{V2Vector(j.at("character").at("position_meters"))},goals;
    for(const auto& e:a){
        V2Keys(e,{"id","character","yaw_degrees","support_sole_material"});
        const auto id=e.at("id").get<std::string>();
        V2Need(!id.empty()&&id.size()<=64&&std::ranges::all_of(id,[](unsigned char c){
            return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';})&&ids.insert(id).second,"V2 invalid or duplicate actor ID");
        V2Need(e.at("yaw_degrees").is_number()&&std::abs(e.at("yaw_degrees").get<double>())<=180.,"V2 invalid peer yaw");
        const auto sole=e.at("support_sole_material").get<std::string>();
        V2Need(!sole.empty()&&sole.size()<=256,"V2 requires explicit signed sole material");
        const auto& c=e.at("character");V2Actor(c,false);
        V2Need(starts.insert(V2Vector(c.at("position_meters"))).second&&goals.insert(V2Vector(c.at("route_goal_meters"))).second,
            "V2 routed starts/goals must be distinct");
    }
}
void V2PhysicalActor(const json& j,bool primary)
{
    V2Keys(j,{"asset_manifest","asset_manifest_sha256","placement","material_profile","presentation_pose_hz","locomotion"},
        {"facial_presentation","original_iris_palette"});
    V2Need(j.at("asset_manifest").is_string()&&V2Portable(j.at("asset_manifest").get<std::string>())&&
        j.at("asset_manifest_sha256").is_string()&&V2Digest(j.at("asset_manifest_sha256").get<std::string>()),"V2 physical invalid actor manifest reference");
    V2Link(j.at("material_profile"));
    V2Need(j.at("presentation_pose_hz").is_number_integer()&&j.at("presentation_pose_hz")==12,
        "V2 physical first profile requires reviewed 12Hz exposure");
    const auto& p=j.at("placement");
    if(primary){
        V2Keys(p,{"kind","world_spawn_meters","model_offset_meters","heading"});
        V2Need(p.at("kind")=="player"&&p.at("heading")=="recipe-spawn-facing","V2 physical player placement policy mismatch");
        (void)V2Vector(p.at("world_spawn_meters"));const auto offset=V2Vector(p.at("model_offset_meters"));
        V2Need(std::ranges::all_of(offset,[](float v){return std::abs(v)<=.25F;}),"V2 physical model-local offset outside reviewed bound");
    }else{
        V2Keys(p,{"kind","start_meters","goal_meters","heading"});
        V2Need(p.at("kind")=="routed"&&p.at("heading")=="route-derived","V2 physical peer placement policy mismatch");
        const auto a=V2Vector(p.at("start_meters")),b=V2Vector(p.at("goal_meters"));
        V2Need(std::hypot(a[0]-b[0],a[2]-b[2])>.23F,"V2 physical route horizontal endpoints too close");
    }
    const auto& l=j.at("locomotion");
    V2Keys(l,{"idle","move","air","move_speed_mps","blend_seconds","walk_cycle_meters","walk_support"},
        {"move_visual_root_y_curve","player_speed_mps"});
    V2Need(primary||!l.contains("player_speed_mps"),"V2 physical routed peer cannot own player speed");
    for(auto k:{"idle","move","air"})V2Link(l.at(k));
    for(auto k:{"move_speed_mps","blend_seconds","walk_cycle_meters","player_speed_mps"})
        if(l.contains(k))V2Need(l.at(k).is_number()&&std::isfinite(l.at(k).get<double>()),"V2 physical invalid locomotion scalar");
    const auto& support=l.at("walk_support");V2Keys(support,{"left","right"});
    for(auto side:{"left","right"}){
        const auto& chain=support.at(side);
        V2Keys(chain,{"nodes","phase","max_correction_m","contact_offset_m"},
            {"max_planted_slip_mps","max_support_edge_slip_mps","max_knee_swivel_degrees"});
        V2Need(chain.at("nodes").is_array()&&chain.at("nodes").size()==3&&
            std::ranges::all_of(chain.at("nodes"),[](const json& x){return x.is_string();}),"V2 physical requires explicit humanoid chains");
        (void)V2Vector(chain.at("phase"));(void)V2Vector(chain.at("contact_offset_m"));
        for(auto k:{"max_correction_m","max_planted_slip_mps","max_support_edge_slip_mps","max_knee_swivel_degrees"})
            if(chain.contains(k))V2Need(chain.at(k).is_number()&&std::isfinite(chain.at(k).get<double>()),"V2 physical invalid support scalar");
    }
    if(j.contains("facial_presentation")){
        const auto& face=j.at("facial_presentation");V2Keys(face,{},{"blink","expression"});
        if(face.contains("blink"))V2Keys(face.at("blink"),{"id","period_seconds","duration_seconds"});
        if(face.contains("expression"))V2Keys(face.at("expression"),{"id","weight"});
    }
    if(j.contains("original_iris_palette"))V2Keys(j.at("original_iris_palette"),{"hue","weight"});
}
void V2PhysicalSchema(const json& j,bool bounded=false)
{
    V2Keys(j,{"version","profile","recipe","brick_lockfile","asset_manifest","fidelity","character","additional_actors","dependency_sha256"});
    V2Need(j.at("version").is_number_integer()&&j.at("version")==2,"Unsupported Project v2 profile");
    for(auto k:{"recipe","brick_lockfile","asset_manifest"})
        V2Need(j.at(k).is_string()&&V2Portable(j.at(k).get<std::string>()),"V2 physical invalid Project reference");
    const auto& f=j.at("fidelity");V2Keys(f,{"default","presets"});
    V2Need(f.at("default").is_string()&&f.at("presets").is_array()&&!f.at("presets").empty(),"V2 physical requires explicit signed Fidelity");
    for(const auto& ref:f.at("presets"))V2Link(ref);
    V2PhysicalActor(j.at("character"),true);
    const auto& a=j.at("additional_actors");
    V2Need(a.is_array()&&(bounded?a.size()<=3:a.size()==2),bounded?"V2 bounded physical CPU requires zero to three routed peers":"V2 physical requires exactly two routed peers");
    std::set<std::string> ids{"primary"};
    std::set<std::array<float,3>> starts{V2Vector(j.at("character").at("placement").at("world_spawn_meters"))},goals;
    for(const auto& e:a){
        V2Keys(e,{"id","character","support_sole_material"});
        const auto id=e.at("id").get<std::string>();
        V2Need(!id.empty()&&id.size()<=64&&std::ranges::all_of(id,[](unsigned char c){
            return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_';})&&ids.insert(id).second,"V2 physical invalid or duplicate actor ID");
        const auto sole=e.at("support_sole_material").get<std::string>();
        V2Need(!sole.empty()&&sole.size()<=256,"V2 physical requires explicit signed sole material");
        const auto& c=e.at("character");V2PhysicalActor(c,false);
        const auto& p=c.at("placement");
        V2Need(starts.insert(V2Vector(p.at("start_meters"))).second&&goals.insert(V2Vector(p.at("goal_meters"))).second,
            "V2 physical routed starts/goals must be distinct");
    }
}
json V2PhysicalLegacyPlacement(const json& signed_actor,bool primary)
{
    // Private decoder adapter, never rewrite the reviewed descriptor.
    auto actor=signed_actor;
    const auto& p=signed_actor.at("placement");
    actor.erase("placement");actor["binding"]=primary?"player":"scene";
    actor["position_meters"]=p.at(primary?"model_offset_meters":"start_meters");
    if(!primary)actor["route_goal_meters"]=p.at("goal_meters");
    return actor;
}
void V2PhysicalRecipe(const json& recipe,const json& project)
{
    V2Keys(recipe,{"version","id","steps","player_spawn_meters","static_instances"},
        {"name","player_spawn_facing_degrees","scene_key_light_overrides","follow_camera"});
    V2Need(V2Vector(recipe.at("player_spawn_meters"))==V2Vector(project.at("character").at("placement").at("world_spawn_meters")),
        "V2 physical separate world spawn mismatch");
    V2Need(recipe.at("steps").is_array()&&recipe.at("static_instances").is_array(),"V2 physical invalid Recipe collections");
    for(const auto& step:recipe.at("steps")){
        V2Keys(step,{"brick","position_meters","params"},{"instance_id"});
        V2Need(step.at("brick")=="door","V2 physical first closure supports basic Door only");
        (void)V2Vector(step.at("position_meters"));V2Keys(step.at("params"),{},{"locked"});
    }
    for(const auto& e:recipe.at("static_instances")){
        V2Keys(e,{"id","asset_manifest","runtime_sha256","position_meters","collision_mode"},
            {"yaw_degrees","uniform_scale","base_color_linear","presentation_background","collision_partition","casts_scene_shadow","collision_box"});
        V2Need(e.at("asset_manifest").is_string()&&V2Portable(e.at("asset_manifest").get<std::string>())&&
            e.at("runtime_sha256").is_string()&&V2Digest(e.at("runtime_sha256").get<std::string>()),"V2 physical invalid static signed reference");
        (void)V2Vector(e.at("position_meters"));
        if(e.contains("collision_box"))V2Keys(e.at("collision_box"),{"center_meters","half_extents_meters"});
    }
    if(recipe.contains("follow_camera")){
        const auto& camera=recipe.at("follow_camera");
        V2Keys(camera,{"yaw_degrees","pitch_degrees","boom_meters","face_focus_height_meters"},{"body_framing","avoid_peer_obstruction"});
        if(camera.contains("body_framing"))V2Keys(camera.at("body_framing"),{"focus_height_meters","lead_meters"});
    }
}
void V2PhysicalFidelity(const json& j)
{
    V2Keys(j,{"version","id","label","ramp","ramp_sha256","features","key_light"},
        {"actor_outline","scene_shadows","actor_moods","scene_moods","runtime_supersample","viewport_samples","actor_key_light",
         "actor_key_space","actor_shadow_tint_linear","actor_exposure_linear","face_key"});
    V2Keys(j.at("features"),{"outline","eye","hair","face"});
    if(j.contains("actor_outline"))V2Keys(j.at("actor_outline"),{"shadow_pixels","lit_pixels","linear_ink"});
}
json V2PhysicalReceipt(const NativeProject& p,const json& doc,std::string_view reviewed_sha)
{
    const bool bounded=doc.at("profile")=="humanoid-routed-physical-cpu-bounded";
    V2Need(p.character&&p.character_binds_player&&p.player_spawn&&p.SelectedFidelity()&&
        (bounded?(p.additional_actors.size()<=3&&p.bricks.empty()):p.additional_actors.size()==2)&&
        p.additional_actors.size()==doc.at("additional_actors").size(),
        "V2 physical decoded owner/Fidelity inventory mismatch");
    json rows=json::object(),fidelity=json::array(),statics=json::array(),bricks=json::array();
    const auto record=[&](const std::string& id,const NativeActorBinding& b,const json& j,bool primary,std::string_view sole){
        V2Need(b.character&&b.character_locomotion&&b.character_walk_support&&b.character_locomotion->walk_cycle_meters&&
            b.character_pose_hz==12&&!b.character_pose_hz_by_state&&!b.character_motion&&b.character_spring_roots.empty()&&
            !b.character_clip_smear&&!b.character_clip_hitstop&&!b.character_practice_hitstop&&!b.character_sprint&&
            !b.character_sprint_smear&&!b.character_sprint_ribbon&&!b.character_locomotion->sprint_clip&&!b.character_locomotion->turn_steps&&
            b.character_locomotion->reviewed_move_visual_root_x_curve.empty()&&!b.character_visual_swing_arc&&
            !b.character_turn_drive&&!b.character_turn_rate_degrees_per_second&&b.character_art_pose_scale.empty()&&
            !b.character_move_exposure_refinement.Enabled()&&!b.character_stop_swing_clearance_m&&!b.character_stop_transition_refinement&&
            !b.character_move_swing_refinement&&(!b.character_facial_presentation||!b.character_facial_presentation->UsesMotionExpressions())&&
            (primary?(b.character_binds_player&&!b.character_route_goal):(!b.character_binds_player&&b.character_route_goal&&!sole.empty())),
            "V2 physical unsupported decoded motion/owner profile");
        V2Need(std::ranges::none_of(*b.character_walk_support,[](const auto& chain){return chain.contact_pivot||chain.reproject_springs_on_publication;}),
            "V2 physical unsupported support pivot/reprojection");
        const auto& c=*b.character;
        V2Need(SupportsOwnedPhysicalGarmentAsset(c),"V2 physical requires exactly one supported signed Jolt garment stream");
        const auto& g=c.garment_contacts.front();
        V2Need(!g.jolt_authored_cage&&g.jolt_cloth&&!g.jolt_follow_presented_pose&&!g.under_layer,
            "V2 physical unsupported authored cage/layer/presented garment");
        V2Need(V2Digest(b.character_runtime_sha256)&&b.character_material_sha256==j.at("material_profile").at("sha256").get_ref<const std::string&>()&&
            b.character_identity_sha256.empty(),"V2 physical decoded binding digest mismatch");
        const auto& image=c.images.at(g.mask_image).encoded;
        json motion=json::object(),chains=json::array();
        for(auto k:{"idle","move","air"})motion[k]=j.at("locomotion").at(k).at("sha256");
        for(const auto& chain:*b.character_walk_support)chains.push_back({c.node_names.at(chain.nodes[0]),c.node_names.at(chain.nodes[1]),c.node_names.at(chain.nodes[2])});
        json rows_g{{"material",c.materials.at(g.material_slot).name},{"body",c.materials.at(g.body_slot).name},
            {"stream",g.stream},{"vertex_count",c.vertex_streams.at(g.stream).size()},
            {"body_indices_sha256",V2Hash(json(g.body_indices).dump())},{"garment_indices_sha256",V2Hash(json(g.garment_indices).dump())},
            {"mask_sha256",picosha2::hash256_hex_string(image.begin(),image.end())},{"mask_cutoff",g.mask_cutoff},
            {"pelvis",c.node_names.at(g.pelvis)},{"thighs",json::array({json::array({c.node_names.at(g.thighs[0][0]),c.node_names.at(g.thighs[0][1])}),json::array({c.node_names.at(g.thighs[1][0]),c.node_names.at(g.thighs[1][1])})})},
            {"waist_height",g.settings.waist_height},{"waist_taper",g.settings.waist_taper},{"step_metres",g.settings.step_metres},
            {"max_displacement",g.settings.max_displacement},{"iterations",g.settings.max_iterations},
            {"hem_max_drop_metres",g.hem_max_drop_metres},{"jolt_vertex_radius_metres",g.jolt_vertex_radius_metres},
            {"jolt_max_skin_distance_metres",g.jolt_max_skin_distance_metres},
            {"fabric",{{"stretch_compliance",g.jolt_fabric_material.stretch_compliance},{"shear_compliance",g.jolt_fabric_material.shear_compliance},
                {"bend_compliance",g.jolt_fabric_material.bend_compliance},{"friction",g.jolt_fabric_material.friction},{"damping",g.jolt_fabric_material.damping}}},
            {"jolt_cloth",true},{"authored_cage",false},{"under_layer",false},{"follow_presented_pose",false}};
        json waist=json::array();for(auto n:g.jolt_waist_follow_nodes)waist.push_back(c.node_names.at(n));rows_g["waist_follow_nodes"]=waist;
        const auto& place=j.at("placement");
        const auto decoded_expected=V2Vector(place.at(primary?"model_offset_meters":"start_meters"));
        V2Need(b.character_position==decoded_expected,"V2 physical decoded placement offset mismatch");
        float yaw=CharacterSpawnFacingYaw(c.faces_negative_z,p.player_spawn_facing_degrees);
        if(!primary){
            const auto goal=V2Vector(place.at("goal_meters"));
            V2Need(*b.character_route_goal==goal,"V2 physical decoded route goal mismatch");
            yaw=CharacterFacingYaw(c.faces_negative_z,goal[0]-b.character_position[0],goal[2]-b.character_position[2]);
        }
        V2Need(std::isfinite(yaw),"V2 physical invalid derived initial heading");
        rows[id]={{"manifest_sha256",j.at("asset_manifest_sha256")},{"glb_sha256",b.character_runtime_sha256},
            {"material_sha256",b.character_material_sha256},{"identity_sha256",nullptr},{"motion_sha256_by_role",motion},
            {"placement",place},{"decoded_character_position",b.character_position},{"initial_heading_radians",yaw},
            {"support_chains",chains},{"support_sole_material",primary?json(nullptr):json(std::string(sole))},{"garment",rows_g}};
    };
    record("primary",p,doc.at("character"),true,{});
    // Actual Recast bake and route query on signed full scene collision data,
    // never a Jolt capsule or gameplay tick.
    NavigationMesh nav;
    V2Need(nav.Bake(p.geometry.CollisionPositions(),p.geometry.CollisionTriangles()),"V2 physical signed scene Recast bake refused");
    V2Need(*p.player_spawn==V2Vector(doc.at("character").at("placement").at("world_spawn_meters")),"V2 physical decoded world spawn mismatch");
    const auto spawn_height=nav.WalkableHeightAtXZ(*p.player_spawn,.3F);
    V2Need(spawn_height.has_value(),"V2 physical player spawn has no audited walkable height");
    for(std::size_t i=0;i<p.additional_actors.size();++i){
        const auto& a=p.additional_actors[i];const auto& e=doc.at("additional_actors").at(i);
        V2Need(a.id==e.at("id").get<std::string>(),"V2 physical decoded stable actor identity mismatch");
        record(a.id,a.binding,e.at("character"),false,a.support_sole_material);
        const auto start=a.binding.character_position,goal=*a.binding.character_route_goal;
        const auto path=nav.FindAuthoredRoute(start,goal);
        const auto sh=nav.WalkableHeightAtXZ(start,.3F),gh=nav.WalkableHeightAtXZ(goal,.3F);
        V2Need(!path.empty()&&sh.has_value()&&gh.has_value(),"V2 physical signed scene Recast route refused");
        rows[a.id]["recast_route"]={{"points",path.size()},{"start_height",*sh},{"goal_height",*gh}};
    }
    rows["primary"]["world_spawn_walkable_height"]=*spawn_height;
    for(const auto& x:p.static_instances)statics.push_back({{"id",x.id},{"manifest",x.manifest},{"runtime_sha256",x.runtime_sha256},{"position",x.position},
        {"yaw_degrees",x.yaw_degrees},{"uniform_scale",x.uniform_scale},{"base_color_linear",x.base_color_linear?json(*x.base_color_linear):json(nullptr)},
        {"mesh_collision",x.mesh_collision},{"collision_partition",x.collision_partition},{"presentation_background",x.presentation_background},
        {"casts_scene_shadow",x.casts_scene_shadow},{"collision_box",x.collision_box?
            json{{"center",x.collision_box->center},{"half_extents",x.collision_box->half_extents}}:json(nullptr)}});
    for(const auto& x:p.bricks)bricks.push_back({{"id",x.id},{"instance_id",x.door_instance_id},{"position",x.position},
        {"locked",x.locked?json(*x.locked):json(nullptr)}});
    for(const auto& f:p.fidelity_profiles){
        const auto shadow=f.EffectiveSceneShadows();
        fidelity.push_back({{"id",f.id},{"preset_sha256",f.signed_preset_sha256},{"ramp_sha256",f.signed_ramp_sha256},
            {"runtime_supersample",f.runtime_supersample},{"viewport_samples",f.viewport_samples},
            {"actor_cast",shadow&&shadow->actor_cast},{"outline",f.outlines},{"eye",f.eye},{"hair",f.hair},{"face",f.face}});
    }
    const auto& active=*p.SelectedFidelity();const auto shadow=active.EffectiveSceneShadows();
    json blockers=json::array();
    if(active.runtime_supersample)blockers.push_back("selected Fidelity runtime_supersample not admitted by current owned physical viewport");
    if(active.viewport_samples!=1)blockers.push_back("selected Fidelity viewport_samples not admitted by current owned physical viewport");
    if(shadow&&shadow->actor_cast)blockers.push_back("selected Fidelity actor_cast not admitted by current owned physical viewport");
    if(bounded)blockers.push_back("bounded physical CPU-only owner has no reviewed renderer admission");
    const bool unsupported=!blockers.empty();
    blockers.push_back("whole signed scene/Fidelity physical rendering not executed in this audit");
    return {{"kind","fate.project.v2.read_only_audit"},{"profile",bounded?"humanoid-routed-physical-cpu-bounded":"humanoid-routed-physical"},{"project_sha256",std::string(reviewed_sha)},
        {"actors",rows},{"scene_sha256",p.scene_runtime_sha256},{"recipe_sha256",p.recipe_sha256},
        {"geometry_counts",{{"render_vertices",p.geometry.positions.size()/3},{"render_triangles",p.geometry.triangles.size()/3},
            {"collision_vertices",p.geometry.CollisionPositions().size()/3},{"collision_triangles",p.geometry.CollisionTriangles().size()/3},
            {"collision_partition_boundaries",p.geometry.CollisionPartitions().size()},{"visual_background",p.geometry.background.has_value()}}},
        {"static_instances",statics},{"bricks",bricks},{"fidelity",fidelity},{"selected_fidelity",active.id},
        {"closure_verified",true},{"decoded_profile_valid",true},{"recast_route_checked",true},
        {"jolt_executed",false},{"render_executed",false},{"production_admitted",false},
        {"render_capability_status",unsupported?"blocked_unsupported":"not_executed"},{"render_blockers",blockers}};
}
enum class V2AuditProfile { HumanoidRouted, AuthoredPrecisionSceneClip, HumanoidRoutedPhysical, HumanoidRoutedPhysicalCpuBounded, GenericRigCreatorPreview };
V2AuditProfile V2Schema(const json& j)
{
    // Distinct capability profile; neither legacy v1 nor existing dry-routed
    // actor layout can implicitly select the authored precision sampler.
    if(j.at("profile")=="humanoid-routed"){V2HumanoidSchema(j);return V2AuditProfile::HumanoidRouted;}
    if(j.at("profile")=="humanoid-routed-physical"){V2PhysicalSchema(j);return V2AuditProfile::HumanoidRoutedPhysical;}
    if(j.at("profile")=="humanoid-routed-physical-cpu-bounded"){V2PhysicalSchema(j,true);return V2AuditProfile::HumanoidRoutedPhysicalCpuBounded;}
    const bool generic=j.at("profile")=="generic-rig-creator-preview";
    V2Need(generic||j.at("profile")=="authored-precision-scene-clip","Unsupported Project v2 profile");
    V2Keys(j,{"version","profile","recipe","brick_lockfile","asset_manifest","character","dependency_sha256"});
    V2Need(j.at("version").is_number_integer()&&j.at("version")==2,"Unsupported Project v2 profile");
    for(auto k:{"recipe","brick_lockfile","asset_manifest"})
        V2Need(j.at(k).is_string()&&V2Portable(j.at(k).get<std::string>()),"V2 invalid Project reference");
    const auto& c=j.at("character");
    if(generic){
        V2Keys(c,{"asset_manifest","asset_manifest_sha256","binding","material_profile","position_meters","presentation_pose_hz","motion","rig_semantics"});
        V2Link(c.at("rig_semantics"));
    }else V2Keys(c,{"asset_manifest","asset_manifest_sha256","binding","material_profile","position_meters","presentation_pose_hz","motion"});
    V2Need(c.at("asset_manifest").is_string()&&V2Portable(c.at("asset_manifest").get<std::string>())&&
        c.at("asset_manifest_sha256").is_string()&&V2Digest(c.at("asset_manifest_sha256").get<std::string>()),"V2 invalid actor manifest reference");
    V2Need(c.at("binding")=="scene","V2 authored precision requires one scene-bound actor");
    (void)V2Vector(c.at("position_meters"));
    V2Need(c.at("presentation_pose_hz").is_number_integer()&&
        std::ranges::any_of(CharacterPoseExposure::Rates,[&](int rate){return rate>0&&c.at("presentation_pose_hz")==rate;}),"V2 unsupported pose rate");
    V2Link(c.at("material_profile"));V2Link(c.at("motion"));
    return generic?V2AuditProfile::GenericRigCreatorPreview:V2AuditProfile::AuthoredPrecisionSceneClip;
}
void V2PrecisionClip(const json& j)
{
    V2Keys(j,{"version","duration_seconds","tracks"});
    V2Need(j.at("version").is_number_integer()&&j.at("version")==1&&j.at("duration_seconds").is_number()&&
        j.at("tracks").is_array(),"V2 precision clip requires exact v1 source shape");
    for(const auto& track:j.at("tracks"))V2Keys(track,{"node","rotation_xyzw"});
}
void V2PrecisionMaterial(const json& j)
{
    // First small source-only profile covers generic opaque skinning
    // without active material-specific rendering/secondary features.
    V2Keys(j,{"version","materials"});
    V2Need(j.at("version").is_number_integer()&&j.at("version")==1&&j.at("materials").is_object(),
        "V2 precision requires exact generic material source");
    for(const auto& slot:j.at("materials")){
        V2Keys(slot,{"semantic"});
        V2Need(slot.at("semantic")=="Generic","V2 precision requires generic material slots");
    }
}
using V2PrecisionStreams=std::set<std::pair<std::uint32_t,std::uint32_t>>;
NativeReviewedGenericFrame V2CapturePrecisionFrame(const SkinnedCharacter& c,
    std::span<const CharacterMatrix> world,const V2PrecisionStreams& streams,float seconds)
{
    V2Need(world.size()==c.node_names.size(),"V2 precision actual pose node mismatch");
    const auto finite=[](const auto& a){return std::ranges::all_of(a,[](float x){return std::isfinite(x);});};
    NativeReviewedGenericFrame out;out.seconds=seconds;
    for(const auto& m:world){V2Need(finite(m),"V2 precision nonfinite pose");out.pose.push_back(m);}
    for(const auto& [stream,skin]:streams){
        NativeReviewedGenericFrame::Stream row;row.stream=stream;row.skin=skin;
        for(const auto& v:c.vertex_streams.at(stream)){
            const auto x=SkinPosition(v,c.skins.at(skin),world);
            V2Need(x.has_value()&&finite(*x),"V2 precision actual skin sample refused");
            row.positions.push_back(*x);
        }
        out.skin.push_back(std::move(row));
    }
    return out;
}
json V2PrecisionFrameJson(const NativeReviewedGenericFrame& frame)
{
    json skin=json::array();
    for(const auto& row:frame.skin)skin.push_back({{"stream",row.stream},{"skin",row.skin},{"positions",row.positions}});
    return {{"seconds",frame.seconds},{"pose",frame.pose},{"skin",std::move(skin)}};
}
json V2PrecisionReceipt(const NativeProject& p,const json& doc,std::string_view reviewed_sha,
    std::vector<NativeReviewedGenericFrame>* retained=nullptr)
{
    const auto& j=doc.at("character");
    V2Need(p.character&&p.character_motion&&!p.character_binds_player&&!p.player_spawn&&!p.character_route_goal&&
        !p.character_locomotion&&!p.character_walk_support&&p.additional_actors.empty()&&p.bricks.empty()&&
        !p.character_facial_presentation&&p.character_spring_roots.empty()&&p.character_identity_sha256.empty(),
        "V2 precision decoded unsupported actor capability");
    const auto& c=*p.character;
    V2Need(c.garment_contacts.empty()&&!c.authored_vrm0_springs&&c.expressions.empty()&&
        std::ranges::all_of(c.materials,[](const auto& m){return m.semantic=="Generic"&&!m.camera_correction&&m.alpha==CharacterMaterial::Alpha::Opaque;})&&
        std::ranges::all_of(c.primitives,[](const auto& primitive){return primitive.camera_morphs.empty();}),
        "V2 precision decoded unsupported material or secondary capability");
    V2Need(V2Digest(p.character_runtime_sha256)&&
        p.character_material_sha256==j.at("material_profile").at("sha256").get_ref<const std::string&>()&&
        p.character_motion_sha256==j.at("motion").at("sha256").get_ref<const std::string&>(),
        "V2 precision decoded binding digest mismatch");
    // Bounded, explicit audited sample receipt only; no playable Project,
    // unbounded pose stream or native renderer state escapes this function.
    V2PrecisionStreams streams;
    std::size_t points=0;
    for(const auto& primitive:c.primitives){
        const auto stream=static_cast<std::uint32_t>(primitive.vertex_stream),skin=static_cast<std::uint32_t>(primitive.skin);
        V2Need(stream<c.vertex_streams.size()&&skin<c.skins.size(),"V2 precision missing signed skin stream");
        if(streams.emplace(stream,skin).second){
            V2Need(c.vertex_streams[stream].size()<=4096-points,"V2 precision sample vertex budget exceeded");
            points+=c.vertex_streams[stream].size();
        }
    }
    V2Need(points>0&&!streams.empty(),"V2 precision missing actual skin vertices");
    NativeCharacterMotion sampler;
    V2Need(sampler.Initialize(c,*p.character_motion,NativeClipSamplingMode::AuthoredPrecision),
        "V2 authored precision rest/rig/clip initialization refused");
    json frames=json::array();
    for(float phase:{0.F,.25F,.5F,.75F,1.F}){
        const float t=phase*p.character_motion->duration_seconds;
        V2Need(sampler.SampleLoop(t),"V2 authored precision sample refused");
        auto frame=V2CapturePrecisionFrame(c,sampler.WorldPose(),streams,t);
        frames.push_back(V2PrecisionFrameJson(frame));
        if(retained)retained->push_back(std::move(frame));
    }
    json tracks=json::array();for(const auto& t:p.character_motion->tracks)tracks.push_back(c.node_names.at(t.node));
    return json{{"kind","fate.project.v2.read_only_audit"},{"profile","authored-precision-scene-clip"},
        {"sampler","authored-precision"},{"project_sha256",std::string(reviewed_sha)},
        {"manifest_sha256",j.at("asset_manifest_sha256")},{"glb_sha256",p.character_runtime_sha256},
        {"material_sha256",p.character_material_sha256},{"motion_sha256",p.character_motion_sha256},
        {"resolved_track_nodes",tracks},{"node_names",c.node_names},{"sample_vertex_count",points},
        {"scene_sha256",p.scene_runtime_sha256},{"recipe_sha256",p.recipe_sha256},
        {"pose_skin_sha256",V2Hash(frames.dump())},{"samples",std::move(frames)},{"production_admitted",false}};
}
using V2Map=std::map<std::string,std::string>;
constexpr std::size_t V2FileLimit=128U*1024U*1024U;
constexpr std::size_t V2TotalLimit=512U*1024U*1024U;
std::string V2ReadBounded(const path& file,std::size_t cap)
{
    std::ifstream in(file,std::ios::binary);V2Need(bool(in),"V2 cannot open dependency");
    std::string bytes;std::array<char,8192> block{};
    do{in.read(block.data(),block.size());const auto n=static_cast<std::size_t>(in.gcount());
        V2Need(n<=cap-bytes.size(),"V2 dependency byte budget exceeded");bytes.append(block.data(),n);}while(in);
    V2Need(in.eof()&&!in.bad()&&!bytes.empty(),"V2 dependency read failed");return bytes;
}
struct V2Closure final:NativeProjectFileAccess
{
    path root;V2Map expected,seen;
    std::size_t total{};
    V2Closure(path r,const path& project,const json& j):root(std::move(r)){
        V2Need(j.is_object()&&!j.empty()&&j.size()<=512,"V2 invalid closure inventory");
        for(auto it=j.begin();it!=j.end();++it){
            V2Need(V2Portable(it.key())&&it.value().is_string()&&V2Digest(it.value().get<std::string>())&&
                root/std::filesystem::u8path(it.key())!=project,"V2 invalid closure member");
            expected.emplace(it.key(),it.value().get<std::string>());
        }
    }
    std::string Name(const path& f) const {
        const auto full=std::filesystem::absolute(f).lexically_normal();
        const auto rel=V2Text(full.lexically_relative(root));
        V2Need(V2Portable(rel)&&std::filesystem::is_regular_file(std::filesystem::symlink_status(full))&&
            std::filesystem::canonical(full)==full,"V2 dependency not regular Project-local file");
        V2Need(expected.contains(rel),"V2 undeclared dependency: "+rel);
        return rel;
    }
    void BeforeRead(const path& f) override {
        (void)Name(f);const auto n=std::filesystem::file_size(f);
        V2Need(n>0&&n<=V2FileLimit,"V2 dependency byte budget exceeded");
    }
    void AfterRead(const path& f,std::string_view b)override{
        const auto name=Name(f);const auto sha=V2Hash(b);
        V2Need(sha==expected.at(name),"V2 dependency digest mismatch: "+name);
        if(seen.emplace(name,sha).second){
            V2Need(b.size()<=V2TotalLimit-total,"V2 closure byte budget exceeded");total+=b.size();
            // All JSON objects/arrays consumed by the decoder must reject
            // duplicate keys, including manifest, Recipe and profile bytes.
            auto text=b;if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
            const auto p=text.find_first_not_of(" \t\r\n");
            if(p!=text.npos&&(text[p]=='{'||text[p]=='['))(void)V2Strict(text);
        }
    }
    void Complete()const{V2Need(seen==expected,"V2 closure contains unconsumed dependencies");}
};
}
