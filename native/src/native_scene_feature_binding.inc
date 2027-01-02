// Private ordinary V1 scene display source scope. Independent audit pins
// remain distinct from normal discovery; no physical actor authority.
namespace {
void FeatureRequire(bool ok,std::string_view why){if(!ok)throw std::runtime_error(std::string(why));}
bool FeatureDigest(std::string_view x)
{
    return x.size()==64&&std::ranges::all_of(x,[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});
}
json FeatureStrict(std::string_view bytes)
{
    std::vector<std::set<std::string>> keys;
    return json::parse(bytes.begin(),bytes.end(),[&](int depth,json::parse_event_t event,json& value){
        FeatureRequire(depth>=0&&depth<=64,"Scene feature JSON nesting budget");
        if(event==json::parse_event_t::object_start)keys.emplace_back();
        if(event==json::parse_event_t::key)
            FeatureRequire(!keys.empty()&&keys.back().insert(value.get<std::string>()).second,"Scene feature duplicate JSON member");
        if(event==json::parse_event_t::object_end)keys.pop_back();
        return true;
    });
}
void FeatureKeys(const json& j,std::initializer_list<const char*> keys)
{
    FeatureRequire(j.is_object()&&j.size()==keys.size(),"Scene feature exact object shape required");
    for(auto k:keys)FeatureRequire(j.contains(k),"Scene feature missing required member");
}
std::string FeatureHash(std::string_view bytes){return picosha2::hash256_hex_string(bytes.begin(),bytes.end());}
bool FeaturePortable(std::string_view x)
{
    if(x.empty()||x.size()>1024||x.front()=='/'||x.back()=='/'||x.find("//")!=x.npos)return false;
    if(std::ranges::any_of(x,[](unsigned char c){return c<32||c==127||std::string_view("\\:\"<>|?*").find(c)!=std::string_view::npos;}))return false;
    const auto p=std::filesystem::u8path(x);
    return !p.has_root_path()&&std::ranges::none_of(p,[](const path& part){return part.empty()||part=="."||part=="..";});
}
void FeatureLink(const json& j)
{
    FeatureKeys(j,{"path","sha256"});
    FeatureRequire(j.at("path").is_string()&&FeaturePortable(j.at("path").get_ref<const std::string&>())&&
        j.at("sha256").is_string()&&FeatureDigest(j.at("sha256").get_ref<const std::string&>()),"Invalid scene feature exact file reference");
}
// Trusted quiescent owner-local source, not an adversarial filesystem
// sandbox. The diagnostic is confined to explicit pinned files, and refuses
// on systems where this initial POSIX ownership check is unavailable.
void FeatureLocalDirectory(const path& directory)
{
#ifdef __linux__
    struct stat info{};std::error_code ec;
    FeatureRequire(directory.is_absolute()&&directory.lexically_normal()==directory&&
        std::filesystem::canonical(directory,ec)==directory&&!ec&&::lstat(directory.c_str(),&info)==0&&S_ISDIR(info.st_mode)&&
        info.st_uid==::geteuid()&&!(info.st_mode&(S_IWGRP|S_IWOTH)),"Scene feature requires owner-local canonical directory");
#else
    (void)directory;
    throw std::runtime_error("Scene feature source audit requires Linux owner-local custody");
#endif
}
std::size_t FeatureLocalFile(const path& file,std::size_t cap)
{
#ifdef __linux__
    struct stat info{};std::error_code ec;
    FeatureRequire(file.is_absolute()&&file.lexically_normal()==file&&
        std::filesystem::canonical(file,ec)==file&&!ec&&::lstat(file.c_str(),&info)==0&&S_ISREG(info.st_mode)&&
        info.st_uid==::geteuid()&&info.st_nlink==1&&!(info.st_mode&(S_IWGRP|S_IWOTH)),
        "Scene feature dependency must be exclusive owner-local canonical regular file");
    FeatureRequire(info.st_size>0&&static_cast<std::uintmax_t>(info.st_size)<=cap,"Scene feature dependency byte budget");
    return static_cast<std::size_t>(info.st_size);
#else
    (void)file;(void)cap;
    throw std::runtime_error("Scene feature source audit requires Linux owner-local custody");
#endif
}
struct SceneFeatureClosure final:NativeProjectFileAccess
{
    static constexpr std::size_t FileLimit=128U*1024U*1024U,TotalLimit=512U*1024U*1024U;
    const path root,project;
    const std::map<std::string,std::string> expected;
    const bool discover;
    NativeProjectFileAccess* const observer;
    std::map<std::string,std::string> seen;
    std::map<std::string,std::size_t> sizes;
    std::size_t total=0;
    SceneFeatureClosure(const path& file,const std::map<std::string,std::string>& pins):
        root(file.parent_path()),project(file),expected(pins),discover(false),observer(nullptr)
    {
        FeatureLocalDirectory(root);
        FeatureRequire(!expected.empty()&&expected.size()<=512,"Scene feature complete Project closure inventory budget");
        for(const auto& [name,digest]:expected)FeatureRequire(FeaturePortable(name)&&FeatureDigest(digest)&&
            root/std::filesystem::u8path(name)!=project,"Scene feature invalid complete Project closure member");
    }
    SceneFeatureClosure(const path& file,NativeProjectFileAccess* outer):
        root(file.parent_path()),project(file),expected{},discover(true),observer(outer)
    {FeatureLocalDirectory(root);}
    std::string Name(const path& file)const
    {
        const auto relative=file.lexically_relative(root).generic_string();
        // Validate lexical scope and independent pin BEFORE any filesystem
        // query on a dependency. Even an existing absolute/escape path is refused.
        FeatureRequire(file.is_absolute()&&file.lexically_normal()==file&&FeaturePortable(relative)&&file!=project&&(discover||expected.contains(relative)),
            "Scene feature dependency outside pinned Project-local closure: "+relative);
        return relative;
    }
    void BeforeRead(const path& file)override
    {
        const auto name=Name(file);
        if(observer)observer->BeforeRead(file);
        for(auto parent=file.parent_path();parent!=root;parent=parent.parent_path())FeatureLocalDirectory(parent);
        FeatureLocalDirectory(root);
        const auto size=FeatureLocalFile(file,FileLimit);
        const auto old=sizes.find(name);
        if(old==sizes.end()){
            FeatureRequire(sizes.size()<512&&size<=TotalLimit-total,"Scene feature complete Project closure byte budget");
            sizes.emplace(name,size);total+=size;
        }else FeatureRequire(old->second==size,"Scene feature dependency size changed");
    }
    void AfterRead(const path& file,std::string_view bytes)override
    {
        const auto name=Name(file);
        const auto digest=FeatureHash(bytes);
        FeatureRequire(sizes.contains(name)&&sizes.at(name)==bytes.size()&&FeatureLocalFile(file,FileLimit)==bytes.size()&&
            (discover||digest==expected.at(name)),"Scene feature dependency digest or size mismatch");
        if(observer)observer->AfterRead(file,bytes);
        const auto [it,inserted]=seen.emplace(name,digest);
        FeatureRequire(it->second==digest,"Scene feature dependency changed during load");
        if(inserted){
            auto text=bytes;if(text.starts_with("\xef\xbb\xbf"))text.remove_prefix(3);
            const auto p=text.find_first_not_of(" \t\r\n");
            if(p!=text.npos&&(text[p]=='{'||text[p]=='['))(void)FeatureStrict(text);
        }
    }
    void Complete()
    {
        FeatureRequire(seen.size()==sizes.size()&&(discover||seen==expected),"Scene feature unconsumed Project closure dependency");
        for(const auto& [name,digest]:seen)
            (void)ReadVerified(root/std::filesystem::u8path(name),digest,FileLimit,"Scene feature whole Project final pin",this);
    }
};
struct SceneFeatureFiles
{
    path root;
    NativeProjectFileAccess* gate;
    std::map<std::string,std::string> pins;
    std::pair<path,std::string> Read(const path& parent,const json& link,std::size_t cap)
    {
        FeatureLink(link);
        const auto file=Resolve(parent,link.at("path").get<std::string>());
        const auto rel=file.lexically_relative(root);
        FeatureRequire(!rel.empty()&&*rel.begin()!="..","Scene feature dependency must be ordinary Project-local canonical file");
        const auto name=rel.generic_string();const auto digest=link.at("sha256").get<std::string>();
        FeatureRequire(pins.emplace(name,digest).second,"Scene feature dependency alias refused");
        return {file,ReadVerified(file,link.at("sha256"),cap,"Scene feature",gate)};
    }
};
}
