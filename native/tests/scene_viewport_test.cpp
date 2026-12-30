#include "native_edit_session.h"
#include "scene_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace
{
using Pixel = std::array<std::uint8_t, 4>;
using Image = std::vector<Pixel>;

Image Capture(SceneRenderer& renderer, SceneViewportTarget& target, std::uint16_t width, std::uint16_t height)
{
    const auto color = renderer.SubmitViewport(target, width, height);
    if (!bgfx::isValid(color) || color.idx != target.Color().idx) return {};

    const auto readback = bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(readback)) return {};
    Image pixels(static_cast<std::size_t>(width) * height);
    bgfx::blit(SceneRenderer::viewport_view + 1, {.handle = readback}, {.handle = color});
    bgfx::frame();
    const auto ready = bgfx::read({.handle = readback}, pixels.data());
    if (ready == UINT32_MAX)
    {
        bgfx::destroy(readback);
        return {};
    }
    while (bgfx::frame() < ready) {}
    bgfx::destroy(readback);
    return pixels;
}

bool IsDoor(const Pixel& p)
{
    return p[0] >= 200 && p[1] >= 110 && p[1] <= 150 && p[2] <= 45;
}

bool DoorTranslated(const Image& before, const Image& after, std::uint16_t width)
{
    double previous_x = 0;
    double next_x = 0;
    std::size_t previous_count = 0;
    std::size_t next_count = 0;
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        const bool was_door = IsDoor(before[i]);
        const bool is_door = IsDoor(after[i]);
        if (!was_door && !is_door && before[i] != after[i]) return false;
        if (was_door) { previous_x += i % width; ++previous_count; }
        if (is_door) { next_x += i % width; ++next_count; }
    }
    if (previous_count == 0 || next_count == 0) return false;
    const auto pixels = std::abs(next_x / next_count - previous_x / previous_count);
    std::cout << "door centroid shifted " << pixels << " pixels; non-door pixels unchanged\n";
    return pixels > 4.0;
}

bool HasProjectGeometry(const Image& image, std::uint16_t width, std::uint16_t height)
{
    if (image.size() != static_cast<std::size_t>(width) * height) return false;
    const auto gap = image[(height / 2) * width + width / 2];
    const auto floors = std::count_if(image.begin(), image.end(), [](const Pixel& p) {
        return p[0] <= 40 && p[1] >= 180 && p[2] >= 115;
    });
    const auto doors = std::count_if(image.begin(), image.end(), IsDoor);
    std::cout << width << 'x' << height << " viewport: " << floors << " floor pixels, "
              << doors << " door pixels; center " << int(gap[0]) << ',' << int(gap[1]) << ',' << int(gap[2]) << '\n';
    return gap == Pixel{0x26, 0x34, 0x45, 0xff} && floors > 100 && doors > 6;
}

