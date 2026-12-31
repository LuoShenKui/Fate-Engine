#include "native_project_v2_audit.h"
#include "native_project.h"
#include "native_project_files.h"
#include <iostream>
#include <string_view>
struct Observer final:NativeProjectFileAccess {
    unsigned reads{};
    void BeforeRead(const std::filesystem::path&)override{}
    void AfterRead(const std::filesystem::path&,std::string_view)override{++reads;}
};
int main(int argc,char** argv)
{
    if(argc!=4)return 2;
    std::string error;NativeProjectSource source;
    if(std::string_view(argv[1])=="legacy"){
        const auto p=LoadNativeProject(argv[2],error);
        if(!p){std::cerr<<error<<'\n';return 1;}
        std::cout<<"Legacy v1 decode passed\n";return 0;
    }
    // Independent fixture witness for genuinely valid legacy garment
    // variants before the stricter new physical capability rejects them.
    if(std::string_view(argv[1])=="legacy-garment-review"){
        const auto p=LoadNativeProject(argv[2],error);
        if(!p||!p->character){std::cerr<<error<<'\n';return 1;}
        const auto& contacts=p->character->garment_contacts;
        const auto expected=std::string_view(argv[3]);
        if((expected=="non-jolt"&&contacts.size()==1&&!contacts[0].jolt_cloth)||
            (expected=="none"&&contacts.empty())){
            std::cout<<"Actual legacy garment inventory verified\n";return 0;
        }
        std::cerr<<"Legacy garment inventory differs from explicit fixture expectation\n";return 1;
    }
    if(std::string_view(argv[1])!="audit")return 2;
    const auto refused=[&]{return error.find("Fate Project: unsupported version")!=std::string::npos;};
    if(LoadNativeProject(argv[2],error)||!refused()||
       LoadNativeProjectForEdit(argv[2],error,source)||!refused()){
        std::cerr<<"Ordinary runtime/editor did not refuse v2: "<<error<<'\n';return 3;}
    Observer gate;
    if(LoadNativeProjectWithFileAccess(argv[2],error,gate)||!refused()||gate.reads!=1){
        std::cerr<<"Ordinary bundle did not refuse v2: "<<error<<'\n';return 3;}
    auto receipt=AuditNativeProjectV2(argv[2],argv[3],error);
    if(!receipt){std::cerr<<error<<'\n';return 1;}
    std::cout<<*receipt<<'\n';return 0;
}
