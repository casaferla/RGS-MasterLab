#pragma once
#include <cstdint>
#include <optional>
#include <string_view>

namespace rgsml::app::l3_automatch::canonical {
// Static C++ registry. Selection is a value captured before the search;
// unknown identity or contract version never silently falls back.
enum class EngineId:std::uint8_t {v1=1U};
struct EngineSelection final {
    EngineId id{EngineId::v1};
    std::uint32_t contract_version{1U};
};
struct EngineDescriptor final {
    EngineSelection selection;
    std::string_view name;
    std::uint32_t implementation_version;
};
inline constexpr EngineDescriptor engine_v1{{EngineId::v1,1U},"V1",1U};
[[nodiscard]] constexpr std::optional<EngineDescriptor> registered_engine(EngineSelection selection) noexcept {
    if(selection.id!=engine_v1.selection.id||
       selection.contract_version!=engine_v1.selection.contract_version)return {};
    return engine_v1;
}
[[nodiscard]] constexpr std::optional<EngineSelection> resolve_engine(
    std::string_view name,std::uint32_t contract_version) noexcept {
    if(name!=engine_v1.name||contract_version!=engine_v1.selection.contract_version)return {};
    return engine_v1.selection;
}
// V1 is the only registered implementation at present. The host supplies
// the strategy invocation, and the same selection drives seeds and search.
template<class V1>
[[nodiscard]] inline auto dispatch_registered_engine(EngineSelection selection,V1&& v1)
    ->decltype(v1()) {
    if(!registered_engine(selection))return {};
    return v1();
}
} // namespace rgsml::app::l3_automatch::canonical