bool PickMatchesImage(SceneRenderer& renderer, const SceneGeometry& geometry, const Image& image,
    std::uint16_t width, std::uint16_t height, const Image* first_only = nullptr)
{
    std::array<std::size_t, 2> hits{};
    if (image.size() != static_cast<std::size_t>(width) * height) return false;
    for (std::size_t i = 0; i < image.size(); ++i)
    {
        if (!IsDoor(image[i])) continue;
        const auto expected = first_only && !IsDoor((*first_only)[i]) ? 1U : 0U;
        const auto y = (i / width + 0.5F) / height;
        const auto slot = renderer.PickViewportDoor(geometry,width,height,(i % width + 0.5F) / width,
            bgfx::getCaps()->originBottomLeft ? 1.F - y : y);
        if (slot != expected)
        {
            std::cerr << "pick mismatch at " << i % width << ',' << i / width << " expected " << expected
                      << ", got " << int(slot.value_or(99)) << '\n';
            return false;
        }
        ++hits[expected];
    }
    // Center is the fixed background gap in the original fixture; a click
    // there or outside the panel cannot select a door.
    const auto center = image[(height / 2) * width + width / 2];
    if (IsDoor(center) || renderer.PickViewportDoor(geometry,width,height,0.5F,0.5F) ||
        renderer.PickViewportDoor(geometry,width,height,-0.01F,0.5F)) return false;
    std::cout << "Display pixels match viewport door picking: " << hits[0] << "/" << hits[1] << '\n';
    return hits[0] > 0 && (!first_only || hits[1] > 0);
}
bool VerifyRigidOcclusion(const SceneGeometry& original, const std::array<float,3>& hinge)
{
    // An actual GLB-format flattened room triangle patch is submitted to
    // the GPU, in front of otherwise unchanged rendered door positions.
    auto room = original;
    const auto base = static_cast<int>(room.positions.size() / 3);
    const auto x = hinge[0], y = hinge[1] + 2.25F, z = hinge[2];
    room.positions.insert(room.positions.end(),{x,y,z-0.2F, x+1.5F,y,z-0.2F,
        x+1.5F,y,z+0.2F, x,y,z+0.2F});
    room.triangles.insert(room.triangles.end(),{base,base+1,base+2, base,base+2,base+3});
    SceneRenderer renderer;
    SceneViewportTarget target;
    constexpr std::uint16_t w = 143, h = 91;
    if (!renderer.Initialize(room,false) || !renderer.SetDoorPose(PoseFromDoorHinge(hinge,false))) return false;
    const auto blocked = Capture(renderer,target,w,h);
    if (blocked.empty() || std::any_of(blocked.begin(),blocked.end(),IsDoor)) return false;
    renderer.TrimDoorPoses(0);
    const auto without_door = Capture(renderer,target,w,h);
    if (without_door != blocked || !renderer.SetDoorPose(PoseFromDoorHinge(hinge,false))) return false;
    SceneRenderer unblocked_renderer;
    if (!unblocked_renderer.Initialize(original,false) ||
        !unblocked_renderer.SetDoorPose(PoseFromDoorHinge(hinge,false))) return false;
    const auto clear = Capture(unblocked_renderer,target,w,h);
    using Pick=SceneRenderer::ViewportPick;
    const std::array one_owner{original.triangles.size()};
    const std::array two_owners{one_owner[0],room.triangles.size()};
    auto stacked=room;
    const auto upper=static_cast<int>(stacked.positions.size()/3);
    stacked.positions.insert(stacked.positions.end(),{x,y+.5F,z-.2F, x+1.5F,y+.5F,z-.2F,
        x+1.5F,y+.5F,z+.2F, x,y+.5F,z+.2F});
    stacked.triangles.insert(stacked.triangles.end(),{upper,upper+1,upper+2, upper,upper+2,upper+3});
    // Removing the upper prop from the query must expose the lower stable
    // index. Marking the nearer patch as environment must hide the door.
    // Mark only the upper six indices selectable in the last case.
    const std::array upper_only{two_owners[1]};
    std::size_t hidden = 0;
    for (std::size_t i = 0; i < clear.size(); ++i)
    {
        if (!IsDoor(clear[i])) continue;
        const auto y_norm = (i / w + 0.5F) / h;
        const auto sx=(i%w+.5F)/w;
        const auto sy=bgfx::getCaps()->originBottomLeft ? 1.F-y_norm : y_norm;
        if (renderer.PickViewportDoor(room,w,h,sx,sy)) return false;
        const auto lower_pick=renderer.PickViewportObject(room,one_owner,w,h,sx,sy);
        const auto upper_pick=renderer.PickViewportObject(stacked,two_owners,w,h,sx,sy);
        const auto without_owner=renderer.PickViewportObject(room,upper_only,w,h,sx,sy);
        if (!lower_pick || lower_pick->kind!=Pick::Kind::StaticInstance || lower_pick->index!=0 ||
            !upper_pick || upper_pick->kind!=Pick::Kind::StaticInstance || upper_pick->index!=1 ||
            without_owner) return false;
        ++hidden;
    }
    std::cout << "Rigid mesh hides " << hidden << " formerly clickable door pixels; nearest prop ID wins overlapping depth.\n";
    return hidden > 6;
}

// The sky must not tint, occlude, or reframe the edit view. Nor may it be
// picked through empty space when the perspective preview is active.
bool VerifyPresentationBackground(const SceneGeometry& original)
{
    auto with=original;
    const auto first_component=with.positions.size(), first_index=with.triangles.size();
    const auto add=[&](const std::array<float,12>& xyz) {
        const auto k=static_cast<int>(with.positions.size()/3);
        with.positions.insert(with.positions.end(),xyz.begin(),xyz.end());
        with.triangles.insert(with.triangles.end(),{k,k+1,k+2,k,k+2,k+3});
    };
    add({-40.F,30.F,-40.F,40.F,30.F,-40.F,40.F,30.F,40.F,-40.F,30.F,40.F});
    add({-40.F,-20.F,26.F,40.F,-20.F,26.F,40.F,40.F,26.F,-40.F,40.F,26.F});
    with.background=SceneGeometry::Background{first_index,with.triangles.size(),first_component,with.positions.size()};
    with.color_ranges.push_back({first_index,with.triangles.size(),{.62F,.22F,.61F}});
    SceneRenderer bare,dressed;
    SceneViewportTarget target;
    constexpr std::uint16_t w=143,h=91;
    if (!bare.Initialize(original,false) || !dressed.Initialize(with,false)) return false;
    const auto ortho=Capture(bare,target,w,h);
    if (ortho.empty() || ortho!=Capture(dressed,target,w,h)) return false;
    const CameraPlacement camera{{0.F,3.F,-8.F},{0.F,2.F,2.F},true};
    bare.SetCamera(camera);
    dressed.SetCamera(camera);
    const auto prev=Capture(bare,target,w,h),next=Capture(dressed,target,w,h);
    if (prev.empty() || prev.size()!=next.size()) return false;
    const Pixel clear{0x26,0x34,0x45,0xff};
    const std::array starts{first_index};
    std::size_t changed=0;
    for (std::size_t i=0;i<prev.size();++i)
    {
        if (prev[i]==next[i]) continue;
        if (prev[i]!=clear) return false;
        const auto x=(i%w+.5F)/w,y=(i/w+.5F)/h;
        if (dressed.PickViewportObject(with,starts,w,h,x,bgfx::getCaps()->originBottomLeft ? 1.F-y : y))
            return false;
        ++changed;
    }
    std::cout << "Background filled " << changed << " perspective-only pixels; orthographic view and picking unchanged.\n";
    return changed>100;
}

