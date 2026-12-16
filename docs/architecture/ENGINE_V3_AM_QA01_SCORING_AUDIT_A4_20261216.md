# Engine V3 — AM-QA01 A4: standalone C++ arithmetic preproduction
2026-12-16 | DEVELOPMENT ONLY, NOT FQ
Continuation A3 85e0f0d91e7599147dff055c227a7d86f3c168d1. Focused CI100 2da6f90d6d706d7be95dbd1d2cd4d56a2d3ead7f / run 49782708907 frozen. HOLD_PRIVATE_TERMINAL_PILOT remains. PO's continuation authorizes preproduction, not lifting HOLD, therefore keep the prototype in this documentary record, no app/src edits, build registration or CI. No native Product/GUI/safety changes.

## Executed independent tests
Standalone C++20 post-loss arithmetic, actually compiled and executed on Linux with GCC 14.2.0 and Clang 17.0.0, flags -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -fno-fast-math -ffp-contract=off. Both: 21 deterministic cases and 10000 random cases passed. Max normalized reconciliation 4.5685219034589768e-15, max normalized error of native-style score against independently accumulated long double oracle 4.5293387587366941e-15 (64 mantissa bits). Same test passed GCC -O1 -g -fsanitize=undefined -fno-sanitize-recover=all, no sanitizer report. These are THREE executions of the same suite, not three independent populations. No Windows/MSVC or actual native measurement/receipt test. Exact previous A2 policy suite is not replaced by this ordinary-case kernel. The input values are already weighted losses; no validation of authentic membership in this prototype.

## Design choices and integration contract
Require ordinary comparable native reason at caller, current authenticated P/G/C population, same component iteration order and effective support. Native Gold reducer remains authoritative. Compare recomputed distances and percentage exactly with independently produced native values in the standalone kernel; if compiler/accumulation order differs, refuse diagnostics rather than alter canonical score. Revisit exact-equality portability using actual native C++ integration on both OS, preserve strict population identities. Separate noncomparable, already-close policy score, unrequested and partial branches in the host adapter, never call this ordinary kernel for them. Compensated sum in normalized units prevents overflowing sum of absolute contributions; tolerance 1e-9 relative to max(1,abs(score)) plus 64 epsilon times sum absolute contributions, explicitly provisional diagnostic engineering policy. Numerical cancellation cannot be repaired by assigning discrepancy to a binding. Native accepted score remains unchanged even if audit refuses. Not a safety tolerance.
Next A4-native: project losses from exact AuthenticatedPairSlot and frozen M07 masses/scales, preserve all row statuses and selectors. Independently compare native reporting and actual M13 receipt. No new rendering solely for ledger. Implement cases for actual native coverage, deadbands, unavailable/partial, protected inclusion, zero support and original vs Fixed reference distinction. Test actual source fixtures and native receipt ownership, Linux/Windows via dedicated four-job V3 CI after HOLD permits focused promotion. Existing A0-A3 documents provide required producer/feature provenance. No tuning to QA01, private corpus holdout sealed.

## Reproducible standalone sources
Extract each fenced block to the indicated filename and compile as described above. No CMake registration or product integration. SHA256 of tested local header 94f4f1da80add8a6bc1b50e186cf64cd520c0279c59a24c708fc3bb81d2968f5; test f5f491c40aa58196fe3a70fd4fc4eccc136cb3cb58fac376180c6b9491dd592f.

### gold_contribution_draft.hpp
```cpp
#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace v3_a4_draft {
// Post-loss arithmetic ONLY. Caller must authenticate canonical population,
// identical row order/support, ordinary comparable reason, and native totals.
// This helper cannot measure features, validate a receipt or authorize Apply.
struct LossPair { double prepared, candidate; };
struct Result {
    std::vector<double> pp;
    double sum_pp, canonical_pp, normalized_error, normalized_tolerance;
};
struct Compensated {
    double sum{}, correction{};
    void add(double x) noexcept {
        const double t = sum + x;
        correction += std::abs(sum) >= std::abs(x) ? (sum-t)+x : (x-t)+sum;
        sum = t;
    }
    double value() const noexcept { return sum + correction; }
};
inline bool finite_nonnegative(double x) noexcept { return std::isfinite(x) && x >= 0; }
// dp, dc, canonical_pp from independently computed native Gold reporting.
// The same E is used for both distances. No clipping or residual allocation.
inline std::optional<Result> decompose_ordinary(
    std::span<const LossPair> rows, double effective_mass,
    double dp, double dc, double canonical_pp) {
    if (rows.empty() || !std::isfinite(effective_mass) || effective_mass <= 0 ||
        !std::isfinite(dp) || dp <= 0 || !finite_nonnegative(dc) ||
        !std::isfinite(canonical_pp)) return {};
    double a=0, b=0;
    for (auto r : rows) {
        if (!finite_nonnegative(r.prepared) || !finite_nonnegative(r.candidate)) return {};
        a += r.prepared; b += r.candidate;
        if (!std::isfinite(a) || !std::isfinite(b)) return {};
    }
    if (a <= 0) return {};
    // Same arithmetic/order as native Gold reducer; require exact match.
    if (std::sqrt(a/effective_mass) != dp || std::sqrt(b/effective_mass) != dc) return {};
    const double q = dc/dp;
    if (!finite_nonnegative(q) || 100*(1-q) != canonical_pp) return {};
    Result out{{},0,canonical_pp,0,0};
    out.pp.reserve(rows.size());
    double scale=std::max(1.0,std::abs(canonical_pp));
    for (auto r : rows) {
        const double delta=r.prepared-r.candidate;
        // Avoid forming b/a, a*b, or a*(1+q). Use q from native distances.
        const double part=q<=1 ? (delta/a)/(1+q) : ((delta/b)*(q/(1+q)))*q;
        const double pp=100*part;
        if (!std::isfinite(pp)) return {};
        out.pp.push_back(pp); scale=std::max(scale,std::abs(pp));
    }
    Compensated net, magnitude;
    for (double pp : out.pp) { net.add(pp/scale); magnitude.add(std::abs(pp)/scale); }
    const double normalized=net.value();
    out.normalized_error=std::abs(normalized-canonical_pp/scale);
    // Initial engineering tolerance for diagnostics, not acoustic safety.
    out.normalized_tolerance=1e-9*(std::max(1.0,std::abs(canonical_pp))/scale)
        +64*std::numeric_limits<double>::epsilon()*magnitude.value();
    if (!finite_nonnegative(out.normalized_error) || !finite_nonnegative(out.normalized_tolerance) ||
        out.normalized_error>out.normalized_tolerance) return {};
    out.sum_pp=normalized*scale;
    if (!std::isfinite(out.sum_pp)) return {};
    return out;
}
} // namespace v3_a4_draft
```

