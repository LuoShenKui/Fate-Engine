#include "native_character_identity.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace {
using V=std::array<float,3>;
using Stream=std::vector<SkinVertex>;
using Term=std::tuple<std::uint32_t,std::optional<std::uint32_t>,float>;
bool finitev(const V& x){return std::ranges::all_of(x,[](float v){return std::isfinite(v);});}
V sub(const V& a,const V& b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
V cross(const V& a,const V& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
float dot(const V& a,const V& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
bool nonzero(const V& v){return v!=V{};}
}

static bool ApplyAuthoredMorphs(SkinnedCharacter& asset,
    std::span<const CharacterIdentityShape> shapes,std::string& error,bool verified_eye_group=false)
{
    const auto fail=[&](const char* message){error=message;return false;};
    error.clear();
    if(shapes.empty())return true;
    if(shapes.size()>16)return fail("Identity profile exceeds 16 authored shape bindings.");
    std::set<std::pair<std::uint32_t,std::string>> seen;
    std::map<std::uint32_t,std::set<Term>> contributions;
    using DeltaPair=std::pair<std::uint32_t,std::optional<std::uint32_t>>;
    std::map<std::uint32_t,std::map<DeltaPair,std::pair<std::uint32_t,std::string>>> owners;
    std::set<std::pair<std::uint32_t,std::uint32_t>> static_targets;
    for(const auto& shape:shapes){
        if(!shape.target.starts_with("FATE_ID_")||shape.target.size()>128||
            !std::isfinite(shape.weight)||shape.weight<0.F||shape.weight>1.F||
            !seen.emplace(shape.mesh,shape.target).second)
            return fail("Identity requires unique dedicated FATE_ID_ targets and [0,1] weights.");
        bool found=false;
        for(const auto& p:asset.primitives){
            if(p.mesh!=shape.mesh)continue;
            const auto t=std::ranges::find(p.morph_targets,shape.target,&CharacterMorphTarget::name);
            if(t==p.morph_targets.end())continue;
            if(std::ranges::count(p.morph_targets,shape.target,&CharacterMorphTarget::name)!=1||
                !t->position||t->default_weight!=0.F||p.vertex_stream>=asset.vertex_streams.size())
                return fail("Invalid identity target or non-neutral authored default.");
            const auto index=static_cast<std::uint32_t>(t-p.morph_targets.begin());
            if(std::ranges::any_of(p.camera_morphs,[&](const auto& b){return b.target==index;}))
                return fail("Identity target aliases a camera corrective.");
            for(const auto& e:asset.expressions)
                if(std::ranges::any_of(e.binds,[&](const auto& b){return b.mesh==p.mesh&&b.target==index;}))
                    return fail("Identity target aliases an expression.");
            static_targets.emplace(p.mesh,index);
            const auto n=asset.vertex_streams[p.vertex_stream].size();
            auto valid=[&](std::uint32_t stream){return stream<asset.morph_delta_streams.size()&&
                asset.morph_delta_streams[stream].size()==n&&std::ranges::all_of(asset.morph_delta_streams[stream],finitev);};
            if(!valid(*t->position)||(t->normal&&!valid(*t->normal)))return fail("Invalid identity delta stream.");
            // A shared stream must never apply the same physical term twice
            // merely because a material split has duplicated the primitive.
            const auto [owner,inserted]=owners[p.vertex_stream].emplace(DeltaPair{*t->position,t->normal},
                std::pair{shape.mesh,shape.target});
            if(!inserted&&owner->second!=std::pair{shape.mesh,shape.target})
                return fail("Distinct identity controls alias the same physical delta stream.");
            contributions[p.vertex_stream].emplace(*t->position,t->normal,shape.weight);
            found=true;
        }
        if(!found)return fail("Identity shape not found on the signed mesh.");
    }
    std::map<std::uint32_t,Stream> proposed;
    std::size_t total_vertices=0;
    for(const auto& [stream,terms]:contributions){
        const auto& base=asset.vertex_streams[stream];
        if(base.size()>65536-total_vertices)return fail("Identity face vertex budget exceeded.");
        total_vertices+=base.size();
        auto& dest=proposed.emplace(stream,base).first->second;
        for(const auto& [position,normal,weight]:terms){
            if(weight==0.F)continue;
            for(std::size_t i=0;i<base.size();++i){
                const auto& d=asset.morph_delta_streams[position][i];
                for(int c=0;c<3;++c)dest[i].position[c]+=weight*d[c];
                if(normal){
                    const auto& nd=asset.morph_delta_streams[*normal][i];
                    if(nonzero(nd)&&!dest[i].normal)return fail("Identity normal delta on a vertex without normals.");
                    if(dest[i].normal)for(int c=0;c<3;++c)(*dest[i].normal)[c]+=weight*nd[c];
                }
            }
        }
        std::vector<bool> moved(base.size()), covered(base.size());
        for(std::size_t i=0;i<base.size();++i){
            moved[i]=dest[i].position!=base[i].position||dest[i].normal!=base[i].normal;
            if(!moved[i])continue;
            const auto delta=sub(dest[i].position,base[i].position);
            if(!finitev(dest[i].position)||dot(delta,delta)>.025F*.025F||
                (dest[i].normal&&(!finitev(*dest[i].normal)||dot(*dest[i].normal,*dest[i].normal)<.25F)))
                return fail("Identity exceeds bounded face displacement or invalid normals.");
        }
        for(const auto& g:asset.garment_contacts)if(g.stream==stream&&std::ranges::any_of(moved,[](bool x){return x;}))
            return fail("Identity cannot alter a signed garment/body-contact stream yet.");
        for(const auto& p:asset.primitives){
            if(p.vertex_stream!=stream)continue;
            if(p.indices.size()%3)return fail("Identity requires triangle geometry.");
            for(std::size_t j=0;j<p.indices.size();j+=3){
                const std::array ids{p.indices[j],p.indices[j+1],p.indices[j+2]};
                if(std::ranges::any_of(ids,[&](auto i){return i>=base.size();}))return fail("Invalid identity triangle index.");
                if(!std::ranges::any_of(ids,[&](auto i){return moved[i];}))continue;
                if(!p.material||*p.material>=asset.materials.size()||!asset.materials[*p.material].face_field||p.skin>=asset.skins.size())
                    return fail("Identity touches material outside authored face scope.");
                const auto head=asset.materials[*p.material].face_field->head;
                const auto& skin=asset.skins[p.skin];
                for(auto i:ids){
                    covered[i]=true;
                    // Every vertex of a changed triangle must be rigid to
                    // the same head pose, including its unchanged neighbours.
                    for(int k=0;k<4;++k)if(base[i].weights[k]>0.F&&
                        (base[i].joints[k]>=skin.size()||skin[base[i].joints[k]].node!=head))
                        return fail("Identity touches nonrigid head skinning.");
                }
                const auto before=cross(sub(base[ids[1]].position,base[ids[0]].position),sub(base[ids[2]].position,base[ids[0]].position));
                const auto after=cross(sub(dest[ids[1]].position,dest[ids[0]].position),sub(dest[ids[2]].position,dest[ids[0]].position));
                const auto a=dot(before,before),b=dot(after,after);
                if(!(a>1e-18F)||dot(before,after)<.30F*a||b>9.F*a)
                    return fail("Identity triangle orientation/area contract failed.");
                // Conservative debut: do not accept overlap with any live
                // morph delta, including a neighbouring vertex of the triangle.
                for(std::size_t t=0;t<p.morph_targets.size();++t){
                    if(static_targets.contains({p.mesh,static_cast<std::uint32_t>(t)}))continue;
                    const auto& mt=p.morph_targets[t];
                    if(verified_eye_group&&IsOriginalEyeIdentity(mt.name))continue;
                    const auto touches=[&](std::optional<std::uint32_t> ref){
                        if(!ref)return false;
                        if(*ref>=asset.morph_delta_streams.size()||asset.morph_delta_streams[*ref].size()!=base.size())return true;
                        return std::ranges::any_of(ids,[&](auto i){return nonzero(asset.morph_delta_streams[*ref][i]);});
                    };
                    if(touches(mt.position)||touches(mt.normal))return fail("Identity overlaps dynamic or another unselected morph triangle.");
                }
            }
        }
        for(std::size_t i=0;i<base.size();++i)if(moved[i]&&!covered[i])return fail("Identity moves an unreferenced vertex.");
    }
    for(auto& [stream,vertices]:proposed)asset.vertex_streams[stream]=std::move(vertices);
    return true;
}

namespace {
bool TranslationOnly(const CharacterMatrix& m)
{
    for (int i=0;i<16;++i) {
        if(!std::isfinite(m[i]))return false;
        if(i>=12&&i<=14)continue;
        if(std::abs(m[i]-((i%5==0)?1.F:0.F))>1e-5F)return false;
    }
    return true;
}
struct FaceWidthStream {
    std::vector<double> scale, shift, normal_length;
    std::uint32_t skin{};
};
bool ApplyFaceAffine(SkinnedCharacter& asset,const CharacterFaceWidthRecipe& r,float w,double eye_scale,std::string& error)
{
    auto fail=[&](const char* e){error=e;return false;};
    const auto n=asset.node_names.size();
    if(n==0||asset.node_parents.size()!=n||asset.bind_local.size()!=n||asset.bind_world.size()!=n||
        r.head>=n||r.mesh!=0)return fail("Face width v1 requires a normalized face rig.");
    const std::set<std::uint32_t> eye_nodes{r.eye_sets[0],r.eye_sets[1],r.eyes[0],r.eyes[1]};
    if(eye_nodes.size()!=4||eye_nodes.contains(r.head)||*eye_nodes.rbegin()>=n)return fail("Invalid dedicated eye pivots.");
    for(std::size_t k=0;k<2;++k){
        if(asset.node_parents[r.eye_sets[k]]!=r.head||asset.node_parents[r.eyes[k]]!=r.eye_sets[k])
            return fail("Face width requires the authored head / eye-set / eye hierarchy.");
        for(std::size_t j=0;j<n;++j)if(asset.node_parents[j]==r.eyes[k]||
            (asset.node_parents[j]==r.eye_sets[k]&&j!=r.eyes[k]))
            return fail("Face width cannot move an unreviewed eye descendant.");
    }
    for(auto i:eye_nodes)if(!TranslationOnly(asset.bind_local[i])||!TranslationOnly(asset.bind_world[i]))
        return fail("Face width requires translation-only bind eye transforms.");
    if(!TranslationOnly(asset.bind_world[r.head]))return fail("Face width head bind frame must be translation-only.");
    const bool eye_mode=eye_scale!=1.0;
    const bool active=w!=0.F||eye_mode;
    const int axis=eye_mode?1:0;
    const double pivot=asset.bind_world[r.head][12],sx=1.0-.14*double(w);
    if(eye_mode&&(w!=0.F||!std::isfinite(eye_scale)||eye_scale<.78||eye_scale>1.0))return fail("Eye shape v1 scale outside the reviewed bounds.");
    const double left=asset.bind_world[r.eye_sets[0]][12]-pivot,right=asset.bind_world[r.eye_sets[1]][12]-pivot;
    if(!(left<-.01&&left>-.10&&right>.01&&right<.10))return fail("Face width eye pivots outside reviewed anatomical bounds.");
    std::map<std::uint32_t,double> shifts;
    std::map<std::uint32_t,double> eye_centers;
    for(std::size_t k=0;k<2;++k) {
        if(eye_mode) {
            const double center=asset.bind_world[r.eye_sets[k]][13];
            const double child_gap=asset.bind_world[r.eyes[k]][13]-center;
            if(!std::isfinite(center)||std::abs(child_gap)>.03)return fail("Eye shape v1 eye child center is outside the normalized rig.");
            eye_centers[r.eyes[k]]=eye_centers[r.eye_sets[k]]=center;
            shifts[r.eye_sets[k]]=0.;
            shifts[r.eyes[k]]=child_gap*(eye_scale-1.);
        }else shifts[r.eyes[k]]=shifts[r.eye_sets[k]]=(k?right:left)*(sx-1.0);
    }
    std::map<std::uint32_t,FaceWidthStream> streams;
    std::size_t budget=0;
    for(const auto& p:asset.primitives) {
        if(p.vertex_stream>=asset.vertex_streams.size()||p.skin>=asset.skins.size())
            return fail("Face width invalid skin stream.");
        const auto& v=asset.vertex_streams[p.vertex_stream];const auto& skin=asset.skins[p.skin];
        if(p.mesh==r.mesh) {
            if(p.node>=n||asset.node_names[p.node]!="Face"||!TranslationOnly(asset.bind_world[p.node]))
                return fail("Face width v1 requires the authored Face mesh.");
            if(auto [it,inserted]=streams.try_emplace(p.vertex_stream);!inserted&&it->second.skin!=p.skin)
                return fail("Face width shared stream has ambiguous skinning.");
            else if(inserted) {
                if(v.size()>65536-budget||v.empty())return fail("Face width vertex budget exceeded.");
                budget+=v.size();auto& d=it->second;d.skin=p.skin;
                for(const auto& x:v) {
                    if(!x.normal||!finitev(x.position)||!finitev(*x.normal))return fail("Face width requires finite positions/normals.");
                    double ew=0,offset=0,sum=0;
                    for(int j=0;j<4;++j) {
                        double weight=x.weights[j];
                        if(!std::isfinite(weight)||weight<0||x.joints[j]>=skin.size())return fail("Face width invalid skin weight.");
                        sum+=weight;if(weight==0)continue;
                        auto node=skin[x.joints[j]].node;
                        if(auto i=shifts.find(node);i!=shifts.end()){ew+=weight;offset+=weight*(eye_mode?(x.position[1]-eye_centers.at(node))*(eye_scale-1.):i->second);}
                        else if(node!=r.head)return fail("Face width only accepts head and dedicated eye skinning.");
                    }
                    if(std::abs(sum-1)>1e-4)return fail("Face width non-normalized skin weights.");
                    const double a=eye_mode?1+(ew/sum)*(eye_scale-1.):1+(1-ew/sum)*(sx-1);
                    const auto& q=*x.normal;
                    const double length=eye_mode?std::sqrt(double(q[0])*q[0]+double(q[1])*q[1]/(a*a)+double(q[2])*q[2]):std::sqrt(double(q[0])*q[0]/(a*a)+double(q[1])*q[1]+double(q[2])*q[2]);
                    if(!(length>.5&&length<1.5))return fail("Face width invalid transformed normal.");
                    d.scale.push_back(a);d.shift.push_back(offset/sum);d.normal_length.push_back(length);
                }
            }
        } else {
            for(const auto& x:v)for(int j=0;j<4;++j)if(x.weights[j]>0&&
                (x.joints[j]>=skin.size()||eye_nodes.contains(skin[x.joints[j]].node)))
                return fail("Face width eye pivots affect non-face geometry.");
        }
    }
    if(streams.empty())return fail("Face width has no authored face streams.");
    for(const auto& p:asset.primitives)if(p.mesh!=r.mesh&&streams.contains(p.vertex_stream))
        return fail("Face width shares streams with another mesh.");
    for(const auto& g:asset.garment_contacts)if(streams.contains(g.stream))return fail("Face width touches signed garment contact.");
    // v1 uses a dedicated morph basis per base stream and delta kind, so no
    // material split or non-face primitive sees a silently changed delta.
    std::map<std::tuple<std::uint32_t,std::uint32_t,bool>,std::uint32_t> converted;
    const auto original_count=asset.morph_delta_streams.size();
    std::size_t derived_vectors=0,total_vectors=0;
    for(const auto& v:asset.morph_delta_streams){if(v.size()>16'000'000-total_vectors)return fail("Procedural face identity total morph-vector budget exceeded.");total_vectors+=v.size();}
    for(auto& p:asset.primitives)if(p.mesh==r.mesh) {
        const auto& d=streams.at(p.vertex_stream);const auto& base=asset.vertex_streams[p.vertex_stream];
        if(p.indices.empty()||p.indices.size()%3)return fail("Face width requires triangle geometry.");
        for(auto i:p.indices)if(i>=base.size())return fail("Face width triangle index outside stream.");
        for(auto& t:p.morph_targets) {
            if(IsReservedIdentityTarget(t.name)||t.tangent)return fail("Face width reserved target or unreviewed tangent morph.");
            for(bool normal:{false,true}){
                auto& ref=normal?t.normal:t.position;if(!ref)continue;
                if(*ref>=original_count||asset.morph_delta_streams[*ref].size()!=base.size())return fail("Face width invalid morph basis.");
                auto key=std::tuple{p.vertex_stream,*ref,normal};
                if(auto old=converted.find(key);old!=converted.end()){if(active)*ref=old->second;continue;}
                const auto& original=asset.morph_delta_streams[*ref];
                if(!std::ranges::all_of(original,finitev))return fail("Face width nonfinite morph basis.");
                if(!active)continue;
                if(original.size()>8'000'000-derived_vectors||original.size()>16'000'000-total_vectors-derived_vectors)return fail("Face width derived morph vector budget exceeded.");
                derived_vectors+=original.size();
                auto values=original;
                for(std::size_t i=0;i<values.size();++i) {
                    if(normal)for(int c=0;c<3;++c)values[i][c]=float(double(values[i][c])/(d.normal_length[i]*(c==axis?d.scale[i]:1)));
                    else values[i][axis]=float(double(values[i][axis])*d.scale[i]);
                }
                if(!std::ranges::all_of(values,finitev))return fail("Face width transformed morph nonfinite.");
                const auto new_id=static_cast<std::uint32_t>(asset.morph_delta_streams.size());
                if(new_id-original_count>=4096)return fail("Face width derived morph budget exceeded.");
                converted.emplace(key,new_id);asset.morph_delta_streams.push_back(std::move(values));*ref=new_id;
            }
        }
        // Even at neutral, reject malformed scope. For nonzero identity the
        // rest oriented area must remain within the existing strict bounds.
        if(active)for(std::size_t j=0;j<p.indices.size();j+=3) {
            const auto a=p.indices[j],b=p.indices[j+1],c=p.indices[j+2];
            const auto pos=[&](std::uint32_t i){auto q=base[i].position;q[axis]=eye_mode?float(double(q[1])+d.shift[i]):float((q[0]-pivot)*d.scale[i]+pivot+d.shift[i]);return q;};
            const auto before=cross(sub(base[b].position,base[a].position),sub(base[c].position,base[a].position));
            const auto after=cross(sub(pos(b),pos(a)),sub(pos(c),pos(a)));
            const float area=dot(before,before),area2=dot(after,after);
            if(!finitev(after)||(area>1e-18F?(dot(before,after)<.30F*area||area2>9.F*area):area2>1e-18F))
                return fail("Face width bind triangle orientation/area contract failed.");
        }
    }
    if(!active)return true;
    for(const auto& [s,d]:streams) {
        auto& vs=asset.vertex_streams[s];
        for(std::size_t i=0;i<vs.size();++i) {
            auto& x=vs[i];const auto old=x.position[axis];
            x.position[axis]=eye_mode?float(double(old)+d.shift[i]):float((old-pivot)*d.scale[i]+pivot+d.shift[i]);
            if(!std::isfinite(x.position[axis])||std::abs(x.position[axis]-old)>.025F)return fail("Face width exceeds bounded displacement.");
            for(int c=0;c<3;++c)(*x.normal)[c]=float(double((*x.normal)[c])/(d.normal_length[i]*(c==axis?d.scale[i]:1)));
        }
    }
    for(const auto& [i,shift]:shifts) {
        const auto p=asset.node_parents[i];const auto parent_shift=p&&shifts.contains(*p)?shifts.at(*p):0.;
        asset.bind_local[i][12+axis]=float(double(asset.bind_local[i][12+axis])+shift-parent_shift);
        asset.bind_world[i][12+axis]=float(double(asset.bind_world[i][12+axis])+shift);
    }
    for(auto& skin:asset.skins)for(auto& joint:skin)if(auto i=shifts.find(joint.node);i!=shifts.end()) {
        auto& m=joint.inverse_bind;
        if(!TranslationOnly(m))return fail("Face width eye inverse bind must be translation-only.");
        for(int c=0;c<4;++c)m[12+c]=float(double(m[12+c])-double(m[axis*4+c])*i->second);
    }
    return true;
}
}
bool ValidateCharacterFaceWidthRecipe(const SkinnedCharacter& asset,const CharacterFaceWidthRecipe& recipe,std::string& error)
{
    // Validate the actual supported endpoint before advertising a control.
    auto candidate=asset;
    if(!ApplyFaceAffine(candidate,recipe,1.F,1.0,error))return false;
    // Validate each allowed family endpoint and combined width before
    // exposing any procedural slider on the manifest.
    if(recipe.eye_almond) {
        candidate=asset;
        if(!ApplyFaceAffine(candidate,recipe,0.F,.78,error)||
            !ApplyFaceAffine(candidate,recipe,1.F,1.0,error))return false;
    }
    return true;
}
bool ValidateCharacterAppearanceRecipe(const SkinnedCharacter& asset,const CharacterAppearanceRecipe& recipe,std::string& error)
{
    auto fail=[&](const char* e){error=e;return false;};
    if(recipe.mesh!=0||recipe.hair_and_brow.empty()||recipe.hair_and_brow.size()>128||
       recipe.iris_material>=asset.materials.size()||recipe.iris_image>=asset.images.size())
        return fail("Invalid signed appearance palette scope.");
    auto rgb=[](const auto& c){return std::ranges::all_of(c,[](float x){return std::isfinite(x)&&x>=0.F&&x<=1.F;});};
    auto image=[&](const CharacterMaterial& m)->std::optional<std::uint32_t>{
        if(!m.base_texture||*m.base_texture>=asset.textures.size())return std::nullopt;
        return asset.textures[*m.base_texture].image;
    };
    auto used=[&](std::uint32_t slot){return std::ranges::any_of(asset.primitives,[&](const auto& p){return p.material&&*p.material==slot;});};
    std::set<std::uint32_t> slots;
    unsigned brow_count=0,hair_count=0;
    for(const auto& p:recipe.hair_and_brow)
    {
        if(p.material>=asset.materials.size()||!slots.insert(p.material).second||
           p.material==recipe.iris_material||!rgb(p.chestnut)||!rgb(p.silver))
            return fail("Appearance palette slot or endpoint is invalid.");
        const auto& m=asset.materials[p.material];
        // No alpha, texture, mask, geometry, or physical material edits.
        if(!image(m)||!used(p.material)||(p.brow?(m.region!="Line"||m.semantic!="Generic"):(m.semantic!="Hair"))||
           bool(p.chestnut_highlight)!=bool(m.hair_image)||bool(p.silver_highlight)!=bool(m.hair_image)||
           (p.chestnut_highlight&&!rgb(*p.chestnut_highlight))||(p.silver_highlight&&!rgb(*p.silver_highlight))||
           !rgb(std::array{m.base_color[0],m.base_color[1],m.base_color[2]}))
            return fail("Appearance palette requires explicit hair/brow material and highlight roles.");
        if(std::ranges::any_of(asset.garment_contacts,[&](const auto& g){return g.material_slot==p.material||g.body_slot==p.material||(g.under_layer&&g.under_layer->outer_slot==p.material);}))
            return fail("Appearance palette cannot target physical garment/body slots.");
        if(p.brow){if(++brow_count>1||m.hair_image)return fail("Appearance palette brow role is ambiguous.");}
        else ++hair_count;
    }
    const auto& iris=asset.materials[recipe.iris_material];
    if(!hair_count||!used(recipe.iris_material)||iris.semantic!="Eye"||
       iris.alpha==CharacterMaterial::Alpha::Blend||iris.hair_cutout_mips||iris.face_layer!=FaceLayerRole::None||
       image(iris)!=recipe.iris_image||asset.images[recipe.iris_image].media_type!="image/png"||
       asset.images[recipe.iris_image].encoded.empty())
        return fail("Appearance palette requires a unique opaque or cutout iris PNG source.");
    for(std::size_t i=0;i<asset.materials.size();++i)
    {
        const auto& m=asset.materials[i];
        if((i!=recipe.iris_material&&image(m)==recipe.iris_image)||m.hair_image==recipe.iris_image||
           (m.face_field&&m.face_field->image==recipe.iris_image)||(m.surface_ink&&m.surface_ink->image==recipe.iris_image))
            return fail("Iris palette source is shared with another render or mask role.");
    }
    for(const auto& g:asset.garment_contacts)if(g.mask_image==recipe.iris_image||g.material_slot==recipe.iris_material||g.body_slot==recipe.iris_material||(g.under_layer&&(g.under_layer->mask_image==recipe.iris_image||g.under_layer->outer_slot==recipe.iris_material)))
        return fail("Iris palette source is shared with physical data.");
    return true;
}
namespace {
bool ApplyAppearance(SkinnedCharacter& asset,float chestnut,float silver,float teal,float violet,std::string& error)
{
    if((chestnut>0.F&&silver>0.F)||(teal>0.F&&violet>0.F))
    {error="Choose one hair and one iris palette endpoint at a time.";return false;}
    if(chestnut==0.F&&silver==0.F&&teal==0.F&&violet==0.F)return true;
    if(!asset.appearance_identity||!ValidateCharacterAppearanceRecipe(asset,*asset.appearance_identity,error))return false;
    const auto& recipe=*asset.appearance_identity;
    const float hair=std::max(chestnut,silver);
    if(hair>0.F)for(const auto& p:recipe.hair_and_brow)
    {
        auto& m=asset.materials[p.material];
        const auto& color=chestnut>0.F?p.chestnut:p.silver;
        const auto& highlight=chestnut>0.F?p.chestnut_highlight:p.silver_highlight;
        for(int c=0;c<3;++c)m.base_color[c]=std::lerp(m.base_color[c],color[c],hair);
        if(highlight)for(int c=0;c<3;++c)m.hair_highlight_tint[c]=std::lerp(m.hair_highlight_tint[c],(*highlight)[c],hair);
    }
    if(teal>0.F||violet>0.F)asset.materials[recipe.iris_material].texture_palette=
        CharacterIrisPalette{teal>0.F?CharacterIrisPalette::Hue::Teal:CharacterIrisPalette::Hue::Violet,std::max(teal,violet)};
    return true;
}
}

namespace {
constexpr std::array<std::string_view,3> body_targets{"FATE_ID_BodyWaist","FATE_ID_BodyShoulder","FATE_ID_BodyLegBuild"};
constexpr std::array<std::string_view,3> fitted_targets{"FATE_BODY_DRAFT_Waist","FATE_BODY_DRAFT_Shoulder","FATE_BODY_DRAFT_LegBuild"};
constexpr std::array<std::string_view,3> fit_regions{"Fate.BodyFit.Base","Fate.BodyFit.Vest","Fate.BodyFit.Skirt"};
using BodySlots=std::array<const SkinnedPrimitive*,3>;
std::optional<BodySlots> BodyFitSlots(const SkinnedCharacter& a,std::string& error)
{
    const auto fail=[&](const char* e)->std::optional<BodySlots>{error=e;return std::nullopt;};
    BodySlots slots{};
    for(const auto& p:a.primitives){
        if(!p.material||*p.material>=a.materials.size())continue;
        const auto& m=a.materials[*p.material];
        if(!m.region.starts_with("Fate.BodyFit."))continue;
        const auto it=std::ranges::find(fit_regions,m.region);
        if(it==fit_regions.end())return fail("Unknown signed original body-fit role.");
        const auto k=std::size_t(it-fit_regions.begin());
        if(slots[k]||m.face_field||m.face_layer!=FaceLayerRole::None||!p.camera_morphs.empty()||
            p.vertex_stream>=a.vertex_streams.size()||p.skin>=a.skins.size()||p.node>=a.bind_world.size()||
            p.indices.empty()||p.indices.size()%3||p.morph_targets.size()!=3)
            return fail("Body fit requires one exclusive, static signed primitive per role.");
        slots[k]=&p;
    }
    if(!slots[0]||!slots[1]||!slots[2])return fail("Body fit requires base, vest and skirt together.");
    for(const auto& p:a.primitives)if(&p!=slots[0]&&std::ranges::any_of(p.morph_targets,[](const auto& t){return IsBodyGirthIdentity(t.name);}))
        return fail("Body girth can only be advertised by the signed base role.");
    constexpr std::array<float,16> id{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    std::set<std::uint32_t> streams,meshes;
    for(std::size_t k=0;k<slots.size();++k){
        const auto& p=*slots[k];const auto& v=a.vertex_streams[p.vertex_stream];
        if(!streams.insert(p.vertex_stream).second||!meshes.insert(p.mesh).second||
           p.skin!=slots[0]->skin||a.bind_world[p.node]!=a.bind_world[slots[0]->node]||
           a.bind_world[p.node]!=id||v.empty()||v.size()>20000||p.indices.size()>60000)
            return fail("Body fit roles require exclusive bounded meshes in one normalized bind frame.");
        for(const auto& x:a.primitives)if(&x!=&p&&(x.vertex_stream==p.vertex_stream||x.mesh==p.mesh))
            return fail("Body fit primitive or stream is shared outside its signed role.");
        for(const auto& g:a.garment_contacts)if(g.stream==p.vertex_stream)
            return fail("Body fit v1 cannot change live cloth/contact streams; refit required.");
        for(const auto& e:a.expressions)for(const auto& b:e.binds)if(b.mesh==p.mesh)
            return fail("Body fit cannot alias authored expression tracks.");
        for(const auto& name:k==0?body_targets:fitted_targets){
            const auto t=std::ranges::find(p.morph_targets,name,&CharacterMorphTarget::name);
            if(t==p.morph_targets.end()||std::ranges::count(p.morph_targets,name,&CharacterMorphTarget::name)!=1||
                !t->position||t->normal||t->tangent||t->default_weight!=0.F||
                *t->position>=a.morph_delta_streams.size()||
                a.morph_delta_streams[*t->position].size()!=v.size()||
                !std::ranges::all_of(a.morph_delta_streams[*t->position],finitev))
                return fail("Body fit requires exactly three signed position-only girth targets per role.");
        }
        for(auto i:p.indices)if(i>=v.size())return fail("Body fit triangle index outside stream.");
        for(const auto& x:v){
            float total=0;
            if(!finitev(x.position)||!x.normal||!finitev(*x.normal))return fail("Body fit requires finite positions and normals.");
            for(std::size_t j=0;j<4;++j){
                if(!std::isfinite(x.weights[j])||x.weights[j]<0||
                    (x.weights[j]>0&&x.joints[j]>=a.skins[p.skin].size()))return fail("Body fit skin weight invalid.");
                total+=x.weights[j];
            }
            if(std::abs(total-1.F)>.002F)return fail("Body fit skin weights not normalized.");
        }
    }
    return slots;
}
struct FitTriangle {std::array<V,3> v;V lo,hi;};
FitTriangle FitTri(const Stream& s,const std::uint32_t* i){
    FitTriangle t{{s[i[0]].position,s[i[1]].position,s[i[2]].position},{},{}};
    for(int k=0;k<3;++k){t.lo[k]=std::min({t.v[0][k],t.v[1][k],t.v[2][k]});t.hi[k]=std::max({t.v[0][k],t.v[1][k],t.v[2][k]});}return t;
}
bool FitTrianglesOverlap(const FitTriangle& a,const FitTriangle& b){
    for(int k=0;k<3;++k)if(a.hi[k]<b.lo[k]||b.hi[k]<a.lo[k])return false;
    const std::array<V,3> ea{sub(a.v[1],a.v[0]),sub(a.v[2],a.v[1]),sub(a.v[0],a.v[2])},eb{sub(b.v[1],b.v[0]),sub(b.v[2],b.v[1]),sub(b.v[0],b.v[2])};
    const auto na=cross(ea[0],ea[1]),nb=cross(eb[0],eb[1]);
    const auto separates=[&](const V& ax){
        const auto d=dot(ax,ax);if(d<1e-24F)return false;
        std::array<float,3> x{},y{};for(std::size_t k=0;k<3;++k){x[k]=dot(ax,sub(a.v[k],a.v[0]));y[k]=dot(ax,sub(b.v[k],a.v[0]));}
        return *std::max_element(x.begin(),x.end())<*std::min_element(y.begin(),y.end())||
            *std::max_element(y.begin(),y.end())<*std::min_element(x.begin(),x.end());
    };
    if(separates(na)||separates(nb))return false;
    for(const auto& x:ea){if(separates(cross(na,x)))return false;for(const auto& y:eb)if(separates(cross(x,y)))return false;}
    for(const auto& y:eb)if(separates(cross(nb,y)))return false;
    return true;
}
bool FitCollisionFree(const std::array<std::vector<FitTriangle>,3>& triangles){
    for(std::size_t i=0;i<3;++i)for(std::size_t j=i;j<3;++j){
        const auto& x=triangles[i];const auto& y=triangles[j];
        for(std::size_t a=0;a<x.size();++a)for(std::size_t b=i==j?a+1:0;b<y.size();++b){
            if(y[b].lo[0]>x[a].hi[0])break;
            if(y[b].hi[0]<x[a].lo[0])continue;
            if(i==j){bool adjacent=false;for(const auto& p:x[a].v)for(const auto& q:y[b].v)adjacent|=p==q;if(adjacent)continue;}
            if(FitTrianglesOverlap(x[a],y[b]))return false;
        }
    }return true;
}
bool ApplyBodyFit(SkinnedCharacter& a,std::span<const CharacterIdentityShape> shapes,std::string& error)
{
    const auto fail=[&](const char* e){error=e;return false;};
    auto found=BodyFitSlots(a,error);if(!found)return false;const auto& slots=*found;
    std::array<float,3> weights{};std::set<std::string> seen;
    for(const auto& shape:shapes){
        const auto it=std::ranges::find(body_targets,shape.target);
        if(it==body_targets.end()||shape.mesh!=slots[0]->mesh||!seen.insert(shape.target).second||
           !std::isfinite(shape.weight)||shape.weight<0.F||shape.weight>1.F)
            return fail("Body girth identity must be a unique [0,1] control on the base mesh.");
        weights[it-body_targets.begin()]=shape.weight;
    }
    std::array<Stream,3> proposed;
    std::array<std::vector<FitTriangle>,3> triangles;
    for(std::size_t k=0;k<3;++k){
        const auto& p=*slots[k];const auto& src=a.vertex_streams[p.vertex_stream];auto& dest=proposed[k];dest=src;
        for(std::size_t q=0;q<3;++q){
            if(weights[q]==0)continue;
            const auto& name=k==0?body_targets[q]:fitted_targets[q];
            const auto t=std::ranges::find(p.morph_targets,name,&CharacterMorphTarget::name);
            const auto& deltas=a.morph_delta_streams[*t->position];
            for(std::size_t v=0;v<src.size();++v)for(int c=0;c<3;++c)dest[v].position[c]+=deltas[v][c]*weights[q];
        }
        std::vector<V> before_norm(src.size()),after_norm(src.size());
        for(std::size_t v=0;v<src.size();++v){
            const auto d=sub(dest[v].position,src[v].position);
            if(!finitev(dest[v].position)||dot(d,d)>.045F*.045F)return fail("Body fit girth delta exceeds 45 mm bound.");
        }
        for(std::size_t j=0;j<p.indices.size();j+=3){
            const auto* ids=p.indices.data()+j;const auto before=FitTri(src,ids),after=FitTri(dest,ids);
            const auto n=cross(sub(before.v[1],before.v[0]),sub(before.v[2],before.v[0]));
            const auto m=cross(sub(after.v[1],after.v[0]),sub(after.v[2],after.v[0]));
            const float d=dot(n,n);
            if(!(d>1e-18F)||dot(n,m)<.3F*d||dot(m,m)>9.F*d)return fail("Body fit triangle orientation/area contract failed.");
            for(int v=0;v<3;++v)for(int c=0;c<3;++c){before_norm[ids[v]][c]+=n[c];after_norm[ids[v]][c]+=m[c];}
            triangles[k].push_back(after);
        }
        for(std::size_t v=0;v<dest.size();++v){
            // Preserve authored normals at zero and transport the change in
            // area-weighted geometric normal on a shaped vertex.
            if(before_norm[v]==after_norm[v])continue;
            const auto l1=std::sqrt(dot(before_norm[v],before_norm[v])),l2=std::sqrt(dot(after_norm[v],after_norm[v]));
            if(l1<1e-9F||l2<1e-9F)return fail("Body fit cannot reconstruct valid normals.");
            auto n=*src[v].normal;
            for(int c=0;c<3;++c)n[c]+=after_norm[v][c]/l2-before_norm[v][c]/l1;
            const auto l=std::sqrt(dot(n,n));if(!finitev(n)||l<.5F)return fail("Body fit normal transport invalid.");
            for(auto& c:n)c/=l;dest[v].normal=n;
        }
        std::ranges::sort(triangles[k],{},[](const auto& t){return t.lo[0];});
    }
    if(!FitCollisionFree(triangles))return fail("Body fit bind-space triangle collision rejected.");
    for(std::size_t k=0;k<3;++k)a.vertex_streams[slots[k]->vertex_stream]=std::move(proposed[k]);
    return true;
}
}
bool ValidateBodyGirthIdentityLayout(const SkinnedCharacter& asset,std::string& error){
    bool tagged=false;
    for(const auto& m:asset.materials)tagged|=m.region.starts_with("Fate.BodyFit.");
    bool advertised=false;for(const auto& p:asset.primitives)for(const auto& t:p.morph_targets)advertised|=IsBodyGirthIdentity(t.name);
    if(!tagged&&!advertised)return true;
    return BodyFitSlots(asset,error).has_value();
}

namespace {
constexpr std::array<std::string_view,2> original_eye_targets{"FATE_ID_OriginalEyeOpen","FATE_ID_OriginalEyeSharp"};
constexpr std::array<std::string_view,2> eye_dependents{"FATE_EYE_DRAFT_Round","FATE_EYE_DRAFT_Sharp"};
constexpr std::array<std::string_view,7> eye_nodes{"Fate_Head_Base_v01","Fate_Eye_Surface_L","Fate_Eye_Surface_R",
    "Fate_UpperLid_L","Fate_LowerLid_L","Fate_UpperLid_R","Fate_LowerLid_R"};
using EyeSlots=std::array<const SkinnedPrimitive*,7>;
bool HasOriginalEyeGroup(const SkinnedCharacter& a){
    for(const auto& m:a.materials)if(m.region.starts_with("Fate.EyeFit."))return true;
    for(const auto& p:a.primitives)for(const auto& t:p.morph_targets)if(IsOriginalEyeIdentity(t.name))return true;
    return false;
}
std::optional<EyeSlots> OriginalEyeSlots(const SkinnedCharacter& a,std::string& error)
{
    auto fail=[&](const char* e)->std::optional<EyeSlots>{error=e;return std::nullopt;};EyeSlots slots{};
    for(const auto& p:a.primitives){
        if(!p.material||*p.material>=a.materials.size()||p.node>=a.node_names.size())continue;
        const auto& m=a.materials[*p.material];const auto& node=a.node_names[p.node];
        const bool base=std::ranges::any_of(p.morph_targets,[](const auto& t){return IsOriginalEyeIdentity(t.name);});
        const bool dependent=m.region.starts_with("Fate.EyeFit.");
        if(!base&&!dependent)continue;
        const auto found=std::ranges::find(eye_nodes,node);
        if(found==eye_nodes.end())return fail("Original eye fit permits exactly seven authored meshes.");
        const auto k=std::size_t(found-eye_nodes.begin());
        if(slots[k]||p.vertex_stream>=a.vertex_streams.size()||p.skin>=a.skins.size()||p.node>=a.bind_world.size()||
           p.indices.empty()||p.indices.size()%3||!p.camera_morphs.empty()||
           (k==0?(!base||m.semantic!="Skin"||m.region!="Face"||!m.face_field||p.morph_targets.size()!=5):
            (base||p.morph_targets.size()!=2||m.face_field||(k<=2?m.region!="Fate.EyeFit.Lens"||m.semantic!="Eye":m.region!="Fate.EyeFit.Lid"))))
            return fail("Original eye fit role, target layout or material invalid.");
        slots[k]=&p;
    }
    if(std::ranges::any_of(slots,[](const auto* p){return !p;}))return fail("Original eye group requires head, two lenses and four lids.");
    const auto head=a.materials[*slots[0]->material].face_field->head;
    if(head>=a.node_names.size()||a.node_names[head]!="Fate_Head")return fail("Original eye group requires original Head anchor.");
    constexpr CharacterMatrix id{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    std::set<std::uint32_t> streams,meshes;
    for(std::size_t k=0;k<slots.size();++k){
        const auto& p=*slots[k];const auto& v=a.vertex_streams[p.vertex_stream];const auto& skin=a.skins[p.skin];
        if(!streams.insert(p.vertex_stream).second||!meshes.insert(p.mesh).second||a.bind_world[p.node]!=id||
           v.empty()||v.size()>12000||p.indices.size()>40000)return fail("Original eye fit requires exclusive bounded normalized streams.");
        for(const auto& q:a.primitives)if(&q!=&p&&(q.mesh==p.mesh||q.vertex_stream==p.vertex_stream))
            return fail("Original eye fit stream is shared.");
        for(const auto& g:a.garment_contacts)if(g.stream==p.vertex_stream)return fail("Original eye group cannot alter physical streams.");
        for(const auto& e:a.expressions)for(const auto& b:e.binds)if(b.mesh==p.mesh)return fail("Original eye group cannot alias live expressions.");
        for(const auto& name:k==0?original_eye_targets:eye_dependents){
            const auto t=std::ranges::find(p.morph_targets,name,&CharacterMorphTarget::name);
            if(t==p.morph_targets.end()||std::ranges::count(p.morph_targets,name,&CharacterMorphTarget::name)!=1||
               !t->position||t->normal||t->tangent||t->default_weight!=0.F||
               *t->position>=a.morph_delta_streams.size()||a.morph_delta_streams[*t->position].size()!=v.size()||
               !std::ranges::all_of(a.morph_delta_streams[*t->position],finitev))
                return fail("Original eye fit requires signed position-only endpoints.");
        }
        for(auto i:p.indices)if(i>=v.size())return fail("Original eye triangle index outside stream.");
        for(const auto& x:v){
            float total=0.F;if(!finitev(x.position)||!x.normal||!finitev(*x.normal))return fail("Original eye fit requires finite positions and normals.");
            for(unsigned i=0;i<4;++i){
                const auto w=x.weights[i];if(!std::isfinite(w)||w<0||(w>0&&(x.joints[i]>=skin.size()||skin[x.joints[i]].node!=head)))
                    return fail("Original eye fit requires rigid original head weights.");
                total+=w;
            }
            if(std::abs(total-1.F)>.002F)return fail("Original eye fit weights invalid.");
            if(k==1||k==2){
                // Original eye atlas is authored relative to the original
                // head rest anchor, not a fixed world-space character height.
                // Keep exact projection widths and bounds; only the known
                // head bind translation moves in a different-height body.
                const auto& anchor=a.bind_world[head];
                const auto xc=anchor[12]+(k==1?.044F:-.044F);
                const auto yc=anchor[13]+.105875F;
                const std::array uv{.5F+(x.position[0]-xc)/.064F,.5F-(x.position[1]-yc)/.034F};
                if(!x.uv0||std::abs((*x.uv0)[0]-uv[0])>1e-4F||std::abs((*x.uv0)[1]-uv[1])>1e-4F)
                    return fail("Original eye fit requires the authored iris projection.");
            }
        }
    }
    return slots;
}
bool EyeAdjacent(const FitTriangle& a,const FitTriangle& b){
    for(const auto& p:a.v)for(const auto& q:b.v)if(dot(sub(p,q),sub(p,q))<4e-12F)return true;
    return false;
}
bool EyeSurfacePairFree(const std::vector<FitTriangle>& a,const std::vector<FitTriangle>& b,bool same){
    for(std::size_t i=0;i<a.size();++i)for(std::size_t j=same?i+1:0;j<b.size();++j){
        if(b[j].lo[0]>a[i].hi[0])break;
        if(b[j].hi[0]<a[i].lo[0]||EyeAdjacent(a[i],b[j]))continue;
        if(FitTrianglesOverlap(a[i],b[j]))return false;
    }return true;
}
bool ApplyOriginalEyeFit(SkinnedCharacter& a,const SkinnedCharacter& neutral,
    std::span<const CharacterIdentityShape> shapes,std::string& error)
{
    const auto fail=[&](const char* e){error=e;return false;};
    auto found=OriginalEyeSlots(neutral,error);if(!found)return false;const auto& slots=*found;
    std::array<float,2> weights{};std::set<std::string> seen;
    for(const auto& s:shapes){const auto it=std::ranges::find(original_eye_targets,s.target);
        if(it==original_eye_targets.end()||s.mesh!=slots[0]->mesh||!seen.insert(s.target).second||
            !std::isfinite(s.weight)||s.weight<0.F||s.weight>1.F)return fail("Original eye identity requires one base control in [0,1].");
        weights[it-original_eye_targets.begin()]=s.weight;
    }
    if(weights[0]>0&&weights[1]>0)return fail("Choose one original eye endpoint at a time.");
    std::array<Stream,7> proposed;
    std::array<std::vector<FitTriangle>,3> collision;
    for(std::size_t k=0;k<slots.size();++k){
        const auto& p=*slots[k];const auto& base=neutral.vertex_streams[p.vertex_stream];
        const auto& src=a.vertex_streams[p.vertex_stream];auto& dest=proposed[k];dest=src;
        for(std::size_t q=0;q<2;++q)if(weights[q]!=0){
            const auto t=std::ranges::find(p.morph_targets,k==0?original_eye_targets[q]:eye_dependents[q],&CharacterMorphTarget::name);
            const auto& delta=neutral.morph_delta_streams[*t->position];
            for(std::size_t i=0;i<base.size();++i)for(int c=0;c<3;++c)dest[i].position[c]+=weights[q]*delta[i][c];
        }
        std::vector<V> before_norm(base.size()),after_norm(base.size());
        for(std::size_t i=0;i<base.size();++i){
            const auto d=sub(dest[i].position,base[i].position);
            if(!finitev(dest[i].position)||dot(d,d)>.025F*.025F)return fail("Original eye fit displacement outside 25 mm bound.");
            if(k==1||k==2){auto uv=*base[i].uv0;uv[0]+=d[0]/.064F;uv[1]-=d[1]/.034F;dest[i].uv0=uv;}
        }
        std::map<std::pair<std::uint32_t,std::uint32_t>,unsigned> edges;
        for(std::size_t j=0;j<p.indices.size();j+=3){
            const auto* ids=p.indices.data()+j;const auto before=FitTri(base,ids),after=FitTri(dest,ids);
            const auto n=cross(sub(before.v[1],before.v[0]),sub(before.v[2],before.v[0]));
            const auto m=cross(sub(after.v[1],after.v[0]),sub(after.v[2],after.v[0]));const auto d=dot(n,n);
            if(!(d>1e-18F)||dot(n,m)<.30F*d||dot(m,m)>9.F*d)return fail("Original eye fit triangle orientation/area contract failed.");
            for(int v=0;v<3;++v){for(int c=0;c<3;++c){before_norm[ids[v]][c]+=n[c];after_norm[ids[v]][c]+=m[c];}
                if(k==1||k==2){auto x=ids[v],y=ids[(v+1)%3];if(x>y)std::swap(x,y);++edges[{x,y}];}}
            if(k<=2)collision[k].push_back(after);
        }
        if(k==1||k==2){
            std::set<std::uint32_t> boundary;for(const auto& [e,n]:edges){if(n>2)return fail("Original eye lens is nonmanifold.");if(n==1){boundary.insert(e.first);boundary.insert(e.second);}}
            if(boundary.size()<12)return fail("Original eye lens needs authored aperture boundary.");
            for(auto i:boundary){
                const auto p=dest[i].position;
                if(std::ranges::none_of(proposed[0],[&](const auto& v){const auto d=sub(p,v.position);return dot(d,d)<4e-12F;}))
                    return fail("Original eye lens detached from face aperture.");
            }
        }
        for(std::size_t i=0;i<dest.size();++i){
            if(before_norm[i]==after_norm[i])continue;
            const auto l1=std::sqrt(dot(before_norm[i],before_norm[i])),l2=std::sqrt(dot(after_norm[i],after_norm[i]));
            if(l1<1e-9F||l2<1e-9F)return fail("Original eye normal transport invalid.");
            auto n=*base[i].normal;for(int c=0;c<3;++c)n[c]+=after_norm[i][c]/l2-before_norm[i][c]/l1;
            const auto len=std::sqrt(dot(n,n));if(!finitev(n)||len<.5F)return fail("Original eye normal transport invalid.");
            for(auto& c:n)c/=len;dest[i].normal=n;
        }
        if(k<=2)std::ranges::sort(collision[k],{},[](const auto& t){return t.lo[0];});
    }
    for(std::size_t k=0;k<3;++k)if(!EyeSurfacePairFree(collision[k],collision[k],true))return fail("Original eye/head surface self intersection.");
    for(std::size_t k=1;k<3;++k)if(!EyeSurfacePairFree(collision[0],collision[k],false))return fail("Original eye lens intersects outside the aperture.");
    for(std::size_t k=0;k<slots.size();++k)a.vertex_streams[slots[k]->vertex_stream]=std::move(proposed[k]);
    return true;
}
}
bool ValidateOriginalEyeIdentityLayout(const SkinnedCharacter& asset,std::string& error){
    return !HasOriginalEyeGroup(asset)||OriginalEyeSlots(asset,error).has_value();
}
bool ApplyCharacterIdentityShapes(SkinnedCharacter& asset,
    std::span<const CharacterIdentityShape> shapes,std::string& error)
{
    if(shapes.size()>16){error="Identity profile exceeds 16 authored shape bindings.";return false;}
    const CharacterIdentityShape* width=nullptr;const CharacterIdentityShape* almond=nullptr;
    const CharacterIdentityShape *chestnut=nullptr,*silver=nullptr,*teal=nullptr,*violet=nullptr;std::vector<CharacterIdentityShape> other,body,original_eye;
    for(const auto& s:shapes)if(IsProceduralFaceIdentity(s.target)){
        if(s.target==EyeRoundIdentityTarget){error="Positive round eye shape is not accepted by the posed topology gate.";return false;}
        auto& slot=s.target==FaceWidthIdentityTarget?width:almond;
        if(slot||!asset.face_width_identity||s.mesh!=asset.face_width_identity->mesh||
           (s.target==EyeAlmondIdentityTarget&&!asset.face_width_identity->eye_almond)||
           !std::isfinite(s.weight)||s.weight<0.F||s.weight>1.F){error="Procedural face identity requires one signed recipe and a finite [0,1] weight.";return false;}
        slot=&s;
    }else if(IsProceduralAppearanceIdentity(s.target)){
        auto& slot=s.target==HairChestnutIdentityTarget?chestnut:s.target==HairSilverIdentityTarget?silver:s.target==IrisTealIdentityTarget?teal:violet;
        if(slot||!asset.appearance_identity||s.mesh!=asset.appearance_identity->mesh||
           !std::isfinite(s.weight)||s.weight<0.F||s.weight>1.F){error="Appearance identity requires a signed recipe and unique finite [0,1] weight.";return false;}
        slot=&s;
    }else if(IsOriginalEyeIdentity(s.target))original_eye.push_back(s);else if(IsBodyGirthIdentity(s.target))body.push_back(s);else other.push_back(s);
    const float a=almond?almond->weight:0.F, w=width?width->weight:0.F;
    const float hc=chestnut?chestnut->weight:0.F,hs=silver?silver->weight:0.F,it=teal?teal->weight:0.F,iv=violet?violet->weight:0.F;
    const bool eye_group=HasOriginalEyeGroup(asset);if(!original_eye.empty()&&!eye_group){error="Original eye identity requires a signed coordinated eye group.";return false;}if(eye_group&&!ValidateOriginalEyeIdentityLayout(asset,error))return false;
    if(!eye_group&&original_eye.empty()&&body.empty()&&a==0.F&&w==0.F&&hc==0.F&&hs==0.F&&it==0.F&&iv==0.F)return ApplyAuthoredMorphs(asset,other,error);
    // Eye shape first, width second, authored disjoint targets last. All
    // operations validate and publish only as one immutable identity.
    auto candidate=asset;
    const double eye_scale=1.-.22*double(a);
    if((eye_scale!=1.0&&!ApplyFaceAffine(candidate,*candidate.face_width_identity,0.F,eye_scale,error))||
       (w!=0.F&&!ApplyFaceAffine(candidate,*candidate.face_width_identity,w,1.0,error))||
       !ApplyAuthoredMorphs(candidate,other,error,eye_group)||(eye_group&&!ApplyOriginalEyeFit(candidate,asset,original_eye,error))||(!body.empty()&&!ApplyBodyFit(candidate,body,error))||!ApplyAppearance(candidate,hc,hs,it,iv,error))return false;
    asset=std::move(candidate);return true;
}