bool VerifyStaticBaseColor(const SceneGeometry& original)
{
    auto geometry=original;
    const auto add=[&](float x) {
        const auto vertex=static_cast<int>(geometry.positions.size()/3);
        const auto index=geometry.triangles.size();
        constexpr float y=2.F;
        geometry.positions.insert(geometry.positions.end(),{x,y,-1.F, x+1.5F,y,-1.F,
            x+1.5F,y,1.F, x,y,1.F});
        // The culled first triangle ensures GPU ranges use emitted vertices,
        // not raw index counts, when there is a degenerate triangle.
        geometry.triangles.insert(geometry.triangles.end(),
            {vertex,vertex,vertex, vertex,vertex+1,vertex+2, vertex,vertex+2,vertex+3});
        return index;
    };
    const auto first=add(-3.F), second=add(2.F);
    SceneRenderer plain, color;
    SceneViewportTarget target;
    constexpr std::uint16_t w=161,h=101;
    if (!plain.Initialize(geometry,false)) return false;
    geometry.color_ranges.push_back({first,second,{.9F,.1F,.12F}});
    if (!color.Initialize(geometry,false)) return false;
    const auto previous=Capture(plain,target,w,h), changed=Capture(color,target,w,h);
    if (previous.empty() || previous.size()!=changed.size()) return false;
    const std::array starts{first,second};
    std::size_t tinted=0, other=0;
    for (std::size_t i=0; i<previous.size(); ++i)
    {
        const auto x=(i%w+.5F)/w,y=(i/w+.5F)/h;
        const auto hit=color.PickViewportObject(geometry,starts,w,h,x,bgfx::getCaps()->originBottomLeft ? 1.F-y : y);
        if (hit && hit->index==1) ++other;
        if (previous[i]==changed[i]) continue;
        if (!hit || hit->index!=0 || changed[i][0]<=previous[i][0]) return false;
        ++tinted;
    }
    std::cout << "Base color changed " << tinted << " selected-object pixels, left " << other
        << " other-instance pixels and all environment pixels untouched.\n";
    return tinted>6 && other>6;
}

bool VerifyStaticTexture(const SceneGeometry& geometry)
{
    SceneRenderer textured, fallback;
    SceneViewportTarget viewport;
    auto unpainted=geometry;
    unpainted.texture_ranges.clear();
    constexpr std::uint16_t w=127,h=101;
    if (!textured.Initialize(geometry,false) || !fallback.Initialize(unpainted,false)) return false;
    const auto texture=Capture(textured,viewport,w,h), plain=Capture(fallback,viewport,w,h);
    if (texture.empty() || texture.size()!=plain.size() || texture!=Capture(textured,viewport,w,h)) return false;
    const Pixel background{0x26,0x34,0x45,0xff};
    std::array<std::size_t,3> dominant{};
    for (std::size_t i=0;i<texture.size();++i)
    {
        if ((texture[i]==background)!=(plain[i]==background)) return false;
        if (texture[i]==background) continue;
        const auto& pixel=texture[i];
        for (unsigned c=0;c<3;++c)
            if (pixel[c]>90 && pixel[(c+1)%3]<24 && pixel[(c+2)%3]<24) ++dominant[c];
    }
    std::cout << "Embedded static texture: " << dominant[0] << " red, " << dominant[1]
        << " green, " << dominant[2] << " blue pixels; identical opaque silhouette and stable repeat capture.\n";
    return std::ranges::all_of(dominant,[](auto n){return n>10;});
}

