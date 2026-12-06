#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

namespace rgsml::app::l3_automatch::canonical {
// Static C++ registry. Selection is a value captured before the search;
// unknown identity or contract version never silently falls back.
enum class EngineId:std::uint8_t {v1=1U,qualification_probe=2U,qualification_seed=3U,v2=4U};
enum class EngineScope:std::uint8_t {product,qualification};
struct EngineSelection final {
    EngineId id{EngineId::v1};
    std::uint32_t contract_version{1U};
    EngineScope scope{EngineScope::product};
};
struct EngineDescriptor final {
    EngineSelection selection;
    std::string_view name;
    std::uint32_t implementation_version;
};
inline constexpr EngineDescriptor engine_v1{{EngineId::v1,1U},"V1",1U};
inline constexpr EngineDescriptor engine_probe{
    {EngineId::qualification_probe,1U,EngineScope::qualification},"QualificationProbe",1U};
inline constexpr EngineDescriptor engine_seed{
    {EngineId::qualification_seed,1U,EngineScope::qualification},"QualificationSeed",1U};
inline constexpr EngineDescriptor engine_v2{{EngineId::v2,1U,EngineScope::qualification},"V2",1U};
[[nodiscard]] constexpr bool uses_shared_refinement(EngineId id) noexcept {
    return id==EngineId::v1||id==EngineId::v2;
}
[[nodiscard]] constexpr std::optional<EngineDescriptor> registered_engine(EngineSelection selection) noexcept {
    if(selection.contract_version!=engine_v1.selection.contract_version||
       (selection.scope!=EngineScope::product&&selection.scope!=EngineScope::qualification))return {};
    if(selection.id==EngineId::v1)return EngineDescriptor{selection,engine_v1.name,engine_v1.implementation_version};
    if(selection.id==EngineId::qualification_probe&&selection.scope==EngineScope::qualification)return engine_probe;
    if(selection.id==EngineId::qualification_seed&&selection.scope==EngineScope::qualification)return engine_seed;
    if(selection.id==EngineId::v2)return EngineDescriptor{selection,engine_v2.name,engine_v2.implementation_version};
    return {};
}
[[nodiscard]] constexpr std::optional<EngineSelection> resolve_engine(
    std::string_view name,std::uint32_t contract_version,EngineScope scope=EngineScope::product) noexcept {
    const auto id=name==engine_v1.name?EngineId::v1:
        name==engine_probe.name?EngineId::qualification_probe:
        name==engine_seed.name?EngineId::qualification_seed:
        name==engine_v2.name?EngineId::v2:static_cast<EngineId>(0U);
    const EngineSelection selected{id,contract_version,scope};
    return registered_engine(selected)?std::optional{selected}:std::nullopt;
}
// A V1-only call site must not dispatch the probe accidentally.
template<class V1>
[[nodiscard]] inline auto dispatch_registered_engine(EngineSelection selection,V1&& v1)
    ->decltype(v1()) {
    if(!registered_engine(selection)||selection.id!=EngineId::v1)return {};
    return v1();
}
// Explicit two-implementation seam. The probe is a qualification witness,
// not a new mastering solver or an automatically available Product engine.
template<class V1,class Probe>
[[nodiscard]] inline auto dispatch_registered_engine(EngineSelection selection,V1&& v1,Probe&& probe)
    ->decltype(v1()) {
    if(!registered_engine(selection))return {};
    if(selection.id==EngineId::v1)return v1();
    if(selection.id==EngineId::qualification_probe)return probe();
    return {};
}
// Explicitly dispatch the third, proposal-producing qualification strategy.
template<class V1,class Probe,class Seed>
[[nodiscard]] inline auto dispatch_registered_engine(EngineSelection selection,V1&& v1,Probe&& probe,Seed&& seed)
    ->decltype(v1()) {
    if(!registered_engine(selection))return {};
    if(selection.id==EngineId::v1)return v1();
    if(selection.id==EngineId::qualification_probe)return probe();
    if(selection.id==EngineId::qualification_seed)return seed();
    return {};
}
// V2 requires explicit four-implementation dispatch. Product default
// selection remains the responsibility of the application composition.
template<class V1,class Probe,class Seed,class V2>
[[nodiscard]] inline auto dispatch_registered_engine(EngineSelection selection,V1&& v1,Probe&& probe,Seed&& seed,V2&& v2)
    ->decltype(v1()) {
    if(!registered_engine(selection))return {};
    if(selection.id==EngineId::v2)return v2();
    return dispatch_registered_engine(selection,v1,probe,seed);
}
} // namespace rgsml::app::l3_automatch::canonical
