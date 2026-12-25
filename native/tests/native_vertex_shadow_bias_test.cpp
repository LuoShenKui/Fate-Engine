#include "native_skinned_character.h"
#include <array>
#include <iostream>
#include <string_view>

int main(int argc,char** argv)
{
    if (argc!=3) return 2;
    const std::string_view mode=argv[2];
    std::string error;
    const auto asset=LoadSkinnedCharacter(argv[1],error);
    if (mode=="reject") return !asset&&!error.empty()?0:1;
    if (!asset||asset->primitives.size()!=2) { std::cerr<<error<<'\n';return 3; }
    constexpr std::array<float,3> painted{-.75F,0.F,.75F},other{.5F,.25F,-.5F};
    const auto& a=asset->primitives[0];const auto& b=asset->primitives[1];
    if ((mode=="split")!=(a.vertex_stream!=b.vertex_stream)) return 4;
    for (std::size_t p=0;p<2;++p)
    {
        const auto& primitive=asset->primitives[p];
        if (primitive.has_shadow_bias!=(mode!="neutral")) return 5;
        const auto& stream=asset->vertex_streams.at(primitive.vertex_stream);
        if (stream.size()!=3) return 6;
        for (std::size_t i=0;i<stream.size();++i)
        {
            const auto expected=mode=="neutral"?0.F:(mode=="split"&&p==1?other[i]:painted[i]);
            if (stream[i].shadow_bias!=expected || stream[i].outline_vertex_alpha!=1.F) return 7;
            const auto blended=BlendCharacterVertex(*asset,primitive,i,{});
            if (!blended||blended->shadow_bias!=expected||blended->position!=stream[i].position||
                blended->weights!=stream[i].weights||blended->joints!=stream[i].joints||
                blended->outline_vertex_alpha!=stream[i].outline_vertex_alpha) return 8;
        }
    }
    std::cout<<"Vertex shadow bias and geometry identity verified: "<<mode<<'\n';
    return 0;
}