bool VerifyStaticMips(const SceneGeometry& fixture,const SceneGeometry& close,const SceneGeometry& alpha)
{
    if (fixture.texture_ranges.size()!=1 || close.texture_ranges.size()!=1 || alpha.texture_ranges.size()!=1) return false;
    auto make=[&](int mode,float tiles) {
        SceneGeometry g;
        g.positions={-4,0,-4,-4,0,4,0,0,4,0,0,-4,0,0,-4,0,0,4,4,0,4,4,0,-4};
        g.triangles={0,1,2,0,2,3,4,5,6,4,6,7};
        for (int side=0;side<2;++side)
        {
            auto range=fixture.texture_ranges.front();
            range.paint={std::size_t(side*6),std::size_t(side*6+6),{1,1,1}};
            const float start=side*tiles,end=start+tiles;
            using UV=std::array<float,2>;
            range.corners=std::make_shared<std::vector<UV>>(std::initializer_list<UV>{
                {start,0},{start,tiles*2},{end,tiles*2},{start,0},{end,tiles*2},{end,0}});
            range.u=range.v=SceneGeometry::Wrap::Repeat;
            range.nearest_min=true;range.nearest_mag=true;
            range.mipmaps=mode==1 || (mode==2 && side==1);
            range.nearest_mip=false;
            g.texture_ranges.push_back(std::move(range));
        }
        return g;
    };
    auto old=make(0,8),filtered=make(1,8),mixed=make(2,8);
    // The mixed geometry references exactly the same embedded image with
    // different declared mip modes. A cache keyed only on image fails.
    SceneRenderer a,b,c;
    SceneViewportTarget target;
    constexpr std::uint16_t w=160,h=120;
    if (!a.Initialize(old,false) || !b.Initialize(filtered,false) || !c.Initialize(mixed,false)) return false;
    Image ap,bp;
    std::uint64_t old_change=0,new_change=0;
    std::size_t samples=0,matching=0,distinct=0;
    for (unsigned frame=0;frame<8;++frame)
    {
        const float dx=frame*.017F;
        const CameraPlacement camera{{dx,6,-3},{dx,0,0},true};
        a.SetCamera(camera);b.SetCamera(camera);c.SetCamera(camera);
        const auto ai=Capture(a,target,w,h),bi=Capture(b,target,w,h),ci=Capture(c,target,w,h);
        if (ai.size()!=std::size_t(w)*h || ai.size()!=bi.size() || ai.size()!=ci.size()) return false;
        for (int side=0;side<2;++side)
        {
            const auto pos=a.ProjectViewport(w,h,{side==0?-1.5F:1.5F,0,0});
            if (!pos) return false;
            int cx=int((*pos)[0]*w),cy=int((*pos)[1]*h);
            // Vulkan readback and ProjectViewport share the top-left origin.
            if (cx<8 || cy<8 || cx>=w-8 || cy>=h-8) return false;
            for (int y=cy-6;y<=cy+6;++y)
                for (int x=cx-6;x<=cx+6;++x)
                {
                    const auto k=std::size_t(y)*w+x;
                    ++samples;
                    matching+=ci[k]==(side==0?ai[k]:bi[k]);
                    distinct+=ai[k]!=bi[k];
                    if (frame)
                    {
                        old_change+=std::abs(int(ai[k][0])-ap[k][0]);
                        new_change+=std::abs(int(bi[k][0])-bp[k][0]);
                    }
                }
        }
        ap=ai;bp=bi;
    }
    // Magnification must be identical to level zero, including both alpha
    // and RGB, rather than applying an unconditional blur.
    auto close_mip=close;close_mip.texture_ranges[0].mipmaps=true;
    SceneRenderer ca,cb;
    if (!ca.Initialize(close,false) || !cb.Initialize(close_mip,false))return false;
    const auto close_a=Capture(ca,target,w,h),close_b=Capture(cb,target,w,h);
    const bool close_exact=!close_a.empty() && close_a==close_b;
    // A single RGBA image shared by an opaque and BLEND material must have
    // distinct mip policies. Red opaque / green invisible checker averages
    // yellow for the opaque half and only red at 50% coverage for BLEND.
    auto alpha_mix=make(1,8);
    for (auto& range : alpha_mix.texture_ranges) range.image=alpha.texture_ranges.front().image;
    alpha_mix.texture_ranges[1].paint.blended=true;
    const auto base=int(alpha_mix.positions.size()/3);
    const auto first=alpha_mix.triangles.size();
    alpha_mix.positions.insert(alpha_mix.positions.end(),{-4,-.1F,-4,-4,-.1F,4,4,-.1F,4,4,-.1F,-4});
    alpha_mix.triangles.insert(alpha_mix.triangles.end(),{base,base+1,base+2,base,base+2,base+3});
    alpha_mix.color_ranges.push_back({first,alpha_mix.triangles.size(),{0,0,1}});
    SceneRenderer ar;
    if (!ar.Initialize(alpha_mix,false))return false;
    ar.SetCamera({{0,6,-3},{0,0,0},true});
    const auto ai=Capture(ar,target,w,h);
    if (ai.size()!=std::size_t(w)*h)return false;
    std::array<Pixel,2> colors{};
    for (int side=0;side<2;++side)
    {
        const auto xy=ar.ProjectViewport(w,h,{side==0?-1.5F:1.5F,0,0});
        if (!xy)return false;
        const auto x=unsigned((*xy)[0]*w),y=unsigned((*xy)[1]*h);
        if (x>=w || y>=h)return false;
        colors[side]=ai[std::size_t(y)*w+x];
    }
    const bool alpha_correct=colors[0][0]>40 && colors[0][1]>40 && colors[0][2]<5 &&
        colors[1][0]>40 && colors[1][1]<5 && colors[1][2]>40;
    std::cout<<"Opaque RGBA mip "<<int(colors[0][0])<<','<<int(colors[0][1])<<','<<int(colors[0][2])
             <<"; alpha-weighted blend "<<int(colors[1][0])<<','<<int(colors[1][1])<<','<<int(colors[1][2])<<'\n';
    std::cout<<"Static minification: "<<samples<<" samples, mixed-cache matched "<<matching
             <<", different from level zero "<<distinct<<", temporal RGB delta "<<old_change
             <<" -> "<<new_change<<", magnification exact="<<close_exact<<"\n";
    return matching==samples && distinct>samples/3 && old_change>1000 &&
           new_change*10<old_change && close_exact && alpha_correct;
}

