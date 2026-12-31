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
enum class V2AuditProfile { HumanoidRouted, AuthoredPrecisionSceneClip };
V2AuditProfile V2Schema(const json& j)
{
    // Distinct capability profile; neither legacy v1 nor existing dry-routed
    // actor layout can implicitly select the authored precision sampler.
    if(j.at("profile")=="humanoid-routed"){V2HumanoidSchema(j);return V2AuditProfile::HumanoidRouted;}
    V2Need(j.at("profile")=="authored-precision-scene-clip","Unsupported Project v2 profile");
    V2Keys(j,{"version","profile","recipe","brick_lockfile","asset_manifest","character","dependency_sha256"});
    V2Need(j.at("version").is_number_integer()&&j.at("version")==2,"Unsupported Project v2 profile");
    for(auto k:{"recipe","brick_lockfile","asset_manifest"})
        V2Need(j.at(k).is_string()&&V2Portable(j.at(k).get<std::string>()),"V2 invalid Project reference");
    const auto& c=j.at("character");
    V2Keys(c,{"asset_manifest","asset_manifest_sha256","binding","material_profile","position_meters","presentation_pose_hz","motion"});
    V2Need(c.at("asset_manifest").is_string()&&V2Portable(c.at("asset_manifest").get<std::string>())&&
        c.at("asset_manifest_sha256").is_string()&&V2Digest(c.at("asset_manifest_sha256").get<std::string>()),"V2 invalid actor manifest reference");
    V2Need(c.at("binding")=="scene","V2 authored precision requires one scene-bound actor");
    (void)V2Vector(c.at("position_meters"));
    V2Need(c.at("presentation_pose_hz").is_number_integer()&&
        std::ranges::any_of(CharacterPoseExposure::Rates,[&](int rate){return rate>0&&c.at("presentation_pose_hz")==rate;}),"V2 unsupported pose rate");
    V2Link(c.at("material_profile"));V2Link(c.at("motion"));
    return V2AuditProfile::AuthoredPrecisionSceneClip;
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
json V2PrecisionReceipt(const NativeProject& p,const json& doc,std::string_view reviewed_sha)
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
    std::set<std::pair<std::uint32_t,std::uint32_t>> streams;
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
    const auto finite=[](const auto& a){return std::ranges::all_of(a,[](float x){return std::isfinite(x);});};
    json frames=json::array();
    for(float phase:{0.F,.25F,.5F,.75F,1.F}){
        const float t=phase*p.character_motion->duration_seconds;
        V2Need(sampler.SampleLoop(t),"V2 authored precision sample refused");
        const auto world=sampler.WorldPose();
        V2Need(world.size()==c.node_names.size(),"V2 precision actual pose node mismatch");
        json pose=json::array(),skinned=json::array();
        for(const auto& m:world){V2Need(finite(m),"V2 precision nonfinite pose");pose.push_back(m);}
        for(const auto& [stream,skin]:streams){
            json positions=json::array();
            for(const auto& v:c.vertex_streams[stream]){
                const auto x=SkinPosition(v,c.skins[skin],world);
                V2Need(x.has_value()&&finite(*x),"V2 precision actual skin sample refused");
                positions.push_back(*x);
            }
            skinned.push_back({{"stream",stream},{"skin",skin},{"positions",positions}});
        }
        frames.push_back({{"seconds",t},{"pose",pose},{"skin",skinned}});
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
