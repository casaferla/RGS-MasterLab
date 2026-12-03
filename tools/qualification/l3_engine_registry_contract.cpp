#include "l3_canonical_engine_registry.hpp"
#include <cassert>
#include <optional>

using namespace rgsml::app::l3_automatch::canonical;

static_assert(registered_engine(EngineSelection{})->name=="V1");
static_assert(resolve_engine("V1",1U).has_value());
static_assert(!resolve_engine("V2",1U).has_value());
static_assert(!resolve_engine("V1",2U).has_value());
static_assert(!resolve_engine("",1U).has_value());
static_assert(!registered_engine({static_cast<EngineId>(255U),1U}).has_value());

int main() {
    unsigned calls=0U;
    auto work=[&]() -> std::optional<int> { ++calls; return 42; };
    const auto selected=resolve_engine("V1",1U);
    assert(selected);
    assert(dispatch_registered_engine(*selected,work)==42);
    assert(calls==1U);
    assert(!dispatch_registered_engine({EngineId::v1,2U},work));
    assert(!dispatch_registered_engine({static_cast<EngineId>(2U),1U},work));
    assert(calls==1U);
    auto no_candidate=[&]() -> std::optional<int> { ++calls; return {}; };
    assert(!dispatch_registered_engine(*selected,no_candidate));
    assert(calls==2U); // no implicit retry or fallback
    assert(dispatch_registered_engine(EngineSelection{},work)==42); // explicit next-call V1
    assert(calls==3U);
}