bool VerifyStaticBlend(const SceneGeometry::TextureRange* fixture=nullptr)
{
    const auto capture=[fixture](bool overlay,float height,float alpha,bool blended,float u=0.25F) {
        SceneGeometry g;
        const auto quad=[&](float size,float y,std::array<float,3> color,float opacity,bool blend) {
            const auto base=static_cast<int>(g.positions.size()/3);
            const auto first=g.triangles.size();
            g.positions.insert(g.positions.end(),{-size,y,-size,size,y,-size,size,y,size,-size,y,size});
            g.triangles.insert(g.triangles.end(),{base,base+2,base+1,base,base+3,base+2});
            g.color_ranges.push_back({first,g.triangles.size(),color,opacity,blend});
        };
        quad(2.F,0.F,{0.F,0.F,1.F},1.F,false);
        if (overlay)
        {
            quad(1.F,height,{1.F,0.F,0.F},alpha,blended);
            if (fixture)
            {
                auto texture=*fixture;
                texture.paint=g.color_ranges.back();
                texture.paint.linear_rgb={1.F,1.F,1.F};
                texture.corners=std::make_shared<const std::vector<std::array<float,2>>>(
                    6,std::array<float,2>{u,0.25F});
                g.color_ranges.pop_back();
                g.texture_ranges.push_back(std::move(texture));
            }
        }
        SceneRenderer renderer;
        SceneViewportTarget viewport;
        return renderer.Initialize(g,false) ? Capture(renderer,viewport,127,101) : Image{};
    };
    const auto base=capture(false,0.F,0.F,false);
    const auto solid=capture(true,0.1F,1.F,false);
    // The texture fixture independently supplies 128/255 alpha in its red texels.
    const auto input_alpha=fixture ? 1.F : 0.5F;
    const auto mixed=capture(true,0.1F,input_alpha,true);
    if (base.empty() || solid.size()!=base.size() || mixed.size()!=base.size() ||
        capture(true,-0.1F,input_alpha,true)!=base ||
        (fixture && capture(true,0.1F,1.F,true,0.75F)!=base) ||
        capture(true,0.1F,0.F,true)!=base ||
        capture(true,0.1F,input_alpha,true)!=mixed) return false;
    std::size_t blended_pixels=0;
    for (std::size_t i=0;i<base.size();++i)
    {
        if (base[i]==solid[i]) { if (mixed[i]!=base[i]) return false; continue; }
        for (unsigned c=0;c<3;++c)
            if (std::abs(2*int(mixed[i][c])-int(base[i][c])-int(solid[i][c]))>2) return false;
        if (mixed[i][3]!=base[i][3]) return false;
        ++blended_pixels;
    }
    std::cout << (fixture ? "Static image alpha: " : "Static material alpha: ") << blended_pixels
        << " half-alpha pixels; zero alpha, occluded and repeat controls exact.\n";
    return blended_pixels>50;
}

