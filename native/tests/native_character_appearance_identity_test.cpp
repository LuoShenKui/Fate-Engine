#include "native_character_identity.h"
#include "character_iris_palette_rgb.h"
#include <array>
#include <iostream>
#include <limits>

namespace {
SkinnedCharacter Fixture()
{
    SkinnedCharacter a;
    a.images={{"hair","image/png",{1}},{"brow","image/png",{1}},{"iris","image/png",{1}},{"clip","image/png",{1}}};
    a.textures.resize(4);
    for(std::uint32_t i=0;i<a.textures.size();++i)a.textures[i].image=i;
    a.materials.resize(4);
    for(std::uint32_t i=0;i<a.materials.size();++i){
        auto& m=a.materials[i];m.base_color={.2F,.2F,.2F,.8F};m.base_texture=i;m.alpha=CharacterMaterial::Alpha::Mask;
        m.alpha_cutoff=.3F;SkinnedPrimitive primitive{};primitive.mesh=i;primitive.material=i;a.primitives.push_back(primitive);
    }
    a.materials[0].semantic="Hair";a.materials[1].semantic="Generic";a.materials[1].region="Line";
    a.materials[2].semantic="Eye";a.materials[3].semantic="Hair";
    a.materials[0].hair_image=0; a.materials[0].hair_highlight_tint={.15F,.3F,.4F};
    CharacterAppearanceRecipe r{};r.mesh=0;r.iris_material=2;r.iris_image=2;
    r.hair_and_brow.push_back(CharacterAppearanceSlot{0,{.4F,.1F,.05F},{.6F,.6F,.7F},std::array{.5F,.2F,.1F},std::array{.8F,.8F,.9F},false});
    r.hair_and_brow.push_back(CharacterAppearanceSlot{1,{.25F,.1F,.05F},{.3F,.3F,.4F},std::nullopt,std::nullopt,true});
    a.appearance_identity=r;return a;
}
bool fail(const char* reason){std::cerr<<reason<<'\n';return false;}
bool Test()
{
    std::string e;auto a=Fixture();if(!ValidateCharacterAppearanceRecipe(a,*a.appearance_identity,e))return fail(e.c_str());
    auto shape=[](std::string_view t,float w){return CharacterIdentityShape{0,std::string(t),w};};
    auto neutral=a;
    std::array z{shape(HairChestnutIdentityTarget,0.F),shape(IrisTealIdentityTarget,0.F)};
    if(!ApplyCharacterIdentityShapes(neutral,z,e)||neutral.materials[0].base_color!=a.materials[0].base_color||
       neutral.materials[2].texture_palette)return fail("zero not a no-op");
    std::array mix{shape(HairChestnutIdentityTarget,.5F),shape(IrisVioletIdentityTarget,1.F)};
    if(!ApplyCharacterIdentityShapes(a,mix,e))return fail(e.c_str());
    if(a.materials[0].base_color!=std::array{.3F,.15F,.125F,.8F}||
       a.materials[0].hair_highlight_tint!=std::array{.325F,.25F,.25F}||
       a.materials[3].base_color!=std::array{.2F,.2F,.2F,.8F}||
       a.materials[2].texture_palette!=CharacterIrisPalette{CharacterIrisPalette::Hue::Violet,1.F})return fail("slot isolation or interpolation");
    auto b=Fixture();
    std::array conflict{shape(HairChestnutIdentityTarget,.5F),shape(HairSilverIdentityTarget,.5F)};
    if(ApplyCharacterIdentityShapes(b,conflict,e)||b.materials[0].base_color!=Fixture().materials[0].base_color)
        return fail("mutually exclusive hair, atomic rollback");
    std::array invalid{shape(IrisTealIdentityTarget,std::numeric_limits<float>::quiet_NaN())};
    if(ApplyCharacterIdentityShapes(b,invalid,e))return fail("invalid strength accepted");
    b.materials[3].base_texture=2;
    if(ValidateCharacterAppearanceRecipe(b,*b.appearance_identity,e))return fail("shared iris image accepted");
    b=Fixture();b.materials[0].hair_image=2;
    if(ValidateCharacterAppearanceRecipe(b,*b.appearance_identity,e))return fail("shared mask image accepted");
    b=Fixture();b.appearance_identity.reset();
    if(ApplyCharacterIdentityShapes(b,mix,e))return fail("unsigned palette accepted");
    // Gold, black pupil, white glint, cool shadow, transparent warm pixel.
    const std::array<std::uint8_t,20> pixels{208,143,82,255,15,12,19,255,245,245,245,255,60,40,80,173,208,143,82,0};
    auto x=pixels;auto y=pixels;auto zero=pixels;
    if(!ApplyCharacterIrisPaletteRgb(x,{CharacterIrisPalette::Hue::Teal,1})||
       !ApplyCharacterIrisPaletteRgb(y,{CharacterIrisPalette::Hue::Violet,.5F})||
       !ApplyCharacterIrisPaletteRgb(zero,{CharacterIrisPalette::Hue::Violet,0})||zero!=pixels)
        return fail("iris transform failed");
    if(x[1]<=x[0]||x[3]!=255||std::equal(x.begin(),x.begin()+3,pixels.begin())||
       !std::equal(x.begin()+4,x.end(),pixels.begin()+4)||
       !std::equal(y.begin()+3,y.end(),pixels.begin()+3))return fail("warm RGB/alpha/shadow isolation failed");
    // Actual original Fate atlas samples: saturated iris blue, dark pupil,
    // cool shaded sclera, bright catchlight and a transparent colored sample.
    const std::array<std::uint8_t,20> original{20,57,127,255,3,4,10,255,186,201,230,255,252,252,255,255,20,57,127,0};
    using Hue=CharacterIrisPalette::Hue;
    for(auto hue:{Hue::OriginalTeal,Hue::OriginalViolet,Hue::OriginalAmber}){
        auto changed=original;
        if(!ApplyCharacterIrisPaletteRgb(changed,{hue,1.F})||
            std::equal(changed.begin(),changed.begin()+3,original.begin())||
            !std::equal(changed.begin()+3,changed.end(),original.begin()+3))
            return fail("Original blue iris or protected sclera/pupil/alpha failed");
    }
    auto original_zero=original;
    if(!ApplyCharacterIrisPaletteRgb(original_zero,{Hue::OriginalTeal,0.F})||original_zero!=original)
        return fail("Original zero weight not exact");
    const std::array<std::uint8_t,16> hair{19,9,7,255,40,20,12,255,64,40,26,255,40,20,12,0};
    for(auto hue:{Hue::OriginalHairBlack,Hue::OriginalHairHoney,Hue::OriginalHairSilver}){
        auto changed=hair;
        if(!ApplyCharacterTexturePaletteRgb(changed,{hue,1.F})||
            !(changed[0]<changed[4]&&changed[4]<changed[8])||
            changed[3]!=hair[3]||changed[7]!=hair[7]||changed[11]!=hair[11]||
            !std::equal(changed.begin()+12,changed.end(),hair.begin()+12))return fail("Original hair pigment value or alpha failed");
    }
    // Actual original body atlas values: white cloth, navy leggings,
    // warm skin lane and transparent skin. Only the warm opaque sample
    // changes under a skin multiplier, and alpha is never modified.
    const std::array<std::uint8_t,16> body{207,213,227,255,24,33,56,255,245,214,194,255,245,214,194,0};
    for(auto hue:{Hue::OriginalSkinWarm,Hue::OriginalSkinBronze}){
        auto changed=body;
        if(!ApplyCharacterTexturePaletteRgb(changed,{hue,1.F})||
            !std::equal(changed.begin(),changed.begin()+8,body.begin())||
            std::equal(changed.begin()+8,changed.begin()+11,body.begin()+8)||
            !std::equal(changed.begin()+11,changed.end(),body.begin()+11))return fail("Original skin atlas clothing or alpha changed");
    }
    std::cout<<"Signed appearance palette: seven positive/negative feature gates; alpha and protected iris pixels exact.\n";
    return true;
}}
int main(){return Test()?0:1;}