### gold_contribution_test.cpp
```cpp
#include "gold_contribution_draft.hpp"
#include <array>
#include <cassert>
#include <iomanip>
#include <iostream>
#include <random>
using namespace v3_a4_draft;
std::optional<Result> run(std::span<const LossPair> rows, double e=1) {
    double a=0,b=0;
    for(auto r:rows){a+=r.prepared;b+=r.candidate;}
    double dp=std::sqrt(a/e),dc=std::sqrt(b/e);
    return decompose_ordinary(rows,e,dp,dc,100*(1-dc/dp));
}
int main(){
    std::size_t cases=0;
    auto check=[&](std::initializer_list<LossPair> rows, double expected){
        auto r=run(rows); assert(r); assert(std::abs(r->sum_pp-expected)<=1e-10*std::max(1.,std::abs(expected))); ++cases;
    };
    check({{1,1}},0);check({{1,0}},100);check({{1,4}},-100);
    check({{1,2},{2,1}},0);check({{0,0},{1,0}},100);
    check({{1e-300,1e300}},100*(1-1e300));
    check({{1e300,1e300}},0);check({{1e-300,1e-300}},0);
    auto cancel=run(std::array<LossPair,2>{{{1,2},{2,1}}});assert(cancel && cancel->pp[0]<0 && cancel->pp[1]>0);++cases;
    auto reject=[&](std::initializer_list<LossPair> rows, double e=1){assert(!run(rows,e));++cases;};
    reject({});reject({{0,0}});reject({{-1,1}});reject({{1,-1}});
    reject({{1,std::numeric_limits<double>::infinity()}});reject({{std::nan(""),1}});
    reject({{1,1}},0);reject({{1,1}},-1);reject({{1e308,1},{1e308,1}});
    reject({{1e-300,1e300}},1e-300); // native distance calculation overflows
    const std::array<LossPair,1> one{{{1,4}}};
    assert(!decompose_ordinary(one,1,1,2,0));++cases;
    assert(!decompose_ordinary(one,1,1,3,-200));++cases;
    std::mt19937_64 rng(20261216);
    std::uniform_real_distribution<double> base_exp(-140,140),ratio_exp(-100,100),u(0,1);
    std::uniform_int_distribution<int> nrows(1,259);
    double max_reconciliation=0; long double max_oracle=0;
    for(int k=0;k<10000;++k){
        const int n=nrows(rng);const double base=std::pow(10.,base_exp(rng)),ratio=std::pow(10.,ratio_exp(rng));
        std::vector<LossPair> rows; rows.reserve(n);
        long double a=0,b=0;
        for(int i=0;i<n;++i){ LossPair r{base*u(rng),base*ratio*u(rng)};rows.push_back(r);a+=r.prepared;b+=r.candidate; }
        auto result=run(rows);assert(result);
        const long double oracle=100*(1-std::sqrt(b/a));
        const long double err=std::abs(static_cast<long double>(result->canonical_pp)-oracle)/std::max(1.L,std::abs(oracle));
        max_oracle=std::max(max_oracle,err);assert(err<1e-12L);
        const double e=std::abs(result->sum_pp-result->canonical_pp)/std::max(1.,std::abs(result->canonical_pp));
        max_reconciliation=std::max(max_reconciliation,e);assert(e<1e-12);
    }
    std::cout<<std::setprecision(17)<<"deterministic="<<cases<<" random=10000 max_reconciliation="<<max_reconciliation<<" max_long_double_oracle="<<max_oracle<<" long_double_digits="<<std::numeric_limits<long double>::digits<<'\n';
}
```