bool VerifyAuthoredFacadeGlass(const SceneGeometry& geometry)
{
    // Keep the real facade and its opaque interior behind the authored glass.
    // Zero-opacity and fully opaque controls change only the glass material.
    auto clear=geometry, solid=geometry;
    std::array<float,3> focus{}, normal{};
    float best_area=0.F;
    std::size_t triangles=0;
    const auto point=[&](std::size_t index) {
        const auto i=3*static_cast<std::size_t>(geometry.triangles.at(index));
        return std::array{geometry.positions.at(i),geometry.positions.at(i+1),geometry.positions.at(i+2)};
    };
    for(std::size_t range=0;range<geometry.color_ranges.size();++range)
    {
        const auto& paint=geometry.color_ranges[range];
        if(!paint.blended) continue;
        if(!(paint.alpha>0.F && paint.alpha<1.F)) return false;
        clear.color_ranges[range].alpha=0.F;
        solid.color_ranges[range].alpha=1.F;
        for(auto i=paint.first_index;i+2<paint.end_index;i+=3)
        {
            ++triangles;
            const auto a=point(i),b=point(i+1),c=point(i+2);
            const std::array u{b[0]-a[0],b[1]-a[1],b[2]-a[2]},v{c[0]-a[0],c[1]-a[1],c[2]-a[2]};
            const std::array n{u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]};
            const float area2=n[0]*n[0]+n[1]*n[1]+n[2]*n[2];
            if(area2<=best_area || n[1]*n[1]>0.1F*area2) continue;
            best_area=area2;
            for(unsigned k=0;k<3;++k) { focus[k]=(a[k]+b[k]+c[k])/3.F; normal[k]=n[k]/std::sqrt(area2); }
        }
    }
    if(triangles!=295 || best_area==0.F ||
        std::ranges::any_of(geometry.texture_ranges,[](const auto& t){return t.paint.blended;})) return false;

    SceneRenderer hidden, authored, opaque;
    SceneViewportTarget viewport;
    if(!hidden.Initialize(clear,false) || !authored.Initialize(geometry,false) ||
        !opaque.Initialize(solid,false)) return false;
    std::size_t mixed_total=0, control_total=0;
    for(const float side : {1.F,-1.F})
    {
        CameraPlacement camera{focus,focus,true};
        for(unsigned k=0;k<3;++k) camera.eye[k]+=side*4.F*normal[k];
        hidden.SetCamera(camera); authored.SetCamera(camera); opaque.SetCamera(camera);
        const auto base=Capture(hidden,viewport,256,192);
        const auto mix=Capture(authored,viewport,256,192);
        const auto full=Capture(opaque,viewport,256,192);
        if(base.empty() || base.size()!=mix.size() || mix.size()!=full.size() ||
            mix!=Capture(authored,viewport,256,192)) return false;
        for(std::size_t i=0;i<base.size();++i)
        {
            if(base[i]==full[i]) { if(mix[i]!=base[i]) return false; ++control_total; continue; }
            // Real modeled thickness can submit front and back panes; require
            // intermediate pixels without assuming a single layer at each ray.
            if(mix[i]==base[i] || mix[i]==full[i]) continue;
            for(unsigned k=0;k<3;++k)
                if(int(mix[i][k])<std::min(base[i][k],full[i][k])-1 ||
                    int(mix[i][k])>std::max(base[i][k],full[i][k])+1) return false;
            if(mix[i][3]!=base[i][3]) return false;
            ++mixed_total;
        }
    }
    std::cout << "Authored facade: " << triangles << " glass triangles, " << mixed_total
        << " intermediate pixels and " << control_total << " unchanged pixels over opposed angles.\n";
    return mixed_total>100 && control_total>100;
}

bool Verify(NativeEditSession& edit)
{
    SceneViewportTarget target;
    SceneRenderer renderer;
    const auto& project = edit.Project();
    const auto door = std::find_if(project.bricks.begin(), project.bricks.end(),
        [](const ProjectBrick& brick) { return brick.id == "fate.door.basic"; });
    if (door == project.bricks.end() || !edit.SelectStep(door - project.bricks.begin()) ||
        !renderer.Initialize(project.geometry, false)) return false;

    const auto original = door->position;
    const auto draw = [&](std::uint16_t w, std::uint16_t h)
    {
        if (!renderer.SetDoorPose(PoseFromDoorHinge(door->position, false))) return Image{};
        return Capture(renderer, target, w, h);
    };

    const auto wide = draw(143, 91);
    const auto previous = target.Framebuffer();
    if (!HasProjectGeometry(wide, 143, 91) || !PickMatchesImage(renderer,project.geometry,wide,143,91) || wide != draw(143, 91) ||
        bgfx::isValid(renderer.SubmitViewport(target, 0, 91)) ||
        target.Framebuffer().idx != previous.idx) return false;

    const auto portrait = draw(97, 137);
    if (target.Framebuffer().idx == previous.idx || !HasProjectGeometry(portrait, 97, 137) || !PickMatchesImage(renderer,project.geometry,portrait,97,137)) return false;
    auto moved = original;
    moved[0] -= 0.9F;
    if (!edit.MoveSelected(moved)) return false;
    const auto changed = draw(97, 137);
    if (!HasProjectGeometry(changed, 97, 137) || !DoorTranslated(portrait, changed, 97)) return false;
    if (!edit.Undo() || draw(97, 137) != portrait) return false;
    // Independent concrete scene-ink control. A real visible door must
    // change when scene ink itself is disabled; the actor-only diagnostic
    // switch must not touch even one actual scene pixel in this fixture.
    if(!project.anime_ramp)return false;
    renderer.SetAnimeProfile(&*project.anime_ramp);
    if(!renderer.SetAnimeEnabled(true))return false;
    renderer.SetOutlineEnabled(false);
    const auto uninked=draw(143,91);
    renderer.SetOutlineEnabled(true);
    const auto inked=draw(143,91);
    if(uninked.empty()||inked.empty()||uninked==inked)return false;
    renderer.SetActorOutlineReviewEnabled(false);
    if(!renderer.OutlineEnabled()||draw(143,91)!=inked)return false;
    renderer.SetActorOutlineReviewEnabled(true);
    if(draw(143,91)!=inked)return false;
    std::cout<<"Actor-only outline review leaves actual visible door/scene ink pixels exactly unchanged.\n";
    renderer.SetOutlineEnabled(false);
    renderer.SetAnimeEnabled(false);
    return draw(143, 91) == wide && VerifyRigidOcclusion(project.geometry, original);
}
bool VerifyTwoDoors(NativeEditSession& edit,const char* path)
{
    const auto& project = edit.Project();
    if (project.bricks.size() != 2 || !edit.SelectStep(1)) return false;
    SceneRenderer renderer;
    SceneViewportTarget target;
    constexpr std::uint16_t width = 216,height = 144;
    const auto first = project.bricks[0].position, second = project.bricks[1].position;
    if (!renderer.Initialize(project.geometry,false) || !renderer.SetDoorPose(PoseFromDoorHinge(first,false),0)) return false;
    const auto baseline = Capture(renderer,target,width,height);
    if (!renderer.SetDoorPose(PoseFromDoorHinge(second,false),1)) return false;
    const auto before = Capture(renderer,target,width,height);
    if (baseline.empty() || !PickMatchesImage(renderer,project.geometry,before,width,height,&baseline)) return false;
    auto changed = second;
    changed[2] += 0.65F;
    if (!edit.MoveSelected(changed) || !renderer.SetDoorPose(PoseFromDoorHinge(changed,false),1)) return false;
    const auto after = Capture(renderer,target,width,height);
    if (baseline.empty() || before.size() != baseline.size() || after.size() != baseline.size()) return false;
    std::size_t primary = 0, added = 0, changed_pixels = 0;
    for (std::size_t i = 0; i < baseline.size(); ++i)
    {
        if (IsDoor(baseline[i]))
        {
            ++primary;
            if (baseline[i] != before[i] || baseline[i] != after[i]) return false;
        }
        added += IsDoor(before[i]) && !IsDoor(baseline[i]);
        changed_pixels += before[i] != after[i];
    }
    if (primary < 10 || added < 10 || changed_pixels < 10 ||
        !edit.Undo() || !renderer.SetDoorPose(PoseFromDoorHinge(second,false),1) ||
        Capture(renderer,target,width,height) != before || !edit.Redo()) return false;
    std::string error;
    if (!edit.Save(error)) return false;
    const auto reopened = NativeEditSession::Open(path,error);
    if (!reopened || reopened->Project().bricks[0].position != first ||
        reopened->Project().bricks[1].position != changed) return false;
    std::cout << "Two rendered doors: " << primary << " primary pixels unchanged, " << added
              << " second-door pixels, " << changed_pixels << " changed by editing door 1 only.\n";
    return true;
}

}

static bool VerifyCoverage(const NativeProject& project)
{
    SceneRenderer renderer;
    SceneViewportTarget viewport;
    constexpr std::uint16_t w=191,h=127;
    if (project.bricks.empty() || !renderer.Initialize(project.geometry,false) ||
        !renderer.SetDoorPose(PoseFromDoorHinge(project.bricks.front().position,false))) return false;
    renderer.SetCamera({{12.F,13.F,13.F},{4.5F,0.F,4.5F},true});
    const auto basic = Capture(renderer,viewport,w,h);
    renderer.SetViewportSamples(4);
    const auto resolved = Capture(renderer,viewport,w,h);
    if (basic.empty() || resolved.size()!=basic.size() || Capture(renderer,viewport,w,h)!=resolved) return false;
    std::vector<Pixel> flat_palette;
    for (const auto& pixel : basic)
        if (std::ranges::find(flat_palette,pixel) == flat_palette.end()) flat_palette.push_back(pixel);
    std::size_t intermediate=0, away_from_edge=0, changed=0;
    for (std::size_t i=0;i<basic.size();++i)
    {
        if (basic[i]==resolved[i]) continue;
        ++changed;
        if (std::ranges::find(flat_palette,resolved[i]) != flat_palette.end()) continue;
        ++intermediate;
        const int x=i%w,y=i/w;
        bool near_edge=false;
        for (int dy=-1;dy<=1;++dy)
            for (int dx=-1;dx<=1;++dx)
            {
                if (x+dx<0 || x+dx>=w || y+dy<0 || y+dy>=h) continue;
                near_edge |= basic[static_cast<std::size_t>(y+dy)*w+x+dx]!=basic[i];
            }
        away_from_edge += !near_edge;
    }
    renderer.SetViewportSamples(1);
    const bool restored = Capture(renderer,viewport,w,h)==basic;
    std::cout << "Actual scene 4x resolve: " << changed << " changed pixels, " << intermediate
        << " intermediate edge colors, " << away_from_edge << " away from base edges; 1x restored=" << restored << '\n';
    return intermediate>60 && away_from_edge*10<intermediate && restored;
}

static bool VerifyEmptyViewport(const NativeProject& loaded)
{
    SceneViewportTarget viewport;
    SceneRenderer blank, environment;
    const auto start = NativeEditSession::StartScreen();
    const auto& project = start.Project();
    constexpr std::uint16_t w = 160, h = 96;
    if (!project.empty_scene || !blank.Initialize(project.geometry, false, project.empty_scene) ||
        !environment.Initialize(loaded.geometry, false))
        return false;

    const auto before = Capture(blank, viewport, w, h);
    const auto with_asset = Capture(environment, viewport, w, h);
    const auto cleared = Capture(blank, viewport, w, h);
    constexpr Pixel background{0x26, 0x34, 0x45, 0xff};
    if (before.size() != std::size_t(w)*h || with_asset.size() != before.size() ||
        !std::ranges::all_of(before, [&](const auto& pixel) { return pixel == background; }) ||
        cleared != before)
        return false;
    const auto geometry_pixels = std::ranges::count_if(with_asset,
        [&](const auto& pixel) { return pixel != background; });
    std::cout << "Real Vulkan editor viewport: blank clear, " << geometry_pixels
              << " environment pixels, blank cleared again on the same target.\n";
    return geometry_pixels > 100;
}

bool VerifyBackgroundEdit(NativeEditSession& edit,const char* path)
{
    std::string error;
    const auto found=std::ranges::find_if(edit.Project().static_instances,
        [](const auto& instance) {return instance.presentation_background;});
    if (found==edit.Project().static_instances.end() || found->mesh_collision ||
        !edit.Project().geometry.background) return false;
    const auto id=found->id;
    const auto position=found->position;
    const auto yaw=found->yaw_degrees;
    const auto scale=found->uniform_scale;
    if (edit.SetStaticInstanceMeshCollision(id,true,error) || error.empty() ||
        edit.DuplicateStaticInstance(id,error) || error.empty()) return false;
    if (!edit.TransformStaticInstance(id,position,15.F,scale,error) ||
        !edit.Undo(&error) || !edit.Redo(&error) || !edit.Save(error)) return false;
    auto reopened=NativeEditSession::Open(path,error);
    if (!reopened || !reopened->Project().geometry.background) return false;
    const auto saved=std::ranges::find(reopened->Project().static_instances,id,&NativeStaticInstance::id);
    if (saved==reopened->Project().static_instances.end() || !saved->presentation_background ||
        saved->mesh_collision || saved->yaw_degrees!=15.F) return false;
    if (!reopened->TransformStaticInstance(id,position,yaw,scale,error) || !reopened->Save(error)) return false;
    std::cout << "Background rejects collision and duplicate; transform, undo/redo and cold reopen preserve its role.\n";
    return true;
}

int main(int argc, char** argv)
{
    const bool static_blend=argc==2 && std::string_view(argv[1])=="--static-blend";
    const bool two = argc == 3 && std::string_view(argv[2]) == "--two-door-staged";
    const bool coverage = argc == 3 && std::string_view(argv[2]) == "--coverage";
    const bool empty = argc == 3 && std::string_view(argv[2]) == "--empty";
    const bool facade_glass=argc==3 && std::string_view(argv[2])=="--authored-facade-glass";
    const bool texture_blend=argc==3 && std::string_view(argv[2])=="--static-texture-blend";
    const bool texture_mips=argc==5 && std::string_view(argv[2])=="--static-texture-mips";
    const bool static_texture=texture_mips || facade_glass || texture_blend || (argc == 3 && std::string_view(argv[2]) == "--static-texture");
    const bool background=argc==3 && std::string_view(argv[2])=="--background-editor";
    if (argc != 2 && !two && !coverage && !empty && !static_texture && !background) return 1;
    std::string error;
    auto geometry=static_texture ? LoadGlbGeometry(argv[1],error) : std::nullopt;
    auto close=texture_mips ? LoadGlbGeometry(argv[3],error) : std::nullopt;
    auto alpha=texture_mips ? LoadGlbGeometry(argv[4],error) : std::nullopt;
    auto edit=(static_texture || static_blend) ? std::nullopt : NativeEditSession::Open(argv[1], error);
    if (!static_blend && !geometry && !edit)
    {
        std::cerr << error << '\n';
        return 1;
    }

    if (background) return VerifyBackgroundEdit(*edit,argv[1]) ? 0 : 1;
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = 0;
    init.swapChain.height = 0;
    if (!bgfx::init(init))
    {
        std::cerr << "headless Vulkan could not initialize\n";
        return 1;
    }
    const bool ok = bgfx::getRendererType() == init.type && (texture_mips ? geometry && close && alpha && VerifyStaticMips(*geometry,*close,*alpha) : static_blend ? VerifyStaticBlend() : facade_glass ? VerifyAuthoredFacadeGlass(*geometry) : texture_blend ? geometry->texture_ranges.size()==1 && geometry->texture_ranges.front().paint.blended &&
            VerifyStaticBlend(&geometry->texture_ranges.front()) : static_texture ? VerifyStaticTexture(*geometry) :
         empty ? VerifyEmptyViewport(edit->Project()) : coverage ? VerifyCoverage(edit->Project()) :
         two ? VerifyTwoDoors(*edit,argv[1]) : Verify(*edit) && VerifyStaticBaseColor(edit->Project().geometry) && VerifyPresentationBackground(edit->Project().geometry));
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::shutdown();
    if (!ok) std::cerr << "Fate project viewport pixel or lifecycle verification failed\n";
    if (ok && !two && !coverage && !empty && !static_texture && !static_blend) std::cout << "Fate project viewport: wide/portrait, edited door, undo and exact resize round trip\n";
    return ok ? 0 : 1;
}
